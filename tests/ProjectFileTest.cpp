/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ProjectFileTest.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unistd.h>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "ProjectFile.h"
#include "TestPrinters.h"
#include "TestUtilities.h"


using namespace HiLo;
using namespace HiLoTest;


static const char* kFixture = "examples/HelloHaiku/HelloHaiku.hiloproj";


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
		std::string("application/x-vnd.HiLo-HelloHaiku"),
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
		"# HiLo project file\n"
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
	ExpectParseError("# header\nformat 5\n", "line 2");
	ExpectParseError("format 5\n", "newest supported is 4");
	ExpectParseError("target T\n\tjam-target\nend\n", "line 2");
	ExpectParseError("format 0\n", "line 1");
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
	std::string path = directory + "/Everything.hiloproj";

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
	CPPUNIT_ASSERT(!ProjectFile::Load(SourcePath("does/not/exist.hiloproj"),
		project, error));
	CPPUNIT_ASSERT(Contains(error, "exist.hiloproj"));

	error.clear();
	CPPUNIT_ASSERT(!ProjectFile::Save(project,
		SourcePath("does/not/exist.hiloproj"), error));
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
	// Untyped and generically typed project files get the type, as do
	// those HaikuCode typed; files with any other type, such as one the
	// user chose, keep theirs.
	CPPUNIT_ASSERT(ProjectFile::ShouldSetType(""));
	CPPUNIT_ASSERT(ProjectFile::ShouldSetType("text/plain"));
	CPPUNIT_ASSERT(ProjectFile::ShouldSetType("application/octet-stream"));
	CPPUNIT_ASSERT(!ProjectFile::ShouldSetType(kProjectFileMimeType));
	// Files that HaikuCode typed get HiLo's type.
	CPPUNIT_ASSERT_EQUAL(std::string("text/x-vnd.Druware-HaikuCode-project"),
		std::string(kLegacyProjectFileMimeType));
	CPPUNIT_ASSERT(ProjectFile::ShouldSetType(kLegacyProjectFileMimeType));
	CPPUNIT_ASSERT(!ProjectFile::ShouldSetType("text/x-source-code"));
	CPPUNIT_ASSERT(!ProjectFile::ShouldSetType("text/plain2"));

	// The sniffer rule matches what Serialize() writes at the start of
	// every project file, the fixtures included, and the header of the
	// files HaikuCode wrote, with a priority above the 0.25 of Haiku's text
	// sniffer.
	CPPUNIT_ASSERT_EQUAL(
		"0.50 (\"" + std::string(kProjectFileHeader) + "\" | \""
			+ std::string(kLegacyProjectFileHeader) + "\")",
		std::string(kProjectFileSnifferRule));
	CPPUNIT_ASSERT_EQUAL(std::string("# HiLo project file"),
		std::string(kProjectFileHeader));
	CPPUNIT_ASSERT_EQUAL(std::string("# HaikuCode project file"),
		std::string(kLegacyProjectFileHeader));
	CPPUNIT_ASSERT(std::strtod(kProjectFileSnifferRule, nullptr) > 0.25);
	CPPUNIT_ASSERT_EQUAL(0u,
		(unsigned)ProjectFile::Serialize(Project()).find(
			std::string(kProjectFileHeader) + "\n"));
	CPPUNIT_ASSERT_EQUAL(0u, (unsigned)ReadTextFile(SourcePath(kFixture))
		.find(std::string(kProjectFileHeader) + "\n"));

	// The type is a text subtype that HiLo's rdef lists as supported.
	CPPUNIT_ASSERT_EQUAL(0u,
		(unsigned)std::string(kProjectFileMimeType).find("text/"));
	std::string rdef = ReadTextFile(SourcePath("resources/HiLo.rdef"));
	CPPUNIT_ASSERT(Contains(rdef,
		"resource file_types message {\n\t\"types\" = \""
			+ std::string(kProjectFileMimeType) + "\"\n};\n"));
	CPPUNIT_ASSERT_EQUAL(std::string("hiloproj"),
		std::string(kProjectFileExtension));
	CPPUNIT_ASSERT_EQUAL(std::string("hcproj"),
		std::string(kLegacyProjectFileExtension));
}


