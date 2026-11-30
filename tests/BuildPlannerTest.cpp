/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "BuildPlannerTest.h"

#include <fstream>
#include <string>
#include <sys/stat.h>
#include <utime.h>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "BuildPlanner.h"
#include "MakefileGenerator.h"
#include "ProjectFile.h"
#include "TestUtilities.h"


using namespace HiLo;
using namespace HiLoTest;


static const time_t kOldTime = 1000000000;


static Project
FixtureIn(const std::string& directory)
{
	Project project;
	std::string error;
	CPPUNIT_ASSERT(ProjectFile::Parse(ReadTextFile(
		SourcePath("examples/HelloHaiku/HelloHaiku.hiloproj")), project,
		error));
	project.directory = directory;
	return project;
}


static time_t
ModificationTime(const std::string& path)
{
	struct stat status;
	if (stat(path.c_str(), &status) != 0)
		return 0;
	return status.st_mtime;
}


// Matches "-j[1-9][0-9]*".
static bool
IsJobsArgument(const std::string& argument)
{
	if (argument.size() < 3 || argument.compare(0, 2, "-j") != 0
		|| argument[2] < '1' || argument[2] > '9')
		return false;
	for (size_t i = 3; i < argument.size(); i++) {
		if (argument[i] < '0' || argument[i] > '9')
			return false;
	}
	return true;
}


static bool
IsDirectory(const std::string& path)
{
	struct stat status;
	return stat(path.c_str(), &status) == 0 && S_ISDIR(status.st_mode);
}


BuildPlannerTest::BuildPlannerTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
BuildPlannerTest::TestPaths()
{
	Project project = FixtureIn("/boot/home/HelloHaiku");
	const Target& target = project.targets.at(0);
	const Configuration& debug = *project.FindConfiguration("Debug");
	CPPUNIT_ASSERT_EQUAL(
		std::string("/boot/home/HelloHaiku/build/HelloHaiku-Debug"),
		BuildPlanner::BuildDirectory(project, target, debug));
	CPPUNIT_ASSERT_EQUAL(
		std::string("/boot/home/HelloHaiku/build/HelloHaiku-Debug/HelloHaiku"),
		BuildPlanner::ProductPath(project, target, debug));

	Target library = target;
	library.name = "Kit";
	library.type = TargetType::SharedLibrary;
	CPPUNIT_ASSERT_EQUAL(
		std::string("/boot/home/HelloHaiku/build/Kit-Debug/libKit.so"),
		BuildPlanner::ProductPath(project, library, debug));

	Target unitTest = target;
	unitTest.name = "KitTests";
	unitTest.type = TargetType::UnitTest;
	CPPUNIT_ASSERT_EQUAL(
		std::string("/boot/home/HelloHaiku/build/KitTests-Debug/KitTests"),
		BuildPlanner::ProductPath(project, unitTest, debug));
}


void
BuildPlannerTest::TestPrepareWritesMakefileOnlyWhenChanged()
{
	std::string directory = FreshDirectory("BuildPlannerPrepare");
	CPPUNIT_ASSERT(!directory.empty());
	Project project = FixtureIn(directory);
	const Scheme& scheme = project.schemes.at(0);
	std::string buildDirectory = directory + "/build/HelloHaiku-Debug";
	std::string makefilePath = buildDirectory + "/Makefile";
	CPPUNIT_ASSERT(!IsDirectory(buildDirectory));

	BuildPlanner planner;
	std::string error;
	CPPUNIT_ASSERT(planner.Prepare(project, scheme, SchemeAction::Build,
		error));
	CPPUNIT_ASSERT_EQUAL(std::string(""), error);
	CPPUNIT_ASSERT(IsDirectory(buildDirectory));
	CPPUNIT_ASSERT_EQUAL(ReadTextFile(makefilePath),
		MakefileGenerator().Generate(
			project, project.targets.at(0),
			*project.FindConfiguration("Debug")));

	struct utimbuf times = { kOldTime, kOldTime };
	CPPUNIT_ASSERT_EQUAL(0, utime(makefilePath.c_str(), &times));
	CPPUNIT_ASSERT(planner.Prepare(project, scheme, SchemeAction::Build,
		error));
	CPPUNIT_ASSERT_EQUAL(kOldTime, ModificationTime(makefilePath));

	project.configurations.at(0).settings["DEFINES"] = "CHANGED";
	CPPUNIT_ASSERT(planner.Prepare(project, scheme, SchemeAction::Build,
		error));
	CPPUNIT_ASSERT(ModificationTime(makefilePath) != kOldTime);
	CPPUNIT_ASSERT(Contains(ReadTextFile(makefilePath), "-DCHANGED"));
}


