/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "MakefileGeneratorTest.h"

#include <fstream>
#include <string>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "MakefileGenerator.h"
#include "ProcessRunner.h"
#include "ProjectFile.h"
#include "ProjectImport.h"
#include "TestUtilities.h"


using namespace HiLo;
using namespace HiLoTest;


static Project
LoadFixture()
{
	Project project;
	std::string error;
	CPPUNIT_ASSERT(ProjectFile::Load(
		SourcePath("examples/HelloHaiku/HelloHaiku.hiloproj"), project, error));
	CPPUNIT_ASSERT_EQUAL(std::string(""), error);
	return project;
}


static Configuration
MakeConfiguration(const std::string& name, const std::string& optimize,
	const std::string& debug)
{
	Configuration configuration;
	configuration.name = name;
	configuration.settings["OPTIMIZE"] = optimize;
	configuration.settings["DEBUG"] = debug;
	return configuration;
}


static Target
MakeTarget(const std::string& name, TargetType type,
	const std::string& source)
{
	Target target;
	target.name = name;
	target.type = type;
	target.sources = { source };
	target.resources = { "Resources.rdef" };
	return target;
}


// Writes the Makefile into a fresh directory and runs "make -n" on it.
static int
DryRun(const std::string& directoryName, const std::string& makefile,
	std::string& output)
{
	std::string directory = FreshDirectory(directoryName);
	CPPUNIT_ASSERT(!directory.empty());
	std::ofstream(directory + "/Makefile") << makefile;

	Command command;
	command.workingDirectory = directory;
	command.arguments = { "make", "-n", "-f", "Makefile", "all" };
	ProcessRunner runner;
	std::string error;
	CPPUNIT_ASSERT(runner.Start(command, error));
	return runner.Wait([&output](const std::string& line) {
		output += line + "\n";
	});
}


MakefileGeneratorTest::MakefileGeneratorTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
MakefileGeneratorTest::TestFlagsPerConfiguration()
{
	Project project = LoadFixture();
	const Target& target = project.targets.at(0);
	MakefileGenerator generator;

	std::string debug = generator.Generate(project, target,
		*project.FindConfiguration("Debug"));
	CPPUNIT_ASSERT(Contains(debug, "SRCDIR := " + project.directory + "\n"));
	CPPUNIT_ASSERT(Contains(debug, "CC := gcc\n"));
	CPPUNIT_ASSERT(Contains(debug, "CXX := g++\n"));
	CPPUNIT_ASSERT(Contains(debug,
		"CXXFLAGS := -std=c++17 -O0 -g -I$(SRCDIR)/src -Wall -Wextra\n"));
	CPPUNIT_ASSERT(Contains(debug, "CFLAGS := -O0 -g -I$(SRCDIR)/src\n"));
	CPPUNIT_ASSERT(Contains(debug, "LDFLAGS := \n"));
	CPPUNIT_ASSERT(Contains(debug, "LIBS := -lbe -llocalestub\n"));
	CPPUNIT_ASSERT(Contains(debug, "PRODUCT := HelloHaiku\n"));
	CPPUNIT_ASSERT(Contains(debug,
		"objects/main.o: $(SRCDIR)/src/main.cpp $(MAKEFILE) | objects\n"
		"\t$(CXX) $(CXXFLAGS) -MMD -MP -c -o $@ $<\n"));
	CPPUNIT_ASSERT(Contains(debug, "-include $(OBJECTS:.o=.d)\n"));
	CPPUNIT_ASSERT(Contains(debug, "clean:\n"));

	std::string release = generator.Generate(project, target,
		*project.FindConfiguration("Release"));
	CPPUNIT_ASSERT(Contains(release,
		"CXXFLAGS := -std=c++17 -O2 -I$(SRCDIR)/src -Wall\n"));
	CPPUNIT_ASSERT(Contains(release, "CFLAGS := -O2 -I$(SRCDIR)/src\n"));
}


void
MakefileGeneratorTest::TestDefinesCompilersAndLinkerFlags()
{
	Project project;
	project.directory = "/boot/home/Project";
	Configuration configuration = MakeConfiguration("Custom", "", "yes");
	configuration.settings["DEFINES"] = "A=1  B";
	configuration.settings["CC"] = "clang";
	configuration.settings["CXX"] = "clang++";
	configuration.settings["LDFLAGS"] = "-L/boot/home/lib";
	Target target = MakeTarget("Tool", TargetType::CommandLineTool,
		"src/tool.c");
	target.settings["CFLAGS"] = "-Wall";
	target.settings["DEFINES"] = "C";

	std::string makefile = MakefileGenerator().Generate(project, target,
		configuration);
	CPPUNIT_ASSERT(Contains(makefile, "CC := clang\n"));
	CPPUNIT_ASSERT(Contains(makefile, "CXX := clang++\n"));
	CPPUNIT_ASSERT(Contains(makefile,
		"CFLAGS := -O0 -g -DA=1 -DB -DC -Wall\n"));
	CPPUNIT_ASSERT(Contains(makefile, "LDFLAGS := -L/boot/home/lib\n"));
	CPPUNIT_ASSERT(Contains(makefile,
		"objects/tool.o: $(SRCDIR)/src/tool.c $(MAKEFILE) | objects\n"
		"\t$(CC) $(CFLAGS) -MMD -MP -c -o $@ $<\n"));
}


