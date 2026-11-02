/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include <cstring>
#include <string>
#include <vector>

#include "ProjectEdit.h"
#include "ProjectFile.h"
#include "TestHarness.h"
#include "TestUtilities.h"


using namespace HaikuCode;
using namespace HaikuCodeTest;


typedef std::vector<std::string> Strings;


static Project
SampleProject()
{
	Project project;
	std::string error;
	EXPECT_TRUE(ProjectFile::Parse(
		"project Sample\n"
		"configuration Debug\n"
		"end\n"
		"target App\n"
		"\ttype application\n"
		"\tsource src/main.cpp\n"
		"end\n"
		"target Lib\n"
		"\ttype static-library\n"
		"end\n"
		"group Sources\n"
		"\tfile src/main.cpp\n"
		"\tgroup Detail\n"
		"\tend\n"
		"end\n", project, error));
	project.directory = "/boot/home/Sample";
	return project;
}


static bool
RoundTrips(const Project& project)
{
	Project parsed;
	std::string error;
	if (!ProjectFile::Parse(ProjectFile::Serialize(project), parsed, error))
		return false;
	parsed.directory = project.directory;
	return parsed == project;
}


TEST(ProjectEditFileRoles)
{
	EXPECT_TRUE(FileRoleForPath("a.c") == FileRole::Source);
	EXPECT_TRUE(FileRoleForPath("src/a.cpp") == FileRole::Source);
	EXPECT_TRUE(FileRoleForPath("a.cc") == FileRole::Source);
	EXPECT_TRUE(FileRoleForPath("a.cxx") == FileRole::Source);
	EXPECT_TRUE(FileRoleForPath("a.h") == FileRole::Header);
	EXPECT_TRUE(FileRoleForPath("a.hpp") == FileRole::Header);
	EXPECT_TRUE(FileRoleForPath("a.hh") == FileRole::Header);
	EXPECT_TRUE(FileRoleForPath("App.rdef") == FileRole::Resource);
	EXPECT_TRUE(FileRoleForPath("README") == FileRole::Other);
	EXPECT_TRUE(FileRoleForPath("notes.txt") == FileRole::Other);
	EXPECT_TRUE(FileRoleForPath("dir.cpp/README") == FileRole::Other);
}


TEST(ProjectEditRelativeProjectPath)
{
	Project project = SampleProject();
	std::string relative;
	EXPECT_TRUE(RelativeProjectPath(project, "/boot/home/Sample/src/a.cpp",
		relative));
	EXPECT_EQ(relative, "src/a.cpp");
	EXPECT_TRUE(RelativeProjectPath(project, "/boot/home/Sample/src/",
		relative));
	EXPECT_EQ(relative, "src");

	relative = "unchanged";
	EXPECT_FALSE(RelativeProjectPath(project, "/boot/home/Sample",
		relative));
	EXPECT_FALSE(RelativeProjectPath(project, "/boot/home/Sample/",
		relative));
	EXPECT_FALSE(RelativeProjectPath(project, "/boot/home/Sample/.",
		relative));
	EXPECT_FALSE(RelativeProjectPath(project, "/boot/home/SampleX/a.cpp",
		relative));
	EXPECT_FALSE(RelativeProjectPath(project, "/boot/home/a.cpp", relative));
	EXPECT_EQ(relative, "unchanged");

	project.directory.clear();
	EXPECT_FALSE(RelativeProjectPath(project, "/boot/home/Sample/a.cpp",
		relative));
}


TEST(ProjectEditAddFile)
{
	Project project = SampleProject();
	std::string error;

	EXPECT_TRUE(AddFile(project, "src/util.cpp", "App",
		{ "Sources", "Detail" }, error));
	EXPECT_TRUE(AddFile(project, "src/util.cpp", "App",
		{ "Sources", "Detail" }, error));
	EXPECT_TRUE(AddFile(project, "src/util.h", "App", { "Sources" },
		error));
	EXPECT_TRUE(AddFile(project, "App.rdef", "App", {}, error));
	EXPECT_TRUE(AddFile(project, "README", "App", {}, error));
	EXPECT_TRUE(AddFile(project, "src/free.cpp", "", { "Sources" }, error));

	const Target& app = project.targets[0];
	EXPECT_TRUE(app.sources == (Strings{ "src/main.cpp", "src/util.cpp" }));
	EXPECT_TRUE(app.headers == Strings{ "src/util.h" });
	EXPECT_TRUE(app.resources == Strings{ "App.rdef" });
	EXPECT_TRUE(project.rootGroup.files == (Strings{ "App.rdef", "README" }));
	const Group& sources = project.rootGroup.groups[0];
	EXPECT_TRUE(sources.files
		== (Strings{ "src/main.cpp", "src/util.h", "src/free.cpp" }));
	EXPECT_TRUE(sources.groups[0].files == Strings{ "src/util.cpp" });
	EXPECT_TRUE(TargetsContaining(project, "src/free.cpp").empty());
	EXPECT_TRUE(RoundTrips(project));

	Project before = project;
	EXPECT_FALSE(AddFile(project, "src/x.cpp", "Missing", {}, error));
	EXPECT_TRUE(Contains(error, "Missing"));
	EXPECT_FALSE(AddFile(project, "src/x.cpp", "App", { "Nope" }, error));
	EXPECT_TRUE(Contains(error, "Nope"));
	EXPECT_FALSE(AddFile(project, "", "App", {}, error));
	EXPECT_TRUE(project == before);
}


