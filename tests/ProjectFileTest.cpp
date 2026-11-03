/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ProjectFileTest.h"

#include <cstdlib>
#include <string>
#include <unistd.h>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "ProjectFile.h"
#include "TestPrinters.h"
#include "TestUtilities.h"


using namespace HaikuCode;
using namespace HaikuCodeTest;


static const char* kFixture = "examples/HelloHaiku/HelloHaiku.hcproj";


static void
ExpectParseError(const std::string& text, const std::string& lineText)
{
	Project project;
	std::string error;
	CPPUNIT_ASSERT(!ProjectFile::Parse(text, project, error));
	CPPUNIT_ASSERT_MESSAGE("error was: " + error, Contains(error, lineText));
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


ProjectFileTest::ProjectFileTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
ProjectFileTest::TestLoadsFixture()
{
	Project project;
	std::string error;
	CPPUNIT_ASSERT(ProjectFile::Load(SourcePath(kFixture), project, error));
	CPPUNIT_ASSERT_EQUAL(std::string(""), error);

	char* expectedDirectory = realpath(
		SourcePath("examples/HelloHaiku").c_str(), nullptr);
	CPPUNIT_ASSERT(expectedDirectory != nullptr);
	// Copied and freed first: a failed assertion throws.
	std::string expected = expectedDirectory;
	free(expectedDirectory);
	CPPUNIT_ASSERT_EQUAL(expected, project.directory);

	CPPUNIT_ASSERT_EQUAL(std::string("HelloHaiku"), project.name);
	CPPUNIT_ASSERT_EQUAL(1, project.formatVersion);
	CPPUNIT_ASSERT_EQUAL(size_t(2), project.configurations.size());
	const Configuration* debug = project.FindConfiguration("Debug");
	CPPUNIT_ASSERT(debug != nullptr);
	CPPUNIT_ASSERT_EQUAL(size_t(2), debug->settings.size());
	CPPUNIT_ASSERT_EQUAL(std::string("0"), debug->settings.at("OPTIMIZE"));
	CPPUNIT_ASSERT_EQUAL(std::string("1"), debug->settings.at("DEBUG"));

	CPPUNIT_ASSERT_EQUAL(size_t(1), project.targets.size());
	const Target* target = project.FindTarget("HelloHaiku");
	CPPUNIT_ASSERT(target != nullptr);
	CPPUNIT_ASSERT_EQUAL(TargetType::Application, target->type);
	CPPUNIT_ASSERT_EQUAL(
		std::string("application/x-vnd.HaikuCode-HelloHaiku"),
		target->signature);
	CPPUNIT_ASSERT(target->sources
		== std::vector<std::string>{ "src/main.cpp" });
	CPPUNIT_ASSERT(target->resources
		== std::vector<std::string>{ "HelloHaiku.rdef" });
	CPPUNIT_ASSERT(target->libraries
		== (std::vector<std::string>{ "be", "localestub" }));
	CPPUNIT_ASSERT(target->includePaths == std::vector<std::string>{ "src" });
	CPPUNIT_ASSERT_EQUAL(size_t(1), target->settings.size());
	CPPUNIT_ASSERT_EQUAL(std::string("-Wall"), target->settings.at("CXXFLAGS"));
	CPPUNIT_ASSERT_EQUAL(size_t(1), target->configurationSettings.size());
	CPPUNIT_ASSERT_EQUAL(std::string("-Wextra"),
		target->configurationSettings.at("Debug").at("CXXFLAGS"));

	const Scheme* scheme = project.FindScheme("HelloHaiku");
	CPPUNIT_ASSERT(scheme != nullptr);
	CPPUNIT_ASSERT_EQUAL(std::string("HelloHaiku"), scheme->targetName);
	CPPUNIT_ASSERT_EQUAL(std::string("Debug"), scheme->configurationName);
	CPPUNIT_ASSERT(scheme->arguments.empty());

	CPPUNIT_ASSERT(project.rootGroup.files.empty());
	CPPUNIT_ASSERT_EQUAL(size_t(1), project.rootGroup.groups.size());
	CPPUNIT_ASSERT_EQUAL(std::string("Sources"),
		project.rootGroup.groups[0].name);
	CPPUNIT_ASSERT(project.rootGroup.groups[0].files
		== std::vector<std::string>{ "src/main.cpp" });
}


void
ProjectFileTest::TestSerializeMatchesFixtureByteForByte()
{
	std::string text = ReadTextFile(SourcePath(kFixture));
	CPPUNIT_ASSERT(!text.empty());

	Project project;
	std::string error;
	std::vector<std::string> warnings;
	CPPUNIT_ASSERT(ProjectFile::Parse(text, project, error, &warnings));
	CPPUNIT_ASSERT(warnings.empty());
	CPPUNIT_ASSERT_EQUAL(text, ProjectFile::Serialize(project));
}


void
ProjectFileTest::TestRoundTripsFixture()
{
	Project first;
	std::string error;
	CPPUNIT_ASSERT(ProjectFile::Parse(ReadTextFile(SourcePath(kFixture)),
		first, error));

	Project second;
	CPPUNIT_ASSERT(ProjectFile::Parse(ProjectFile::Serialize(first), second,
		error));
	CPPUNIT_ASSERT(first == second);
}


void
ProjectFileTest::TestRoundTripsEveryFeature()
{
	Project original = RichProject();
	std::string text = ProjectFile::Serialize(original);

	Project parsed;
	std::string error;
	std::vector<std::string> warnings;
	CPPUNIT_ASSERT(ProjectFile::Parse(text, parsed, error, &warnings));
	CPPUNIT_ASSERT_EQUAL(std::string(""), error);
	CPPUNIT_ASSERT(warnings.empty());
	CPPUNIT_ASSERT_MESSAGE(text, parsed == original);
	CPPUNIT_ASSERT_EQUAL(text, ProjectFile::Serialize(parsed));
}


void
ProjectFileTest::TestRoundTripsUnitTestTarget()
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
	CPPUNIT_ASSERT(ProjectFile::Parse(text, project, error, &warnings));
	CPPUNIT_ASSERT_EQUAL(std::string(""), error);
	CPPUNIT_ASSERT(warnings.empty());
	CPPUNIT_ASSERT_EQUAL(size_t(1), project.targets.size());
	CPPUNIT_ASSERT_EQUAL(TargetType::UnitTest, project.targets[0].type);
	CPPUNIT_ASSERT_EQUAL(std::string(text), ProjectFile::Serialize(project));
}


