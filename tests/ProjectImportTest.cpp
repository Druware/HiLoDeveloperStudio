/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ProjectImportTest.h"

#include <algorithm>
#include <map>
#include <string>
#include <sys/stat.h>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "MakefileGenerator.h"
#include "ProjectFile.h"
#include "ProjectImport.h"
#include "TestPrinters.h"
#include "TestUtilities.h"


using namespace HiLo;
using namespace HiLoTest;


typedef std::vector<std::string> Strings;


static const char* kConfigurationsNote = "the Debug configuration builds "
	"with OPTIMIZE 0 and DEBUG 1, Release with OPTIMIZE 2 and DEBUG 0";
static const char* kCxxLibraryNote = "HiLo links C++ targets with g++, "
	"which adds the C++ standard library";
static const char* kUnitTestNote = ": imported as a unit-test target linked "
	"with cppunit; HiLo runs it with its own runner, so its main() must "
	"speak the runner protocol of the TestRunner.cpp that File > New Unit "
	"Test Target... generates";


// One item per line, so that a failed comparison shows both lists readably.
static std::string
Describe(const Strings& list)
{
	std::string text;
	for (const std::string& item : list)
		text += "\n\t" + item;
	return text;
}


static std::string
Fixture(const std::string& name)
{
	return ReadTextFile(SourcePath("tests/fixtures/import/" + name));
}


// Jam builds the targets that name a jam target, not the generated Makefile.
static void
CheckValidates(const Project& project)
{
	for (const Target& target : project.targets) {
		if (!target.jamTarget.empty())
			continue;
		std::string error;
		bool valid = MakefileGenerator::Validate(target, error);
		CPPUNIT_ASSERT_MESSAGE(target.name + ": " + error, valid);
	}
}


static Project
Import(ImportKind kind, const std::string& text, Strings& warnings,
	const ImportFileExists& fileExists = ImportFileExists(),
	const ImportListDirectory& listDirectory = ImportListDirectory(),
	const ImportReadFile& readFile = ImportReadFile())
{
	Project project;
	std::string error;
	bool imported = ImportBuildFile(kind, text, "Fallback", project,
		warnings, error, fileExists, listDirectory, readFile);
	CPPUNIT_ASSERT_MESSAGE(error, imported);
	CPPUNIT_ASSERT_EQUAL(std::string(""), error);
	CheckValidates(project);
	return project;
}


static const Target&
OnlyTarget(const Project& project)
{
	CPPUNIT_ASSERT_EQUAL((size_t)1, project.targets.size());
	return project.targets[0];
}


static bool
IsRegularFile(const std::string& path)
{
	struct stat status;
	return stat(path.c_str(), &status) == 0 && S_ISREG(status.st_mode);
}


// A file check that knows just the given files.
static ImportFileExists
FilesExist(const Strings& files)
{
	return [files](const std::string& path) {
		return std::find(files.begin(), files.end(), path) != files.end();
	};
}


// Reads the files below directory, which ends in '/', as MainWindow does.
static ImportReadFile
ReadBelow(const std::string& directory)
{
	return [directory](const std::string& path, std::string& text) {
		if (!IsRegularFile(directory + path))
			return false;
		text = ReadTextFile(directory + path);
		return true;
	};
}


// text, count times over.
static std::string
Repeat(const std::string& text, int count)
{
	std::string result;
	for (int i = 0; i < count; i++)
		result += text;
	return result;
}


// The part of a serialized project from its first target on.
static std::string
FromFirstTarget(const Project& project)
{
	std::string text = ProjectFile::Serialize(project);
	return text.substr(std::min(text.find("target "), text.size()));
}


// The value of CFLAGS as imported from a Makefile that sets it to value.
static std::string
ImportedFlags(const std::string& value, Strings& warnings,
	const ImportListDirectory& listDirectory)
{
	Project project = Import(ImportKind::Makefile,
		"SRCS = main.cpp\nCFLAGS = " + value + "\n", warnings,
		ImportFileExists(), listDirectory);
	const Settings& settings = OnlyTarget(project).settings;
	Settings::const_iterator flags = settings.find("CFLAGS");
	return flags == settings.end() ? std::string() : flags->second;
}


ProjectImportTest::ProjectImportTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
ProjectImportTest::TestKindForFileName()
{
	CPPUNIT_ASSERT_EQUAL(ImportKind::Makefile,
		ImportKindForFileName("Makefile"));
	CPPUNIT_ASSERT_EQUAL(ImportKind::Makefile,
		ImportKindForFileName("makefile"));
	CPPUNIT_ASSERT_EQUAL(ImportKind::Makefile,
		ImportKindForFileName("GNUmakefile"));
	CPPUNIT_ASSERT_EQUAL(ImportKind::Makefile,
		ImportKindForFileName("rules.mk"));
	CPPUNIT_ASSERT_EQUAL(ImportKind::Makefile,
		ImportKindForFileName("/boot/home/App/Makefile"));
	CPPUNIT_ASSERT_EQUAL(ImportKind::Jamfile,
		ImportKindForFileName("Jamfile"));
	CPPUNIT_ASSERT_EQUAL(ImportKind::Jamfile,
		ImportKindForFileName("src/apps/App/Jamfile"));

	CPPUNIT_ASSERT_EQUAL(ImportKind::Unknown,
		ImportKindForFileName("Jamrules"));
	CPPUNIT_ASSERT_EQUAL(ImportKind::Unknown,
		ImportKindForFileName("jamfile"));
	CPPUNIT_ASSERT_EQUAL(ImportKind::Unknown,
		ImportKindForFileName("Makefile.host"));
	CPPUNIT_ASSERT_EQUAL(ImportKind::Unknown, ImportKindForFileName(".mk"));
	CPPUNIT_ASSERT_EQUAL(ImportKind::Unknown,
		ImportKindForFileName("App.hiloproj"));
	CPPUNIT_ASSERT_EQUAL(ImportKind::Unknown, ImportKindForFileName(""));
}


// The template as Haiku installs it: every value is empty, so there is
// nothing to import.
void
ProjectImportTest::TestEngineTemplate()
{
	Project project;
	project.name = "Untouched";
	Strings warnings;
	std::string error;
	CPPUNIT_ASSERT(!ImportMakefile(Fixture("engine-template.Makefile"),
		"Template", project, warnings, error));
	CPPUNIT_ASSERT_EQUAL(
		std::string("no target with C or C++ sources was found in the "
			"Makefile"), error);
	CPPUNIT_ASSERT_EQUAL(Describe({
		"line 12: target 'Template' has no C or C++ sources; not imported"
	}), Describe(warnings));
	CPPUNIT_ASSERT_EQUAL(std::string("Untouched"), project.name);
}


void
ProjectImportTest::TestMakefileVariables()
{
	Strings warnings;
	Project project = Import(ImportKind::Makefile,
		Fixture("HelloWorld.Makefile"), warnings,
		[](const std::string& path) {
			return path == "src/App.h" || path == "src/MainWindow.h";
		});

	CPPUNIT_ASSERT_EQUAL(std::string(
		"# HiLo project file\n"
		"project HelloWorld\n"
		"format 1\n"
		"\n"
		"configuration Debug\n"
		"\tsetting OPTIMIZE 0\n"
		"\tsetting DEBUG 1\n"
		"end\n"
		"\n"
		"configuration Release\n"
		"\tsetting OPTIMIZE 2\n"
		"\tsetting DEBUG 0\n"
		"end\n"
		"\n"
		"target HelloWorld\n"
		"\ttype application\n"
		"\tsignature application/x-vnd.HiLo-HelloWorld\n"
		"\tsource src/App.cpp\n"
		"\tsource src/MainWindow.cpp\n"
		"\tsource src/util/Strings.c\n"
		"\tsource main.cpp\n"
		"\theader src/App.h\n"
		"\theader src/MainWindow.h\n"
		"\tresource HelloWorld.rdef\n"
		"\tresource Icons.rsrc\n"
		"\tlibrary be\n"
		"\tlibrary tracker\n"
		"\tlibrary localestub\n"
		"\tinclude src\n"
		"\tinclude src/util\n"
		"\tinclude src/include\n"
		"\tsetting DEFINES HELLO_VERSION=1 USE_COLOR\n"
		"\tsetting CFLAGS -Wno-multichar\n"
		"\tsetting CXXFLAGS -Wno-multichar\n"
		"\tsetting LDFLAGS -Wl,--as-needed\n"
		"end\n"
		"\n"
		"scheme HelloWorld\n"
		"\ttarget HelloWorld\n"
		"\tconfiguration Debug\n"
		"end\n"
		"\n"
		"file main.cpp\n"
		"file HelloWorld.rdef\n"
		"file Icons.rsrc\n"
		"\n"
		"group src\n"
		"\tfile src/App.cpp\n"
		"\tfile src/App.h\n"
		"\tfile src/MainWindow.cpp\n"
		"\tfile src/MainWindow.h\n"
		"\tgroup util\n"
		"\t\tfile src/util/Strings.c\n"
		"\tend\n"
		"end\n"), ProjectFile::Serialize(project));

	CPPUNIT_ASSERT_EQUAL(Describe({
		std::string("line 20: $(STDCPPLIBS) was dropped: ")
			+ kCxxLibraryNote,
		std::string("line 25: OPTIMIZE = FULL is not imported; ")
			+ kConfigurationsNote,
		"line 26: LOCALES = en de is not imported",
		"line 28: WARNINGS = ALL is not imported",
		"line 29: SYMBOLS = TRUE is not imported",
		"line 18: 'Icons.rsrc' is not a resource definition (.rdef); "
			"HiLo compiles resources with rc, which reads .rdef files"
	}), Describe(warnings));

	// Without a file-existence callback there are no headers.
	project = Import(ImportKind::Makefile, Fixture("HelloWorld.Makefile"),
		warnings);
	CPPUNIT_ASSERT(OnlyTarget(project).headers.empty());
}


