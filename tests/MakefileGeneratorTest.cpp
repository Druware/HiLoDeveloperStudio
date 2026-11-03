/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include <fstream>
#include <string>

#include "MakefileGenerator.h"
#include "ProcessRunner.h"
#include "ProjectFile.h"
#include "TestHarness.h"
#include "TestUtilities.h"


using namespace HaikuCode;
using namespace HaikuCodeTest;


static Project
LoadFixture()
{
	Project project;
	std::string error;
	EXPECT_TRUE(ProjectFile::Load(
		SourcePath("examples/HelloHaiku/HelloHaiku.hcproj"), project, error));
	EXPECT_EQ(error, "");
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
	EXPECT_FALSE(directory.empty());
	std::ofstream(directory + "/Makefile") << makefile;

	Command command;
	command.workingDirectory = directory;
	command.arguments = { "make", "-n", "-f", "Makefile", "all" };
	ProcessRunner runner;
	std::string error;
	EXPECT_TRUE(runner.Start(command, error));
	return runner.Wait([&output](const std::string& line) {
		output += line + "\n";
	});
}


TEST(MakefileGeneratorFlagsPerConfiguration)
{
	Project project = LoadFixture();
	const Target& target = project.targets.at(0);
	MakefileGenerator generator;

	std::string debug = generator.Generate(project, target,
		*project.FindConfiguration("Debug"));
	EXPECT_TRUE(Contains(debug, "SRCDIR := " + project.directory + "\n"));
	EXPECT_TRUE(Contains(debug, "CC := gcc\n"));
	EXPECT_TRUE(Contains(debug, "CXX := g++\n"));
	EXPECT_TRUE(Contains(debug,
		"CXXFLAGS := -std=c++17 -O0 -g -I$(SRCDIR)/src -Wall -Wextra\n"));
	EXPECT_TRUE(Contains(debug, "CFLAGS := -O0 -g -I$(SRCDIR)/src\n"));
	EXPECT_TRUE(Contains(debug, "LDFLAGS := \n"));
	EXPECT_TRUE(Contains(debug, "LIBS := -lbe -llocalestub\n"));
	EXPECT_TRUE(Contains(debug, "PRODUCT := HelloHaiku\n"));
	EXPECT_TRUE(Contains(debug,
		"objects/main.o: $(SRCDIR)/src/main.cpp $(MAKEFILE) | objects\n"
		"\t$(CXX) $(CXXFLAGS) -MMD -MP -c -o $@ $<\n"));
	EXPECT_TRUE(Contains(debug, "-include $(OBJECTS:.o=.d)\n"));
	EXPECT_TRUE(Contains(debug, "clean:\n"));

	std::string release = generator.Generate(project, target,
		*project.FindConfiguration("Release"));
	EXPECT_TRUE(Contains(release,
		"CXXFLAGS := -std=c++17 -O2 -I$(SRCDIR)/src -Wall\n"));
	EXPECT_TRUE(Contains(release, "CFLAGS := -O2 -I$(SRCDIR)/src\n"));
}


TEST(MakefileGeneratorDefinesCompilersAndLinkerFlags)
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
	EXPECT_TRUE(Contains(makefile, "CC := clang\n"));
	EXPECT_TRUE(Contains(makefile, "CXX := clang++\n"));
	EXPECT_TRUE(Contains(makefile, "CFLAGS := -O0 -g -DA=1 -DB -DC -Wall\n"));
	EXPECT_TRUE(Contains(makefile, "LDFLAGS := -L/boot/home/lib\n"));
	EXPECT_TRUE(Contains(makefile,
		"objects/tool.o: $(SRCDIR)/src/tool.c $(MAKEFILE) | objects\n"
		"\t$(CC) $(CFLAGS) -MMD -MP -c -o $@ $<\n"));
}