TEST(ProjectEditRemoveFile)
{
	Project project = SampleProject();
	std::string error;
	EXPECT_TRUE(AddFile(project, "src/main.cpp", "", { "Sources", "Detail" },
		error));
	EXPECT_TRUE(SetTargetMembership(project, "src/main.cpp", "Lib", true,
		error));

	EXPECT_TRUE(RemoveFile(project, "src/main.cpp"));
	EXPECT_TRUE(TargetsContaining(project, "src/main.cpp").empty());
	EXPECT_TRUE(project.rootGroup.groups[0].files.empty());
	EXPECT_TRUE(project.rootGroup.groups[0].groups[0].files.empty());
	EXPECT_FALSE(RemoveFile(project, "src/main.cpp"));
	EXPECT_TRUE(RoundTrips(project));
}


TEST(ProjectEditGroups)
{
	Project project = SampleProject();
	std::string error;

	EXPECT_TRUE(AddGroup(project, { "Sources" }, "New", error));
	EXPECT_TRUE(AddGroup(project, {}, "Resources", error));
	EXPECT_FALSE(AddGroup(project, { "Sources" }, "New", error));
	EXPECT_FALSE(AddGroup(project, { "Sources" }, "", error));
	EXPECT_FALSE(AddGroup(project, { "Nope" }, "X", error));
	EXPECT_EQ(project.rootGroup.groups.size(), 2u);
	EXPECT_EQ(project.rootGroup.groups[0].groups.size(), 2u);
	EXPECT_TRUE(RoundTrips(project));

	EXPECT_FALSE(RemoveGroup(project, { "Sources" }, error));
	EXPECT_TRUE(Contains(error, "not empty"));
	EXPECT_FALSE(RemoveGroup(project, {}, error));
	EXPECT_FALSE(RemoveGroup(project, { "Sources", "Missing" }, error));
	EXPECT_FALSE(RemoveGroup(project, { "Missing", "New" }, error));
	EXPECT_TRUE(RemoveGroup(project, { "Sources", "New" }, error));
	EXPECT_TRUE(RemoveGroup(project, { "Resources" }, error));
	EXPECT_EQ(project.rootGroup.groups.size(), 1u);
	EXPECT_EQ(project.rootGroup.groups[0].groups.size(), 1u);
	EXPECT_EQ(project.rootGroup.groups[0].groups[0].name, "Detail");
	EXPECT_TRUE(RoundTrips(project));
}


TEST(ProjectEditTargetMembership)
{
	Project project = SampleProject();
	std::string error;

	EXPECT_TRUE(TargetsContaining(project, "src/main.cpp") == Strings{ "App" });
	EXPECT_TRUE(SetTargetMembership(project, "src/main.cpp", "Lib", true,
		error));
	EXPECT_TRUE(SetTargetMembership(project, "src/main.cpp", "Lib", true,
		error));
	EXPECT_TRUE(TargetsContaining(project, "src/main.cpp")
		== (Strings{ "App", "Lib" }));
	EXPECT_TRUE(project.targets[1].sources == Strings{ "src/main.cpp" });

	EXPECT_TRUE(SetTargetMembership(project, "src/main.cpp", "App", false,
		error));
	EXPECT_TRUE(TargetsContaining(project, "src/main.cpp") == Strings{ "Lib" });
	EXPECT_TRUE(SetTargetMembership(project, "include/lib.h", "Lib", true,
		error));
	EXPECT_TRUE(project.targets[1].headers == Strings{ "include/lib.h" });
	EXPECT_TRUE(RoundTrips(project));

	EXPECT_FALSE(SetTargetMembership(project, "README", "Lib", true, error));
	EXPECT_FALSE(error.empty());
	EXPECT_FALSE(SetTargetMembership(project, "a.cpp", "Missing", true,
		error));
	EXPECT_TRUE(Contains(error, "Missing"));
}


TEST(ProjectEditAllFiles)
{
	Project project;
	EXPECT_TRUE(AllFiles(project).empty());

	std::string error;
	EXPECT_TRUE(ProjectFile::Parse(
		"project Sample\n"
		"group Sources\n"
		"\tfile src/main.cpp\n"
		"\tgroup Detail\n"
		"\t\tfile src/detail/a.cpp\n"
		"\t\tgroup Deeper\n"
		"\t\t\tfile src/detail/deeper/b.cpp\n"
		"\t\tend\n"
		"\t\tfile src/detail/c.cpp\n"
		"\tend\n"
		"\tgroup Empty\n"
		"\tend\n"
		"\tfile src/util.cpp\n"
		"end\n"
		"group Documentation\n"
		"\tfile README.md\n"
		"end\n"
		"file LICENSE\n", project, error));

	// A group's own files come before its subgroups, whatever the order of
	// the lines in the project file; the root group's files come first.
	EXPECT_TRUE(AllFiles(project) == (Strings{ "LICENSE", "src/main.cpp",
		"src/util.cpp", "src/detail/a.cpp", "src/detail/c.cpp",
		"src/detail/deeper/b.cpp", "README.md" }));

	EXPECT_TRUE(AllFiles(SampleProject()) == Strings{ "src/main.cpp" });
}


TEST(ProjectEditKnownBuildSettings)
{
	const std::vector<BuildSettingInfo>& settings = KnownBuildSettings();
	const char* names[] = { "OPTIMIZE", "DEBUG", "DEFINES", "CFLAGS",
		"CXXFLAGS", "LDFLAGS", "CC", "CXX" };
	const char* defaults[] = { "0", "0", "", "", "", "", "gcc", "g++" };
	EXPECT_EQ(settings.size(), 8u);
	for (size_t i = 0; i < settings.size() && i < 8; i++) {
		EXPECT_STREQ(settings[i].name, names[i]);
		EXPECT_STREQ(settings[i].defaultValue, defaults[i]);
		EXPECT_TRUE(strlen(settings[i].description) > 0);
	}
}
