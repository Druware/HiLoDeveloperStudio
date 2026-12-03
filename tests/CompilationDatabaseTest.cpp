/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "CompilationDatabaseTest.h"

#include <sstream>
#include <string>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "CompilationDatabase.h"
#include "Json.h"
#include "MakefileGenerator.h"
#include "TestUtilities.h"


using namespace HiLo;
using namespace HiLoTest;


// An application with a C and two C++ sources, a shared library that
// shares a source with it and has its own compiler and optimization in
// Debug, and a target built by jam.
static Project
DemoProject(const std::string& directory)
{
	Project project;
	project.name = "Demo";
	project.directory = directory;
	project.configurations.push_back(Configuration{ "Debug",
		{ { "OPTIMIZE", "0" }, { "DEBUG", "1" } } });
	project.configurations.push_back(Configuration{ "Release",
		{ { "OPTIMIZE", "2" }, { "DEBUG", "0" } } });

	Target app;
	app.name = "App";
	app.type = TargetType::Application;
	app.sources = { "src/main.cpp", "src/util.c", "src/shared.cpp" };
	app.headers = { "src/util.h" };
	app.includePaths = { "include", "/opt/include" };
	app.settings = { { "DEFINES", "A=1 B" }, { "CXXFLAGS", "-Wall -Wextra" },
		{ "CFLAGS", "-std=c11" } };
	project.targets.push_back(app);

	Target library;
	library.name = "Lib";
	library.type = TargetType::SharedLibrary;
	library.sources = { "src/shared.cpp", "lib/lib.cc" };
	library.settings = { { "CXX", "clang++" } };
	library.configurationSettings["Debug"] = { { "OPTIMIZE", "2" } };
	project.targets.push_back(library);

	Target kernel;
	kernel.name = "Kernel";
	kernel.jamTarget = "kernel_x86_64";
	kernel.sources = { "kernel/main.cpp" };
	project.targets.push_back(kernel);
	return project;
}


static JsonValue
ParseDatabase(const std::string& text)
{
	JsonValue database;
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(error, ParseJson(text, database, error));
	CPPUNIT_ASSERT(database.IsArray());
	return database;
}


// The flags of an entry between the compiler and "-c <file>", joined with
// spaces, with the project directory written as the Makefile writes it.
static std::string
Flags(const JsonValue& entry, const std::string& directory)
{
	const JsonValue* arguments = entry.Find("arguments");
	CPPUNIT_ASSERT(arguments != nullptr && arguments->Size() >= 3);
	std::string flags;
	for (size_t index = 1; index + 2 < arguments->Size(); index++) {
		std::string flag = arguments->At(index).AsString();
		if (flag.compare(0, directory.size() + 2, "-I" + directory) == 0)
			flag = "-I$(SRCDIR)" + flag.substr(directory.size() + 2);
		flags += (flags.empty() ? "" : " ") + flag;
	}
	return flags;
}


// The value of "NAME := value" in a generated Makefile.
static std::string
MakefileVariable(const std::string& makefile, const std::string& name)
{
	std::istringstream lines(makefile);
	std::string line;
	std::string prefix = name + " := ";
	while (std::getline(lines, line)) {
		if (line.compare(0, prefix.size(), prefix) == 0)
			return line.substr(prefix.size());
	}
	return std::string();
}


CompilationDatabaseTest::CompilationDatabaseTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
CompilationDatabaseTest::TestGenerates()
{
	Project project = DemoProject("/work/demo");
	CPPUNIT_ASSERT_EQUAL(std::string("/work/demo/build/compile_commands.json"),
		CompilationDatabasePath(project));
	CPPUNIT_ASSERT_EQUAL(std::string("[\n"
		"  {\"directory\":\"/work/demo/build/App-Debug\","
			"\"file\":\"/work/demo/src/main.cpp\","
			"\"arguments\":[\"g++\",\"-std=c++17\",\"-O0\",\"-g\","
			"\"-DA=1\",\"-DB\",\"-I/work/demo/include\",\"-I/opt/include\","
			"\"-Wall\",\"-Wextra\",\"-c\",\"/work/demo/src/main.cpp\"]},\n"
		"  {\"directory\":\"/work/demo/build/App-Debug\","
			"\"file\":\"/work/demo/src/util.c\","
			"\"arguments\":[\"gcc\",\"-O0\",\"-g\","
			"\"-DA=1\",\"-DB\",\"-I/work/demo/include\",\"-I/opt/include\","
			"\"-std=c11\",\"-c\",\"/work/demo/src/util.c\"]},\n"
		"  {\"directory\":\"/work/demo/build/App-Debug\","
			"\"file\":\"/work/demo/src/shared.cpp\","
			"\"arguments\":[\"g++\",\"-std=c++17\",\"-O0\",\"-g\","
			"\"-DA=1\",\"-DB\",\"-I/work/demo/include\",\"-I/opt/include\","
			"\"-Wall\",\"-Wextra\",\"-c\",\"/work/demo/src/shared.cpp\"]},\n"
		"  {\"directory\":\"/work/demo/build/Lib-Debug\","
			"\"file\":\"/work/demo/lib/lib.cc\","
			"\"arguments\":[\"clang++\",\"-std=c++17\",\"-O2\",\"-g\","
			"\"-fPIC\",\"-c\",\"/work/demo/lib/lib.cc\"]}\n"
		"]\n"), GenerateCompilationDatabase(project, "Debug"));

	// Release: other optimization, no -g, other build directories.
	JsonValue database = ParseDatabase(
		GenerateCompilationDatabase(project, "Release"));
	CPPUNIT_ASSERT_EQUAL((size_t)4, database.Size());
	CPPUNIT_ASSERT_EQUAL(std::string("/work/demo/build/Lib-Release"),
		database.At(3).StringAt("directory"));
	CPPUNIT_ASSERT_EQUAL(std::string("-std=c++17 -O2 -fPIC"),
		Flags(database.At(3), "/work/demo"));
}


