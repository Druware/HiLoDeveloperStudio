/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "SchemeEditTest.h"

#include <string>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "ProjectFile.h"
#include "SchemeEdit.h"
#include "TestUtilities.h"


using namespace HaikuCode;
using namespace HaikuCodeTest;


static Configuration
MakeConfiguration(const std::string& name)
{
	Configuration configuration;
	configuration.name = name;
	return configuration;
}


static Target
MakeTarget(const std::string& name, TargetType type)
{
	Target target;
	target.name = name;
	target.type = type;
	return target;
}


static Scheme
MakeScheme(const std::string& name, const std::string& targetName,
	const std::string& configurationName = "Debug")
{
	Scheme scheme;
	scheme.name = name;
	scheme.targetName = targetName;
	scheme.configurationName = configurationName;
	return scheme;
}


// Debug and Release; an application with a stored scheme, a library and a
// unit-test target without one.
static Project
SampleProject()
{
	Project project;
	project.name = "Sample";
	project.directory = "/boot/home/Sample";
	project.configurations = { MakeConfiguration("Debug"),
		MakeConfiguration("Release") };
	project.targets = { MakeTarget("App", TargetType::Application),
		MakeTarget("Kit", TargetType::SharedLibrary),
		MakeTarget("AppTests", TargetType::UnitTest) };
	project.schemes = { MakeScheme("App", "App", "Release") };
	return project;
}


static std::vector<std::string>
Names(const std::vector<SchemeEntry>& entries)
{
	std::vector<std::string> names;
	for (const SchemeEntry& entry : entries)
		names.push_back(entry.scheme.name);
	return names;
}


static void
ExpectInvalid(const Project& project, const Scheme& scheme,
	const std::string& originalName, const std::string& part)
{
	std::string error;
	CPPUNIT_ASSERT(!ValidateScheme(project, scheme, originalName, error));
	CPPUNIT_ASSERT_MESSAGE("error was: " + error, Contains(error, part));

	Project saved = project;
	error.clear();
	CPPUNIT_ASSERT(!SaveScheme(saved, originalName, scheme, error));
	CPPUNIT_ASSERT(Contains(error, part));
	CPPUNIT_ASSERT(saved == project);
}


SchemeEditTest::SchemeEditTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
SchemeEditTest::TestAvailableSchemes()
{
	Project project = SampleProject();
	std::vector<SchemeEntry> entries = AvailableSchemes(project);
	CPPUNIT_ASSERT(Names(entries)
		== (std::vector<std::string>{ "App", "Kit", "AppTests" }));

	CPPUNIT_ASSERT(entries[0].stored);
	CPPUNIT_ASSERT(entries[0].scheme == project.schemes[0]);

	// A default scheme builds its target with Debug and sets nothing else.
	Scheme expected = MakeScheme("Kit", "Kit");
	CPPUNIT_ASSERT(!entries[1].stored);
	CPPUNIT_ASSERT(entries[1].scheme == expected);
	CPPUNIT_ASSERT(!entries[2].stored);
	CPPUNIT_ASSERT(entries[2].scheme == MakeScheme("AppTests", "AppTests"));

	// Every target with a stored scheme of its own has no default one.
	project.schemes.push_back(MakeScheme("Library", "Kit"));
	CPPUNIT_ASSERT(Names(AvailableSchemes(project))
		== (std::vector<std::string>{ "App", "Library", "AppTests" }));
}


void
SchemeEditTest::TestDefaultSchemeNamesAreUnique()
{
	Project project = SampleProject();
	project.targets = { MakeTarget("App", TargetType::Application),
		MakeTarget("B", TargetType::CommandLineTool),
		MakeTarget("B 2", TargetType::CommandLineTool),
		MakeTarget("C", TargetType::CommandLineTool) };
	project.schemes = { MakeScheme("B", "App"), MakeScheme("C", "App"),
		MakeScheme("C 2", "App") };

	std::vector<SchemeEntry> entries = AvailableSchemes(project);
	CPPUNIT_ASSERT(Names(entries) == (std::vector<std::string>{ "B", "C",
		"C 2", "B 2", "B 2 2", "C 3" }));
	CPPUNIT_ASSERT_EQUAL(std::string("B"), entries[3].scheme.targetName);
	CPPUNIT_ASSERT_EQUAL(std::string("B 2"), entries[4].scheme.targetName);
	CPPUNIT_ASSERT_EQUAL(std::string("C"), entries[5].scheme.targetName);
}