void
ProjectFileTest::TestProjectFileNames()
{
	CPPUNIT_ASSERT(IsProjectFileName("/p/App.hiloproj"));
	CPPUNIT_ASSERT(IsProjectFileName("/p/App.hcproj"));
	CPPUNIT_ASSERT(IsProjectFileName("App.hcproj"));
	CPPUNIT_ASSERT(!IsProjectFileName("/p/App.hcproj.bak"));
	CPPUNIT_ASSERT(!IsProjectFileName("/p/App.proj"));
	CPPUNIT_ASSERT(!IsProjectFileName("/p/hiloproj"));
	CPPUNIT_ASSERT(!IsProjectFileName(".hcproj"));
	CPPUNIT_ASSERT(!IsProjectFileName(""));

	// A .hcproj is saved as the .hiloproj next to it; everything else where
	// it is.
	CPPUNIT_ASSERT_EQUAL(std::string("/p/App.hiloproj"),
		ProjectFileSavePath("/p/App.hcproj"));
	CPPUNIT_ASSERT_EQUAL(std::string("App.hiloproj"),
		ProjectFileSavePath("App.hcproj"));
	CPPUNIT_ASSERT_EQUAL(std::string("/p/App.hiloproj"),
		ProjectFileSavePath("/p/App.hiloproj"));
	CPPUNIT_ASSERT_EQUAL(std::string("/p.hcproj/App.hiloproj"),
		ProjectFileSavePath("/p.hcproj/App.hiloproj"));
	CPPUNIT_ASSERT_EQUAL(std::string("/p/App.hcproj.bak"),
		ProjectFileSavePath("/p/App.hcproj.bak"));
}


// A project file as HaikuCode, HiLo's earlier name, wrote it.
static const char* kLegacyText =
	"# HaikuCode project file\n"
	"project Old\n"
	"format 1\n"
	"\n"
	"target Old\n"
	"\ttype application\n"
	"\tsource src/main.cpp\n"
	"end\n";


void
ProjectFileTest::TestLegacyProjectFile()
{
	std::string directory = FreshDirectory("ProjectFileLegacy");
	CPPUNIT_ASSERT(!directory.empty());
	const std::string legacyPath = directory + "/Old.hcproj";
	FILE* file = fopen(legacyPath.c_str(), "w");
	CPPUNIT_ASSERT(file != nullptr);
	CPPUNIT_ASSERT_EQUAL(1u, (unsigned)fwrite(kLegacyText,
		strlen(kLegacyText), 1, file));
	CPPUNIT_ASSERT_EQUAL(0, fclose(file));

	Project project;
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(error, ProjectFile::Load(legacyPath, project,
		error));
	CPPUNIT_ASSERT_EQUAL(std::string("Old"), project.name);
	CPPUNIT_ASSERT_EQUAL(directory, project.directory);
	CPPUNIT_ASSERT_EQUAL(1u, (unsigned)project.targets.size());
	CPPUNIT_ASSERT_EQUAL(std::string("src/main.cpp"),
		project.targets[0].sources.at(0));

	// Saving writes the .hiloproj with the new header and leaves the
	// .hcproj as it was.
	const std::string savePath = ProjectFileSavePath(legacyPath);
	CPPUNIT_ASSERT_EQUAL(directory + "/Old.hiloproj", savePath);
	CPPUNIT_ASSERT(ProjectFile::Save(project, savePath, error));
	CPPUNIT_ASSERT_EQUAL(std::string(kLegacyText), ReadTextFile(legacyPath));
	const std::string saved = ReadTextFile(savePath);
	CPPUNIT_ASSERT_EQUAL(0u,
		(unsigned)saved.find(std::string(kProjectFileHeader) + "\n"));

	Project reloaded;
	CPPUNIT_ASSERT(ProjectFile::Load(savePath, reloaded, error));
	CPPUNIT_ASSERT(reloaded == project);
}


// A canonical version 2 file: every scheme key, empty fields left out.
static const char* kVersion2Text =
	"# HiLo project file\n"
	"project P\n"
	"format 2\n"
	"\n"
	"configuration Debug\n"
	"end\n"
	"\n"
	"configuration Release\n"
	"end\n"
	"\n"
	"target App\n"
	"\ttype application\n"
	"\tsource src/main.cpp\n"
	"end\n"
	"\n"
	"target AppTests\n"
	"\ttype unit-test\n"
	"\tsource tests/AppTest.cpp\n"
	"end\n"
	"\n"
	"scheme App\n"
	"\ttarget App\n"
	"\tconfiguration Debug\n"
	"\trun-configuration Release\n"
	"\tdebug-configuration Debug\n"
	"\ttest-configuration Release\n"
	"\targument --verbose\n"
	"\targument two words\n"
	"\tenvironment TRACE=1\n"
	"\tenvironment EMPTY=\n"
	"\tenvironment URL=a=b c\n"
	"\tworking-directory data/run\n"
	"end\n"
	"\n"
	"scheme Tests\n"
	"\ttarget AppTests\n"
	"\tconfiguration Debug\n"
	"\tworking-directory /boot/home/scratch\n"
	"end\n";


