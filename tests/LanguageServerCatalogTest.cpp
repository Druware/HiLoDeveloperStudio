/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "LanguageServerCatalogTest.h"

#include <fstream>
#include <map>
#include <string>
#include <sys/stat.h>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "LanguageServerCatalog.h"
#include "TestUtilities.h"


using namespace HiLo;
using namespace HiLoTest;


// Writes a shell script that does nothing to path, executable or not.
static void
WriteScript(const std::string& path, bool executable = true)
{
	std::ofstream(path) << "#!/bin/sh\nexit 0\n";
	CPPUNIT_ASSERT_EQUAL(0, chmod(path.c_str(), executable ? 0755 : 0644));
}


LanguageServerCatalogTest::LanguageServerCatalogTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
LanguageServerCatalogTest::TestLanguageIds()
{
	const struct {
		const char*	path;
		const char*	languageId;
	} kCases[] = {
		{ "main.c", "c" },
		{ "src/main.cpp", "cpp" },
		{ "/a/B.CC", "cpp" },
		{ "x.cxx", "cpp" },
		{ "x.c++", "cpp" },
		{ "View.h", "cpp" },
		{ "View.HPP", "cpp" },
		{ "v.hh", "cpp" },
		{ "v.hxx", "cpp" },
		{ "app.js", "javascript" },
		{ "app.mjs", "javascript" },
		{ "app.cjs", "javascript" },
		{ "App.jsx", "javascriptreact" },
		{ "app.ts", "typescript" },
		{ "App.tsx", "typescriptreact" },
		{ "tool.py", "python" },
		{ "Package.swift", "swift" },
		{ "HiLo.rdef", "" },
		{ "README.md", "" },
		{ "Makefile", "" },
		{ "dir.cpp/file", "" },
		{ "", "" },
		{ "trailing.", "" }
	};
	for (const auto& testCase : kCases) {
		CPPUNIT_ASSERT_EQUAL_MESSAGE(testCase.path,
			std::string(testCase.languageId),
			LspLanguageIdForPath(testCase.path));
	}
}


// Every server is complete and serves languages that files can have.
void
LanguageServerCatalogTest::TestKnownServers()
{
	const std::vector<LanguageServer>& servers = KnownLanguageServers();
	CPPUNIT_ASSERT(!servers.empty());
	CPPUNIT_ASSERT_EQUAL(std::string("clangd"), servers[0].name);

	const char* kPaths[] = { "a.c", "a.cpp", "a.js", "a.jsx", "a.ts",
		"a.tsx", "a.py", "a.swift" };
	for (const LanguageServer& server : servers) {
		CPPUNIT_ASSERT(!server.name.empty());
		CPPUNIT_ASSERT_MESSAGE(server.name, !server.program.empty());
		CPPUNIT_ASSERT_MESSAGE(server.name, !server.languageIds.empty());
		CPPUNIT_ASSERT_MESSAGE(server.name, Contains(server.hint,
			server.name));
		for (const std::string& languageId : server.languageIds) {
			bool known = false;
			for (const char* path : kPaths)
				known = known || LspLanguageIdForPath(path) == languageId;
			CPPUNIT_ASSERT_MESSAGE(server.name + ": " + languageId, known);
		}
	}

	// Each language a file can have has a server.
	for (const char* path : kPaths) {
		CPPUNIT_ASSERT_MESSAGE(path,
			!LanguageServerHint(LspLanguageIdForPath(path)).empty());
	}
}