void
SchemeEditTest::TestDefaultConfiguration()
{
	Project project = SampleProject();
	project.configurations = { MakeConfiguration("Release"),
		MakeConfiguration("Debug") };
	CPPUNIT_ASSERT_EQUAL(std::string("Debug"),
		AvailableSchemes(project).at(1).scheme.configurationName);

	project.configurations = { MakeConfiguration("Release"),
		MakeConfiguration("Profile") };
	CPPUNIT_ASSERT_EQUAL(std::string("Release"),
		AvailableSchemes(project).at(1).scheme.configurationName);
}


void
SchemeEditTest::TestNoConfigurationsNoDefaults()
{
	Project project = SampleProject();
	project.configurations.clear();
	CPPUNIT_ASSERT(Names(AvailableSchemes(project))
		== std::vector<std::string>{ "App" });

	project.schemes.clear();
	CPPUNIT_ASSERT(AvailableSchemes(project).empty());
}


void
SchemeEditTest::TestFindAvailableScheme()
{
	Project project = SampleProject();
	Scheme scheme;
	bool stored = false;
	CPPUNIT_ASSERT(FindAvailableScheme(project, "App", scheme, &stored));
	CPPUNIT_ASSERT(stored);
	CPPUNIT_ASSERT(scheme == project.schemes[0]);

	CPPUNIT_ASSERT(FindAvailableScheme(project, "AppTests", scheme, &stored));
	CPPUNIT_ASSERT(!stored);
	CPPUNIT_ASSERT(scheme == MakeScheme("AppTests", "AppTests"));
	CPPUNIT_ASSERT(FindAvailableScheme(project, "Kit", scheme));

	scheme = Scheme();
	CPPUNIT_ASSERT(!FindAvailableScheme(project, "Missing", scheme, &stored));
	CPPUNIT_ASSERT(scheme == Scheme());
}


void
SchemeEditTest::TestUniqueNameAndNewScheme()
{
	Project project = SampleProject();
	CPPUNIT_ASSERT_EQUAL(std::string("New"),
		UniqueSchemeName(project, "New"));
	CPPUNIT_ASSERT_EQUAL(std::string("App 2"),
		UniqueSchemeName(project, "App"));
	// Default scheme names are taken too.
	CPPUNIT_ASSERT_EQUAL(std::string("Kit 2"),
		UniqueSchemeName(project, "Kit"));

	Scheme scheme = DefaultScheme(project, "App");
	CPPUNIT_ASSERT(scheme == MakeScheme("App 2", "App"));
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(error, ValidateScheme(project, scheme, "", error));
}


void
SchemeEditTest::TestValidateScheme()
{
	Project project = SampleProject();
	Scheme valid = MakeScheme("App", "App");
	valid.runConfigurationName = "Release";
	valid.debugConfigurationName = "Debug";
	valid.testConfigurationName = "Release";
	valid.arguments = { "--flag", "two words" };
	valid.environment = { { "TRACE", "1" }, { "EMPTY", "" } };
	valid.workingDirectory = "data";
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(error,
		ValidateScheme(project, valid, "App", error));

	Scheme scheme = valid;
	scheme.name = "  ";
	ExpectInvalid(project, scheme, "App", "name is empty");
	scheme.name = "Two\nLines";
	ExpectInvalid(project, scheme, "App", "line break");

	// The name of another scheme, stored or default.
	scheme = valid;
	ExpectInvalid(project, scheme, "", "'App' already exists");
	scheme.name = "Kit";
	ExpectInvalid(project, scheme, "App", "'Kit' already exists");
	scheme.name = " Kit ";
	ExpectInvalid(project, scheme, "App", "'Kit' already exists");
	scheme.name = "Kit";
	CPPUNIT_ASSERT_MESSAGE(error,
		ValidateScheme(project, scheme, "Kit", error));

	scheme = valid;
	scheme.targetName = "";
	ExpectInvalid(project, scheme, "App", "no target");
	scheme.targetName = "Missing";
	ExpectInvalid(project, scheme, "App", "unknown target 'Missing'");

	scheme = valid;
	scheme.configurationName = "";
	ExpectInvalid(project, scheme, "App", "no Build configuration");
	scheme.configurationName = "Profile";
	ExpectInvalid(project, scheme, "App",
		"unknown Build configuration 'Profile'");
	scheme = valid;
	scheme.runConfigurationName = "Profile";
	ExpectInvalid(project, scheme, "App", "unknown Run configuration");
	scheme = valid;
	scheme.debugConfigurationName = "Profile";
	ExpectInvalid(project, scheme, "App", "unknown Debug configuration");
	scheme = valid;
	scheme.testConfigurationName = "Profile";
	ExpectInvalid(project, scheme, "App", "unknown Test configuration");

	scheme = valid;
	scheme.arguments = { "--flag", " \t" };
	ExpectInvalid(project, scheme, "App", "argument 2 is empty");
	scheme.arguments = { "a\nb" };
	ExpectInvalid(project, scheme, "App", "argument 1 contains a line break");

	scheme = valid;
	scheme.environment = { { "1ABC", "x" } };
	ExpectInvalid(project, scheme, "App", "'1ABC' is not a valid");
	scheme.environment = { { "A B", "x" } };
	ExpectInvalid(project, scheme, "App", "'A B' is not a valid");
	scheme.environment = { { "", "x" } };
	ExpectInvalid(project, scheme, "App", "is not a valid");
	scheme.environment = { { "A", "x\ny" } };
	ExpectInvalid(project, scheme, "App", "value of 'A'");

	scheme = valid;
	scheme.workingDirectory = "a\nb";
	ExpectInvalid(project, scheme, "App", "working directory");
}


