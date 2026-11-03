/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include <cstdlib>
#include <iostream>
#include <string>
#include <unistd.h>
#include <vector>

#include "ProjectFile.h"
#include "TestHarness.h"
#include "TestUtilities.h"


using namespace HaikuCode;
using namespace HaikuCodeTest;


static const char* kFixture = "examples/HelloHaiku/HelloHaiku.hcproj";


static void
ExpectParseError(const std::string& text, const std::string& lineText)
{
	Project project;
	std::string error;
	EXPECT_FALSE(ProjectFile::Parse(text, project, error));
	EXPECT_TRUE(Contains(error, lineText));
	if (!Contains(error, lineText))
		std::cout << "      error was: " << error << std::endl;
}


static Project
RichProject()
{
	Project project;
	project.name = "Everything";

	Configuration debug;
	debug.name = "Debug";
	debug.settings["OPTIMIZE"] = "0";
	debug.settings["DEBUG"] = "1";
	debug.settings["DEFINES"] = "TRACE=1 DEBUG_BUILD";
	debug.settings["ZEXTRA"] = "";
	Configuration release;
	release.name = "Release";
	release.settings["OPTIMIZE"] = "2";
	project.configurations = { debug, release };

	Target application;
	application.name = "My App";
	application.signature = "application/x-vnd.Test-MyApp";
	application.sources = { "src/main.cpp", "src/util.c" };
	application.headers = { "src/util.h" };
	application.resources = { "MyApp.rdef" };
	application.libraries = { "be", "tracker" };
	application.includePaths = { "src", "third party/include" };
	application.settings["CXXFLAGS"] = "-Wall   -Wextra";
	application.settings["LDFLAGS"] = "-L/boot/home/lib";
	application.settings["CUSTOM"] = "value with spaces";
	application.configurationSettings["Release"]["DEFINES"] = "NDEBUG";
	application.configurationSettings["Debug"]["CXXFLAGS"] = "-fsanitize";

	Target tool;
	tool.name = "tool";
	tool.type = TargetType::CommandLineTool;
	tool.sources = { "tool/tool.cc" };

	Target shared;
	shared.name = "shared";
	shared.type = TargetType::SharedLibrary;
	shared.sources = { "lib/shared.cxx" };

	Target archive;
	archive.name = "archive";
	archive.type = TargetType::StaticLibrary;
	archive.sources = { "lib/archive.cpp" };
	project.targets = { application, tool, shared, archive };

	Scheme scheme;
	scheme.name = "Run My App";
	scheme.targetName = "My App";
	scheme.configurationName = "Release";
	scheme.arguments = { "--verbose", "two words" };
	Scheme toolScheme;
	toolScheme.name = "tool";
	toolScheme.targetName = "tool";
	toolScheme.configurationName = "Debug";
	project.schemes = { scheme, toolScheme };

	Group inner;
	inner.name = "Inner";
	inner.files = { "src/util.c", "src/util.h" };
	Group sources;
	sources.name = "Sources";
	sources.files = { "src/main.cpp" };
	sources.groups = { inner };
	Group resources;
	resources.name = "Resources";
	resources.files = { "MyApp.rdef" };
	project.rootGroup.files = { "README" };
	project.rootGroup.groups = { sources, resources };
	return project;
}