void
ProjectFileTest::TestIgnoresCommentsAndIndentation()
{
	Project project;
	std::string error;
	CPPUNIT_ASSERT(ProjectFile::Parse(
		"   # comment\n"
		"project   Spaced Name  \n"
		"\n"
		"configuration Debug\n"
		"      setting   DEFINES   A=1   B  \n"
		"\t# inside\n"
		"end\n", project, error));
	CPPUNIT_ASSERT_EQUAL(std::string("Spaced Name"), project.name);
	CPPUNIT_ASSERT_EQUAL(size_t(1), project.configurations.size());
	CPPUNIT_ASSERT_EQUAL(std::string("A=1   B"),
		project.configurations[0].settings.at("DEFINES"));
}


void
ProjectFileTest::TestTargetSettingSelector()
{
	Project project;
	std::string error;
	CPPUNIT_ASSERT(ProjectFile::Parse(
		"configuration Debug\n"
		"end\n"
		"target T\n"
		"\tsetting Debug DEFINES TRACE\n"
		"\tsetting Release DEFINES X\n"
		"end\n", project, error));
	CPPUNIT_ASSERT_EQUAL(size_t(1), project.targets.size());
	const Target& target = project.targets[0];
	CPPUNIT_ASSERT_EQUAL(std::string("TRACE"),
		target.configurationSettings.at("Debug").at("DEFINES"));
	// "Release" is not a declared configuration, so it is a setting.
	CPPUNIT_ASSERT_EQUAL(std::string("DEFINES X"),
		target.settings.at("Release"));
}


void
ProjectFileTest::TestUnknownKeyIsWarning()
{
	Project project;
	std::string error;
	std::vector<std::string> warnings;
	CPPUNIT_ASSERT(ProjectFile::Parse(
		"project P\n"
		"target T\n"
		"\tcolor blue\n"
		"end\n", project, error, &warnings));
	CPPUNIT_ASSERT_EQUAL(size_t(1), warnings.size());
	CPPUNIT_ASSERT(Contains(warnings[0], "line 3"));
	CPPUNIT_ASSERT(Contains(warnings[0], "color"));
	CPPUNIT_ASSERT(ProjectFile::Parse("target T\n\tcolor blue\nend\n", project,
		error));
}