void
SchemeEditTest::TestSaveReplacesInPlace()
{
	Project project = SampleProject();
	project.schemes = { MakeScheme("A", "App"), MakeScheme("B", "App"),
		MakeScheme("C", "App") };

	Scheme renamed = MakeScheme("Bee", "Kit", "Release");
	renamed.environment = { { "TRACE", "1" } };
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(error, SaveScheme(project, "B", renamed, error));
	CPPUNIT_ASSERT_EQUAL(size_t(3), project.schemes.size());
	CPPUNIT_ASSERT(project.schemes[1] == renamed);
	CPPUNIT_ASSERT_EQUAL(std::string("C"), project.schemes[2].name);
	CPPUNIT_ASSERT_EQUAL(2, project.formatVersion);

	// Kept name, changed field.
	Scheme changed = project.schemes[0];
	changed.arguments = { "-v" };
	CPPUNIT_ASSERT_MESSAGE(error, SaveScheme(project, "A", changed, error));
	CPPUNIT_ASSERT(project.schemes[0] == changed);
	CPPUNIT_ASSERT_EQUAL(size_t(3), project.schemes.size());
}


void
SchemeEditTest::TestSaveDefaultAndNewScheme()
{
	Project project = SampleProject();
	Scheme tests;
	CPPUNIT_ASSERT(FindAvailableScheme(project, "AppTests", tests));
	tests.testConfigurationName = "Release";
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(error,
		SaveScheme(project, "AppTests", tests, error));
	CPPUNIT_ASSERT_EQUAL(size_t(2), project.schemes.size());
	CPPUNIT_ASSERT(project.schemes[1] == tests);
	bool stored = false;
	CPPUNIT_ASSERT(FindAvailableScheme(project, "AppTests", tests, &stored));
	CPPUNIT_ASSERT(stored);
	CPPUNIT_ASSERT(Names(AvailableSchemes(project))
		== (std::vector<std::string>{ "App", "AppTests", "Kit" }));

	// A default scheme saved under another name.
	Scheme kit;
	CPPUNIT_ASSERT(FindAvailableScheme(project, "Kit", kit));
	kit.name = "Library";
	CPPUNIT_ASSERT_MESSAGE(error, SaveScheme(project, "Kit", kit, error));
	CPPUNIT_ASSERT(Names(AvailableSchemes(project))
		== (std::vector<std::string>{ "App", "AppTests", "Library" }));

	// New Scheme...
	Scheme added = DefaultScheme(project, "App");
	CPPUNIT_ASSERT_EQUAL(std::string("App 2"), added.name);
	CPPUNIT_ASSERT_MESSAGE(error, SaveScheme(project, "", added, error));
	CPPUNIT_ASSERT_EQUAL(size_t(4), project.schemes.size());
	CPPUNIT_ASSERT(project.schemes.back() == added);
	CPPUNIT_ASSERT(!SaveScheme(project, "", added, error));
	CPPUNIT_ASSERT(Contains(error, "already exists"));
}