void
BuildPlannerTest::TestPrepareReportsErrors()
{
	std::string directory = FreshDirectory("BuildPlannerErrors");
	CPPUNIT_ASSERT(!directory.empty());
	BuildPlanner planner;
	std::string error;

	Project unsaved = FixtureIn("");
	CPPUNIT_ASSERT(!planner.Prepare(unsaved, unsaved.schemes.at(0),
		SchemeAction::Build, error));
	CPPUNIT_ASSERT(!error.empty());

	Project project = FixtureIn(directory);
	Scheme scheme = project.schemes.at(0);
	scheme.targetName = "Missing";
	error.clear();
	CPPUNIT_ASSERT(!planner.Prepare(project, scheme, SchemeAction::Build,
		error));
	CPPUNIT_ASSERT(Contains(error, "Missing"));

	scheme = project.schemes.at(0);
	scheme.configurationName = "Profile";
	error.clear();
	CPPUNIT_ASSERT(!planner.Prepare(project, scheme, SchemeAction::Build,
		error));
	CPPUNIT_ASSERT(Contains(error, "Profile"));

	// Only the action's own configuration is checked (before anything is
	// created).
	scheme = project.schemes.at(0);
	scheme.testConfigurationName = "Coverage";
	error.clear();
	CPPUNIT_ASSERT(!planner.Prepare(project, scheme, SchemeAction::Test,
		error));
	CPPUNIT_ASSERT(Contains(error, "Coverage"));
	CPPUNIT_ASSERT(!IsDirectory(directory + "/build"));

	Project invalid = project;
	invalid.targets.at(0).sources.push_back("other/main.cpp");
	error.clear();
	CPPUNIT_ASSERT(!planner.Prepare(invalid, invalid.schemes.at(0),
		SchemeAction::Build, error));
	CPPUNIT_ASSERT(Contains(error, "other/main.cpp"));

	std::ofstream(directory + "/build") << "not a directory";
	error.clear();
	CPPUNIT_ASSERT(!planner.Prepare(project, project.schemes.at(0),
		SchemeAction::Build, error));
	CPPUNIT_ASSERT(Contains(error, "build"));
}


// Run, Debug and Test build and run their own configuration; the others
// fall back to Build's.
void
BuildPlannerTest::TestPrepareBuildsActionConfiguration()
{
	std::string directory = FreshDirectory("BuildPlannerActions");
	CPPUNIT_ASSERT(!directory.empty());
	Project project = FixtureIn(directory);
	Scheme scheme = project.schemes.at(0);
	scheme.runConfigurationName = "Release";
	// Not checked by Run or Debug.
	scheme.testConfigurationName = "Coverage";

	BuildPlanner planner;
	std::string error;
	CPPUNIT_ASSERT(planner.Prepare(project, scheme, SchemeAction::Run, error));
	CPPUNIT_ASSERT(IsDirectory(directory + "/build/HelloHaiku-Release"));
	CPPUNIT_ASSERT(!IsDirectory(directory + "/build/HelloHaiku-Debug"));
	CPPUNIT_ASSERT_EQUAL(
		ReadTextFile(directory + "/build/HelloHaiku-Release/Makefile"),
		MakefileGenerator().Generate(project, project.targets.at(0),
			*project.FindConfiguration("Release")));

	CPPUNIT_ASSERT(planner.Prepare(project, scheme, SchemeAction::Debug,
		error));
	CPPUNIT_ASSERT(IsDirectory(directory + "/build/HelloHaiku-Debug"));
}