void
ProjectImportTest::TestMakefileWarnings()
{
	Strings warnings;
	Project project = Import(ImportKind::Makefile,
		"NAME = Tool\n"
		"TYPE = SHARED\n"
		"VERSION := $(shell git describe)\n"
		"SRCS = a.cpp b.y a.cpp sub/a.cpp /abs/c.cpp $(UNKNOWN) \\\n"
		"\t$(wildcard extra/*.cpp) d.cc\n"
		"ifeq ($(VERSION),)\n"
		"SRCS += never.cpp\n"
		"else\n"
		"SRCS += never2.cpp\n"
		"endif\n"
		"include other.mk\n"
		"LIBS = be libz.so -lm path/libx.a\n"
		"LIBPATHS = lib\n"
		"LOCAL_INCLUDE_PATHS = /usr/include ./src\n"
		".PHONY: all\n"
		"all: $(NAME)\n"
		"\techo built\n"
		"OPTIMIZE = NONE\n"
		"DEBUGGER = FALSE\n"
		"DRIVER_PATH = misc\n"
		"$(info done)\n"
		"strange line\n", warnings);

	const Target& target = OnlyTarget(project);
	CPPUNIT_ASSERT_EQUAL(std::string("Tool"), project.name);
	CPPUNIT_ASSERT_EQUAL(std::string("Tool"), target.name);
	CPPUNIT_ASSERT_EQUAL(TargetType::SharedLibrary, target.type);
	CPPUNIT_ASSERT_EQUAL(Describe({ "a.cpp", "d.cc" }),
		Describe(target.sources));
	CPPUNIT_ASSERT_EQUAL(Describe({ "be", "z", "m", "x" }),
		Describe(target.libraries));
	CPPUNIT_ASSERT_EQUAL(std::string("lib path"),
		target.settings.at("LIBPATHS"));
	CPPUNIT_ASSERT_EQUAL(Describe({ "/usr/include", "src" }),
		Describe(target.includePaths));

	CPPUNIT_ASSERT_EQUAL(Describe({
		"line 3: $(shell ...) is not evaluated; it expands to nothing",
		"line 6: conditional 'ifeq ($(VERSION),)' is not evaluated; lines "
			"6-10 were skipped",
		"line 11: 'include other.mk' is not followed; only the variables of "
			"this file are imported",
		"line 16: the rule for 'all' has a recipe, which is not imported",
		"line 21: '$(info done)' is not evaluated",
		"line 22: 'strange line' is not understood; ignored",
		"line 4: $(UNKNOWN) is not defined in this Makefile; dropped",
		"line 4: $(wildcard ...) is not evaluated; it expands to nothing",
		std::string("line 18: OPTIMIZE = NONE is not imported; ")
			+ kConfigurationsNote,
		std::string("line 19: DEBUGGER = FALSE is not imported; ")
			+ kConfigurationsNote,
		"line 4: 'b.y' is not a C or C++ source (.c, .cpp, .cc, .cxx); "
			"dropped",
		"line 4: 'a.cpp' is listed twice; the second entry was dropped",
		"line 4: 'sub/a.cpp' was dropped: sources 'a.cpp' and 'sub/a.cpp' "
			"would both be compiled to 'objects/a.o'",
		"line 4: source '/abs/c.cpp' is an absolute path; dropped (the "
			"project file stores paths relative to the project directory)"
	}), Describe(warnings));

	// += appends to a simply expanded variable at once and ?= keeps a
	// value; a value that refers to itself is not expanded at all.
	project = Import(ImportKind::Makefile,
		"LOOP = $(LOOP) x.rdef\n"
		"DIR := src\n"
		"SRCS := $(DIR)/a.cpp\n"
		"DIR := lib\n"
		"SRCS += $(DIR)/b.cpp\n"
		"SRCS ?= ignored.cpp\n"
		"RDEFS = App.rdef $(LOOP)\n", warnings);
	CPPUNIT_ASSERT_EQUAL(std::string("Fallback"), project.name);
	CPPUNIT_ASSERT_EQUAL(Describe({ "src/a.cpp", "lib/b.cpp" }),
		Describe(OnlyTarget(project).sources));
	CPPUNIT_ASSERT(OnlyTarget(project).resources.empty());
	CPPUNIT_ASSERT_EQUAL(Describe({
		"line 1: $(LOOP) is nested too deeply (does it refer to itself?); "
			"the value was not expanded"
	}), Describe(warnings));
}


// An application that compiles the sources of a library in a sibling
// directory, as the user's IHaveIssues Makefile does: $(wildcard ...) and
// $(filter-out ...) find the library's sources, LIBPATHS and the directory
// of the prebuilt archive become the LIBPATHS setting, and the absolute
// include directory is kept. Before the fix for relative-path library
// sources, all of these were dropped, the library's sources with no more
// than a warning that $(filter-out ...) is not evaluated.
void
ProjectImportTest::TestMakefileSiblingLibrary()
{
	const std::string directory
		= SourcePath("tests/fixtures/import/sibling/app/");
	Strings warnings;
	Project project = Import(ImportKind::Makefile,
		Fixture("sibling/app/Makefile"), warnings,
		[&directory](const std::string& path) {
			return IsRegularFile(directory + path);
		},
		[&directory](const std::string& relativeDirectory) {
			return DirectoryEntries(directory + relativeDirectory);
		});

	CPPUNIT_ASSERT_EQUAL(std::string(
		"# HiLo project file\n"
		"project SiblingApp\n"
		"format 1\n"
		"\n"
		"configuration Debug\n"
		"\tsetting OPTIMIZE 0\n"
		"\tsetting DEBUG 1\n"
		"end\n"
		"\n"
		"configuration Release\n"
		"\tsetting OPTIMIZE 2\n"
		"\tsetting DEBUG 0\n"
		"end\n"
		"\n"
		"target SiblingApp\n"
		"\ttype application\n"
		"\tsignature application/x-vnd.HiLo-SiblingApp\n"
		"\tsource ../lib/src/Alpha.cpp\n"
		"\tsource ../lib/src/Beta.cpp\n"
		"\tsource src/App.cpp\n"
		"\theader src/App.h\n"
		"\tresource SiblingApp.rdef\n"
		"\tlibrary be\n"
		"\tlibrary helper\n"
		"\tinclude src\n"
		"\tinclude ../lib/include\n"
		"\tinclude /boot/system/develop/headers/private/interface\n"
		"\tsetting CFLAGS -std=c++17\n"
		"\tsetting CXXFLAGS -std=c++17\n"
		"\tsetting LIBPATHS ../lib/build ../prebuilt\n"
		"end\n"
		"\n"
		"scheme SiblingApp\n"
		"\ttarget SiblingApp\n"
		"\tconfiguration Debug\n"
		"end\n"
		"\n"
		"file SiblingApp.rdef\n"
		"\n"
		"group lib\n"
		"\tgroup src\n"
		"\t\tfile ../lib/src/Alpha.cpp\n"
		"\t\tfile ../lib/src/Beta.cpp\n"
		"\tend\n"
		"end\n"
		"\n"
		"group src\n"
		"\tfile src/App.cpp\n"
		"\tfile src/App.h\n"
		"end\n"), ProjectFile::Serialize(project));

	CPPUNIT_ASSERT_EQUAL(Describe({
		"line 10: conditional 'ifeq ($(strip $(LIB_SRCS)),)' is not "
			"evaluated; lines 10-13 were skipped",
		std::string("line 20: $(STDCPPLIBS) was dropped: ")
			+ kCxxLibraryNote,
		std::string("line 26: OPTIMIZE = FULL is not imported; ")
			+ kConfigurationsNote,
		"line 27: WARNINGS = ALL is not imported"
	}), Describe(warnings));
}


// The make functions the importer evaluates, on a fixed directory listing.
void
ProjectImportTest::TestMakefileFunctions()
{
	const ImportListDirectory listDirectory
		= [](const std::string& directory) {
			if (directory == ".") {
				return Strings{ "main.cpp", ".hidden.cpp", "README",
					"Zeta.cpp" };
			}
			if (directory == "src") {
				return Strings{ "b.cpp", "a.cpp", "Z.cpp", "c1.c", "c22.c",
					"cx.c", "notes.txt", ".dot.cpp" };
			}
			if (directory == "/opt/lib")
				return Strings{ "libz.so" };
			return Strings();
		};

	const struct {
		const char*	value;
		const char*	expansion;
		const char*	warning;
	} cases[] = {
		// Sorted in byte order, without dot-files unless the pattern
		// starts with a dot.
		{ "$(wildcard src/*.cpp)", "src/Z.cpp src/a.cpp src/b.cpp", "" },
		{ "$(wildcard *.cpp)", "Zeta.cpp main.cpp", "" },
		{ "$(wildcard .*.cpp src/.*)", ".hidden.cpp src/.dot.cpp", "" },
		{ "$(wildcard src/c?.c)", "src/c1.c src/cx.c", "" },
		{ "$(wildcard src/[ab].cpp src/[A-Z]*)",
			"src/a.cpp src/b.cpp src/Z.cpp", "" },
		{ "$(wildcard src/[!a-c]* src/c[^0-9].c)",
			"src/Z.cpp src/notes.txt src/cx.c", "" },
		{ "$(wildcard /opt/lib/lib*.so)", "/opt/lib/libz.so", "" },
		{ "$(wildcard src/a.cpp src/A.cpp)", "src/a.cpp",
			"$(wildcard src/A.cpp) matched no file" },
		{ "$(wildcard missing/*.cpp)", "",
			"$(wildcard missing/*.cpp) matched no file" },
		{ "$(wildcard */*.cpp)", "",
			"$(wildcard */*.cpp) has a wildcard in a directory component, "
				"which is not evaluated; it expands to nothing" },

		{ "$(filter %.c %.h main.cpp,a.c b.cpp c.h main.cpp xmain.cpp)",
			"a.c c.h main.cpp", "" },
		{ "$(filter-out src/%.cpp b.c,src/a.cpp b.c lib/b.cpp src/c.c)",
			"lib/b.cpp src/c.c", "" },
		// A ':' in an argument is no substitution reference.
		{ "$(filter a:b,a:b c)", "a:b", "" },
		{ "[$(strip   a   b  c  )]", "[a b c]", "" },
		{ "$(addprefix src/,a.cpp b.cpp)", "src/a.cpp src/b.cpp", "" },
		{ "$(addsuffix .o,a b)", "a.o b.o", "" },
		// Nested functions; the commas of a nested reference do not split
		// the arguments.
		{ "$(addprefix objects/,$(filter-out %/Z.cpp,$(wildcard src/*.cpp)))",
			"objects/src/a.cpp objects/src/b.cpp", "" },
		{ "$(filter %.cpp,$(addsuffix .cpp,a b) c.h)", "a.cpp b.cpp", "" },
		{ "$(patsubst %.cpp,%.o,a.cpp)", "",
			"$(patsubst ...) is not evaluated; it expands to nothing" }
	};
	for (const auto& testCase : cases) {
		Strings warnings;
		CPPUNIT_ASSERT_EQUAL_MESSAGE(std::string(testCase.value),
			std::string(testCase.expansion),
			ImportedFlags(testCase.value, warnings, listDirectory));

		Strings expected;
		if (testCase.warning[0] != '\0')
			expected.push_back(std::string("line 2: ") + testCase.warning);
		CPPUNIT_ASSERT_EQUAL_MESSAGE(std::string(testCase.value),
			Describe(expected), Describe(warnings));
	}

	// Without a directory listing, $(wildcard ...) is not evaluated.
	Strings warnings;
	CPPUNIT_ASSERT_EQUAL(std::string("main.cpp"),
		ImportedFlags("$(wildcard *.cpp) main.cpp", warnings,
			ImportListDirectory()));
	CPPUNIT_ASSERT_EQUAL(Describe({
		"line 2: $(wildcard ...) is not evaluated; it expands to nothing"
	}), Describe(warnings));
}