void
ProjectFileTest::TestErrorsReportLineNumbers()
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


void
ProjectFileTest::TestParseFailureLeavesProjectUntouched()
{
	Project project;
	project.name = "Unchanged";
	std::string error;
	CPPUNIT_ASSERT(!ProjectFile::Parse("project Other\nend\n", project, error));
	CPPUNIT_ASSERT_EQUAL(std::string("Unchanged"), project.name);
}


void
ProjectFileTest::TestSavesAndLoads()
{
	std::string directory = FreshDirectory("ProjectFileSavesAndLoads");
	CPPUNIT_ASSERT(!directory.empty());
	std::string path = directory + "/Everything.hcproj";

	Project original = RichProject();
	std::string error;
	CPPUNIT_ASSERT(ProjectFile::Save(original, path, error));
	CPPUNIT_ASSERT_EQUAL(std::string(""), error);
	CPPUNIT_ASSERT_EQUAL(ReadTextFile(path), ProjectFile::Serialize(original));
	CPPUNIT_ASSERT(access((path + ".tmp").c_str(), F_OK) != 0);

	Project loaded;
	CPPUNIT_ASSERT(ProjectFile::Load(path, loaded, error));
	CPPUNIT_ASSERT(!loaded.directory.empty());
	CPPUNIT_ASSERT(!(loaded.directory.back() == '/'));
	loaded.directory.clear();
	CPPUNIT_ASSERT(loaded == original);
}


void
ProjectFileTest::TestLoadAndSaveReportErrors()
{
	Project project;
	std::string error;
	CPPUNIT_ASSERT(!ProjectFile::Load(SourcePath("does/not/exist.hcproj"),
		project, error));
	CPPUNIT_ASSERT(Contains(error, "exist.hcproj"));

	error.clear();
	CPPUNIT_ASSERT(!ProjectFile::Save(project,
		SourcePath("does/not/exist.hcproj"), error));
	CPPUNIT_ASSERT(!error.empty());
}


void
ProjectFileTest::TestTargetProductNamesAndEffectiveSettings()
{
	Target target;
	target.name = "Foo";
	CPPUNIT_ASSERT_EQUAL(std::string("Foo"), target.ProductName());
	target.type = TargetType::CommandLineTool;
	CPPUNIT_ASSERT_EQUAL(std::string("Foo"), target.ProductName());
	target.type = TargetType::SharedLibrary;
	CPPUNIT_ASSERT_EQUAL(std::string("libFoo.so"), target.ProductName());
	target.type = TargetType::StaticLibrary;
	CPPUNIT_ASSERT_EQUAL(std::string("libFoo.a"), target.ProductName());
	target.type = TargetType::UnitTest;
	CPPUNIT_ASSERT_EQUAL(std::string("Foo"), target.ProductName());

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
	CPPUNIT_ASSERT_EQUAL(std::string("2"), settings.at("OPTIMIZE"));
	CPPUNIT_ASSERT_EQUAL(std::string("-Wall -Wextra -Werror"),
		settings.at("CXXFLAGS"));
	CPPUNIT_ASSERT_EQUAL(std::string("A B"), settings.at("DEFINES"));

	TargetType type;
	CPPUNIT_ASSERT(TargetTypeFromName("shared-library", type));
	CPPUNIT_ASSERT_EQUAL(TargetType::SharedLibrary, type);
	CPPUNIT_ASSERT(!TargetTypeFromName("gadget", type));
	CPPUNIT_ASSERT_EQUAL(std::string("command-line-tool"),
		std::string(TargetTypeName(TargetType::CommandLineTool)));
	CPPUNIT_ASSERT(TargetTypeFromName("unit-test", type));
	CPPUNIT_ASSERT_EQUAL(TargetType::UnitTest, type);
	CPPUNIT_ASSERT_EQUAL(std::string("unit-test"),
		std::string(TargetTypeName(TargetType::UnitTest)));
}