void
BuildPlannerTest::TestCommands()
{
	Project project = FixtureIn("/boot/home/HelloHaiku");
	Scheme scheme = project.schemes.at(0);
	scheme.arguments = { "--verbose", "two words" };
	BuildPlanner planner;

	Command build = planner.MakeCommand(project, scheme, SchemeAction::Build,
		BuildAction::Build);
	CPPUNIT_ASSERT_EQUAL(
		std::string("/boot/home/HelloHaiku/build/HelloHaiku-Debug"),
		build.workingDirectory);
	CPPUNIT_ASSERT_EQUAL(size_t(5), build.arguments.size());
	CPPUNIT_ASSERT(IsJobsArgument(build.arguments[1]));
	build.arguments.erase(build.arguments.begin() + 1);
	CPPUNIT_ASSERT(build.arguments == (std::vector<std::string>{ "make", "-f",
		"Makefile", "all" }));

	Command clean = planner.MakeCommand(project, scheme, SchemeAction::Build,
		BuildAction::Clean);
	CPPUNIT_ASSERT_EQUAL(clean.workingDirectory, build.workingDirectory);
	CPPUNIT_ASSERT_EQUAL(size_t(5), clean.arguments.size());
	CPPUNIT_ASSERT(IsJobsArgument(clean.arguments[1]));
	clean.arguments.erase(clean.arguments.begin() + 1);
	CPPUNIT_ASSERT(clean.arguments == (std::vector<std::string>{ "make", "-f",
		"Makefile", "clean" }));

	Command run = planner.RunCommand(project, scheme);
	CPPUNIT_ASSERT_EQUAL(std::string("/boot/home/HelloHaiku"),
		run.workingDirectory);
	CPPUNIT_ASSERT(run.arguments == (std::vector<std::string>{
		"/boot/home/HelloHaiku/build/HelloHaiku-Debug/HelloHaiku",
		"--verbose", "two words" }));
	CPPUNIT_ASSERT(run.environment.empty());

	scheme.targetName = "Missing";
	CPPUNIT_ASSERT(planner.RunCommand(project, scheme).arguments.empty());
}