// A directory tree for $(shell find ...); an empty listing is a file.
static Strings
FindTree(const std::string& directory)
{
	static const std::map<std::string, Strings> kTree = {
		{ ".", { "Makefile", "src", "tests" } },
		{ "src", { "notes.txt", "main.cpp", "haiku", "core" } },
		{ "src/core", { "a.h", "B.cpp", "A.cpp" } },
		{ "src/haiku", { "haiku.mk", "App.cpp", ".hidden.cpp" } },
		{ "tests", { "x_test.cpp" } }
	};
	// find names the entries below "." "./src" and so on.
	std::map<std::string, Strings>::const_iterator found = kTree.find(
		directory.compare(0, 2, "./") == 0 ? directory.substr(2) : directory);
	return found == kTree.end() ? Strings() : found->second;
}


// $(shell ...) is evaluated for find commands only, through the directory
// listing.
void
ProjectImportTest::TestMakefileShellFind()
{
	const char* notEvaluated
		= "$(shell ...) is not evaluated; it expands to nothing";
	const struct {
		const char*	value;
		const char*	expansion;
		const char*	warning;
	} cases[] = {
		// Depth-first, the entries of each directory in byte order; -name
		// matches a leading dot.
		{ "$(shell find src -name '*.cpp')", "src/core/A.cpp "
			"src/core/B.cpp src/haiku/.hidden.cpp src/haiku/App.cpp "
			"src/main.cpp", "" },
		{ "$(shell find tests src/core -name \"*.cpp\")",
			"tests/x_test.cpp src/core/A.cpp src/core/B.cpp", "" },
		{ "$(shell find tests src/core -name '*.cpp' | LC_ALL=C sort)",
			"src/core/A.cpp src/core/B.cpp tests/x_test.cpp", "" },
		{ "$(shell find src/core/ -name '*.h' -o -name 'A*' | sort)",
			"src/core/A.cpp src/core/a.h", "" },
		{ "$(shell find src -type f -name '*.mk' -print)",
			"src/haiku/haiku.mk", "" },
		{ "$(shell find -name x\\* -a -type f)", "./tests/x_test.cpp", "" },
		{ "$(shell find src -name 'c*')", "src/core", "" },
		{ "$(shell find tests -name '*.c')", "",
			"$(shell find tests -name '*.c') matched no file" },

		// Anything else is not evaluated.
		{ "$(shell find src -name *.cpp)", "", notEvaluated },
		{ "$(shell find src -name '*.cpp' | grep -v test)", "",
			notEvaluated },
		{ "$(shell find src -maxdepth 1 -name '*.cpp')", "", notEvaluated },
		{ "$(shell find src \\( -name a -o -name b \\))", "",
			notEvaluated },
		{ "$(shell find src -name a -o -name b -print)", "", notEvaluated },
		{ "$(shell find src -type d)", "", notEvaluated },
		{ "$(shell find src -name '*.cpp'; rm -rf src)", "", notEvaluated },
		{ "$(shell ls src)", "", notEvaluated }
	};
	for (const auto& testCase : cases) {
		Strings warnings;
		CPPUNIT_ASSERT_EQUAL_MESSAGE(std::string(testCase.value),
			std::string(testCase.expansion),
			ImportedFlags(testCase.value, warnings, FindTree));

		Strings expected;
		if (testCase.warning[0] != '\0')
			expected.push_back(std::string("line 2: ") + testCase.warning);
		CPPUNIT_ASSERT_EQUAL_MESSAGE(std::string(testCase.value),
			Describe(expected), Describe(warnings));
	}

	// Without a directory listing, nothing is run.
	Strings warnings;
	CPPUNIT_ASSERT_EQUAL(std::string(""),
		ImportedFlags("$(shell find src -name '*.cpp')", warnings,
			ImportListDirectory()));
	CPPUNIT_ASSERT_EQUAL(Describe({ std::string("line 2: ") + notEvaluated }),
		Describe(warnings));
}


// A Makefile that is not written for the makefile-engine, modeled on a real
// one: the longest list of sources is imported, and without one the error
// says what is missing.
void
ProjectImportTest::TestMakefileWithoutSrcs()
{
	Strings warnings;
	Project project = Import(ImportKind::Makefile,
		"CXXFLAGS := -std=c++20 -O2\n"
		"CPPFLAGS := -Isrc -I /opt/include -D FOO=1 -DBAR -include x.h\n"
		"ALL_SOURCES := $(shell find src -name '*.cpp' | LC_ALL=C sort)\n"
		"PORTABLE_SOURCES := $(filter-out src/haiku/%,$(ALL_SOURCES))\n"
		"TEST_SOURCES := $(wildcard tests/*_test.cpp)\n"
		"HEADER_SOURCES := src/core/a.h\n"
		"OBJS := $(ALL_SOURCES:%.cpp=build/%.o)\n"
		"\n"
		"app: $(OBJS)\n"
		"\t$(CXX) $^ -o $@\n", warnings, ImportFileExists(), FindTree);
	const Target& target = OnlyTarget(project);
	CPPUNIT_ASSERT_EQUAL(std::string("Fallback"), target.name);
	CPPUNIT_ASSERT_EQUAL(Describe({ "src/core/A.cpp", "src/core/B.cpp",
		"src/haiku/.hidden.cpp", "src/haiku/App.cpp", "src/main.cpp" }),
		Describe(target.sources));
	CPPUNIT_ASSERT_EQUAL(std::string("-include x.h -std=c++20 -O2"),
		target.settings.at("CXXFLAGS"));
	CPPUNIT_ASSERT_EQUAL(std::string("-include x.h"),
		target.settings.at("CFLAGS"));
	CPPUNIT_ASSERT_EQUAL(std::string("FOO=1 BAR"),
		target.settings.at("DEFINES"));
	CPPUNIT_ASSERT_EQUAL(Describe({ "src", "/opt/include" }),
		Describe(target.includePaths));
	CPPUNIT_ASSERT_EQUAL(Describe({
		"line 7: the substitution reference $(ALL_SOURCES:%.cpp=build/%.o) "
			"is not evaluated; it expands to nothing",
		"line 9: the rule for 'app' has a recipe, which is not imported",
		"line 3: the Makefile does not set SRCS; the sources of "
			"ALL_SOURCES, the longest list of C and C++ sources in it, were "
			"imported (not PORTABLE_SOURCES, TEST_SOURCES)"
	}), Describe(warnings));

	const struct {
		const char*	text;
		const char*	error;
	} failures[] = {
		{ "CXXFLAGS = -O2\nMY_SRCS = a.cpp b.h\nall:\n\techo hi\n",
			"this is not a makefile-engine Makefile: it neither includes the "
			"makefile-engine nor sets SRCS, and no variable in it lists C or "
			"C++ sources" },
		{ "NAME = X\nFILES = a.cpp\n"
			"include $(DEVEL_DIRECTORY)/etc/makefile-engine\n",
			"the Makefile does not set SRCS, and no other variable in it "
			"lists C or C++ sources" },
		// SRCS is set, if to nothing: the engine template's case.
		{ "NAME = X\nSRCS =\nALL_SRCS = a.cpp\n",
			"no target with C or C++ sources was found in the Makefile" }
	};
	for (const auto& failure : failures) {
		Project failed;
		std::string error;
		CPPUNIT_ASSERT(!ImportMakefile(failure.text, "Fallback", failed,
			warnings, error, ImportFileExists(), FindTree));
		CPPUNIT_ASSERT_EQUAL(std::string(failure.error), error);
	}
}