void
LanguageServerCatalogTest::TestFindsProgramOnPath()
{
	std::string directory = FreshDirectory("LanguageServerCatalogPath");
	CPPUNIT_ASSERT(!directory.empty());
	std::string first = directory + "/first";
	std::string second = directory + "/second";
	CPPUNIT_ASSERT_EQUAL(0, mkdir(first.c_str(), 0755));
	CPPUNIT_ASSERT_EQUAL(0, mkdir(second.c_str(), 0755));
	WriteScript(first + "/plain", false);
	WriteScript(second + "/plain");
	WriteScript(second + "/tool");
	WriteScript(first + "/tool");
	CPPUNIT_ASSERT_EQUAL(0, mkdir((first + "/folder").c_str(), 0755));

	std::string path = "/nonexistent/bin:" + first + ":" + second;
	CPPUNIT_ASSERT_EQUAL(first + "/tool", FindProgramOnPath("tool", path));
	// Not executable, or a directory: the next one, or none.
	CPPUNIT_ASSERT_EQUAL(second + "/plain", FindProgramOnPath("plain", path));
	CPPUNIT_ASSERT_EQUAL(std::string(), FindProgramOnPath("folder", path));
	CPPUNIT_ASSERT_EQUAL(std::string(), FindProgramOnPath("missing", path));
	CPPUNIT_ASSERT_EQUAL(std::string(), FindProgramOnPath("tool", ""));
	CPPUNIT_ASSERT_EQUAL(std::string(), FindProgramOnPath("", path));

	// A path is taken as it is.
	CPPUNIT_ASSERT_EQUAL(second + "/tool",
		FindProgramOnPath(second + "/tool", ""));
	CPPUNIT_ASSERT_EQUAL(std::string(),
		FindProgramOnPath(first + "/plain", path));
}


void
LanguageServerCatalogTest::TestFindsServerByPreference()
{
	std::string directory = FreshDirectory("LanguageServerCatalogServers");
	CPPUNIT_ASSERT(!directory.empty());

	std::string executable = "unchanged";
	CPPUNIT_ASSERT(FindLanguageServer("python", directory, &executable)
		== nullptr);
	CPPUNIT_ASSERT_EQUAL(std::string("unchanged"), executable);

	WriteScript(directory + "/pyright-langserver");
	const LanguageServer* server = FindLanguageServer("python", directory,
		&executable);
	CPPUNIT_ASSERT(server != nullptr);
	CPPUNIT_ASSERT_EQUAL(std::string("pyright"), server->name);
	CPPUNIT_ASSERT_EQUAL(directory + "/pyright-langserver", executable);

	// pylsp comes first when both are there.
	WriteScript(directory + "/pylsp");
	server = FindLanguageServer("python", directory, &executable);
	CPPUNIT_ASSERT(server != nullptr);
	CPPUNIT_ASSERT_EQUAL(std::string("pylsp"), server->name);
	CPPUNIT_ASSERT_EQUAL(directory + "/pylsp", executable);

	CPPUNIT_ASSERT(FindLanguageServer("cpp", directory) == nullptr);
	WriteScript(directory + "/clangd");
	for (const char* languageId : { "c", "cpp" }) {
		server = FindLanguageServer(languageId, directory);
		CPPUNIT_ASSERT(server != nullptr);
		CPPUNIT_ASSERT_EQUAL(std::string("clangd"), server->name);
	}
	CPPUNIT_ASSERT(FindLanguageServer("rust", directory) == nullptr);
	CPPUNIT_ASSERT(FindLanguageServer("", directory) == nullptr);
}


void
LanguageServerCatalogTest::TestCommandAndHint()
{
	const LanguageServer& clangd = KnownLanguageServers()[0];
	Command command = LanguageServerCommand(clangd, "/bin/clangd",
		"/boot/home/project");
	CPPUNIT_ASSERT_EQUAL(std::string("/boot/home/project"),
		command.workingDirectory);
	CPPUNIT_ASSERT_EQUAL(clangd.arguments.size() + 1,
		command.arguments.size());
	CPPUNIT_ASSERT_EQUAL(std::string("/bin/clangd"), command.arguments[0]);
	CPPUNIT_ASSERT(std::vector<std::string>(command.arguments.begin() + 1,
		command.arguments.end()) == clangd.arguments);
	CPPUNIT_ASSERT(command.environment.empty());

	CPPUNIT_ASSERT(Contains(LanguageServerHint("cpp"), "clangd"));
	CPPUNIT_ASSERT(Contains(LanguageServerHint("python"), "pylsp"));
	CPPUNIT_ASSERT(Contains(LanguageServerHint("typescript"),
		"typescript-language-server"));
	CPPUNIT_ASSERT(Contains(LanguageServerHint("swift"), "sourcekit-lsp"));
	CPPUNIT_ASSERT_EQUAL(std::string(), LanguageServerHint("rust"));
}