void
BuildPlannerTest::TestActionCommands()
{
	Project project = FixtureIn("/boot/home/HelloHaiku");
	Scheme scheme = project.schemes.at(0);
	scheme.runConfigurationName = "Release";
	scheme.testConfigurationName = "Release";
	scheme.arguments = { "--verbose" };
	scheme.environment = { { "TRACE", "1" }, { "TRACE", "2" } };
	BuildPlanner planner;

	CPPUNIT_ASSERT_EQUAL(
		std::string("/boot/home/HelloHaiku/build/HelloHaiku-Debug"),
		planner.MakeCommand(project, scheme, SchemeAction::Build,
			BuildAction::Build).workingDirectory);
	CPPUNIT_ASSERT_EQUAL(
		std::string("/boot/home/HelloHaiku/build/HelloHaiku-Release"),
		planner.MakeCommand(project, scheme, SchemeAction::Run,
			BuildAction::Build).workingDirectory);
	CPPUNIT_ASSERT_EQUAL(
		std::string("/boot/home/HelloHaiku/build/HelloHaiku-Debug"),
		planner.MakeCommand(project, scheme, SchemeAction::Debug,
			BuildAction::Build).workingDirectory);
	CPPUNIT_ASSERT_EQUAL(
		std::string("/boot/home/HelloHaiku/build/HelloHaiku-Release"),
		planner.MakeCommand(project, scheme, SchemeAction::Test,
			BuildAction::Build).workingDirectory);

	const std::string releaseProduct
		= "/boot/home/HelloHaiku/build/HelloHaiku-Release/HelloHaiku";
	Command run = planner.RunCommand(project, scheme);
	CPPUNIT_ASSERT(run.arguments == (std::vector<std::string>{
		releaseProduct, "--verbose" }));
	CPPUNIT_ASSERT(run.environment == scheme.environment);
	CPPUNIT_ASSERT_EQUAL(std::string("/boot/home/HelloHaiku"),
		run.workingDirectory);

	Command debug = planner.RunCommand(project, scheme, SchemeAction::Debug);
	CPPUNIT_ASSERT(debug.arguments == (std::vector<std::string>{
		"/boot/home/HelloHaiku/build/HelloHaiku-Debug/HelloHaiku",
		"--verbose" }));

	// The product path stays absolute in another working directory.
	scheme.workingDirectory = "data/in";
	run = planner.RunCommand(project, scheme);
	CPPUNIT_ASSERT_EQUAL(std::string("/boot/home/HelloHaiku/data/in"),
		run.workingDirectory);
	CPPUNIT_ASSERT_EQUAL(releaseProduct, run.arguments.at(0));
	scheme.workingDirectory = "/boot/home/elsewhere";
	CPPUNIT_ASSERT_EQUAL(std::string("/boot/home/elsewhere"),
		planner.RunCommand(project, scheme).workingDirectory);
	CPPUNIT_ASSERT_EQUAL(std::string("/boot/home/elsewhere"),
		BuildPlanner::WorkingDirectory(project, scheme));

	CPPUNIT_ASSERT(CanLaunch(TargetType::Application));
	CPPUNIT_ASSERT(CanLaunch(TargetType::CommandLineTool));
	CPPUNIT_ASSERT(CanLaunch(TargetType::UnitTest));
	CPPUNIT_ASSERT(!CanLaunch(TargetType::SharedLibrary));
	CPPUNIT_ASSERT(!CanLaunch(TargetType::StaticLibrary));
}


// A target with a jamTarget is built by jam in the project directory,
// without a Makefile, and only built.
void
BuildPlannerTest::TestJamTarget()
{
	std::string directory = FreshDirectory("BuildPlannerJam");
	CPPUNIT_ASSERT(!directory.empty());
	Project project = FixtureIn(directory);
	Target& target = project.targets.at(0);
	target.type = TargetType::SharedLibrary;
	target.jamTarget = "mediatekwifi";
	// The generated Makefile would refuse these; jam does not care.
	target.sources = { "glue.c", "dev/pci/glue.c" };
	const Scheme& scheme = project.schemes.at(0);
	const Configuration& debug = *project.FindConfiguration("Debug");
	CPPUNIT_ASSERT_EQUAL(directory,
		BuildPlanner::BuildDirectory(project, target, debug));

	BuildPlanner planner;
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(error, planner.Prepare(project, scheme,
		SchemeAction::Build, error));
	CPPUNIT_ASSERT(!IsDirectory(directory + "/build"));

	Command build = planner.MakeCommand(project, scheme, SchemeAction::Build,
		BuildAction::Build);
	CPPUNIT_ASSERT_EQUAL(directory, build.workingDirectory);
	CPPUNIT_ASSERT_EQUAL(size_t(4), build.arguments.size());
	CPPUNIT_ASSERT(IsJobsArgument(build.arguments[2]));
	build.arguments.erase(build.arguments.begin() + 2);
	CPPUNIT_ASSERT(build.arguments == (std::vector<std::string>{ "jam", "-q",
		"mediatekwifi" }));

	CPPUNIT_ASSERT(!planner.Prepare(project, scheme, SchemeAction::Build,
		error, BuildAction::Clean));
	CPPUNIT_ASSERT(Contains(error, "cannot clean"));
	const SchemeAction others[] = { SchemeAction::Run, SchemeAction::Debug,
		SchemeAction::Test };
	for (SchemeAction action : others) {
		error.clear();
		CPPUNIT_ASSERT(!planner.Prepare(project, scheme, action, error));
		CPPUNIT_ASSERT(Contains(error, "only Build"));
	}
	CPPUNIT_ASSERT(!IsDirectory(directory + "/build"));
}


