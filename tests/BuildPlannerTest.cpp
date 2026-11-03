/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include <fstream>
#include <string>
#include <sys/stat.h>
#include <utime.h>
#include <vector>

#include "BuildPlanner.h"
#include "MakefileGenerator.h"
#include "ProjectFile.h"
#include "TestHarness.h"
#include "TestUtilities.h"


using namespace HaikuCode;
using namespace HaikuCodeTest;


static const time_t kOldTime = 1000000000;


static Project
FixtureIn(const std::string& directory)
{
	Project project;
	std::string error;
	EXPECT_TRUE(ProjectFile::Parse(ReadTextFile(
		SourcePath("examples/HelloHaiku/HelloHaiku.hcproj")), project,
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


TEST(BuildPlannerPaths)
{
	Project project = FixtureIn("/boot/home/HelloHaiku");
	const Target& target = project.targets.at(0);
	const Configuration& debug = *project.FindConfiguration("Debug");
	EXPECT_EQ(BuildPlanner::BuildDirectory(project, target, debug),
		"/boot/home/HelloHaiku/build/HelloHaiku-Debug");
	EXPECT_EQ(BuildPlanner::ProductPath(project, target, debug),
		"/boot/home/HelloHaiku/build/HelloHaiku-Debug/HelloHaiku");

	Target library = target;
	library.name = "Kit";
	library.type = TargetType::SharedLibrary;
	EXPECT_EQ(BuildPlanner::ProductPath(project, library, debug),
		"/boot/home/HelloHaiku/build/Kit-Debug/libKit.so");

	Target unitTest = target;
	unitTest.name = "KitTests";
	unitTest.type = TargetType::UnitTest;
	EXPECT_EQ(BuildPlanner::ProductPath(project, unitTest, debug),
		"/boot/home/HelloHaiku/build/KitTests-Debug/KitTests");
}


TEST(BuildPlannerPrepareWritesMakefileOnlyWhenChanged)
{
	std::string directory = FreshDirectory("BuildPlannerPrepare");
	EXPECT_FALSE(directory.empty());
	Project project = FixtureIn(directory);
	const Scheme& scheme = project.schemes.at(0);
	std::string buildDirectory = directory + "/build/HelloHaiku-Debug";
	std::string makefilePath = buildDirectory + "/Makefile";
	EXPECT_FALSE(IsDirectory(buildDirectory));

	BuildPlanner planner;
	std::string error;
	EXPECT_TRUE(planner.Prepare(project, scheme, error));
	EXPECT_EQ(error, "");
	EXPECT_TRUE(IsDirectory(buildDirectory));
	EXPECT_EQ(ReadTextFile(makefilePath), MakefileGenerator().Generate(
		project, project.targets.at(0), *project.FindConfiguration("Debug")));

	struct utimbuf times = { kOldTime, kOldTime };
	EXPECT_EQ(utime(makefilePath.c_str(), &times), 0);
	EXPECT_TRUE(planner.Prepare(project, scheme, error));
	EXPECT_EQ(ModificationTime(makefilePath), kOldTime);

	project.configurations.at(0).settings["DEFINES"] = "CHANGED";
	EXPECT_TRUE(planner.Prepare(project, scheme, error));
	EXPECT_TRUE(ModificationTime(makefilePath) != kOldTime);
	EXPECT_TRUE(Contains(ReadTextFile(makefilePath), "-DCHANGED"));
}


TEST(BuildPlannerPrepareReportsErrors)
{
	std::string directory = FreshDirectory("BuildPlannerErrors");
	EXPECT_FALSE(directory.empty());
	BuildPlanner planner;
	std::string error;

	Project unsaved = FixtureIn("");
	EXPECT_FALSE(planner.Prepare(unsaved, unsaved.schemes.at(0), error));
	EXPECT_FALSE(error.empty());

	Project project = FixtureIn(directory);
	Scheme scheme = project.schemes.at(0);
	scheme.targetName = "Missing";
	error.clear();
	EXPECT_FALSE(planner.Prepare(project, scheme, error));
	EXPECT_TRUE(Contains(error, "Missing"));

	scheme = project.schemes.at(0);
	scheme.configurationName = "Profile";
	error.clear();
	EXPECT_FALSE(planner.Prepare(project, scheme, error));
	EXPECT_TRUE(Contains(error, "Profile"));

	Project invalid = project;
	invalid.targets.at(0).sources.push_back("other/main.cpp");
	error.clear();
	EXPECT_FALSE(planner.Prepare(invalid, invalid.schemes.at(0), error));
	EXPECT_TRUE(Contains(error, "other/main.cpp"));

	std::ofstream(directory + "/build") << "not a directory";
	error.clear();
	EXPECT_FALSE(planner.Prepare(project, project.schemes.at(0), error));
	EXPECT_TRUE(Contains(error, "build"));
}


TEST(BuildPlannerCommands)
{
	Project project = FixtureIn("/boot/home/HelloHaiku");
	Scheme scheme = project.schemes.at(0);
	scheme.arguments = { "--verbose", "two words" };
	BuildPlanner planner;

	Command build = planner.MakeCommand(project, scheme, BuildAction::Build);
	EXPECT_EQ(build.workingDirectory,
		"/boot/home/HelloHaiku/build/HelloHaiku-Debug");
	EXPECT_EQ(build.arguments.size(), 5u);
	if (build.arguments.size() == 5) {
		EXPECT_TRUE(IsJobsArgument(build.arguments[1]));
		build.arguments.erase(build.arguments.begin() + 1);
	}
	EXPECT_TRUE(build.arguments == (std::vector<std::string>{ "make", "-f",
		"Makefile", "all" }));

	Command clean = planner.MakeCommand(project, scheme, BuildAction::Clean);
	EXPECT_EQ(clean.workingDirectory, build.workingDirectory);
	EXPECT_EQ(clean.arguments.size(), 5u);
	if (clean.arguments.size() == 5) {
		EXPECT_TRUE(IsJobsArgument(clean.arguments[1]));
		clean.arguments.erase(clean.arguments.begin() + 1);
	}
	EXPECT_TRUE(clean.arguments == (std::vector<std::string>{ "make", "-f",
		"Makefile", "clean" }));

	Command run = planner.RunCommand(project, scheme);
	EXPECT_EQ(run.workingDirectory, "/boot/home/HelloHaiku");
	EXPECT_TRUE(run.arguments == (std::vector<std::string>{
		"/boot/home/HelloHaiku/build/HelloHaiku-Debug/HelloHaiku",
		"--verbose", "two words" }));

	scheme.targetName = "Missing";
	EXPECT_TRUE(planner.RunCommand(project, scheme).arguments.empty());
}