static std::string
Replaced(std::string text, const std::string& from, const std::string& to)
{
	size_t position = text.find(from);
	if (position != std::string::npos)
		text.replace(position, from.size(), to);
	return text;
}


void
ProjectFileTest::TestReadsSchemeActionKeys()
{
	Project project;
	std::string error;
	std::vector<std::string> warnings;
	CPPUNIT_ASSERT(ProjectFile::Parse(kVersion2Text, project, error,
		&warnings));
	CPPUNIT_ASSERT_EQUAL(std::string(""), error);
	CPPUNIT_ASSERT(warnings.empty());
	CPPUNIT_ASSERT_EQUAL(2, project.formatVersion);
	CPPUNIT_ASSERT_EQUAL(size_t(2), project.schemes.size());

	const Scheme& scheme = project.schemes[0];
	CPPUNIT_ASSERT_EQUAL(std::string("Debug"), scheme.configurationName);
	CPPUNIT_ASSERT_EQUAL(std::string("Release"), scheme.runConfigurationName);
	CPPUNIT_ASSERT_EQUAL(std::string("Debug"), scheme.debugConfigurationName);
	CPPUNIT_ASSERT_EQUAL(std::string("Release"),
		scheme.testConfigurationName);
	CPPUNIT_ASSERT(scheme.arguments
		== (std::vector<std::string>{ "--verbose", "two words" }));
	CPPUNIT_ASSERT(scheme.environment == (std::vector<EnvironmentVariable>{
		{ "TRACE", "1" }, { "EMPTY", "" }, { "URL", "a=b c" } }));
	CPPUNIT_ASSERT_EQUAL(std::string("data/run"), scheme.workingDirectory);

	const Scheme& tests = project.schemes[1];
	CPPUNIT_ASSERT(tests.runConfigurationName.empty());
	CPPUNIT_ASSERT(tests.environment.empty());
	CPPUNIT_ASSERT_EQUAL(std::string("/boot/home/scratch"),
		tests.workingDirectory);

	CPPUNIT_ASSERT_EQUAL(std::string("Release"),
		scheme.ConfigurationName(SchemeAction::Run));
	CPPUNIT_ASSERT_EQUAL(std::string("Debug"),
		scheme.ConfigurationName(SchemeAction::Build));
	CPPUNIT_ASSERT_EQUAL(std::string("Debug"),
		tests.ConfigurationName(SchemeAction::Test));

	// An environment statement loses the blanks around name and value.
	CPPUNIT_ASSERT(ProjectFile::Parse(Replaced(kVersion2Text,
		"environment TRACE=1", "environment   TRACE =  1  "), project,
		error));
	CPPUNIT_ASSERT(project.schemes[0].environment[0]
		== (EnvironmentVariable{ "TRACE", "1" }));
}


// Both round-trip guarantees with version 2 keys, and the order the writer
// emits them in.
void
ProjectFileTest::TestRoundTripsSchemeActionKeys()
{
	Project first;
	std::string error;
	CPPUNIT_ASSERT(ProjectFile::Parse(kVersion2Text, first, error));
	std::string text = ProjectFile::Serialize(first);
	CPPUNIT_ASSERT_EQUAL(std::string(kVersion2Text), text);

	Project second;
	CPPUNIT_ASSERT(ProjectFile::Parse(text, second, error));
	CPPUNIT_ASSERT(first == second);
	CPPUNIT_ASSERT_EQUAL(text, ProjectFile::Serialize(second));

	// The writer's order does not depend on the order fields were set in,
	// nor on the order of the statements read.
	Project shuffled;
	CPPUNIT_ASSERT(ProjectFile::Parse(
		"configuration Debug\nend\n"
		"configuration Release\nend\n"
		"target App\nend\n"
		"scheme S\n"
		"\tworking-directory w\n"
		"\tenvironment B=2\n"
		"\targument a\n"
		"\ttest-configuration Release\n"
		"\tenvironment A=1\n"
		"\tdebug-configuration Debug\n"
		"\trun-configuration Release\n"
		"\tconfiguration Debug\n"
		"\targument b\n"
		"\ttarget App\n"
		"end\n", shuffled, error));
	CPPUNIT_ASSERT(Contains(ProjectFile::Serialize(shuffled),
		"scheme S\n"
		"\ttarget App\n"
		"\tconfiguration Debug\n"
		"\trun-configuration Release\n"
		"\tdebug-configuration Debug\n"
		"\ttest-configuration Release\n"
		"\targument a\n"
		"\targument b\n"
		"\tenvironment B=2\n"
		"\tenvironment A=1\n"
		"\tworking-directory w\n"
		"end\n"));
}