// The settings' "key = command line" text, both ways, and the server a
// chosen command line starts.
void
LanguageServerCatalogTest::TestChosenCommands()
{
	const std::map<std::string, std::string> commands
		= ParseLanguageServerCommands("  swift =  sourcekit-lsp  \n"
			"cpp=/opt/llvm/bin/clangd\t--log=verbose\r\n"
			"rust = rust-analyzer\npython =\nno equals sign\n");
	CPPUNIT_ASSERT_EQUAL((size_t)2, commands.size());
	CPPUNIT_ASSERT_EQUAL(std::string("/opt/llvm/bin/clangd\t--log=verbose"),
		commands.at("cpp"));
	CPPUNIT_ASSERT_EQUAL(std::string("sourcekit-lsp"), commands.at("swift"));
	CPPUNIT_ASSERT_EQUAL(std::string("cpp = /opt/llvm/bin/clangd\t"
		"--log=verbose\nswift = sourcekit-lsp\n"),
		LanguageServerCommandsText(commands));
	CPPUNIT_ASSERT(ParseLanguageServerCommands(
		LanguageServerCommandsText(commands)) == commands);
	CPPUNIT_ASSERT_EQUAL(std::string(),
		LanguageServerCommandsText({ { "python", " " } }));
	CPPUNIT_ASSERT_EQUAL((size_t)4, LanguageServerChoices().size());

	LanguageServer server;
	CPPUNIT_ASSERT(ChosenLanguageServer(commands.at("cpp"), { "c", "cpp" },
		server));
	CPPUNIT_ASSERT_EQUAL(std::string("clangd"), server.name);
	CPPUNIT_ASSERT_EQUAL(std::string("/opt/llvm/bin/clangd"), server.program);
	CPPUNIT_ASSERT(server.arguments
		== std::vector<std::string>{ "--log=verbose" });
	CPPUNIT_ASSERT(server.languageIds
		== (std::vector<std::string>{ "c", "cpp" }));
	CPPUNIT_ASSERT_MESSAGE(server.hint,
		Contains(server.hint, "/opt/llvm/bin/clangd was not found"));
	CPPUNIT_ASSERT(ChosenLanguageServer("pylsp", { "python" }, server));
	CPPUNIT_ASSERT_EQUAL(std::string("pylsp"), server.name);
	CPPUNIT_ASSERT(server.arguments.empty());
	CPPUNIT_ASSERT(!ChosenLanguageServer(" \t ", { "python" }, server));
}


CppUnit::Test*
LanguageServerCatalogTest::suite()
{
	CppUnit::TestSuite* suite
		= new CppUnit::TestSuite("LanguageServerCatalogTest");
	suite->addTest(new CppUnit::TestCaller<LanguageServerCatalogTest>(
		"LanguageIds", &LanguageServerCatalogTest::TestLanguageIds));
	suite->addTest(new CppUnit::TestCaller<LanguageServerCatalogTest>(
		"KnownServers", &LanguageServerCatalogTest::TestKnownServers));
	suite->addTest(new CppUnit::TestCaller<LanguageServerCatalogTest>(
		"FindsProgramOnPath",
		&LanguageServerCatalogTest::TestFindsProgramOnPath));
	suite->addTest(new CppUnit::TestCaller<LanguageServerCatalogTest>(
		"FindsServerByPreference",
		&LanguageServerCatalogTest::TestFindsServerByPreference));
	suite->addTest(new CppUnit::TestCaller<LanguageServerCatalogTest>(
		"CommandAndHint", &LanguageServerCatalogTest::TestCommandAndHint));
	suite->addTest(new CppUnit::TestCaller<LanguageServerCatalogTest>(
		"ChosenCommands", &LanguageServerCatalogTest::TestChosenCommands));
	return suite;
}