// Relative include and library directories are below $(SRCDIR), absolute
// ones stay as they are; LIBPATHS adds up from the configuration on.
void
MakefileGeneratorTest::TestIncludeAndLibraryDirectories()
{
	Project project;
	project.directory = "/boot/home/Project";
	Configuration configuration = MakeConfiguration("Debug", "0", "1");
	configuration.settings["LIBPATHS"] = "../more";
	Target target = MakeTarget("App", TargetType::Application,
		"src/main.cpp");
	target.includePaths = { "src",
		"/boot/system/develop/headers/private/interface" };
	target.libraries = { "be", "helper" };
	target.settings["LIBPATHS"] = "../prebuilt /boot/home/lib";

	std::string makefile = MakefileGenerator().Generate(project, target,
		configuration);
	CPPUNIT_ASSERT(Contains(makefile, "CXXFLAGS := -std=c++17 -O0 -g "
		"-I$(SRCDIR)/src -I/boot/system/develop/headers/private/interface\n"));
	CPPUNIT_ASSERT(Contains(makefile, "LIBS := -L$(SRCDIR)/../more "
		"-L$(SRCDIR)/../prebuilt -L/boot/home/lib -lbe -lhelper\n"));
}


void
MakefileGeneratorTest::TestProductRulePerTargetType()
{
	Project project;
	project.directory = "/boot/home/Project";
	Configuration configuration = MakeConfiguration("Debug", "0", "1");
	MakefileGenerator generator;

	std::string application = generator.Generate(project,
		MakeTarget("App", TargetType::Application, "app.cpp"),
		configuration);
	CPPUNIT_ASSERT(Contains(application, "PRODUCT := App\n"));
	CPPUNIT_ASSERT(Contains(application,
		"\t$(CXX) $(LDFLAGS) -o $@ $(OBJECTS) $(LIBS)\n"));
	CPPUNIT_ASSERT(Contains(application,
		"RDEFS := $(SRCDIR)/Resources.rdef\n"));
	CPPUNIT_ASSERT(Contains(application, "\trc -o App.rsrc $(RDEFS)\n"
		"\txres -o $@ App.rsrc\n\tmimeset -f $@\n"));

	Target bareApplication = MakeTarget("Bare", TargetType::Application,
		"app.cpp");
	bareApplication.resources.clear();
	std::string bare = generator.Generate(project, bareApplication,
		configuration);
	CPPUNIT_ASSERT(!Contains(bare, "rc -o"));
	CPPUNIT_ASSERT(!Contains(bare, "xres"));
	CPPUNIT_ASSERT(!Contains(bare, "mimeset"));

	std::string tool = generator.Generate(project,
		MakeTarget("tool", TargetType::CommandLineTool, "tool.cpp"),
		configuration);
	CPPUNIT_ASSERT(Contains(tool, "PRODUCT := tool\n"));
	CPPUNIT_ASSERT(Contains(tool,
		"\t$(CXX) $(LDFLAGS) -o $@ $(OBJECTS) $(LIBS)\n"));
	CPPUNIT_ASSERT(!Contains(tool, "rc -o"));
	CPPUNIT_ASSERT(!Contains(tool, "xres"));
	CPPUNIT_ASSERT(!Contains(tool, "mimeset"));

	std::string shared = generator.Generate(project,
		MakeTarget("shared", TargetType::SharedLibrary, "shared.cc"),
		configuration);
	CPPUNIT_ASSERT(Contains(shared, "PRODUCT := libshared.so\n"));
	CPPUNIT_ASSERT(Contains(shared, " -fPIC"));
	CPPUNIT_ASSERT(Contains(shared,
		"\t$(CXX) $(LDFLAGS) -shared -o $@ $(OBJECTS) $(LIBS)\n"));
	CPPUNIT_ASSERT(!Contains(shared, "rc -o"));
	CPPUNIT_ASSERT(!Contains(shared, "xres"));
	CPPUNIT_ASSERT(!Contains(shared, "mimeset"));

	std::string archive = generator.Generate(project,
		MakeTarget("archive", TargetType::StaticLibrary, "archive.cxx"),
		configuration);
	CPPUNIT_ASSERT(Contains(archive, "PRODUCT := libarchive.a\n"));
	CPPUNIT_ASSERT(Contains(archive, "\tar rcs $@ $(OBJECTS)\n"));
	CPPUNIT_ASSERT(!Contains(archive, "rc -o"));
	CPPUNIT_ASSERT(!Contains(archive, "xres"));
	CPPUNIT_ASSERT(!Contains(archive, "mimeset"));

	// Unit tests build like tools; the target lists cppunit as a library.
	Target unitTest = MakeTarget("tests", TargetType::UnitTest,
		"TestRunner.cpp");
	unitTest.libraries = { "cppunit" };
	std::string tests = generator.Generate(project, unitTest,
		configuration);
	CPPUNIT_ASSERT(Contains(tests, "PRODUCT := tests\n"));
	CPPUNIT_ASSERT(Contains(tests, "LIBS := -lcppunit\n"));
	CPPUNIT_ASSERT(Contains(tests,
		"\t$(CXX) $(LDFLAGS) -o $@ $(OBJECTS) $(LIBS)\n"));
	CPPUNIT_ASSERT(!Contains(tests, " -fPIC"));
	CPPUNIT_ASSERT(!Contains(tests, "-shared"));
	CPPUNIT_ASSERT(!Contains(tests, "RDEFS"));
	CPPUNIT_ASSERT(!Contains(tests, "rc -o"));
	CPPUNIT_ASSERT(!Contains(tests, "xres"));
	CPPUNIT_ASSERT(!Contains(tests, "mimeset"));
}