// The fixture's target "App" plus static libraries named by libraries,
// each a copy of it; dependencies are set by the caller.
static Project
DependencyFixtureIn(const std::string& directory,
	const std::vector<std::string>& libraries)
{
	Project project = FixtureIn(directory);
	Target application = project.targets.at(0);
	for (const std::string& name : libraries) {
		Target library = application;
		library.name = name;
		library.type = TargetType::StaticLibrary;
		library.resources.clear();
		project.targets.push_back(library);
	}
	return project;
}


static std::vector<std::string>
StepTargets(const std::vector<BuildStep>& steps)
{
	std::vector<std::string> names;
	for (const BuildStep& step : steps)
		names.push_back(step.scheme.targetName);
	return names;
}


// Without dependencies the plan is the one step Prepare() always made.
void
BuildPlannerTest::TestPlanWithoutDependencies()
{
	std::string directory = FreshDirectory("BuildPlannerPlanOne");
	CPPUNIT_ASSERT(!directory.empty());
	Project project = FixtureIn(directory);
	const Scheme& scheme = project.schemes.at(0);

	BuildPlanner planner;
	std::vector<BuildStep> steps;
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(error, planner.Plan(project, scheme,
		SchemeAction::Run, steps, error));
	CPPUNIT_ASSERT_EQUAL(size_t(1), steps.size());
	CPPUNIT_ASSERT(steps[0].scheme == scheme);
	CPPUNIT_ASSERT(steps[0].action == SchemeAction::Run);
	CPPUNIT_ASSERT(IsDirectory(directory + "/build/HelloHaiku-Debug"));
}


// A chain builds the deepest dependency first; every step is prepared, in
// the requested action's configuration; Clean plans the target alone.
void
BuildPlannerTest::TestPlanChain()
{
	std::string directory = FreshDirectory("BuildPlannerPlanChain");
	CPPUNIT_ASSERT(!directory.empty());
	Project project = DependencyFixtureIn(directory, { "Kit", "Base" });
	project.targets.at(0).dependencies = { "Kit" };
	project.targets.at(1).dependencies = { "Base" };
	Scheme scheme = project.schemes.at(0);
	scheme.runConfigurationName = "Release";

	BuildPlanner planner;
	std::vector<BuildStep> steps;
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(error, planner.Plan(project, scheme,
		SchemeAction::Run, steps, error));
	CPPUNIT_ASSERT(StepTargets(steps) == (std::vector<std::string>{ "Base",
		"Kit", "HelloHaiku" }));
	CPPUNIT_ASSERT(steps[0].action == SchemeAction::Build);
	CPPUNIT_ASSERT_EQUAL(std::string("Release"),
		steps[0].scheme.ConfigurationName(steps[0].action));
	CPPUNIT_ASSERT(steps[2].action == SchemeAction::Run);
	CPPUNIT_ASSERT(steps[2].scheme == scheme);
	CPPUNIT_ASSERT(IsDirectory(directory + "/build/Base-Release"));
	CPPUNIT_ASSERT(IsDirectory(directory + "/build/Kit-Release"));
	CPPUNIT_ASSERT(IsDirectory(directory + "/build/HelloHaiku-Release"));
	CPPUNIT_ASSERT_EQUAL(directory + "/build/Kit-Release",
		planner.MakeCommand(project, steps[1].scheme, steps[1].action,
			BuildAction::Build).workingDirectory);

	CPPUNIT_ASSERT(planner.Plan(project, scheme, SchemeAction::Build, steps,
		error, BuildAction::Clean));
	CPPUNIT_ASSERT(StepTargets(steps)
		== (std::vector<std::string>{ "HelloHaiku" }));

	// A dependency that cannot be built fails the plan before any step.
	project.targets.at(2).sources = { "base.pas" };
	CPPUNIT_ASSERT(!planner.Plan(project, scheme, SchemeAction::Build, steps,
		error));
	CPPUNIT_ASSERT(steps.empty());
	CPPUNIT_ASSERT_MESSAGE(error, Contains(error, "target 'Base'"));
}