// The database gives clangd the flags the build uses: the same as the
// generated Makefile's CFLAGS and CXXFLAGS.
void
CompilationDatabaseTest::TestMatchesMakefileFlags()
{
	Project project = DemoProject("/work/demo");
	MakefileGenerator generator;
	for (const char* configurationName : { "Debug", "Release" }) {
		const Configuration* configuration
			= project.FindConfiguration(configurationName);
		CPPUNIT_ASSERT(configuration != nullptr);
		JsonValue database = ParseDatabase(
			GenerateCompilationDatabase(project, configurationName));

		std::string app = generator.Generate(project, project.targets[0],
			*configuration);
		CPPUNIT_ASSERT_EQUAL(MakefileVariable(app, "CXXFLAGS"),
			Flags(database.At(0), project.directory));
		CPPUNIT_ASSERT_EQUAL(MakefileVariable(app, "CC"),
			database.At(1).Find("arguments")->At(0).AsString());
		CPPUNIT_ASSERT_EQUAL(MakefileVariable(app, "CFLAGS"),
			Flags(database.At(1), project.directory));

		std::string library = generator.Generate(project, project.targets[1],
			*configuration);
		CPPUNIT_ASSERT_EQUAL(MakefileVariable(library, "CXX"),
			database.At(3).Find("arguments")->At(0).AsString());
		CPPUNIT_ASSERT_EQUAL(MakefileVariable(library, "CXXFLAGS"),
			Flags(database.At(3), project.directory));
	}
}


void
CompilationDatabaseTest::TestEmptyAndUnknownConfiguration()
{
	Project empty;
	empty.directory = "/work/empty";
	CPPUNIT_ASSERT_EQUAL(std::string("[]\n"),
		GenerateCompilationDatabase(empty, "Debug"));

	// Without the configuration's settings: -O0, no -g, its name in the
	// build directory.
	JsonValue database = ParseDatabase(GenerateCompilationDatabase(
		DemoProject("/work/demo"), "Profile"));
	CPPUNIT_ASSERT_EQUAL((size_t)4, database.Size());
	CPPUNIT_ASSERT_EQUAL(std::string("/work/demo/build/App-Profile"),
		database.At(0).StringAt("directory"));
	CPPUNIT_ASSERT_EQUAL(std::string("-std=c++17 -O0 -DA=1 -DB "
		"-I$(SRCDIR)/include -I/opt/include -Wall -Wextra"),
		Flags(database.At(0), "/work/demo"));
}


void
CompilationDatabaseTest::TestWritesWhenChanged()
{
	std::string directory = FreshDirectory("CompilationDatabaseWrite");
	CPPUNIT_ASSERT(!directory.empty());
	Project project = DemoProject(directory);
	std::string path = directory + "/build/compile_commands.json";

	std::string error;
	bool changed = false;
	CPPUNIT_ASSERT_MESSAGE(error, WriteCompilationDatabase(project, "Debug",
		error, &changed));
	CPPUNIT_ASSERT(changed);
	CPPUNIT_ASSERT_EQUAL(GenerateCompilationDatabase(project, "Debug"),
		ReadTextFile(path));

	CPPUNIT_ASSERT_MESSAGE(error, WriteCompilationDatabase(project, "Debug",
		error, &changed));
	CPPUNIT_ASSERT(!changed);

	CPPUNIT_ASSERT_MESSAGE(error, WriteCompilationDatabase(project, "Release",
		error, &changed));
	CPPUNIT_ASSERT(changed);
	CPPUNIT_ASSERT_EQUAL(GenerateCompilationDatabase(project, "Release"),
		ReadTextFile(path));
	CPPUNIT_ASSERT_MESSAGE(error, WriteCompilationDatabase(project, "Release",
		error));

	// Nothing is left beside it.
	std::vector<std::string> entries = DirectoryEntries(directory + "/build");
	CPPUNIT_ASSERT(entries
		== std::vector<std::string>{ "compile_commands.json" });

	// A project directory that does not exist.
	project.directory = directory + "/missing/project";
	error.clear();
	CPPUNIT_ASSERT(!WriteCompilationDatabase(project, "Debug", error,
		&changed));
	CPPUNIT_ASSERT(!changed);
	CPPUNIT_ASSERT_MESSAGE(error, Contains(error, "missing/project"));
}


CppUnit::Test*
CompilationDatabaseTest::suite()
{
	CppUnit::TestSuite* suite
		= new CppUnit::TestSuite("CompilationDatabaseTest");
	suite->addTest(new CppUnit::TestCaller<CompilationDatabaseTest>(
		"Generates", &CompilationDatabaseTest::TestGenerates));
	suite->addTest(new CppUnit::TestCaller<CompilationDatabaseTest>(
		"MatchesMakefileFlags",
		&CompilationDatabaseTest::TestMatchesMakefileFlags));
	suite->addTest(new CppUnit::TestCaller<CompilationDatabaseTest>(
		"EmptyAndUnknownConfiguration",
		&CompilationDatabaseTest::TestEmptyAndUnknownConfiguration));
	suite->addTest(new CppUnit::TestCaller<CompilationDatabaseTest>(
		"WritesWhenChanged", &CompilationDatabaseTest::TestWritesWhenChanged));
	return suite;
}