// A kernel add-on, as in a Wi-Fi driver's Jamfile in the Haiku tree: a
// shared-library target that jam builds, without its libraries and with
// sources whose object names would clash in a generated Makefile.
void
ProjectImportTest::TestJamfileKernelAddon()
{
	Strings warnings;
	Project project = Import(ImportKind::Jamfile,
		"SubDir HAIKU_TOP src add-ons kernel drivers network wlan "
			"mediatekwifi ;\n"
		"\n"
		"UseHeaders [ FDirName $(HAIKU_TOP) src libs compat openbsd_network "
			"compat ] : true ;\n"
		"UseHeaders [ FDirName $(HAIKU_TOP) src libs compat openbsd_wlan ] "
			": true ;\n"
		"UseHeaders [ FDirName $(HAIKU_TOP) src libs compat freebsd_network "
			"compat ] : true ;\n"
		"UsePrivateHeaders net system ;\n"
		"UsePrivateKernelHeaders ;\n"
		"\n"
		"SubDirCcFlags [ FDefines _KERNEL=1 _XOPEN_SOURCE ]\n"
		"\t-Wno-unused -Wno-sign-compare ;\n"
		"\n"
		"UseHeaders [ FDirName $(SUBDIR) ] : true ;\n"
		"\n"
		"SEARCH_SOURCE += [ FDirName $(SUBDIR) dev pci ] ;\n"
		"\n"
		"KernelAddon mediatekwifi :\n"
		"\tif_mwx.c\n"
		"\tglue.c\n"
		"\tdev/pci/glue.c\n"
		"\t:\n"
		"\topenbsd_wlan.a\n"
		"\tlibfreebsd_network.a\n"
		"\t;\n", warnings,
		FilesExist({ "glue.c", "dev/pci/if_mwx.c", "dev/pci/glue.c" }));

	CPPUNIT_ASSERT_EQUAL(std::string(
		"target mediatekwifi\n"
		"\ttype shared-library\n"
		"\tjam-target mediatekwifi\n"
		"\tsource dev/pci/if_mwx.c\n"
		"\tsource glue.c\n"
		"\tsource dev/pci/glue.c\n"
		"\tinclude .\n"
		"\tinclude dev/pci\n"
		"\tinclude ../../../../../../libs/compat/openbsd_network/compat\n"
		"\tinclude ../../../../../../libs/compat/openbsd_wlan\n"
		"\tinclude ../../../../../../libs/compat/freebsd_network/compat\n"
		"end\n"
		"\n"
		"scheme mediatekwifi\n"
		"\ttarget mediatekwifi\n"
		"\tconfiguration Debug\n"
		"end\n"
		"\n"
		"file glue.c\n"
		"\n"
		"group dev\n"
		"\tgroup pci\n"
		"\t\tfile dev/pci/if_mwx.c\n"
		"\t\tfile dev/pci/glue.c\n"
		"\tend\n"
		"end\n"), FromFirstTarget(project));
	CPPUNIT_ASSERT(ProjectFile::Serialize(project).find("\nformat 3\n")
		!= std::string::npos);

	CPPUNIT_ASSERT_EQUAL(Describe({
		"line 6: UsePrivateHeaders net system: Haiku's private headers are "
			"not available to a makefile build; not imported",
		"line 7: UsePrivateKernelHeaders : Haiku's private headers are not "
			"available to a makefile build; not imported",
		"line 9: the rule 'SubDirCcFlags' is not imported",
		"line 16: the kernel add-on 'mediatekwifi' is imported as a shared "
			"library that jam builds: Build runs 'jam -q mediatekwifi' in the "
			"project directory, which has to be in a configured Haiku tree and "
			"reached from its top Jamfile through SubInclude; jam links its "
			"libraries, and Clean, Run and Debug are not available"
	}), Describe(warnings));
}


// HiLo's own Makefile imports as the HiLo target of the dogfood
// project, apart from the headers, settings and groups the Makefile does
// not describe.
void
ProjectImportTest::TestHiLoMakefile()
{
	Project dogfood;
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(error, ProjectFile::Load(
		SourcePath("HiLo.hiloproj"), dogfood, error));
	const Target* expected = dogfood.FindTarget("HiLo");
	CPPUNIT_ASSERT(expected != nullptr);

	Strings warnings;
	Project project = Import(ImportKind::Makefile,
		ReadTextFile(SourcePath("Makefile")), warnings,
		[](const std::string& path) {
			return IsRegularFile(SourcePath(path));
		});
	const Target& target = OnlyTarget(project);
	CPPUNIT_ASSERT_EQUAL(std::string("HiLo"), project.name);
	CPPUNIT_ASSERT_EQUAL(std::string("HiLo"), target.name);
	CPPUNIT_ASSERT_EQUAL(TargetType::Application, target.type);
	CPPUNIT_ASSERT_EQUAL(std::string("application/x-vnd.Druware-HiLo"),
		target.signature);
	CPPUNIT_ASSERT_EQUAL(Describe(expected->sources),
		Describe(target.sources));
	CPPUNIT_ASSERT_EQUAL(Describe(expected->resources),
		Describe(target.resources));
	CPPUNIT_ASSERT_EQUAL(Describe({ "be", "localestub", "tracker" }),
		Describe(target.libraries));
	CPPUNIT_ASSERT_EQUAL(Describe(expected->libraries),
		Describe(target.libraries));
	CPPUNIT_ASSERT_EQUAL(Describe(expected->includePaths),
		Describe(target.includePaths));
	CPPUNIT_ASSERT_EQUAL(std::string("-std=c++17"),
		target.settings.at("CXXFLAGS"));

	// The headers next to the sources, all of which the dogfood project
	// lists.
	CPPUNIT_ASSERT(Contains(Describe(target.headers),
		"src/core/ProjectImport.h"));
	for (const std::string& header : target.headers) {
		CPPUNIT_ASSERT_MESSAGE(header, std::find(expected->headers.begin(),
			expected->headers.end(), header) != expected->headers.end());
	}

	const Strings expectedWarnings = {
		"the rule for 'test' has a recipe, which is not imported",
		std::string("$(STDCPPLIBS) was dropped: ") + kCxxLibraryNote,
		"LOCALES = en de is not imported",
		"WARNINGS = ALL is not imported"
	};
	CPPUNIT_ASSERT_EQUAL_MESSAGE(Describe(warnings),
		expectedWarnings.size(), warnings.size());
	for (size_t i = 0; i < warnings.size(); i++) {
		CPPUNIT_ASSERT_MESSAGE(warnings[i],
			warnings[i].compare(0, 5, "line ") == 0
				&& Contains(warnings[i], ": " + expectedWarnings[i]));
	}
}


void
ProjectImportTest::TestJamfileNetworkStatus()
{
	Strings warnings;
	Project project = Import(ImportKind::Jamfile,
		Fixture("jam/networkstatus/Jamfile"), warnings);

	CPPUNIT_ASSERT_EQUAL(std::string(
		"# HiLo project file\n"
		"project NetworkStatus\n"
		"format 1\n"
		"\n"
		"configuration Debug\n"
		"\tsetting OPTIMIZE 0\n"
		"\tsetting DEBUG 1\n"
		"end\n"
		"\n"
		"configuration Release\n"
		"\tsetting OPTIMIZE 2\n"
		"\tsetting DEBUG 0\n"
		"end\n"
		"\n"
		"target NetworkStatus\n"
		"\ttype application\n"
		"\tsignature application/x-vnd.Haiku-NetworkStatus\n"
		"\tsource NetworkStatusWindow.cpp\n"
		"\tsource NetworkStatusView.cpp\n"
		"\tsource NetworkStatus.cpp\n"
		"\tsource RadioView.cpp\n"
		"\tsource WirelessNetworkMenuItem.cpp\n"
		"\tresource NetworkStatus.rdef\n"
		"\tresource NetworkStatusIcons.rdef\n"
		"\tlibrary be\n"
		"\tlibrary shared\n"
		"\tlibrary localestub\n"
		"\tlibrary bnetapi\n"
		"end\n"
		"\n"
		"scheme NetworkStatus\n"
		"\ttarget NetworkStatus\n"
		"\tconfiguration Debug\n"
		"end\n"
		"\n"
		"file NetworkStatusWindow.cpp\n"
		"file NetworkStatusView.cpp\n"
		"file NetworkStatus.cpp\n"
		"file RadioView.cpp\n"
		"file WirelessNetworkMenuItem.cpp\n"
		"file NetworkStatus.rdef\n"
		"file NetworkStatusIcons.rdef\n"), ProjectFile::Serialize(project));

	CPPUNIT_ASSERT_EQUAL(Describe({
		"line 4: UsePrivateHeaders interface net: Haiku's private headers "
			"are not available to a makefile build; not imported",
		"line 5: the rule 'UseLibraryHeaders' is not imported",
		"line 14: $(TARGET_NETWORK_LIBS) is not defined in this Jamfile; "
			"dropped",
		std::string("line 15: '[ TargetLibstdc++ ]' was dropped: ")
			+ kCxxLibraryNote,
		"line 19: DoCatalogs NetworkStatus: catalogs are not imported"
	}), Describe(warnings));
}


// A local variable holds the sources; UseHeaders paths from $(HAIKU_TOP)
// become relative to the Jamfile's directory.
void
ProjectImportTest::TestJamfileTelnet()
{
	Strings warnings;
	Project project = Import(ImportKind::Jamfile,
		Fixture("jam/telnet/Jamfile"), warnings);

	const Target& target = OnlyTarget(project);
	CPPUNIT_ASSERT_EQUAL(std::string("telnet"), project.name);
	CPPUNIT_ASSERT_EQUAL(std::string("telnet"), target.name);
	CPPUNIT_ASSERT_EQUAL(TargetType::Application, target.type);
	CPPUNIT_ASSERT_EQUAL(std::string(""), target.signature);
	CPPUNIT_ASSERT_EQUAL(Describe({ "authenc.c", "commands.c", "main.c",
		"network.c", "ring.c", "sys_bsd.c", "telnet.c", "terminal.c",
		"utilities.c" }), Describe(target.sources));
	CPPUNIT_ASSERT(target.resources.empty());
	CPPUNIT_ASSERT_EQUAL(Describe({ "telnet", "util", "bsd" }),
		Describe(target.libraries));
	CPPUNIT_ASSERT_EQUAL(Describe({ "../../../../headers/compatibility/bsd",
		"../../../libs", "../../../libs/libtelnet" }),
		Describe(target.includePaths));
	CPPUNIT_ASSERT(target.settings.empty());
	CPPUNIT_ASSERT_EQUAL((size_t)1, project.schemes.size());
	CPPUNIT_ASSERT_EQUAL(Describe(target.sources),
		Describe(project.rootGroup.files));

	CPPUNIT_ASSERT_EQUAL(Describe({
		"line 8: the rule 'UseBuildFeatureHeaders' is not imported",
		"line 10: the rule 'SubDirCcFlags' is not imported",
		"line 24: the rule 'Includes' is not imported",
		"line 30: '[ BuildFeatureAttribute ... ]' is not evaluated; dropped",
		"line 31: $(TARGET_NETWORK_LIBS) is not defined in this Jamfile; "
			"dropped"
	}), Describe(warnings));
}