void
MakefileGeneratorTest::TestValidate()
{
	Target target;
	target.name = "T";
	std::string error;
	target.sources = { "src/a.c", "src/b.cpp", "src/c.cc", "src/d.cxx" };
	CPPUNIT_ASSERT(MakefileGenerator::Validate(target, error));

	target.sources = { "one/main.cpp", "two/main.cpp" };
	CPPUNIT_ASSERT(!MakefileGenerator::Validate(target, error));
	CPPUNIT_ASSERT(Contains(error, "one/main.cpp"));
	CPPUNIT_ASSERT(Contains(error, "two/main.cpp"));

	target.sources = { "main.c", "main.cpp" };
	CPPUNIT_ASSERT(!MakefileGenerator::Validate(target, error));

	target.sources = { "src/a.cpp", "src/thing.foo" };
	CPPUNIT_ASSERT(!MakefileGenerator::Validate(target, error));
	CPPUNIT_ASSERT(Contains(error, "src/thing.foo"));

	target.sources = { "Makefile" };
	CPPUNIT_ASSERT(!MakefileGenerator::Validate(target, error));
}


void
MakefileGeneratorTest::TestDryRunsWithMake()
{
	Project project = LoadFixture();
	const Target& target = project.targets.at(0);
	MakefileGenerator generator;

	for (const Configuration& configuration : project.configurations) {
		std::string output;
		CPPUNIT_ASSERT_EQUAL(0, DryRun("DryRun-" + configuration.name,
			generator.Generate(project, target, configuration), output));
		CPPUNIT_ASSERT(Contains(output, "src/main.cpp"));
		CPPUNIT_ASSERT(Contains(output, "rc -o HelloHaiku.rsrc"));
		CPPUNIT_ASSERT(Contains(output, "xres -o HelloHaiku HelloHaiku.rsrc"));
		CPPUNIT_ASSERT(Contains(output, "mimeset -f HelloHaiku"));
	}

	// The other target types, compiled from the fixture's real source.
	Configuration debug = *project.FindConfiguration("Debug");
	const TargetType types[] = { TargetType::CommandLineTool,
		TargetType::SharedLibrary, TargetType::StaticLibrary,
		TargetType::UnitTest };
	for (TargetType type : types) {
		Target other = MakeTarget(TargetTypeName(type), type,
			"src/main.cpp");
		std::string output;
		CPPUNIT_ASSERT_EQUAL(0,
			DryRun(std::string("DryRun-") + TargetTypeName(type),
				generator.Generate(project, other, debug), output));
		CPPUNIT_ASSERT(Contains(output, other.ProductName()));
	}
}


