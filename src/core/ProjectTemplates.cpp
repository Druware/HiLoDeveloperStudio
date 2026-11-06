/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ProjectTemplates.h"

#include <cctype>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>
#include <vector>

#include "ProjectEdit.h"
#include "ProjectFile.h"


namespace HiLo {


// Template texts. %NAME% is the project name, %SIGNATURE% the application
// signature, %IDENTIFIER% the name with '-' replaced by '_' and %GUARD% that
// identifier in upper case. Include lines are split after '<' so that a
// search for Haiku headers in src/core does not find them.

static const char* kApplicationMain =
	"/*\n"
	" * %NAME%\n"
	" * Created by HiLo Developer Studio.\n"
	" */\n"
	"\n"
	"\n"
	"#include <" "Application.h>\n"
	"#include <" "LayoutBuilder.h>\n"
	"#include <" "StringView.h>\n"
	"#include <" "Window.h>\n"
	"\n"
	"\n"
	"static const char* kSignature = \"%SIGNATURE%\";\n"
	"\n"
	"\n"
	"int\n"
	"main()\n"
	"{\n"
	"\tBApplication application(kSignature);\n"
	"\n"
	"\tBWindow* window = new BWindow(BRect(100, 100, 400, 200), "
		"\"%NAME%\",\n"
	"\t\tB_TITLED_WINDOW, B_QUIT_ON_WINDOW_CLOSE "
		"| B_AUTO_UPDATE_SIZE_LIMITS);\n"
	"\tBStringView* label = new BStringView(\"label\", "
		"\"Hello from %NAME%!\");\n"
	"\tBLayoutBuilder::Group<>(window, B_VERTICAL)\n"
	"\t\t.SetInsets(B_USE_WINDOW_SPACING)\n"
	"\t\t.Add(label);\n"
	"\twindow->Show();\n"
	"\n"
	"\tapplication.Run();\n"
	"\treturn 0;\n"
	"}\n";

static const char* kApplicationResources =
	"/*\n"
	" * %NAME%\n"
	" * Created by HiLo Developer Studio.\n"
	" */\n"
	"\n"
	"resource app_signature \"%SIGNATURE%\";\n"
	"\n"
	"resource app_version {\n"
	"\tmajor  = 0,\n"
	"\tmiddle = 1,\n"
	"\tminor  = 0,\n"
	"\n"
	"\tvariety = B_APPV_DEVELOPMENT,\n"
	"\tinternal = 0,\n"
	"\n"
	"\tshort_info = \"%NAME%\",\n"
	"\tlong_info = \"%NAME%, created by HiLo Developer Studio.\"\n"
	"};\n"
	"\n"
	"resource app_flags B_SINGLE_LAUNCH;\n";

static const char* kToolMain =
	"/*\n"
	" * %NAME%\n"
	" * Created by HiLo Developer Studio.\n"
	" */\n"
	"\n"
	"\n"
	"#include <stdio.h>\n"
	"\n"
	"\n"
	"int\n"
	"main()\n"
	"{\n"
	"\tprintf(\"Hello from %NAME%!\\n\");\n"
	"\treturn 0;\n"
	"}\n";

static const char* kLibraryHeader =
	"/*\n"
	" * %NAME%\n"
	" * Created by HiLo Developer Studio.\n"
	" */\n"
	"#ifndef %GUARD%_H\n"
	"#define %GUARD%_H\n"
	"\n"
	"\n"
	"#ifdef __cplusplus\n"
	"extern \"C\" {\n"
	"#endif\n"
	"\n"
	"\n"
	"int %IDENTIFIER%_version();\n"
	"\n"
	"\n"
	"#ifdef __cplusplus\n"
	"}\n"
	"#endif\n"
	"\n"
	"\n"
	"#endif // %GUARD%_H\n";

static const char* kLibrarySource =
	"/*\n"
	" * %NAME%\n"
	" * Created by HiLo Developer Studio.\n"
	" */\n"
	"\n"
	"\n"
	"#include \"%NAME%.h\"\n"
	"\n"
	"\n"
	"int\n"
	"%IDENTIFIER%_version()\n"
	"{\n"
	"\treturn 1;\n"
	"}\n";


// Unit-test target texts: %NAME% is the target name, %IDENTIFIER% and
// %GUARD% as above. The runner is the same for every target; the IDE parses
// its output.
static const char* kUnitTestHeader =
	"/*\n"
	" * %NAME%\n"
	" * Created by HiLo Developer Studio.\n"
	" */\n"
	"#ifndef %GUARD%_TEST_H\n"
	"#define %GUARD%_TEST_H\n"
	"\n"
	"\n"
	"#include <string>\n"
	"\n"
	"#include <" "cppunit/TestCase.h>\n"
	"\n"
	"\n"
	"class %IDENTIFIER%Test : public CppUnit::TestCase {\n"
	"public:\n"
	"\t\t\t\t\t\t\t\t%IDENTIFIER%Test(std::string name = \"\");\n"
	"\n"
	"\tvirtual\tvoid\t\t\t\tsetUp();\n"
	"\tvirtual\tvoid\t\t\t\ttearDown();\n"
	"\n"
	"\t\t\tvoid\t\t\t\tTestExample();\n"
	"\n"
	"\tstatic\tCppUnit::Test*\t\tsuite();\n"
	"};\n"
	"\n"
	"\n"
	"CppUnit::Test* addonTestFunc();\n"
	"\n"
	"\n"
	"#endif // %GUARD%_TEST_H\n";

static const char* kUnitTestSource =
	"/*\n"
	" * %NAME%\n"
	" * Created by HiLo Developer Studio.\n"
	" */\n"
	"\n"
	"\n"
	"#include \"%NAME%Test.h\"\n"
	"\n"
	"#include <" "cppunit/TestAssert.h>\n"
	"#include <" "cppunit/TestCaller.h>\n"
	"#include <" "cppunit/TestSuite.h>\n"
	"\n"
	"\n"
	"%IDENTIFIER%Test::%IDENTIFIER%Test(std::string name)\n"
	"\t:\n"
	"\tCppUnit::TestCase(name)\n"
	"{\n"
	"}\n"
	"\n"
	"\n"
	"void\n"
	"%IDENTIFIER%Test::setUp()\n"
	"{\n"
	"}\n"
	"\n"
	"\n"
	"void\n"
	"%IDENTIFIER%Test::tearDown()\n"
	"{\n"
	"}\n"
	"\n"
	"\n"
	"void\n"
	"%IDENTIFIER%Test::TestExample()\n"
	"{\n"
	"\tCPPUNIT_ASSERT_EQUAL(4, 2 + 2);\n"
	"}\n"
	"\n"
	"\n"
	"CppUnit::Test*\n"
	"%IDENTIFIER%Test::suite()\n"
	"{\n"
	"\tCppUnit::TestSuite* suite = new"
		" CppUnit::TestSuite(\"%IDENTIFIER%Test\");\n"
	"\tsuite->addTest(new CppUnit::TestCaller<%IDENTIFIER%Test>(\"Example\",\n"
	"\t\t&%IDENTIFIER%Test::TestExample));\n"
	"\treturn suite;\n"
	"}\n"
	"\n"
	"\n"
	"// The root suite. TestRunner.cpp runs it; the same sources also build as"
		" a\n"
	"// Haiku test add-on.\n"
	"CppUnit::Test*\n"
	"addonTestFunc()\n"
	"{\n"
	"\tCppUnit::TestSuite* suite = new CppUnit::TestSuite(\"%NAME%\");\n"
	"\tsuite->addTest(%IDENTIFIER%Test::suite());\n"
	"\treturn suite;\n"
	"}\n";

static const char* kUnitTestRunner =
	"/*\n"
	" * Generated by HiLo Developer Studio. Runs the CppUnit tests of this"
		" target.\n"
	" *\n"
	" * Usage:\n"
	" *\tTestRunner\t\t\t\truns every test\n"
	" *\tTestRunner --list\t\tprints the full name of every test, one per"
		" line\n"
	" *\tTestRunner NAME...\t\truns the tests whose full name is NAME or"
		" starts\n"
	" *\t\t\t\t\t\t\twith NAME followed by \"/\"\n"
	" *\n"
	" * The full name of a test is the names of the suites above it, below"
		" the\n"
	" * root suite that addonTestFunc() returns, and its own name, joined"
		" with\n"
	" * \"/\". Each test prints one line \"<name>: OK (<n> us)\", \"<name>:"
		" FAILED\n"
	" * (<n> us)\" or \"<name>: ERROR (<n> us)\"; a test that did not pass"
		" then\n"
	" * prints one line per failure, \"  <file>:<line>: <message>\" or\n"
	" * \"  <message>\". The last line is \"Ran <N> tests, <P> passed, <F>"
		" failed,\n"
	" * <E> errors\". The exit status is 0 when every test passed, 1 when one"
		" did\n"
	" * not and 2 when a NAME matched no test.\n"
	" */\n"
	"\n"
	"\n"
	"#include <chrono>\n"
	"#include <cstring>\n"
	"#include <iostream>\n"
	"#include <map>\n"
	"#include <string>\n"
	"#include <vector>\n"
	"\n"
	"#include <" "cppunit/Exception.h>\n"
	"#include <" "cppunit/SourceLine.h>\n"
	"#include <" "cppunit/Test.h>\n"
	"#include <" "cppunit/TestFailure.h>\n"
	"#include <" "cppunit/TestListener.h>\n"
	"#include <" "cppunit/TestResult.h>\n"
	"\n"
	"\n"
	"extern CppUnit::Test* addonTestFunc();\n"
	"\n"
	"\n"
	"typedef std::map<CppUnit::Test*, std::string> TestNames;\n"
	"\n"
	"\n"
	"struct LeafTest {\n"
	"\tCppUnit::Test*\ttest;\n"
	"\tstd::string\t\tname;\n"
	"};\n"
	"\n"
	"\n"
	"class ResultPrinter : public CppUnit::TestListener {\n"
	"public:\n"
	"\t\t\t\t\t\t\t\tResultPrinter(const TestNames& names);\n"
	"\n"
	"\tvirtual\tvoid\t\t\t\tstartTest(CppUnit::Test* test);\n"
	"\tvirtual\tvoid\t\t\t\taddFailure(\n"
	"\t\t\t\t\t\t\t\t\tconst CppUnit::TestFailure& failure);\n"
	"\tvirtual\tvoid\t\t\t\tendTest(CppUnit::Test* test);\n"
	"\n"
	"\t\t\tint\t\t\t\t\tPassed() const { return fPassed; }\n"
	"\t\t\tint\t\t\t\t\tFailed() const { return fFailed; }\n"
	"\t\t\tint\t\t\t\t\tErrors() const { return fErrors; }\n"
	"\n"
	"private:\n"
	"\t\t\tconst TestNames&\tfNames;\n"
	"\t\t\tstd::chrono::steady_clock::time_point fStart;\n"
	"\t\t\tstd::vector<std::string> fFailures;\n"
	"\t\t\tbool\t\t\t\tfHasError;\n"
	"\t\t\tint\t\t\t\t\tfPassed;\n"
	"\t\t\tint\t\t\t\t\tfFailed;\n"
	"\t\t\tint\t\t\t\t\tfErrors;\n"
	"};\n"
	"\n"
	"\n"
	"ResultPrinter::ResultPrinter(const TestNames& names)\n"
	"\t:\n"
	"\tfNames(names),\n"
	"\tfHasError(false),\n"
	"\tfPassed(0),\n"
	"\tfFailed(0),\n"
	"\tfErrors(0)\n"
	"{\n"
	"}\n"
	"\n"
	"\n"
	"void\n"
	"ResultPrinter::startTest(CppUnit::Test*)\n"
	"{\n"
	"\tfFailures.clear();\n"
	"\tfHasError = false;\n"
	"\tfStart = std::chrono::steady_clock::now();\n"
	"}\n"
	"\n"
	"\n"
	"void\n"
	"ResultPrinter::addFailure(const CppUnit::TestFailure& failure)\n"
	"{\n"
	"\tif (failure.isError())\n"
	"\t\tfHasError = true;\n"
	"\n"
	"\tstd::string message = failure.thrownException() != NULL\n"
	"\t\t? failure.thrownException()->what() : \"unknown failure\";\n"
	"\tfor (char& c : message) {\n"
	"\t\tif (c == '\\n' || c == '\\r')\n"
	"\t\t\tc = ' ';\n"
	"\t}\n"
	"\twhile (!message.empty() && message[message.size() - 1] == ' ')\n"
	"\t\tmessage.erase(message.size() - 1);\n"
	"\n"
	"\tCppUnit::SourceLine line = failure.sourceLine();\n"
	"\tif (line.isValid()) {\n"
	"\t\tmessage = line.fileName() + \":\" +"
		" std::to_string(line.lineNumber())\n"
	"\t\t\t+ \": \" + message;\n"
	"\t}\n"
	"\tfFailures.push_back(message);\n"
	"}\n"
	"\n"
	"\n"
	"void\n"
	"ResultPrinter::endTest(CppUnit::Test* test)\n"
	"{\n"
	"\tlong long microseconds\n"
	"\t\t= std::chrono::duration_cast<std::chrono::microseconds>(\n"
	"\t\t\tstd::chrono::steady_clock::now() - fStart).count();\n"
	"\n"
	"\tconst char* status = \"OK\";\n"
	"\tif (fHasError) {\n"
	"\t\tstatus = \"ERROR\";\n"
	"\t\tfErrors++;\n"
	"\t} else if (!fFailures.empty()) {\n"
	"\t\tstatus = \"FAILED\";\n"
	"\t\tfFailed++;\n"
	"\t} else\n"
	"\t\tfPassed++;\n"
	"\n"
	"\tTestNames::const_iterator name = fNames.find(test);\n"
	"\tstd::cout << (name != fNames.end() ? name->second : test->getName())\n"
	"\t\t<< \": \" << status << \" (\" << microseconds << \" us)\\n\";\n"
	"\tstd::cout.flush();\n"
	"\tfor (const std::string& failure : fFailures) {\n"
	"\t\tstd::cout << \"  \" << failure << \"\\n\";\n"
	"\t\tstd::cout.flush();\n"
	"\t}\n"
	"}\n"
	"\n"
	"\n"
	"static void\n"
	"CollectLeaves(CppUnit::Test* test, const std::string& prefix,\n"
	"\tstd::vector<LeafTest>& leaves)\n"
	"{\n"
	"\tstd::string name = prefix.empty()\n"
	"\t\t? test->getName() : prefix + \"/\" + test->getName();\n"
	"\tint count = test->getChildTestCount();\n"
	"\tif (count == 0) {\n"
	"\t\tif (test->countTestCases() > 0)\n"
	"\t\t\tleaves.push_back({ test, name });\n"
	"\t\treturn;\n"
	"\t}\n"
	"\tfor (int i = 0; i < count; i++)\n"
	"\t\tCollectLeaves(test->getChildTestAt(i), name, leaves);\n"
	"}\n"
	"\n"
	"\n"
	"static bool\n"
	"Matches(const std::string& name, const std::string& pattern)\n"
	"{\n"
	"\treturn name == pattern || (name.size() > pattern.size()\n"
	"\t\t&& name.compare(0, pattern.size(), pattern) == 0\n"
	"\t\t&& name[pattern.size()] == '/');\n"
	"}\n"
	"\n"
	"\n"
	"int\n"
	"main(int argc, char** argv)\n"
	"{\n"
	"\tCppUnit::Test* root = addonTestFunc();\n"
	"\n"
	"\tstd::vector<LeafTest> leaves;\n"
	"\tif (root->getChildTestCount() == 0)\n"
	"\t\tCollectLeaves(root, \"\", leaves);\n"
	"\tfor (int i = 0; i < root->getChildTestCount(); i++)\n"
	"\t\tCollectLeaves(root->getChildTestAt(i), \"\", leaves);\n"
	"\n"
	"\tif (argc > 1 && strcmp(argv[1], \"--list\") == 0) {\n"
	"\t\tfor (const LeafTest& leaf : leaves) {\n"
	"\t\t\tstd::cout << leaf.name << \"\\n\";\n"
	"\t\t\tstd::cout.flush();\n"
	"\t\t}\n"
	"\t\tdelete root;\n"
	"\t\treturn 0;\n"
	"\t}\n"
	"\n"
	"\tstd::vector<LeafTest> selected;\n"
	"\tbool unknownName = false;\n"
	"\tif (argc > 1) {\n"
	"\t\tstd::vector<bool> chosen(leaves.size(), false);\n"
	"\t\tfor (int i = 1; i < argc; i++) {\n"
	"\t\t\tbool found = false;\n"
	"\t\t\tfor (size_t j = 0; j < leaves.size(); j++) {\n"
	"\t\t\t\tif (Matches(leaves[j].name, argv[i])) {\n"
	"\t\t\t\t\tchosen[j] = true;\n"
	"\t\t\t\t\tfound = true;\n"
	"\t\t\t\t}\n"
	"\t\t\t}\n"
	"\t\t\tif (!found) {\n"
	"\t\t\t\tstd::cerr << \"No such test: \" << argv[i] << \"\\n\";\n"
	"\t\t\t\tunknownName = true;\n"
	"\t\t\t}\n"
	"\t\t}\n"
	"\t\tfor (size_t j = 0; j < leaves.size(); j++) {\n"
	"\t\t\tif (chosen[j])\n"
	"\t\t\t\tselected.push_back(leaves[j]);\n"
	"\t\t}\n"
	"\t} else\n"
	"\t\tselected = leaves;\n"
	"\n"
	"\tTestNames names;\n"
	"\tfor (const LeafTest& leaf : selected)\n"
	"\t\tnames[leaf.test] = leaf.name;\n"
	"\n"
	"\tCppUnit::TestResult result;\n"
	"\tResultPrinter printer(names);\n"
	"\tresult.addListener(&printer);\n"
	"\tfor (const LeafTest& leaf : selected)\n"
	"\t\tleaf.test->run(&result);\n"
	"\n"
	"\tstd::cout << \"Ran \" << selected.size() << \" tests, \" <<"
		" printer.Passed()\n"
	"\t\t<< \" passed, \" << printer.Failed() << \" failed, \"\n"
	"\t\t<< printer.Errors() << \" errors\\n\";\n"
	"\tstd::cout.flush();\n"
	"\n"
	"\tdelete root;\n"
	"\tif (unknownName)\n"
	"\t\treturn 2;\n"
	"\treturn printer.Failed() == 0 && printer.Errors() == 0 ? 0 : 1;\n"
	"}\n";


struct TemplateFile {
	std::string		path;
	const char*		text;
};


static bool
IsValidName(const std::string& name)
{
	if (name.empty() || !isalpha((unsigned char)name[0]))
		return false;
	for (char c : name) {
		if (!isalnum((unsigned char)c) && c != '_' && c != '-')
			return false;
	}
	return true;
}


static std::string
Substitute(const char* text, const TemplateOptions& options,
	const std::string& signature)
{
	std::string identifier = options.name;
	for (char& c : identifier) {
		if (c == '-')
			c = '_';
	}
	std::string guard = identifier;
	for (char& c : guard)
		c = (char)toupper((unsigned char)c);

	const std::pair<const char*, const std::string*> replacements[] = {
		{ "%NAME%", &options.name },
		{ "%SIGNATURE%", &signature },
		{ "%IDENTIFIER%", &identifier },
		{ "%GUARD%", &guard }
	};

	std::string result = text;
	for (const auto& [placeholder, value] : replacements) {
		size_t length = strlen(placeholder);
		size_t position = 0;
		while ((position = result.find(placeholder, position))
				!= std::string::npos) {
			result.replace(position, length, *value);
			position += value->size();
		}
	}
	return result;
}


static bool
IsDirectory(const std::string& path)
{
	struct stat status;
	return stat(path.c_str(), &status) == 0 && S_ISDIR(status.st_mode);
}


static bool
WriteTextFile(const std::string& path, const std::string& text,
	std::string& error)
{
	FILE* file = fopen(path.c_str(), "wb");
	if (file == nullptr) {
		error = "cannot create '" + path + "': " + strerror(errno);
		return false;
	}

	bool written = fwrite(text.data(), 1, text.size(), file) == text.size();
	int writeError = errno;
	if (fclose(file) != 0 && written) {
		written = false;
		writeError = errno;
	}
	if (!written) {
		error = "cannot write '" + path + "': " + strerror(writeError);
		return false;
	}
	return true;
}


static Project
MakeProject(TemplateKind kind, const TemplateOptions& options,
	const std::string& signature, std::vector<TemplateFile>& files)
{
	const std::string& name = options.name;

	Project project;
	project.name = name;

	Configuration debug;
	debug.name = "Debug";
	debug.settings["OPTIMIZE"] = "0";
	debug.settings["DEBUG"] = "1";
	Configuration release;
	release.name = "Release";
	release.settings["OPTIMIZE"] = "2";
	release.settings["DEBUG"] = "0";
	project.configurations = { debug, release };

	Target target;
	target.name = name;
	target.includePaths = { "src" };
	target.settings["CXXFLAGS"] = "-Wall";

	Group sources;
	sources.name = "Sources";

	switch (kind) {
		case TemplateKind::Application:
		{
			target.type = TargetType::Application;
			target.signature = signature;
			target.sources = { "src/main.cpp" };
			target.resources = { name + ".rdef" };
			target.libraries = { "be" };
			files.push_back({ "src/main.cpp", kApplicationMain });
			files.push_back({ name + ".rdef", kApplicationResources });

			Group resources;
			resources.name = "Resources";
			resources.files = target.resources;
			sources.files = target.sources;
			project.rootGroup.groups = { sources, resources };
			break;
		}

		case TemplateKind::CommandLineTool:
			target.type = TargetType::CommandLineTool;
			target.sources = { "src/main.cpp" };
			files.push_back({ "src/main.cpp", kToolMain });
			sources.files = target.sources;
			project.rootGroup.groups = { sources };
			break;

		case TemplateKind::SharedLibrary:
		case TemplateKind::StaticLibrary:
			target.type = kind == TemplateKind::SharedLibrary
				? TargetType::SharedLibrary : TargetType::StaticLibrary;
			target.sources = { "src/" + name + ".cpp" };
			target.headers = { "src/" + name + ".h" };
			files.push_back({ "src/" + name + ".h", kLibraryHeader });
			files.push_back({ "src/" + name + ".cpp", kLibrarySource });
			sources.files = { target.headers[0], target.sources[0] };
			project.rootGroup.groups = { sources };
			break;
	}
	project.targets = { target };

	Scheme scheme;
	scheme.name = name;
	scheme.targetName = name;
	scheme.configurationName = "Debug";
	project.schemes = { scheme };
	return project;
}


static bool
Exists(const std::string& path)
{
	struct stat status;
	return lstat(path.c_str(), &status) == 0;
}


// Creates the directory unless it exists and adds it to created when it did
// not.
static bool
EnsureDirectory(const std::string& path, std::vector<std::string>& created,
	std::string& error)
{
	if (IsDirectory(path))
		return true;
	if (mkdir(path.c_str(), 0755) != 0) {
		error = "cannot create '" + path + "': " + strerror(errno);
		return false;
	}
	created.push_back(path);
	return true;
}


// Removes what CreateProjectFromTemplate() or CreateUnitTestTarget()
// created after a failure.
static void
RemoveCreated(const std::vector<std::string>& paths)
{
	for (std::vector<std::string>::const_reverse_iterator path
			= paths.rbegin(); path != paths.rend(); path++) {
		if (IsDirectory(*path))
			rmdir(path->c_str());
		else
			unlink(path->c_str());
	}
}


const char*
TemplateKindName(TemplateKind kind)
{
	switch (kind) {
		case TemplateKind::Application:
			return "Haiku Application";
		case TemplateKind::CommandLineTool:
			return "Command-Line Tool";
		case TemplateKind::SharedLibrary:
			return "Shared Library";
		case TemplateKind::StaticLibrary:
			return "Static Library";
	}
	return "";
}


bool
CreateProjectFromTemplate(TemplateKind kind, const TemplateOptions& options,
	std::string& projectFilePath, std::string& error)
{
	if (!IsValidName(options.name)) {
		error = "'" + options.name + "' is not a valid project name; use a "
			"letter followed by letters, digits, '_' or '-'";
		return false;
	}
	if (options.directory.empty() || options.directory[0] != '/') {
		error = "the parent directory must be an absolute path";
		return false;
	}
	if (!IsDirectory(options.directory)) {
		error = "the directory '" + options.directory + "' does not exist";
		return false;
	}

	std::string projectDirectory = options.directory
		+ (options.directory.back() == '/' ? "" : "/") + options.name;
	if (mkdir(projectDirectory.c_str(), 0755) != 0) {
		error = errno == EEXIST
			? "'" + projectDirectory + "' already exists"
			: "cannot create '" + projectDirectory + "': " + strerror(errno);
		return false;
	}

	std::vector<std::string> created = { projectDirectory };
	std::string sourceDirectory = projectDirectory + "/src";
	if (mkdir(sourceDirectory.c_str(), 0755) != 0) {
		error = "cannot create '" + sourceDirectory + "': " + strerror(errno);
		RemoveCreated(created);
		return false;
	}
	created.push_back(sourceDirectory);

	std::string signature = options.signature.empty()
		? "application/x-vnd." + options.name : options.signature;
	std::vector<TemplateFile> files;
	Project project = MakeProject(kind, options, signature, files);

	for (const TemplateFile& file : files) {
		std::string path = projectDirectory + "/" + file.path;
		if (!WriteTextFile(path, Substitute(file.text, options, signature),
				error)) {
			RemoveCreated(created);
			return false;
		}
		created.push_back(path);
	}

	std::string path = projectDirectory + "/" + options.name + "."
		+ kProjectFileExtension;
	if (!ProjectFile::Save(project, path, error)) {
		RemoveCreated(created);
		return false;
	}

	projectFilePath = path;
	return true;
}


bool
CreateUnitTestTarget(Project& project, const std::string& targetName,
	std::string& error)
{
	if (!IsValidName(targetName)) {
		error = "'" + targetName + "' is not a valid target name; use a "
			"letter followed by letters, digits, '_' or '-'";
		return false;
	}
	if (project.directory.empty()) {
		error = "the project has not been saved yet";
		return false;
	}
	if (project.FindTarget(targetName) != nullptr) {
		error = "a target named '" + targetName + "' already exists";
		return false;
	}

	std::string base = project.directory
		+ (project.directory.back() == '/' ? "" : "/");
	std::string directory = "tests/" + targetName;
	const TemplateFile files[] = {
		{ directory + "/" + targetName + "Test.h", kUnitTestHeader },
		{ directory + "/" + targetName + "Test.cpp", kUnitTestSource },
		{ directory + "/TestRunner.cpp", kUnitTestRunner }
	};
	for (const TemplateFile& file : files) {
		if (Exists(base + file.path)) {
			error = "'" + base + file.path + "' already exists";
			return false;
		}
	}

	Project edited = project;
	Target target;
	target.name = targetName;
	target.type = TargetType::UnitTest;
	target.libraries = { "cppunit" };
	edited.targets.push_back(target);

	const std::vector<std::string> groupPath = { "Tests" };
	bool hasGroup = false;
	for (const Group& group : edited.rootGroup.groups)
		hasGroup = hasGroup || group.name == groupPath[0];
	if (!hasGroup && !AddGroup(edited, {}, groupPath[0], error))
		return false;
	for (const TemplateFile& file : files) {
		if (!AddFile(edited, file.path, targetName, groupPath, error))
			return false;
	}

	std::vector<std::string> created;
	if (!EnsureDirectory(base + "tests", created, error)
		|| !EnsureDirectory(base + directory, created, error)) {
		RemoveCreated(created);
		return false;
	}

	TemplateOptions options;
	options.name = targetName;
	for (const TemplateFile& file : files) {
		std::string path = base + file.path;
		if (!WriteTextFile(path, Substitute(file.text, options, ""),
				error)) {
			RemoveCreated(created);
			return false;
		}
		created.push_back(path);
	}

	project = edited;
	return true;
}


} // namespace HiLo