TEST(ProjectFileLoadsFixture)
{
	Project project;
	std::string error;
	EXPECT_TRUE(ProjectFile::Load(SourcePath(kFixture), project, error));
	EXPECT_EQ(error, "");

	char* expectedDirectory = realpath(
		SourcePath("examples/HelloHaiku").c_str(), nullptr);
	EXPECT_TRUE(expectedDirectory != nullptr);
	if (expectedDirectory != nullptr) {
		EXPECT_EQ(project.directory, std::string(expectedDirectory));
		free(expectedDirectory);
	}

	EXPECT_EQ(project.name, "HelloHaiku");
	EXPECT_EQ(project.formatVersion, 1);
	EXPECT_EQ(project.configurations.size(), 2u);
	const Configuration* debug = project.FindConfiguration("Debug");
	EXPECT_TRUE(debug != nullptr);
	if (debug != nullptr) {
		EXPECT_EQ(debug->settings.size(), 2u);
		EXPECT_EQ(debug->settings.at("OPTIMIZE"), "0");
		EXPECT_EQ(debug->settings.at("DEBUG"), "1");
	}

	EXPECT_EQ(project.targets.size(), 1u);
	const Target* target = project.FindTarget("HelloHaiku");
	EXPECT_TRUE(target != nullptr);
	if (target != nullptr) {
		EXPECT_TRUE(target->type == TargetType::Application);
		EXPECT_EQ(target->signature,
			"application/x-vnd.HaikuCode-HelloHaiku");
		EXPECT_TRUE(target->sources
			== std::vector<std::string>{ "src/main.cpp" });
		EXPECT_TRUE(target->resources
			== std::vector<std::string>{ "HelloHaiku.rdef" });
		EXPECT_TRUE(target->libraries
			== (std::vector<std::string>{ "be", "localestub" }));
		EXPECT_TRUE(target->includePaths
			== std::vector<std::string>{ "src" });
		EXPECT_EQ(target->settings.size(), 1u);
		EXPECT_EQ(target->settings.at("CXXFLAGS"), "-Wall");
		EXPECT_EQ(target->configurationSettings.size(), 1u);
		EXPECT_EQ(target->configurationSettings.at("Debug").at("CXXFLAGS"),
			"-Wextra");
	}

	const Scheme* scheme = project.FindScheme("HelloHaiku");
	EXPECT_TRUE(scheme != nullptr);
	if (scheme != nullptr) {
		EXPECT_EQ(scheme->targetName, "HelloHaiku");
		EXPECT_EQ(scheme->configurationName, "Debug");
		EXPECT_TRUE(scheme->arguments.empty());
	}

	EXPECT_TRUE(project.rootGroup.files.empty());
	EXPECT_EQ(project.rootGroup.groups.size(), 1u);
	if (project.rootGroup.groups.size() == 1) {
		EXPECT_EQ(project.rootGroup.groups[0].name, "Sources");
		EXPECT_TRUE(project.rootGroup.groups[0].files
			== std::vector<std::string>{ "src/main.cpp" });
	}
}


TEST(ProjectFileSerializeMatchesFixtureByteForByte)
{
	std::string text = ReadTextFile(SourcePath(kFixture));
	EXPECT_FALSE(text.empty());

	Project project;
	std::string error;
	std::vector<std::string> warnings;
	EXPECT_TRUE(ProjectFile::Parse(text, project, error, &warnings));
	EXPECT_TRUE(warnings.empty());
	EXPECT_EQ(ProjectFile::Serialize(project), text);
}


TEST(ProjectFileRoundTripsFixture)
{
	Project first;
	std::string error;
	EXPECT_TRUE(ProjectFile::Parse(ReadTextFile(SourcePath(kFixture)),
		first, error));

	Project second;
	EXPECT_TRUE(ProjectFile::Parse(ProjectFile::Serialize(first), second,
		error));
	EXPECT_TRUE(first == second);
}


TEST(ProjectFileRoundTripsEveryFeature)
{
	Project original = RichProject();
	std::string text = ProjectFile::Serialize(original);

	Project parsed;
	std::string error;
	std::vector<std::string> warnings;
	EXPECT_TRUE(ProjectFile::Parse(text, parsed, error, &warnings));
	EXPECT_EQ(error, "");
	EXPECT_TRUE(warnings.empty());
	EXPECT_TRUE(parsed == original);
	EXPECT_EQ(ProjectFile::Serialize(parsed), text);
	if (!(parsed == original))
		std::cout << text << std::endl;
}