void
ProjectFileTest::TestWritesLowestFormatVersion()
{
	Project project;
	CPPUNIT_ASSERT_EQUAL(1, RequiredFormatVersion(project));
	Scheme scheme;
	scheme.name = "S";
	scheme.targetName = "T";
	scheme.configurationName = "Debug";
	scheme.arguments = { "--flag" };
	project.schemes = { scheme };
	CPPUNIT_ASSERT_EQUAL(1, RequiredFormatVersion(project));

	std::vector<Scheme> versionTwo(5, scheme);
	versionTwo[0].runConfigurationName = "Debug";
	versionTwo[1].debugConfigurationName = "Debug";
	versionTwo[2].testConfigurationName = "Debug";
	versionTwo[3].environment = { { "A", "" } };
	versionTwo[4].workingDirectory = "/";
	for (const Scheme& changed : versionTwo) {
		project.schemes = { scheme, changed };
		CPPUNIT_ASSERT_EQUAL(2, RequiredFormatVersion(project));
		CPPUNIT_ASSERT(Contains(ProjectFile::Serialize(project),
			"\nformat 2\n"));
	}

	// The writer ignores formatVersion.
	project.schemes = { scheme };
	project.formatVersion = 2;
	CPPUNIT_ASSERT(Contains(ProjectFile::Serialize(project), "\nformat 1\n"));

	// A target built by jam needs version 3, whatever the schemes need.
	Target target;
	target.name = "T";
	target.type = TargetType::SharedLibrary;
	target.jamTarget = "mediatekwifi";
	target.sources = { "glue.c" };
	Configuration debug;
	debug.name = "Debug";
	project.configurations = { debug };
	project.targets = { target };
	project.schemes = { versionTwo[0] };
	CPPUNIT_ASSERT_EQUAL(3, RequiredFormatVersion(project));
	const std::string text = ProjectFile::Serialize(project);
	CPPUNIT_ASSERT(Contains(text, "\nformat 3\n"));
	CPPUNIT_ASSERT(Contains(text, "\ttype shared-library\n"
		"\tjam-target mediatekwifi\n"
		"\tsource glue.c\n"));

	Project parsed;
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(error, ProjectFile::Parse(text, parsed, error));
	CPPUNIT_ASSERT_EQUAL(3, parsed.formatVersion);
	CPPUNIT_ASSERT_EQUAL(std::string("mediatekwifi"),
		parsed.targets.at(0).jamTarget);
	CPPUNIT_ASSERT_EQUAL(text, ProjectFile::Serialize(parsed));

	parsed.targets.at(0).jamTarget.clear();
	CPPUNIT_ASSERT(!(parsed == project));
	CPPUNIT_ASSERT_EQUAL(2, RequiredFormatVersion(parsed));
}


// A file that declares version 2 but uses no version 2 key is written back
// as version 1, so that a build that reads only version 1 still opens it;
// version 2 keys are read whatever version the file declares.
void
ProjectFileTest::TestFormatVersionFollowsContent()
{
	const std::string declaredTwo = std::string(kProjectFileHeader) + "\n"
		"project P\n"
		"format 2\n"
		"\n"
		"configuration Debug\n"
		"end\n"
		"\n"
		"target App\n"
		"\ttype application\n"
		"end\n"
		"\n"
		"scheme App\n"
		"\ttarget App\n"
		"\tconfiguration Debug\n"
		"\targument -v\n"
		"end\n";
	const std::string asOne = Replaced(declaredTwo, "format 2", "format 1");

	Project first;
	std::string error;
	CPPUNIT_ASSERT(ProjectFile::Parse(declaredTwo, first, error));
	CPPUNIT_ASSERT_EQUAL(1, first.formatVersion);
	std::string text = ProjectFile::Serialize(first);
	CPPUNIT_ASSERT_EQUAL(asOne, text);

	Project second;
	CPPUNIT_ASSERT(ProjectFile::Parse(text, second, error));
	CPPUNIT_ASSERT(first == second);
	CPPUNIT_ASSERT_EQUAL(text, ProjectFile::Serialize(second));

	// Declared as version 1, or not at all, with a version 2 key.
	const std::string withKey = Replaced(asOne, "\targument -v\n",
		"\targument -v\n\tenvironment A=1\n");
	Project third;
	CPPUNIT_ASSERT(ProjectFile::Parse(withKey, third, error));
	CPPUNIT_ASSERT_EQUAL(2, third.formatVersion);
	CPPUNIT_ASSERT_EQUAL(Replaced(withKey, "format 1", "format 2"),
		ProjectFile::Serialize(third));
	Project fourth;
	CPPUNIT_ASSERT(ProjectFile::Parse(Replaced(withKey, "format 1\n", ""),
		fourth, error));
	CPPUNIT_ASSERT(third == fourth);
}