// AddResources comes before the Application and LinkAgainst after it.
void
ProjectImportTest::TestJamfileInspector()
{
	Strings warnings;
	Project project = Import(ImportKind::Jamfile,
		Fixture("jam/inspector/Jamfile"), warnings,
		[](const std::string& path) { return path == "InspectorApp.h"; });

	const Target& target = OnlyTarget(project);
	CPPUNIT_ASSERT_EQUAL(std::string("Inspector"), project.name);
	CPPUNIT_ASSERT_EQUAL(TargetType::Application, target.type);
	CPPUNIT_ASSERT_EQUAL(std::string("application/x.vnd.OBOS-Inspector"),
		target.signature);
	CPPUNIT_ASSERT_EQUAL(Describe({ "TranslatorItem.cpp", "StatusCheck.cpp",
		"ActiveTranslatorsWindow.cpp", "InfoWindow.cpp", "ImageView.cpp",
		"ImageWindow.cpp", "InspectorApp.cpp" }), Describe(target.sources));
	CPPUNIT_ASSERT_EQUAL(Describe({ "InspectorApp.h" }),
		Describe(target.headers));
	CPPUNIT_ASSERT_EQUAL(Describe({ "Inspector.rsrc" }),
		Describe(target.resources));
	CPPUNIT_ASSERT_EQUAL(Describe({ "be", "tracker", "translation",
		"localestub" }), Describe(target.libraries));
	CPPUNIT_ASSERT(target.includePaths.empty());

	CPPUNIT_ASSERT_EQUAL(Describe({
		"line 15: DoCatalogs Inspector: catalogs are not imported",
		std::string("line 25: '[ TargetLibsupc++ ]' was dropped: ")
			+ kCxxLibraryNote,
		"line 4: 'Inspector.rsrc' is not a resource definition (.rdef); "
			"HiLo compiles resources with rc, which reads .rdef files"
	}), Describe(warnings));
}


void
ProjectImportTest::TestJamfileSeveralTargets()
{
	Strings warnings;
	Project project = Import(ImportKind::Jamfile,
		"SubDir TOP src kits demo ;\n"
		"local kitSources = Kit.cpp Util.cpp ;\n"
		"DEFINES += DEMO=1 ;\n"
		"SubDirHdrs [ FDirName $(SUBDIR) $(DOTDOT) headers ] ;\n"
		"UseHeaders [ FDirName $(TOP) headers os ] : true ;\n"
		"SharedLibrary libdemokit.so : $(kitSources) : be ;\n"
		"StaticLibrary libdemo.a : Static.cpp : other.o ;\n"
		"Addon DemoAddon : addon/Addon.cpp : libdemokit.so ;\n"
		"Application Demo : main.cpp : demokit be [ TargetLibstdc++ ]\n"
		"\t: Demo.rdef ;\n"
		"UnitTest DemoTest : tests/DemoTest.cpp $(kitSources:S=.o) : be ;\n"
		"UnitTestLib libdemotest.so : tests/LibTest.cpp : be ;\n"
		"AddResources Demo : Extra.rdef ;\n"
		"LinkAgainst Demo : libtranslation.so ;\n"
		"SubInclude TOP src kits demo tests ;\n", warnings);

	CPPUNIT_ASSERT_EQUAL(std::string("Demo"), project.name);
	CPPUNIT_ASSERT_EQUAL((size_t)6, project.targets.size());
	// A target with a source in a subdirectory also gets the Jamfile's
	// directory, which jam passes with -I as SEARCH_SOURCE.
	const Strings includes = { "../headers", "../../../headers/os" };
	const Strings withSubDir = { ".", "../headers", "../../../headers/os" };
	for (size_t i = 0; i < project.targets.size(); i++) {
		const Target& target = project.targets[i];
		CPPUNIT_ASSERT_EQUAL(Describe(i == 2 || i >= 4 ? withSubDir
			: includes), Describe(target.includePaths));
		CPPUNIT_ASSERT_EQUAL(std::string("DEMO=1"),
			target.settings.at("DEFINES"));
	}

	const Target& kit = project.targets[0];
	CPPUNIT_ASSERT_EQUAL(std::string("demokit"), kit.name);
	CPPUNIT_ASSERT_EQUAL(TargetType::SharedLibrary, kit.type);
	CPPUNIT_ASSERT_EQUAL(Describe({ "Kit.cpp", "Util.cpp" }),
		Describe(kit.sources));
	CPPUNIT_ASSERT_EQUAL(Describe({ "be" }), Describe(kit.libraries));

	const Target& archive = project.targets[1];
	CPPUNIT_ASSERT_EQUAL(std::string("demo"), archive.name);
	CPPUNIT_ASSERT_EQUAL(TargetType::StaticLibrary, archive.type);
	CPPUNIT_ASSERT_EQUAL(Describe({ "Static.cpp" }),
		Describe(archive.sources));
	CPPUNIT_ASSERT(archive.libraries.empty());

	const Target& addon = project.targets[2];
	CPPUNIT_ASSERT_EQUAL(std::string("DemoAddon"), addon.name);
	CPPUNIT_ASSERT_EQUAL(TargetType::SharedLibrary, addon.type);
	CPPUNIT_ASSERT_EQUAL(Describe({ "addon/Addon.cpp" }),
		Describe(addon.sources));
	CPPUNIT_ASSERT_EQUAL(Describe({ "demokit" }), Describe(addon.libraries));

	const Target& application = project.targets[3];
	CPPUNIT_ASSERT_EQUAL(std::string("Demo"), application.name);
	CPPUNIT_ASSERT_EQUAL(TargetType::Application, application.type);
	CPPUNIT_ASSERT_EQUAL(Describe({ "main.cpp" }),
		Describe(application.sources));
	CPPUNIT_ASSERT_EQUAL(Describe({ "Demo.rdef", "Extra.rdef" }),
		Describe(application.resources));
	CPPUNIT_ASSERT_EQUAL(Describe({ "demokit", "be", "translation" }),
		Describe(application.libraries));

	const Target& test = project.targets[4];
	CPPUNIT_ASSERT_EQUAL(std::string("DemoTest"), test.name);
	CPPUNIT_ASSERT_EQUAL(TargetType::UnitTest, test.type);
	CPPUNIT_ASSERT_EQUAL(Describe({ "tests/DemoTest.cpp" }),
		Describe(test.sources));
	CPPUNIT_ASSERT_EQUAL(Describe({ "be", "cppunit" }),
		Describe(test.libraries));

	const Target& testLibrary = project.targets[5];
	CPPUNIT_ASSERT_EQUAL(std::string("demotest"), testLibrary.name);
	CPPUNIT_ASSERT_EQUAL(TargetType::UnitTest, testLibrary.type);
	CPPUNIT_ASSERT_EQUAL(Describe({ "be", "cppunit" }),
		Describe(testLibrary.libraries));

	// No scheme for the unit-test targets, as for one added in the IDE.
	Strings schemes;
	for (const Scheme& scheme : project.schemes) {
		CPPUNIT_ASSERT_EQUAL(scheme.name, scheme.targetName);
		CPPUNIT_ASSERT_EQUAL(std::string("Debug"), scheme.configurationName);
		schemes.push_back(scheme.name);
	}
	CPPUNIT_ASSERT_EQUAL(Describe({ "demokit", "demo", "DemoAddon",
		"Demo" }), Describe(schemes));

	CPPUNIT_ASSERT_EQUAL(Describe({
		"line 7: the other objects of the static library 'libdemo.a' are "
			"not imported",
		"line 8: the add-on 'DemoAddon' is imported as a shared library",
		std::string("line 9: '[ TargetLibstdc++ ]' was dropped: ")
			+ kCxxLibraryNote,
		"line 11: $(kitSources:S=.o) uses variable modifiers or subscripts, "
			"which are not evaluated; dropped",
		std::string("line 11: UnitTest DemoTest") + kUnitTestNote,
		std::string("line 12: UnitTestLib libdemotest.so") + kUnitTestNote,
		"line 15: SubInclude TOP src kits demo tests: subdirectories are not "
			"followed; import their Jamfiles separately"
	}), Describe(warnings));
}


void
ProjectImportTest::TestJamfileConditional()
{
	Strings warnings;
	Project project = Import(ImportKind::Jamfile,
		"SubDir TOP app ;\n"
		"if $(DEBUG) {\n"
		"\tDEFINES += DEBUG=1 ;\n"
		"\tApplication Never : never.cpp ;\n"
		"} else if $(OTHER) {\n"
		"\tApplication Other : other.cpp ;\n"
		"} else {\n"
		"\tApplication Else : else.cpp ;\n"
		"}\n"
		"for f in a b { Application Loop : $(f).cpp ; }\n"
		"Application App : main.cpp ;\n", warnings);

	const Target& target = OnlyTarget(project);
	CPPUNIT_ASSERT_EQUAL(std::string("App"), target.name);
	CPPUNIT_ASSERT_EQUAL(Describe({ "main.cpp" }), Describe(target.sources));
	CPPUNIT_ASSERT(target.settings.empty());
	CPPUNIT_ASSERT_EQUAL(Describe({
		"line 2: 'if' is not evaluated; lines 2-9 were skipped",
		"line 10: 'for' is not evaluated; lines 10-10 were skipped"
	}), Describe(warnings));
}