TEST(MakefileGeneratorProductRulePerTargetType)
{
	Project project;
	project.directory = "/boot/home/Project";
	Configuration configuration = MakeConfiguration("Debug", "0", "1");
	MakefileGenerator generator;

	std::string application = generator.Generate(project,
		MakeTarget("App", TargetType::Application, "app.cpp"),
		configuration);
	EXPECT_TRUE(Contains(application, "PRODUCT := App\n"));
	EXPECT_TRUE(Contains(application,
		"\t$(CXX) $(LDFLAGS) -o $@ $(OBJECTS) $(LIBS)\n"));
	EXPECT_TRUE(Contains(application,
		"RDEFS := $(SRCDIR)/Resources.rdef\n"));
	EXPECT_TRUE(Contains(application, "\trc -o App.rsrc $(RDEFS)\n"
		"\txres -o $@ App.rsrc\n\tmimeset -f $@\n"));

	Target bareApplication = MakeTarget("Bare", TargetType::Application,
		"app.cpp");
	bareApplication.resources.clear();
	std::string bare = generator.Generate(project, bareApplication,
		configuration);
	EXPECT_FALSE(Contains(bare, "rc -o"));
	EXPECT_FALSE(Contains(bare, "xres"));
	EXPECT_FALSE(Contains(bare, "mimeset"));

	std::string tool = generator.Generate(project,
		MakeTarget("tool", TargetType::CommandLineTool, "tool.cpp"),
		configuration);
	EXPECT_TRUE(Contains(tool, "PRODUCT := tool\n"));
	EXPECT_TRUE(Contains(tool,
		"\t$(CXX) $(LDFLAGS) -o $@ $(OBJECTS) $(LIBS)\n"));
	EXPECT_FALSE(Contains(tool, "rc -o"));
	EXPECT_FALSE(Contains(tool, "xres"));
	EXPECT_FALSE(Contains(tool, "mimeset"));

	std::string shared = generator.Generate(project,
		MakeTarget("shared", TargetType::SharedLibrary, "shared.cc"),
		configuration);
	EXPECT_TRUE(Contains(shared, "PRODUCT := libshared.so\n"));
	EXPECT_TRUE(Contains(shared, " -fPIC"));
	EXPECT_TRUE(Contains(shared,
		"\t$(CXX) $(LDFLAGS) -shared -o $@ $(OBJECTS) $(LIBS)\n"));
	EXPECT_FALSE(Contains(shared, "rc -o"));
	EXPECT_FALSE(Contains(shared, "xres"));
	EXPECT_FALSE(Contains(shared, "mimeset"));

	std::string archive = generator.Generate(project,
		MakeTarget("archive", TargetType::StaticLibrary, "archive.cxx"),
		configuration);
	EXPECT_TRUE(Contains(archive, "PRODUCT := libarchive.a\n"));
	EXPECT_TRUE(Contains(archive, "\tar rcs $@ $(OBJECTS)\n"));
	EXPECT_FALSE(Contains(archive, "rc -o"));
	EXPECT_FALSE(Contains(archive, "xres"));
	EXPECT_FALSE(Contains(archive, "mimeset"));

	// Unit tests build like tools; the target lists cppunit as a library.
	Target unitTest = MakeTarget("tests", TargetType::UnitTest,
		"TestRunner.cpp");
	unitTest.libraries = { "cppunit" };
	std::string tests = generator.Generate(project, unitTest,
		configuration);
	EXPECT_TRUE(Contains(tests, "PRODUCT := tests\n"));
	EXPECT_TRUE(Contains(tests, "LIBS := -lcppunit\n"));
	EXPECT_TRUE(Contains(tests,
		"\t$(CXX) $(LDFLAGS) -o $@ $(OBJECTS) $(LIBS)\n"));
	EXPECT_FALSE(Contains(tests, " -fPIC"));
	EXPECT_FALSE(Contains(tests, "-shared"));
	EXPECT_FALSE(Contains(tests, "RDEFS"));
	EXPECT_FALSE(Contains(tests, "rc -o"));
	EXPECT_FALSE(Contains(tests, "xres"));
	EXPECT_FALSE(Contains(tests, "mimeset"));
}


TEST(MakefileGeneratorValidate)
{
	Target target;
	target.name = "T";
	std::string error;
	target.sources = { "src/a.c", "src/b.cpp", "src/c.cc", "src/d.cxx" };
	EXPECT_TRUE(MakefileGenerator::Validate(target, error));

	target.sources = { "one/main.cpp", "two/main.cpp" };
	EXPECT_FALSE(MakefileGenerator::Validate(target, error));
	EXPECT_TRUE(Contains(error, "one/main.cpp"));
	EXPECT_TRUE(Contains(error, "two/main.cpp"));

	target.sources = { "main.c", "main.cpp" };
	EXPECT_FALSE(MakefileGenerator::Validate(target, error));

	target.sources = { "src/a.cpp", "src/thing.foo" };
	EXPECT_FALSE(MakefileGenerator::Validate(target, error));
	EXPECT_TRUE(Contains(error, "src/thing.foo"));

	target.sources = { "Makefile" };
	EXPECT_FALSE(MakefileGenerator::Validate(target, error));
}


TEST(MakefileGeneratorDryRunsWithMake)
{
	Project project = LoadFixture();
	const Target& target = project.targets.at(0);
	MakefileGenerator generator;

	for (const Configuration& configuration : project.configurations) {
		std::string output;
		EXPECT_EQ(DryRun("DryRun-" + configuration.name,
			generator.Generate(project, target, configuration), output), 0);
		EXPECT_TRUE(Contains(output, "src/main.cpp"));
		EXPECT_TRUE(Contains(output, "rc -o HelloHaiku.rsrc"));
		EXPECT_TRUE(Contains(output, "xres -o HelloHaiku HelloHaiku.rsrc"));
		EXPECT_TRUE(Contains(output, "mimeset -f HelloHaiku"));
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
		EXPECT_EQ(DryRun(std::string("DryRun-") + TargetTypeName(type),
			generator.Generate(project, other, debug), output), 0);
		EXPECT_TRUE(Contains(output, other.ProductName()));
	}
}