void
ProjectFileTest::TestSchemeActionKeyErrors()
{
	const std::string head =
		"configuration Debug\nend\n"
		"target T\nend\n"
		"scheme S\n"
		"\ttarget T\n"
		"\tconfiguration Debug\n";
	// Lines 1 to 7; the statement under test is line 8.
	ExpectParseError(head + "\trun-configuration Missing\nend\n", "line 8");
	ExpectParseError(head + "\tdebug-configuration Missing\nend\n",
		"line 8");
	ExpectParseError(head + "\ttest-configuration Missing\nend\n", "line 8");
	ExpectParseError(head + "\ttest-configuration Missing\nend\n",
		"unknown configuration 'Missing'");
	ExpectParseError(head + "\trun-configuration\nend\n", "line 8");
	ExpectParseError(head + "\tworking-directory\nend\n", "line 8");
	ExpectParseError(head + "\tenvironment\nend\n", "line 8");
	ExpectParseError(head + "\tenvironment NOVALUE\nend\n", "line 8");
	ExpectParseError(head + "\tenvironment 1A=x\nend\n", "line 8");
	ExpectParseError(head + "\tenvironment A B=x\nend\n", "line 8");
	ExpectParseError(head + "\tenvironment A-B=x\nend\n",
		"invalid environment variable 'A-B=x'");
	ExpectParseError(head + "\tenvironment =x\nend\n", "line 8");

	Project project;
	std::string error;
	CPPUNIT_ASSERT(ProjectFile::Parse(head + "\tenvironment _a1=\nend\n",
		project, error));
	CPPUNIT_ASSERT(project.schemes[0].environment
		== (std::vector<EnvironmentVariable>{ { "_a1", "" } }));
}


static const char* kDependencyProject =
	"# HiLo project file\n"
	"project P\n"
	"format 4\n"
	"\n"
	"configuration Debug\n"
	"end\n"
	"\n"
	"target Kit\n"
	"\ttype static-library\n"
	"\tsource kit.cpp\n"
	"end\n"
	"\n"
	"target Tool\n"
	"\ttype application\n"
	"\tsource main.cpp\n"
	"\tlibrary be\n"
	"\tdependency Kit\n"
	"\tdependency Late\n"
	"\tinclude kit\n"
	"end\n"
	"\n"
	"target Late\n"
	"\ttype static-library\n"
	"\tsource late.cpp\n"
	"end\n"
	"\n"
	"scheme Tool\n"
	"\ttarget Tool\n"
	"\tconfiguration Debug\n"
	"end\n";


// dependency is written after library and before include, may name a
// target declared later, and needs format 4.
void
ProjectFileTest::TestRoundTripsDependencies()
{
	Project project;
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(error, ProjectFile::Parse(kDependencyProject,
		project, error));
	CPPUNIT_ASSERT_EQUAL(4, project.formatVersion);
	CPPUNIT_ASSERT_EQUAL(size_t(2), project.targets.at(1).dependencies.size());
	CPPUNIT_ASSERT_EQUAL(std::string("Kit"),
		project.targets.at(1).dependencies.at(0));
	CPPUNIT_ASSERT_EQUAL(std::string("Late"),
		project.targets.at(1).dependencies.at(1));
	CPPUNIT_ASSERT_EQUAL(std::string(kDependencyProject),
		ProjectFile::Serialize(project));

	Project reparsed;
	CPPUNIT_ASSERT(ProjectFile::Parse(ProjectFile::Serialize(project),
		reparsed, error));
	CPPUNIT_ASSERT(reparsed == project);
	reparsed.targets.at(1).dependencies.pop_back();
	CPPUNIT_ASSERT(!(reparsed == project));

	// Without dependencies the version is what the rest needs.
	project.targets.at(1).dependencies.clear();
	CPPUNIT_ASSERT_EQUAL(1, RequiredFormatVersion(project));
	project.targets.at(0).jamTarget = "kit";
	CPPUNIT_ASSERT_EQUAL(3, RequiredFormatVersion(project));
	project.targets.at(2).dependencies = { "Kit" };
	CPPUNIT_ASSERT_EQUAL(4, RequiredFormatVersion(project));

	// A duplicate is a warning and dropped.
	std::vector<std::string> warnings;
	CPPUNIT_ASSERT(ProjectFile::Parse("target A\nend\ntarget B\n"
		"\tdependency A\n\tdependency A\nend\n", project, error,
		&warnings));
	CPPUNIT_ASSERT_EQUAL(size_t(1), project.targets.at(1).dependencies.size());
	CPPUNIT_ASSERT_EQUAL(size_t(1), warnings.size());
	CPPUNIT_ASSERT(Contains(warnings[0], "line 5"));
}