// What is saved is what the project file reads back.
void
SchemeEditTest::TestSaveNormalizesAndKeepsFileStable()
{
	Project project = SampleProject();
	Scheme scheme = MakeScheme("  Spaced Name ", "App");
	scheme.arguments = { "  --flag ", "two words\t" };
	scheme.environment = { { " TRACE ", "  1 " } };
	scheme.workingDirectory = " data ";
	std::string error;
	std::string savedName;
	CPPUNIT_ASSERT_MESSAGE(error, SaveScheme(project, "", scheme, error,
		&savedName));
	CPPUNIT_ASSERT_EQUAL(std::string("Spaced Name"), savedName);

	const Scheme& saved = project.schemes.back();
	CPPUNIT_ASSERT_EQUAL(std::string("Spaced Name"), saved.name);
	CPPUNIT_ASSERT(saved.arguments
		== (std::vector<std::string>{ "--flag", "two words" }));
	CPPUNIT_ASSERT(saved.environment
		== (std::vector<EnvironmentVariable>{ { "TRACE", "1" } }));
	CPPUNIT_ASSERT_EQUAL(std::string("data"), saved.workingDirectory);

	// Blank working directory: the project directory.
	Scheme blank = saved;
	blank.workingDirectory = "  ";
	CPPUNIT_ASSERT_MESSAGE(error,
		SaveScheme(project, "Spaced Name", blank, error));
	CPPUNIT_ASSERT(project.schemes.back().workingDirectory.empty());
	CPPUNIT_ASSERT_MESSAGE(error,
		SaveScheme(project, "Spaced Name", saved, error));

	Project parsed;
	CPPUNIT_ASSERT(ProjectFile::Parse(ProjectFile::Serialize(project),
		parsed, error));
	parsed.directory = project.directory;
	CPPUNIT_ASSERT(parsed == project);
}


void
SchemeEditTest::TestRemoveScheme()
{
	Project project = SampleProject();
	Scheme scheme = MakeScheme("Run", "App");
	scheme.workingDirectory = "/tmp";
	std::string error;
	CPPUNIT_ASSERT(SaveScheme(project, "", scheme, error));
	CPPUNIT_ASSERT_EQUAL(2, project.formatVersion);

	CPPUNIT_ASSERT(RemoveScheme(project, "Run", error));
	CPPUNIT_ASSERT_EQUAL(size_t(1), project.schemes.size());
	CPPUNIT_ASSERT_EQUAL(1, project.formatVersion);

	Project before = project;
	CPPUNIT_ASSERT(!RemoveScheme(project, "Kit", error));
	CPPUNIT_ASSERT(Contains(error, "default scheme"));
	CPPUNIT_ASSERT(!RemoveScheme(project, "Missing", error));
	CPPUNIT_ASSERT(Contains(error, "unknown scheme 'Missing'"));
	CPPUNIT_ASSERT(project == before);

	// Removing the last scheme of a target brings its default back.
	CPPUNIT_ASSERT(RemoveScheme(project, "App", error));
	CPPUNIT_ASSERT(project.schemes.empty());
	CPPUNIT_ASSERT(Names(AvailableSchemes(project))
		== (std::vector<std::string>{ "App", "Kit", "AppTests" }));
}


void
SchemeEditTest::TestArgumentsText()
{
	CPPUNIT_ASSERT(ArgumentsFromText("").empty());
	CPPUNIT_ASSERT(ArgumentsFromText("  \n\t\n").empty());
	std::vector<std::string> arguments
		= ArgumentsFromText("  --flag \n\n two words\t\r\n-x");
	CPPUNIT_ASSERT(arguments
		== (std::vector<std::string>{ "--flag", "two words", "-x" }));
	CPPUNIT_ASSERT_EQUAL(std::string("--flag\ntwo words\n-x"),
		ArgumentsToText(arguments));
	CPPUNIT_ASSERT(ArgumentsFromText(ArgumentsToText(arguments))
		== arguments);
	CPPUNIT_ASSERT_EQUAL(std::string(""), ArgumentsToText({}));
}