// A shared dependency is built once, before both dependents, in file order.
void
BuildPlannerTest::TestPlanDiamond()
{
	std::string directory = FreshDirectory("BuildPlannerPlanDiamond");
	CPPUNIT_ASSERT(!directory.empty());
	Project project = DependencyFixtureIn(directory,
		{ "Left", "Right", "Base" });
	project.targets.at(0).dependencies = { "Left", "Right" };
	project.targets.at(1).dependencies = { "Base" };
	project.targets.at(2).dependencies = { "Base" };

	BuildPlanner planner;
	std::vector<BuildStep> steps;
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(error, planner.Plan(project, project.schemes.at(0),
		SchemeAction::Build, steps, error));
	CPPUNIT_ASSERT(StepTargets(steps) == (std::vector<std::string>{ "Base",
		"Left", "Right", "HelloHaiku" }));
}


void
BuildPlannerTest::TestPlanCycle()
{
	std::string directory = FreshDirectory("BuildPlannerPlanCycle");
	CPPUNIT_ASSERT(!directory.empty());
	Project project = DependencyFixtureIn(directory, { "Kit" });
	project.targets.at(0).dependencies = { "Kit" };
	project.targets.at(1).dependencies = { "HelloHaiku" };

	BuildPlanner planner;
	std::vector<BuildStep> steps;
	std::string error;
	CPPUNIT_ASSERT(!planner.Plan(project, project.schemes.at(0),
		SchemeAction::Build, steps, error));
	CPPUNIT_ASSERT_EQUAL(std::string(
		"dependency cycle: HelloHaiku -> Kit -> HelloHaiku"), error);
	CPPUNIT_ASSERT(steps.empty());
	CPPUNIT_ASSERT(!IsDirectory(directory + "/build"));
}


CppUnit::Test*
BuildPlannerTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("BuildPlannerTest");
	suite->addTest(new CppUnit::TestCaller<BuildPlannerTest>(
		"PlanWithoutDependencies",
		&BuildPlannerTest::TestPlanWithoutDependencies));
	suite->addTest(new CppUnit::TestCaller<BuildPlannerTest>("PlanChain",
		&BuildPlannerTest::TestPlanChain));
	suite->addTest(new CppUnit::TestCaller<BuildPlannerTest>("PlanDiamond",
		&BuildPlannerTest::TestPlanDiamond));
	suite->addTest(new CppUnit::TestCaller<BuildPlannerTest>("PlanCycle",
		&BuildPlannerTest::TestPlanCycle));
	suite->addTest(new CppUnit::TestCaller<BuildPlannerTest>("Paths",
		&BuildPlannerTest::TestPaths));
	suite->addTest(new CppUnit::TestCaller<BuildPlannerTest>(
		"PrepareWritesMakefileOnlyWhenChanged",
		&BuildPlannerTest::TestPrepareWritesMakefileOnlyWhenChanged));
	suite->addTest(new CppUnit::TestCaller<BuildPlannerTest>(
		"PrepareReportsErrors", &BuildPlannerTest::TestPrepareReportsErrors));
	suite->addTest(new CppUnit::TestCaller<BuildPlannerTest>(
		"PrepareBuildsActionConfiguration",
		&BuildPlannerTest::TestPrepareBuildsActionConfiguration));
	suite->addTest(new CppUnit::TestCaller<BuildPlannerTest>("Commands",
		&BuildPlannerTest::TestCommands));
	suite->addTest(new CppUnit::TestCaller<BuildPlannerTest>("ActionCommands",
		&BuildPlannerTest::TestActionCommands));
	suite->addTest(new CppUnit::TestCaller<BuildPlannerTest>("JamTarget",
		&BuildPlannerTest::TestJamTarget));
	return suite;
}