// An unknown target, the target itself and a cycle are errors on the line
// of the dependency at fault.
void
ProjectFileTest::TestDependencyErrors()
{
	ExpectParseError("target A\n\tdependency B\nend\n",
		"line 2: target 'A' depends on unknown target 'B'");
	ExpectParseError("target A\n\ttype application\n\tdependency A\nend\n",
		"line 3: target 'A' depends on itself");
	ExpectParseError("target A\n\tdependency B\nend\n"
		"target B\n\tdependency A\nend\n",
		"line 5: dependency cycle: A -> B -> A");
	ExpectParseError("target A\n\tdependency B\nend\n"
		"target B\n\tdependency C\nend\n"
		"target C\n\tdependency A\nend\n",
		"line 8: dependency cycle: A -> B -> C -> A");
	ExpectParseError("target A\n\tdependency\nend\n", "line 2");
}


// A format 3 file without dependencies loads and is written back byte for
// byte, still as format 3; the same for the version 1 fixture.
void
ProjectFileTest::TestOlderFormatUnchanged()
{
	const std::string text = std::string(kProjectFileHeader) + "\n"
		"project P\n"
		"format 3\n"
		"\n"
		"configuration Debug\n"
		"end\n"
		"\n"
		"target T\n"
		"\ttype shared-library\n"
		"\tjam-target t\n"
		"\tsource t.c\n"
		"end\n";
	Project project;
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(error, ProjectFile::Parse(text, project, error));
	CPPUNIT_ASSERT_EQUAL(3, project.formatVersion);
	CPPUNIT_ASSERT_EQUAL(text, ProjectFile::Serialize(project));
}


CppUnit::Test*
ProjectFileTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("ProjectFileTest");
	suite->addTest(new CppUnit::TestCaller<ProjectFileTest>(
		"RoundTripsDependencies",
		&ProjectFileTest::TestRoundTripsDependencies));
	suite->addTest(new CppUnit::TestCaller<ProjectFileTest>(
		"DependencyErrors", &ProjectFileTest::TestDependencyErrors));
	suite->addTest(new CppUnit::TestCaller<ProjectFileTest>(
		"OlderFormatUnchanged", &ProjectFileTest::TestOlderFormatUnchanged));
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
		"ReadsSchemeActionKeys",
		&ProjectFileTest::TestReadsSchemeActionKeys));
	suite->addTest(new CppUnit::TestCaller<ProjectFileTest>(
		"RoundTripsSchemeActionKeys",
		&ProjectFileTest::TestRoundTripsSchemeActionKeys));
	suite->addTest(new CppUnit::TestCaller<ProjectFileTest>(
		"WritesLowestFormatVersion",
		&ProjectFileTest::TestWritesLowestFormatVersion));
	suite->addTest(new CppUnit::TestCaller<ProjectFileTest>(
		"FormatVersionFollowsContent",
		&ProjectFileTest::TestFormatVersionFollowsContent));
	suite->addTest(new CppUnit::TestCaller<ProjectFileTest>(
		"SchemeActionKeyErrors",
		&ProjectFileTest::TestSchemeActionKeyErrors));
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
	suite->addTest(new CppUnit::TestCaller<ProjectFileTest>(
		"ProjectFileNames", &ProjectFileTest::TestProjectFileNames));
	suite->addTest(new CppUnit::TestCaller<ProjectFileTest>(
		"LegacyProjectFile", &ProjectFileTest::TestLegacyProjectFile));
	return suite;
}