TEST(ProjectFileRoundTripsUnitTestTarget)
{
	const char* text =
		"# HaikuCode project file\n"
		"project P\n"
		"format 1\n"
		"\n"
		"target PTests\n"
		"\ttype unit-test\n"
		"\tsource tests/PTests/PTestsTest.cpp\n"
		"\tsource tests/PTests/TestRunner.cpp\n"
		"\theader tests/PTests/PTestsTest.h\n"
		"\tlibrary cppunit\n"
		"end\n";

	Project project;
	std::string error;
	std::vector<std::string> warnings;
	EXPECT_TRUE(ProjectFile::Parse(text, project, error, &warnings));
	EXPECT_EQ(error, "");
	EXPECT_TRUE(warnings.empty());
	EXPECT_EQ(project.targets.size(), 1u);
	if (project.targets.size() == 1)
		EXPECT_TRUE(project.targets[0].type == TargetType::UnitTest);
	EXPECT_EQ(ProjectFile::Serialize(project), text);
}


TEST(ProjectFileIgnoresCommentsAndIndentation)
{
	Project project;
	std::string error;
	EXPECT_TRUE(ProjectFile::Parse(
		"   # comment\n"
		"project   Spaced Name  \n"
		"\n"
		"configuration Debug\n"
		"      setting   DEFINES   A=1   B  \n"
		"\t# inside\n"
		"end\n", project, error));
	EXPECT_EQ(project.name, "Spaced Name");
	EXPECT_EQ(project.configurations.size(), 1u);
	if (project.configurations.size() == 1) {
		EXPECT_EQ(project.configurations[0].settings.at("DEFINES"),
			"A=1   B");
	}
}


TEST(ProjectFileTargetSettingSelector)
{
	Project project;
	std::string error;
	EXPECT_TRUE(ProjectFile::Parse(
		"configuration Debug\n"
		"end\n"
		"target T\n"
		"\tsetting Debug DEFINES TRACE\n"
		"\tsetting Release DEFINES X\n"
		"end\n", project, error));
	EXPECT_EQ(project.targets.size(), 1u);
	if (project.targets.size() == 1) {
		const Target& target = project.targets[0];
		EXPECT_EQ(target.configurationSettings.at("Debug").at("DEFINES"),
			"TRACE");
		// "Release" is not a declared configuration, so it is a setting.
		EXPECT_EQ(target.settings.at("Release"), "DEFINES X");
	}
}


TEST(ProjectFileUnknownKeyIsWarning)
{
	Project project;
	std::string error;
	std::vector<std::string> warnings;
	EXPECT_TRUE(ProjectFile::Parse(
		"project P\n"
		"target T\n"
		"\tcolor blue\n"
		"end\n", project, error, &warnings));
	EXPECT_EQ(warnings.size(), 1u);
	if (warnings.size() == 1) {
		EXPECT_TRUE(Contains(warnings[0], "line 3"));
		EXPECT_TRUE(Contains(warnings[0], "color"));
	}
	EXPECT_TRUE(ProjectFile::Parse("target T\n\tcolor blue\nend\n", project,
		error));
}


TEST(ProjectFileErrorsReportLineNumbers)
{
	ExpectParseError("project P\n\ntarget T\n\ttype application\n",
		"line 3");
	ExpectParseError("project P\ngroup A\n\tgroup B\n\tend\n", "line 2");
	ExpectParseError("project P\nend\n", "line 2");
	ExpectParseError("project P\n\nwidget W\nend\n", "line 3");
	ExpectParseError("target T\n\ttype gadget\nend\n", "line 2");
	ExpectParseError("# header\nformat 2\n", "line 2");
	ExpectParseError("format one\n", "line 1");
	ExpectParseError("configuration A\nend\nconfiguration A\nend\n",
		"line 3");
	ExpectParseError("target T\nend\ntarget T\nend\n", "line 3");
	ExpectParseError(
		"configuration Debug\nend\ntarget T\nend\n"
		"scheme S\n\ttarget T\n\tconfiguration Debug\nend\n"
		"scheme S\n\ttarget T\n\tconfiguration Debug\nend\n", "line 9");
	ExpectParseError(
		"configuration Debug\nend\ntarget T\nend\n"
		"scheme S\n\ttarget Missing\n\tconfiguration Debug\nend\n",
		"line 6");
	ExpectParseError(
		"configuration Debug\nend\ntarget T\nend\n"
		"scheme S\n\ttarget T\n\tconfiguration Missing\nend\n", "line 7");
	ExpectParseError("configuration Debug\n\ttarget T\nend\n", "line 2");
	ExpectParseError("target\nend\n", "line 1");
	ExpectParseError("target T\n\tsource\nend\n", "line 2");
}