void
ProjectImportTest::TestJamfileNothingUsable()
{
	Project project;
	Strings warnings;
	std::string error;
	CPPUNIT_ASSERT(!ImportJamfile(
		"SubDir TOP empty ;\n"
		"UsePrivateHeaders shared ;\n"
		"Application Empty : $(missing) ;\n"
		"HaikuInstall install : Empty ;\n"
		"UsePublicHeaders interface ;\n", "Empty", project, warnings,
		error));
	CPPUNIT_ASSERT_EQUAL(
		std::string("no target with C or C++ sources was found in the "
			"Jamfile"), error);
	CPPUNIT_ASSERT_EQUAL(Describe({
		"line 2: UsePrivateHeaders shared: Haiku's private headers are not "
			"available to a makefile build; not imported",
		"line 3: $(missing) is not defined in this Jamfile; dropped",
		"line 4: the rule 'HaikuInstall' is not imported",
		"line 5: UsePublicHeaders interface: not imported; Haiku's gcc "
			"searches the public headers by default",
		"line 3: target 'Empty' has no C or C++ sources; not imported"
	}), Describe(warnings));

	CPPUNIT_ASSERT(!ImportJamfile("# nothing\n", "Empty", project, warnings,
		error));
	CPPUNIT_ASSERT_EQUAL(
		std::string("no target with C or C++ sources was found in the "
			"Jamfile"), error);
	CPPUNIT_ASSERT(warnings.empty());
}


// A source named with its directory keeps it and goes into that group, and
// the Jamfile's directory becomes an include directory, as jam passes it
// with -I; two sources that would both be compiled to the same object are
// not both kept, because the generated Makefile puts every object into one
// directory.
void
ProjectImportTest::TestJamfileSourcePaths()
{
	Strings warnings;
	Project project = Import(ImportKind::Jamfile,
		"SubDir TOP ;\n"
		"Application Paths : src/main.cpp src/ui/View.cpp a/Util.cpp\n"
		"\tb/Util.cpp : be : rsrc/Paths.rdef ;\n", warnings,
		FilesExist({ "src/ui/View.h" }));

	CPPUNIT_ASSERT_EQUAL(std::string(
		"target Paths\n"
		"\ttype application\n"
		"\tsource src/main.cpp\n"
		"\tsource src/ui/View.cpp\n"
		"\tsource a/Util.cpp\n"
		"\theader src/ui/View.h\n"
		"\tresource rsrc/Paths.rdef\n"
		"\tlibrary be\n"
		"\tinclude .\n"
		"end\n"
		"\n"
		"scheme Paths\n"
		"\ttarget Paths\n"
		"\tconfiguration Debug\n"
		"end\n"
		"\n"
		"group src\n"
		"\tfile src/main.cpp\n"
		"\tgroup ui\n"
		"\t\tfile src/ui/View.cpp\n"
		"\t\tfile src/ui/View.h\n"
		"\tend\n"
		"end\n"
		"\n"
		"group a\n"
		"\tfile a/Util.cpp\n"
		"end\n"
		"\n"
		"group rsrc\n"
		"\tfile rsrc/Paths.rdef\n"
		"end\n"), FromFirstTarget(project));
	CPPUNIT_ASSERT_EQUAL(Describe({
		"line 3: 'b/Util.cpp' was dropped: sources 'a/Util.cpp' and "
			"'b/Util.cpp' would both be compiled to 'objects/Util.o'"
	}), Describe(warnings));

	project.directory = "/boot/home/Paths";
	std::string makefile = MakefileGenerator().Generate(project,
		project.targets[0], *project.FindConfiguration("Debug"));
	CPPUNIT_ASSERT_MESSAGE(makefile, Contains(makefile,
		"objects/View.o: $(SRCDIR)/src/ui/View.cpp $(MAKEFILE) | objects\n"));
	CPPUNIT_ASSERT_MESSAGE(makefile, Contains(makefile,
		"RDEFS := $(SRCDIR)/rsrc/Paths.rdef\n"));
}


// SEARCH_SOURCE is a search path: SubDir starts it with the Jamfile's
// directory, += adds to it, and each source and resource comes from the
// first directory that holds it, else from the directory jam runs in. Its
// directories are passed to the compiler with -I, as jam does, unless the
// only one holds every source.
void
ProjectImportTest::TestJamfileSearchSource()
{
	Strings warnings;
	Project project = Import(ImportKind::Jamfile,
		"SubDir TOP ;\n"
		"SEARCH_SOURCE += [ FDirName $(SUBDIR) src ] ;\n"
		"SEARCH_SOURCE += [ FDirName $(TOP) lib common ] ;\n"
		"Application Demo : main.cpp Both.cpp ui/View.cpp Common.cpp\n"
		"\tMissing.cpp : be : Demo.rdef ;\n"
		"AddResources Demo : Icons.rdef ;\n", warnings,
		FilesExist({ "src/main.cpp", "Both.cpp", "src/Both.cpp",
			"src/ui/View.cpp", "lib/common/Common.cpp",
			"lib/common/Common.h", "src/Demo.rdef", "Icons.rdef" }));

	const Target& target = OnlyTarget(project);
	CPPUNIT_ASSERT_EQUAL(Describe({ "src/main.cpp", "Both.cpp",
		"src/ui/View.cpp", "lib/common/Common.cpp", "Missing.cpp" }),
		Describe(target.sources));
	CPPUNIT_ASSERT_EQUAL(Describe({ "lib/common/Common.h" }),
		Describe(target.headers));
	CPPUNIT_ASSERT_EQUAL(Describe({ "src/Demo.rdef", "Icons.rdef" }),
		Describe(target.resources));
	CPPUNIT_ASSERT_EQUAL(Describe({ ".", "src", "lib/common" }),
		Describe(target.includePaths));
	CPPUNIT_ASSERT_EQUAL(Describe({
		"line 5: 'Missing.cpp' is in none of the SEARCH_SOURCE directories "
			"., src, lib/common; imported as 'Missing.cpp'"
	}), Describe(warnings));

	// Without SubDir, SEARCH_SOURCE is only what the Jamfile sets, and a
	// file that none of its directories holds is looked for where jam runs.
	project = Import(ImportKind::Jamfile,
		"SEARCH_SOURCE = src ;\n"
		"Application Demo : main.cpp Top.cpp ;\n", warnings,
		FilesExist({ "src/main.cpp", "Top.cpp" }));
	CPPUNIT_ASSERT_EQUAL(Describe({ "src/main.cpp", "Top.cpp" }),
		Describe(OnlyTarget(project).sources));
	CPPUNIT_ASSERT_EQUAL(Describe({ "src" }),
		Describe(OnlyTarget(project).includePaths));
	CPPUNIT_ASSERT(warnings.empty());

	// The value SEARCH_SOURCE has when the rule is invoked counts.
	project = Import(ImportKind::Jamfile,
		"SubDir TOP ;\n"
		"Application Early : early.cpp ;\n"
		"SEARCH_SOURCE += src ;\n"
		"Application Late : late.cpp ;\n", warnings,
		FilesExist({ "early.cpp", "src/late.cpp" }));
	CPPUNIT_ASSERT_EQUAL((size_t)2, project.targets.size());
	CPPUNIT_ASSERT_EQUAL(Describe({ "early.cpp" }),
		Describe(project.targets[0].sources));
	CPPUNIT_ASSERT(project.targets[0].includePaths.empty());
	CPPUNIT_ASSERT_EQUAL(Describe({ "src/late.cpp" }),
		Describe(project.targets[1].sources));
	CPPUNIT_ASSERT(warnings.empty());

	// Without a file check nothing can be searched: the first directory is
	// taken, and a warning says so.
	project = Import(ImportKind::Jamfile,
		"SubDir TOP ;\n"
		"SEARCH_SOURCE += src ;\n"
		"Application Demo : main.cpp App.cpp ;\n", warnings);
	CPPUNIT_ASSERT_EQUAL(Describe({ "main.cpp", "App.cpp" }),
		Describe(OnlyTarget(project).sources));
	CPPUNIT_ASSERT_EQUAL(Describe({
		"line 3: SEARCH_SOURCE names several directories, which cannot be "
			"searched without a file check; the sources were taken from the "
			"first, '.'"
	}), Describe(warnings));
}