void
ProjectFileTest::TestFileType()
{
	// Untyped and generically typed project files get the type; files with
	// any other type, such as one the user chose, keep theirs.
	CPPUNIT_ASSERT(ProjectFile::ShouldSetType(""));
	CPPUNIT_ASSERT(ProjectFile::ShouldSetType("text/plain"));
	CPPUNIT_ASSERT(ProjectFile::ShouldSetType("application/octet-stream"));
	CPPUNIT_ASSERT(!ProjectFile::ShouldSetType(kProjectFileMimeType));
	CPPUNIT_ASSERT(!ProjectFile::ShouldSetType("text/x-source-code"));
	CPPUNIT_ASSERT(!ProjectFile::ShouldSetType("text/plain2"));

	// The sniffer rule matches what Serialize() writes at the start of
	// every project file, the fixtures included, with a priority above the
	// 0.25 of Haiku's text sniffer.
	CPPUNIT_ASSERT_EQUAL(
		"0.50 (\"" + std::string(kProjectFileHeader) + "\")",
		std::string(kProjectFileSnifferRule));
	CPPUNIT_ASSERT(std::strtod(kProjectFileSnifferRule, nullptr) > 0.25);
	CPPUNIT_ASSERT_EQUAL(0u,
		(unsigned)ProjectFile::Serialize(Project()).find(
			std::string(kProjectFileHeader) + "\n"));
	CPPUNIT_ASSERT_EQUAL(0u, (unsigned)ReadTextFile(SourcePath(kFixture))
		.find(std::string(kProjectFileHeader) + "\n"));

	// The type is a text subtype that HaikuCode's rdef lists as supported.
	CPPUNIT_ASSERT_EQUAL(0u,
		(unsigned)std::string(kProjectFileMimeType).find("text/"));
	std::string rdef = ReadTextFile(SourcePath("resources/HaikuCode.rdef"));
	CPPUNIT_ASSERT(Contains(rdef,
		"resource file_types message {\n\t\"types\" = \""
			+ std::string(kProjectFileMimeType) + "\"\n};\n"));
	CPPUNIT_ASSERT_EQUAL(std::string("hcproj"),
		std::string(kProjectFileExtension));
}


CppUnit::Test*
ProjectFileTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("ProjectFileTest");
	suite->addTest(new CppUnit::TestCaller<ProjectFileTest>("LoadsFixture",
		&ProjectFileTest::TestLoadsFixture));
	suite->addTest(new CppUnit::TestCaller<ProjectFileTest>(
		"SerializeMatchesFixtureByteForByte",
		&ProjectFileTest::TestSerializeMatchesFixtureByteForByte));
	suite->addTest(new CppUnit::TestCaller<ProjectFileTest>("RoundTripsFixture",
		&ProjectFileTest::TestRoundTripsFixture));
	suite->addTest(new CppUnit::TestCaller<ProjectFileTest>(
		"RoundTripsEveryFeature",
		&ProjectFileTest::TestRoundTripsEveryFeature));
	suite->addTest(new CppUnit::TestCaller<ProjectFileTest>(
		"RoundTripsUnitTestTarget",
		&ProjectFileTest::TestRoundTripsUnitTestTarget));
	suite->addTest(new CppUnit::TestCaller<ProjectFileTest>(
		"IgnoresCommentsAndIndentation",
		&ProjectFileTest::TestIgnoresCommentsAndIndentation));
	suite->addTest(new CppUnit::TestCaller<ProjectFileTest>(
		"TargetSettingSelector", &ProjectFileTest::TestTargetSettingSelector));
	suite->addTest(new CppUnit::TestCaller<ProjectFileTest>(
		"UnknownKeyIsWarning", &ProjectFileTest::TestUnknownKeyIsWarning));
	suite->addTest(new CppUnit::TestCaller<ProjectFileTest>(
		"ErrorsReportLineNumbers",
		&ProjectFileTest::TestErrorsReportLineNumbers));
	suite->addTest(new CppUnit::TestCaller<ProjectFileTest>(
		"ParseFailureLeavesProjectUntouched",
		&ProjectFileTest::TestParseFailureLeavesProjectUntouched));
	suite->addTest(new CppUnit::TestCaller<ProjectFileTest>("SavesAndLoads",
		&ProjectFileTest::TestSavesAndLoads));
	suite->addTest(new CppUnit::TestCaller<ProjectFileTest>(
		"LoadAndSaveReportErrors",
		&ProjectFileTest::TestLoadAndSaveReportErrors));
	suite->addTest(new CppUnit::TestCaller<ProjectFileTest>(
		"TargetProductNamesAndEffectiveSettings",
		&ProjectFileTest::TestTargetProductNamesAndEffectiveSettings));
	suite->addTest(new CppUnit::TestCaller<ProjectFileTest>("FileType",
		&ProjectFileTest::TestFileType));
	return suite;
}