TEST(ProjectFileParseFailureLeavesProjectUntouched)
{
	Project project;
	project.name = "Unchanged";
	std::string error;
	EXPECT_FALSE(ProjectFile::Parse("project Other\nend\n", project, error));
	EXPECT_EQ(project.name, "Unchanged");
}


TEST(ProjectFileSavesAndLoads)
{
	std::string directory = FreshDirectory("ProjectFileSavesAndLoads");
	EXPECT_FALSE(directory.empty());
	std::string path = directory + "/Everything.hcproj";

	Project original = RichProject();
	std::string error;
	EXPECT_TRUE(ProjectFile::Save(original, path, error));
	EXPECT_EQ(error, "");
	EXPECT_EQ(ReadTextFile(path), ProjectFile::Serialize(original));
	EXPECT_TRUE(access((path + ".tmp").c_str(), F_OK) != 0);

	Project loaded;
	EXPECT_TRUE(ProjectFile::Load(path, loaded, error));
	EXPECT_FALSE(loaded.directory.empty());
	EXPECT_FALSE(loaded.directory.back() == '/');
	loaded.directory.clear();
	EXPECT_TRUE(loaded == original);
}


TEST(ProjectFileLoadAndSaveReportErrors)
{
	Project project;
	std::string error;
	EXPECT_FALSE(ProjectFile::Load(SourcePath("does/not/exist.hcproj"),
		project, error));
	EXPECT_TRUE(Contains(error, "exist.hcproj"));

	error.clear();
	EXPECT_FALSE(ProjectFile::Save(project,
		SourcePath("does/not/exist.hcproj"), error));
	EXPECT_FALSE(error.empty());
}


TEST(TargetProductNamesAndEffectiveSettings)
{
	Target target;
	target.name = "Foo";
	EXPECT_EQ(target.ProductName(), "Foo");
	target.type = TargetType::CommandLineTool;
	EXPECT_EQ(target.ProductName(), "Foo");
	target.type = TargetType::SharedLibrary;
	EXPECT_EQ(target.ProductName(), "libFoo.so");
	target.type = TargetType::StaticLibrary;
	EXPECT_EQ(target.ProductName(), "libFoo.a");
	target.type = TargetType::UnitTest;
	EXPECT_EQ(target.ProductName(), "Foo");

	Configuration configuration;
	configuration.name = "Debug";
	configuration.settings["OPTIMIZE"] = "0";
	configuration.settings["CXXFLAGS"] = "-Wall";
	configuration.settings["DEFINES"] = "A";
	target.settings["OPTIMIZE"] = "1";
	target.settings["CXXFLAGS"] = "-Wextra";
	target.configurationSettings["Debug"]["OPTIMIZE"] = "2";
	target.configurationSettings["Debug"]["CXXFLAGS"] = "-Werror";
	target.configurationSettings["Debug"]["DEFINES"] = "B";
	target.configurationSettings["Release"]["OPTIMIZE"] = "3";

	Settings settings = target.EffectiveSettings(configuration);
	EXPECT_EQ(settings.at("OPTIMIZE"), "2");
	EXPECT_EQ(settings.at("CXXFLAGS"), "-Wall -Wextra -Werror");
	EXPECT_EQ(settings.at("DEFINES"), "A B");

	TargetType type;
	EXPECT_TRUE(TargetTypeFromName("shared-library", type));
	EXPECT_TRUE(type == TargetType::SharedLibrary);
	EXPECT_FALSE(TargetTypeFromName("gadget", type));
	EXPECT_STREQ(TargetTypeName(TargetType::CommandLineTool),
		"command-line-tool");
	EXPECT_TRUE(TargetTypeFromName("unit-test", type));
	EXPECT_TRUE(type == TargetType::UnitTest);
	EXPECT_STREQ(TargetTypeName(TargetType::UnitTest), "unit-test");
}