// haiku/src/preferences/network takes two of its sources from the
// directory of NetworkStatus through SEARCH_SOURCE, and includes their
// headers through it.
void
ProjectImportTest::TestJamfileNetworkPreferences()
{
	// The files of the three directories at 7aa66482ecdd, relative to
	// src/preferences/network.
	Strings files = { "IPAddressControl.cpp", "IPAddressControl.h",
		"InterfaceAddressView.cpp", "InterfaceAddressView.h",
		"InterfaceIcons.rdef", "InterfaceListItem.cpp", "InterfaceListItem.h",
		"InterfaceView.cpp", "InterfaceView.h", "Jamfile", "Network.cpp",
		"Network.rdef", "NetworkProfile.cpp", "NetworkSettingsAddOn.cpp",
		"NetworkWindow.cpp", "NetworkWindow.h", "ServiceListItem.cpp",
		"ServiceListItem.h", "ServiceView.cpp", "ServiceView.h" };
	for (const char* name : { "Jamfile", "NetworkStatus.cpp",
			"NetworkStatus.h", "NetworkStatus.rdef", "NetworkStatusIcons.h",
			"NetworkStatusIcons.rdef", "NetworkStatusView.cpp",
			"NetworkStatusView.h", "NetworkStatusWindow.cpp",
			"NetworkStatusWindow.h", "RadioView.cpp", "RadioView.h",
			"WirelessNetworkMenuItem.cpp", "WirelessNetworkMenuItem.h" })
		files.push_back(std::string("../../apps/networkstatus/") + name);
	for (const char* name : { "Jamfile", "MediaTypes.cpp", "MediaTypes.h",
			"ifconfig.cpp" })
		files.push_back(std::string("../../bin/network/ifconfig/") + name);

	Strings warnings;
	Project project = Import(ImportKind::Jamfile,
		Fixture("jam/network/Jamfile"), warnings, FilesExist(files));

	CPPUNIT_ASSERT_EQUAL(std::string(
		"target Network\n"
		"\ttype application\n"
		"\tsignature application/x-vnd.Haiku-Network\n"
		"\tsource Network.cpp\n"
		"\tsource NetworkWindow.cpp\n"
		"\tsource NetworkProfile.cpp\n"
		"\tsource NetworkSettingsAddOn.cpp\n"
		"\tsource InterfaceListItem.cpp\n"
		"\tsource InterfaceView.cpp\n"
		"\tsource IPAddressControl.cpp\n"
		"\tsource InterfaceAddressView.cpp\n"
		"\tsource ServiceListItem.cpp\n"
		"\tsource ServiceView.cpp\n"
		"\tsource ../../apps/networkstatus/RadioView.cpp\n"
		"\tsource ../../apps/networkstatus/WirelessNetworkMenuItem.cpp\n"
		"\theader NetworkWindow.h\n"
		"\theader InterfaceListItem.h\n"
		"\theader InterfaceView.h\n"
		"\theader IPAddressControl.h\n"
		"\theader InterfaceAddressView.h\n"
		"\theader ServiceListItem.h\n"
		"\theader ServiceView.h\n"
		"\theader ../../apps/networkstatus/RadioView.h\n"
		"\theader ../../apps/networkstatus/WirelessNetworkMenuItem.h\n"
		"\tresource Network.rdef\n"
		"\tresource InterfaceIcons.rdef\n"
		"\tlibrary be\n"
		"\tlibrary bnetapi\n"
		"\tlibrary shared\n"
		"\tlibrary localestub\n"
		"\tinclude .\n"
		"\tinclude ../../apps/networkstatus\n"
		"\tinclude ../../bin/network/ifconfig\n"
		"end\n"
		"\n"
		"scheme Network\n"
		"\ttarget Network\n"
		"\tconfiguration Debug\n"
		"end\n"
		"\n"
		"file Network.cpp\n"
		"file NetworkWindow.cpp\n"
		"file NetworkWindow.h\n"
		"file NetworkProfile.cpp\n"
		"file NetworkSettingsAddOn.cpp\n"
		"file InterfaceListItem.cpp\n"
		"file InterfaceListItem.h\n"
		"file InterfaceView.cpp\n"
		"file InterfaceView.h\n"
		"file IPAddressControl.cpp\n"
		"file IPAddressControl.h\n"
		"file InterfaceAddressView.cpp\n"
		"file InterfaceAddressView.h\n"
		"file ServiceListItem.cpp\n"
		"file ServiceListItem.h\n"
		"file ServiceView.cpp\n"
		"file ServiceView.h\n"
		"file Network.rdef\n"
		"file InterfaceIcons.rdef\n"
		"\n"
		"group apps\n"
		"\tgroup networkstatus\n"
		"\t\tfile ../../apps/networkstatus/RadioView.cpp\n"
		"\t\tfile ../../apps/networkstatus/RadioView.h\n"
		"\t\tfile ../../apps/networkstatus/WirelessNetworkMenuItem.cpp\n"
		"\t\tfile ../../apps/networkstatus/WirelessNetworkMenuItem.h\n"
		"\tend\n"
		"end\n"), FromFirstTarget(project));

	CPPUNIT_ASSERT_EQUAL(Describe({
		"line 4: UsePublicHeaders add-ons/network_settings: not imported; "
			"Haiku's gcc searches the public headers by default",
		"line 5: UsePrivateHeaders net shared storage: Haiku's private "
			"headers are not available to a makefile build; not imported",
		std::string("line 29: '[ TargetLibstdc++ ]' was dropped: ")
			+ kCxxLibraryNote,
		"line 28: the library '<src!bin!network!ifconfig>MediaTypes.o' is a "
			"file of another directory, not a library name; dropped",
		"line 33: DoCatalogs Network: catalogs are not imported"
	}), Describe(warnings));
}


// The top Jamfile of tests/fixtures/import/jam/subdirs lists no source and
// includes the Jamfiles of app and tool, whose paths become relative to the
// top directory, as jam run there makes them.
void
ProjectImportTest::TestJamfileSubInclude()
{
	const std::string directory
		= SourcePath("tests/fixtures/import/jam/subdirs/");
	ImportFileExists exists = [&directory](const std::string& path) {
		return IsRegularFile(directory + path);
	};

	Strings warnings;
	Project project = Import(ImportKind::Jamfile,
		Fixture("jam/subdirs/Jamfile"), warnings, exists,
		ImportListDirectory(), ReadBelow(directory));

	CPPUNIT_ASSERT_EQUAL(std::string(
		"# HiLo project file\n"
		"project SubDirApp\n"
		"format 1\n"
		"\n"
		"configuration Debug\n"
		"\tsetting OPTIMIZE 0\n"
		"\tsetting DEBUG 1\n"
		"end\n"
		"\n"
		"configuration Release\n"
		"\tsetting OPTIMIZE 2\n"
		"\tsetting DEBUG 0\n"
		"end\n"
		"\n"
		"target SubDirApp\n"
		"\ttype application\n"
		"\tsource app/src/main.cpp\n"
		"\tsource app/src/App.cpp\n"
		"\tsource shared/Shared.cpp\n"
		"\theader app/src/App.h\n"
		"\theader shared/Shared.h\n"
		"\tlibrary be\n"
		"\tinclude app\n"
		"\tinclude app/src\n"
		"\tinclude shared\n"
		"end\n"
		"\n"
		"target subdirtool\n"
		"\ttype application\n"
		"\tsource tool/src/main.cpp\n"
		"\tlibrary root\n"
		"\tinclude tool\n"
		"end\n"
		"\n"
		"scheme SubDirApp\n"
		"\ttarget SubDirApp\n"
		"\tconfiguration Debug\n"
		"end\n"
		"\n"
		"scheme subdirtool\n"
		"\ttarget subdirtool\n"
		"\tconfiguration Debug\n"
		"end\n"
		"\n"
		"group app\n"
		"\tgroup src\n"
		"\t\tfile app/src/main.cpp\n"
		"\t\tfile app/src/App.cpp\n"
		"\t\tfile app/src/App.h\n"
		"\tend\n"
		"end\n"
		"\n"
		"group shared\n"
		"\tfile shared/Shared.cpp\n"
		"\tfile shared/Shared.h\n"
		"end\n"
		"\n"
		"group tool\n"
		"\tgroup src\n"
		"\t\tfile tool/src/main.cpp\n"
		"\tend\n"
		"end\n"), ProjectFile::Serialize(project));
	CPPUNIT_ASSERT_EQUAL(Describe({}), Describe(warnings));

	// Imported on its own, app/Jamfile reaches shared through $(TOP).
	const std::string app = directory + "app/";
	project = Import(ImportKind::Jamfile, Fixture("jam/subdirs/app/Jamfile"),
		warnings, [&app](const std::string& path) {
			return IsRegularFile(app + path);
		});
	CPPUNIT_ASSERT_EQUAL(Describe({ "src/main.cpp", "src/App.cpp",
		"../shared/Shared.cpp" }), Describe(OnlyTarget(project).sources));
	CPPUNIT_ASSERT_EQUAL(Describe({ ".", "src", "../shared" }),
		Describe(OnlyTarget(project).includePaths));
	CPPUNIT_ASSERT_EQUAL(Describe({}), Describe(warnings));
}


// Only Jamfiles below the imported one are read, each once; SubDir starts
// a directory's include directories and SEARCH_SOURCE afresh, and those of
// the including Jamfile come back after SubInclude.
void
ProjectImportTest::TestJamfileSubIncludeLimits()
{
	const std::map<std::string, std::string> jamfiles = {
		{ "sub/Jamfile",
			"SubDir TOP apps demo sub ;\n"
			"SubDirHdrs $(SUBDIR) include ;\n"
			"Application Sub : sub.cpp : $(missing) ;\n" },
		{ "other/Jamfile",
			"SubDir TOP apps demo other ;\n"
			"Application Other : other.cpp ;\n" },
		// Outside the imported directory: never to be read.
		{ "../Jamfile",
			"SubDir TOP apps ;\n"
			"Application Outside : outside.cpp ;\n" }
	};
	ImportReadFile readFile = [&jamfiles](const std::string& path,
			std::string& text) {
		std::map<std::string, std::string>::const_iterator found
			= jamfiles.find(path);
		if (found == jamfiles.end())
			return false;
		text = found->second;
		return true;
	};

	Strings warnings;
	Project project = Import(ImportKind::Jamfile,
		"SubDir TOP apps demo ;\n"
		"SubDirHdrs $(SUBDIR) include ;\n"
		"SEARCH_SOURCE += src ;\n"
		"SubInclude TOP apps demo sub ;\n"
		"HaikuSubInclude other ;\n"
		"SubInclude TOP apps elsewhere ;\n"
		"SubInclude TOP apps demo missing ;\n"
		"SubInclude TOP apps demo sub ;\n"
		"SubInclude OTHER_TOP x ;\n"
		"SubInclude TOP apps demo sub .. .. ;\n"
		"SubInclude TOP apps demo . ;\n"
		"Application Demo : main.cpp ;\n", warnings,
		FilesExist({ "src/main.cpp", "sub/sub.cpp", "other/other.cpp" }),
		ImportListDirectory(), readFile);

	CPPUNIT_ASSERT_EQUAL((size_t)3, project.targets.size());
	const Target& sub = project.targets[0];
	CPPUNIT_ASSERT_EQUAL(std::string("Sub"), sub.name);
	CPPUNIT_ASSERT_EQUAL(Describe({ "sub/sub.cpp" }), Describe(sub.sources));
	CPPUNIT_ASSERT_EQUAL(Describe({ "sub/include" }),
		Describe(sub.includePaths));
	const Target& other = project.targets[1];
	CPPUNIT_ASSERT_EQUAL(Describe({ "other/other.cpp" }),
		Describe(other.sources));
	CPPUNIT_ASSERT(other.includePaths.empty());
	const Target& demo = project.targets[2];
	CPPUNIT_ASSERT_EQUAL(Describe({ "src/main.cpp" }),
		Describe(demo.sources));
	CPPUNIT_ASSERT_EQUAL(Describe({ ".", "src", "include" }),
		Describe(demo.includePaths));

	CPPUNIT_ASSERT_EQUAL(Describe({
		"sub/Jamfile: line 3: $(missing) is not defined in this Jamfile; "
			"dropped",
		"line 6: SubInclude TOP apps elsewhere: the directory is not below "
			"this Jamfile's; not followed",
		"line 7: SubInclude TOP apps demo missing: missing/Jamfile could not "
			"be read; not followed",
		"line 8: SubInclude TOP apps demo sub: sub/Jamfile was read already; "
			"not followed again",
		"line 9: SubInclude OTHER_TOP x: no SubDir before it names OTHER_TOP; "
			"not followed",
		"line 10: SubInclude TOP apps demo sub .. ..: the directory is not "
			"below this Jamfile's; not followed",
		"line 11: SubInclude TOP apps demo .: the directory is not below "
			"this Jamfile's; not followed"
	}), Describe(warnings));

	// Through a directory that links back to its parent, a Jamfile that
	// adds to its own SubInclude path is a new path on every level; the
	// nesting stops at 32 levels.
	readFile = [](const std::string&, std::string& text) {
		text = "X += loop ;\nSubInclude TOP $(X) ;\n";
		return true;
	};
	project = Import(ImportKind::Jamfile,
		"SubDir TOP ;\n"
		"X = loop ;\n"
		"SubInclude TOP $(X) ;\n"
		"Application Demo : main.cpp ;\n", warnings, ImportFileExists(),
		ImportListDirectory(), readFile);
	CPPUNIT_ASSERT_EQUAL(Describe({ "main.cpp" }),
		Describe(OnlyTarget(project).sources));
	CPPUNIT_ASSERT_EQUAL((size_t)1, warnings.size());
	CPPUNIT_ASSERT_EQUAL(Repeat("loop/", 32) + "Jamfile: line 2: SubInclude "
		"TOP" + Repeat(" loop", 33) + ": SubInclude nests deeper than 32 "
		"levels; not followed", warnings[0]);
}