// The sibling fixture of ProjectImportTest, imported, compiles the sources
// of its library in ../lib and links with its library directories.
void
MakefileGeneratorTest::TestDryRunsImportedSiblingLibrary()
{
	const std::string directory
		= SourcePath("tests/fixtures/import/sibling/app");
	Project project;
	std::vector<std::string> warnings;
	std::string error;
	bool imported = ImportMakefile(ReadTextFile(directory + "/Makefile"),
		"SiblingApp", project, warnings, error, ImportFileExists(),
		[&directory](const std::string& relativeDirectory) {
			return DirectoryEntries(directory + "/" + relativeDirectory);
		});
	CPPUNIT_ASSERT_MESSAGE(error, imported);
	project.directory = directory;

	std::string output;
	CPPUNIT_ASSERT_EQUAL(0, DryRun("DryRun-SiblingApp",
		MakefileGenerator().Generate(project, project.targets.at(0),
			*project.FindConfiguration("Debug")), output));
	CPPUNIT_ASSERT_MESSAGE(output, Contains(output, "-L" + directory
		+ "/../lib/build -L" + directory + "/../prebuilt -lbe -lhelper"));
	CPPUNIT_ASSERT_MESSAGE(output, Contains(output,
		directory + "/../lib/src/Alpha.cpp"));
	CPPUNIT_ASSERT_MESSAGE(output, Contains(output,
		"-I/boot/system/develop/headers/private/interface"));
}


// The Jamfile of tests/fixtures/import/jam/subdirs, imported with its
// subdirectories: make finds every source from the project directory, and
// the -I of a SEARCH_SOURCE directory reaches the header there.
void
MakefileGeneratorTest::TestDryRunsImportedJamSubdirectories()
{
	const std::string directory
		= SourcePath("tests/fixtures/import/jam/subdirs");
	Project project;
	std::vector<std::string> warnings;
	std::string error;
	bool imported = ImportJamfile(ReadTextFile(directory + "/Jamfile"),
		"subdirs", project, warnings, error,
		[&directory](const std::string& path) {
			return !ReadTextFile(directory + "/" + path).empty();
		},
		[&directory](const std::string& path, std::string& text) {
			text = ReadTextFile(directory + "/" + path);
			return !text.empty();
		});
	CPPUNIT_ASSERT_MESSAGE(error, imported);
	CPPUNIT_ASSERT_EQUAL((size_t)2, project.targets.size());
	project.directory = directory;

	std::string output;
	CPPUNIT_ASSERT_EQUAL(0, DryRun("DryRun-SubDirApp",
		MakefileGenerator().Generate(project, project.targets[0],
			*project.FindConfiguration("Debug")), output));
	CPPUNIT_ASSERT_MESSAGE(output, Contains(output, "-I" + directory
		+ "/app -I" + directory + "/app/src -I" + directory + "/shared"));
	CPPUNIT_ASSERT_MESSAGE(output, Contains(output,
		"-o objects/main.o " + directory + "/app/src/main.cpp"));
	CPPUNIT_ASSERT_MESSAGE(output, Contains(output,
		"-o objects/Shared.o " + directory + "/shared/Shared.cpp"));

	output.clear();
	CPPUNIT_ASSERT_EQUAL(0, DryRun("DryRun-subdirtool",
		MakefileGenerator().Generate(project, project.targets[1],
			*project.FindConfiguration("Debug")), output));
	CPPUNIT_ASSERT_MESSAGE(output, Contains(output, "-I" + directory
		+ "/tool -MMD -MP -c -o objects/main.o " + directory
		+ "/tool/src/main.cpp"));
}


CppUnit::Test*
MakefileGeneratorTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("MakefileGeneratorTest");
	suite->addTest(new CppUnit::TestCaller<MakefileGeneratorTest>(
		"FlagsPerConfiguration",
		&MakefileGeneratorTest::TestFlagsPerConfiguration));
	suite->addTest(new CppUnit::TestCaller<MakefileGeneratorTest>(
		"DefinesCompilersAndLinkerFlags",
		&MakefileGeneratorTest::TestDefinesCompilersAndLinkerFlags));
	suite->addTest(new CppUnit::TestCaller<MakefileGeneratorTest>(
		"IncludeAndLibraryDirectories",
		&MakefileGeneratorTest::TestIncludeAndLibraryDirectories));
	suite->addTest(new CppUnit::TestCaller<MakefileGeneratorTest>(
		"ProductRulePerTargetType",
		&MakefileGeneratorTest::TestProductRulePerTargetType));
	suite->addTest(new CppUnit::TestCaller<MakefileGeneratorTest>("Validate",
		&MakefileGeneratorTest::TestValidate));
	suite->addTest(new CppUnit::TestCaller<MakefileGeneratorTest>(
		"DryRunsWithMake", &MakefileGeneratorTest::TestDryRunsWithMake));
	suite->addTest(new CppUnit::TestCaller<MakefileGeneratorTest>(
		"DryRunsImportedSiblingLibrary",
		&MakefileGeneratorTest::TestDryRunsImportedSiblingLibrary));
	suite->addTest(new CppUnit::TestCaller<MakefileGeneratorTest>(
		"DryRunsImportedJamSubdirectories",
		&MakefileGeneratorTest::TestDryRunsImportedJamSubdirectories));
	return suite;
}