void
SchemeEditTest::TestEnvironmentText()
{
	std::vector<EnvironmentVariable> environment;
	std::string error;
	CPPUNIT_ASSERT(EnvironmentFromText(
		"TRACE=1\n\n  URL = a=b c \nEMPTY=\r\n", environment, error));
	CPPUNIT_ASSERT(environment == (std::vector<EnvironmentVariable>{
		{ "TRACE", "1" }, { "URL", "a=b c" }, { "EMPTY", "" } }));
	CPPUNIT_ASSERT_EQUAL(std::string("TRACE=1\nURL=a=b c\nEMPTY="),
		EnvironmentToText(environment));

	std::vector<EnvironmentVariable> parsed;
	CPPUNIT_ASSERT(EnvironmentFromText(EnvironmentToText(environment),
		parsed, error));
	CPPUNIT_ASSERT(parsed == environment);

	// The first bad line is named; the output is left alone.
	CPPUNIT_ASSERT(!EnvironmentFromText("A=1\n\nNOVALUE\n2B=x", parsed,
		error));
	CPPUNIT_ASSERT_MESSAGE(error, Contains(error, "line 3"));
	CPPUNIT_ASSERT_MESSAGE(error, Contains(error, "'NOVALUE'"));
	CPPUNIT_ASSERT(parsed == environment);
	CPPUNIT_ASSERT(!EnvironmentFromText("2B=x", parsed, error));
	CPPUNIT_ASSERT(Contains(error, "line 1"));

	CPPUNIT_ASSERT(EnvironmentFromText("", parsed, error));
	CPPUNIT_ASSERT(parsed.empty());
	CPPUNIT_ASSERT_EQUAL(std::string(""), EnvironmentToText({}));
}


// HaikuCode's own project stores one scheme; its unit-test target gets a
// default one, so that it can be picked.
void
SchemeEditTest::TestDogfoodProjectOffersCoreTests()
{
	Project project;
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(error, ProjectFile::Load(
		SourcePath("HaikuCode.hcproj"), project, error));
	CPPUNIT_ASSERT_EQUAL(size_t(1), project.schemes.size());

	Scheme scheme;
	bool stored = true;
	CPPUNIT_ASSERT(FindAvailableScheme(project, "CoreTests", scheme,
		&stored));
	CPPUNIT_ASSERT(!stored);
	CPPUNIT_ASSERT_EQUAL(std::string("CoreTests"), scheme.targetName);
	CPPUNIT_ASSERT_EQUAL(std::string("Debug"), scheme.configurationName);
}


CppUnit::Test*
SchemeEditTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("SchemeEditTest");
	suite->addTest(new CppUnit::TestCaller<SchemeEditTest>(
		"AvailableSchemes", &SchemeEditTest::TestAvailableSchemes));
	suite->addTest(new CppUnit::TestCaller<SchemeEditTest>(
		"DefaultSchemeNamesAreUnique",
		&SchemeEditTest::TestDefaultSchemeNamesAreUnique));
	suite->addTest(new CppUnit::TestCaller<SchemeEditTest>(
		"DefaultConfiguration", &SchemeEditTest::TestDefaultConfiguration));
	suite->addTest(new CppUnit::TestCaller<SchemeEditTest>(
		"NoConfigurationsNoDefaults",
		&SchemeEditTest::TestNoConfigurationsNoDefaults));
	suite->addTest(new CppUnit::TestCaller<SchemeEditTest>(
		"FindAvailableScheme", &SchemeEditTest::TestFindAvailableScheme));
	suite->addTest(new CppUnit::TestCaller<SchemeEditTest>(
		"UniqueNameAndNewScheme",
		&SchemeEditTest::TestUniqueNameAndNewScheme));
	suite->addTest(new CppUnit::TestCaller<SchemeEditTest>(
		"ValidateScheme", &SchemeEditTest::TestValidateScheme));
	suite->addTest(new CppUnit::TestCaller<SchemeEditTest>(
		"SaveReplacesInPlace", &SchemeEditTest::TestSaveReplacesInPlace));
	suite->addTest(new CppUnit::TestCaller<SchemeEditTest>(
		"SaveDefaultAndNewScheme",
		&SchemeEditTest::TestSaveDefaultAndNewScheme));
	suite->addTest(new CppUnit::TestCaller<SchemeEditTest>(
		"SaveNormalizesAndKeepsFileStable",
		&SchemeEditTest::TestSaveNormalizesAndKeepsFileStable));
	suite->addTest(new CppUnit::TestCaller<SchemeEditTest>(
		"RemoveScheme", &SchemeEditTest::TestRemoveScheme));
	suite->addTest(new CppUnit::TestCaller<SchemeEditTest>(
		"ArgumentsText", &SchemeEditTest::TestArgumentsText));
	suite->addTest(new CppUnit::TestCaller<SchemeEditTest>(
		"EnvironmentText", &SchemeEditTest::TestEnvironmentText));
	suite->addTest(new CppUnit::TestCaller<SchemeEditTest>(
		"DogfoodProjectOffersCoreTests",
		&SchemeEditTest::TestDogfoodProjectOffersCoreTests));
	return suite;
}