// An imported project is written and read back unchanged.
void
ProjectImportTest::TestRoundTrip()
{
	const std::pair<ImportKind, std::string> files[] = {
		{ ImportKind::Makefile, Fixture("HelloWorld.Makefile") },
		{ ImportKind::Makefile, ReadTextFile(SourcePath("Makefile")) },
		{ ImportKind::Jamfile, Fixture("jam/networkstatus/Jamfile") },
		{ ImportKind::Jamfile, Fixture("jam/telnet/Jamfile") },
		{ ImportKind::Jamfile, Fixture("jam/inspector/Jamfile") }
	};
	for (const auto& [kind, text] : files) {
		Strings warnings;
		Project project = Import(kind, text, warnings,
			[](const std::string&) { return true; });

		std::string serialized = ProjectFile::Serialize(project);
		Project parsed;
		std::string error;
		CPPUNIT_ASSERT_MESSAGE(error,
			ProjectFile::Parse(serialized, parsed, error));
		CPPUNIT_ASSERT_MESSAGE(project.name, parsed == project);
		CPPUNIT_ASSERT_EQUAL(serialized, ProjectFile::Serialize(parsed));
	}
}


void
ProjectImportTest::TestImportBuildFile()
{
	Strings warnings;
	Strings directWarnings;
	std::string error;
	Project direct;
	CPPUNIT_ASSERT(ImportMakefile(Fixture("HelloWorld.Makefile"), "Fallback",
		direct, directWarnings, error));
	CPPUNIT_ASSERT(Import(ImportKind::Makefile,
		Fixture("HelloWorld.Makefile"), warnings) == direct);
	CPPUNIT_ASSERT_EQUAL(Describe(directWarnings), Describe(warnings));

	CPPUNIT_ASSERT(ImportJamfile(Fixture("jam/telnet/Jamfile"), "Fallback",
		direct, directWarnings, error));
	CPPUNIT_ASSERT(Import(ImportKind::Jamfile, Fixture("jam/telnet/Jamfile"),
		warnings) == direct);
	CPPUNIT_ASSERT_EQUAL(Describe(directWarnings), Describe(warnings));

	Project project;
	project.name = "Untouched";
	warnings = { "stale" };
	CPPUNIT_ASSERT(!ImportBuildFile(ImportKind::Unknown, "NAME = X\n",
		"Fallback", project, warnings, error));
	CPPUNIT_ASSERT_EQUAL(std::string("only makefile-engine Makefiles and "
		"Jamfiles can be imported"), error);
	CPPUNIT_ASSERT(warnings.empty());
	CPPUNIT_ASSERT_EQUAL(std::string("Untouched"), project.name);
}


void
ProjectImportTest::TestProjectFromDirectory()
{
	const std::string root = FreshDirectory("FromDirectory");
	CPPUNIT_ASSERT(!root.empty());
	CPPUNIT_ASSERT_EQUAL(0, std::system(("cd '" + root + "' && mkdir -p "
		"src/deep .git empty && touch a.txt src/b.cpp src/deep/c.h "
		".git/HEAD .hidden Old.hiloproj").c_str()));

	Project project;
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(error,
		ProjectFromDirectory(root, "Folder", project, error));
	CPPUNIT_ASSERT_EQUAL(std::string("Folder"), project.name);
	CPPUNIT_ASSERT(project.targets.empty());
	CPPUNIT_ASSERT_EQUAL(size_t(2), project.configurations.size());
	CPPUNIT_ASSERT_EQUAL(Describe({ "a.txt" }),
		Describe(project.rootGroup.files));

	// "empty" has no files, so it has no group.
	CPPUNIT_ASSERT_EQUAL(size_t(1), project.rootGroup.groups.size());
	const Group& source = project.rootGroup.groups[0];
	CPPUNIT_ASSERT_EQUAL(std::string("src"), source.name);
	CPPUNIT_ASSERT_EQUAL(Describe({ "src/b.cpp" }), Describe(source.files));
	CPPUNIT_ASSERT_EQUAL(size_t(1), source.groups.size());
	CPPUNIT_ASSERT_EQUAL(Describe({ "src/deep/c.h" }),
		Describe(source.groups[0].files));

	Project parsed;
	CPPUNIT_ASSERT_MESSAGE(error, ProjectFile::Parse(
		ProjectFile::Serialize(project), parsed, error));
	CPPUNIT_ASSERT(parsed == project);

	CPPUNIT_ASSERT(!ProjectFromDirectory(root + "/missing", "X", project,
		error));
}


CppUnit::Test*
ProjectImportTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("ProjectImportTest");
	suite->addTest(new CppUnit::TestCaller<ProjectImportTest>(
		"KindForFileName", &ProjectImportTest::TestKindForFileName));
	suite->addTest(new CppUnit::TestCaller<ProjectImportTest>(
		"EngineTemplate", &ProjectImportTest::TestEngineTemplate));
	suite->addTest(new CppUnit::TestCaller<ProjectImportTest>(
		"MakefileVariables", &ProjectImportTest::TestMakefileVariables));
	suite->addTest(new CppUnit::TestCaller<ProjectImportTest>(
		"MakefileWarnings", &ProjectImportTest::TestMakefileWarnings));
	suite->addTest(new CppUnit::TestCaller<ProjectImportTest>(
		"MakefileSiblingLibrary",
		&ProjectImportTest::TestMakefileSiblingLibrary));
	suite->addTest(new CppUnit::TestCaller<ProjectImportTest>(
		"MakefileFunctions", &ProjectImportTest::TestMakefileFunctions));
	suite->addTest(new CppUnit::TestCaller<ProjectImportTest>(
		"MakefileShellFind", &ProjectImportTest::TestMakefileShellFind));
	suite->addTest(new CppUnit::TestCaller<ProjectImportTest>(
		"MakefileWithoutSrcs", &ProjectImportTest::TestMakefileWithoutSrcs));
	suite->addTest(new CppUnit::TestCaller<ProjectImportTest>(
		"HiLoMakefile", &ProjectImportTest::TestHiLoMakefile));
	suite->addTest(new CppUnit::TestCaller<ProjectImportTest>(
		"JamfileNetworkStatus",
		&ProjectImportTest::TestJamfileNetworkStatus));
	suite->addTest(new CppUnit::TestCaller<ProjectImportTest>(
		"JamfileTelnet", &ProjectImportTest::TestJamfileTelnet));
	suite->addTest(new CppUnit::TestCaller<ProjectImportTest>(
		"JamfileInspector", &ProjectImportTest::TestJamfileInspector));
	suite->addTest(new CppUnit::TestCaller<ProjectImportTest>(
		"JamfileSeveralTargets",
		&ProjectImportTest::TestJamfileSeveralTargets));
	suite->addTest(new CppUnit::TestCaller<ProjectImportTest>(
		"JamfileConditional", &ProjectImportTest::TestJamfileConditional));
	suite->addTest(new CppUnit::TestCaller<ProjectImportTest>(
		"JamfileNothingUsable",
		&ProjectImportTest::TestJamfileNothingUsable));
	suite->addTest(new CppUnit::TestCaller<ProjectImportTest>(
		"JamfileSourcePaths", &ProjectImportTest::TestJamfileSourcePaths));
	suite->addTest(new CppUnit::TestCaller<ProjectImportTest>(
		"JamfileSearchSource", &ProjectImportTest::TestJamfileSearchSource));
	suite->addTest(new CppUnit::TestCaller<ProjectImportTest>(
		"JamfileNetworkPreferences",
		&ProjectImportTest::TestJamfileNetworkPreferences));
	suite->addTest(new CppUnit::TestCaller<ProjectImportTest>(
		"JamfileSubInclude", &ProjectImportTest::TestJamfileSubInclude));
	suite->addTest(new CppUnit::TestCaller<ProjectImportTest>(
		"JamfileSubIncludeLimits",
		&ProjectImportTest::TestJamfileSubIncludeLimits));
	suite->addTest(new CppUnit::TestCaller<ProjectImportTest>(
		"JamfileKernelAddon", &ProjectImportTest::TestJamfileKernelAddon));
	suite->addTest(new CppUnit::TestCaller<ProjectImportTest>(
		"RoundTrip", &ProjectImportTest::TestRoundTrip));
	suite->addTest(new CppUnit::TestCaller<ProjectImportTest>(
		"ImportBuildFile", &ProjectImportTest::TestImportBuildFile));
	suite->addTest(new CppUnit::TestCaller<ProjectImportTest>(
		"ProjectFromDirectory",
		&ProjectImportTest::TestProjectFromDirectory));
	return suite;
}
