/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ProjectEditTest.h"

#include <cstring>
#include <string>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "ProjectEdit.h"
#include "ProjectFile.h"
#include "TestPrinters.h"
#include "TestUtilities.h"


using namespace HiLo;
using namespace HiLoTest;


typedef std::vector<std::string> Strings;


static Project
SampleProject()
{
	Project project;
	std::string error;
	CPPUNIT_ASSERT(ProjectFile::Parse(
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


ProjectEditTest::ProjectEditTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
ProjectEditTest::TestFileRoles()
{
	CPPUNIT_ASSERT_EQUAL(FileRole::Source, FileRoleForPath("a.c"));
	CPPUNIT_ASSERT_EQUAL(FileRole::Source, FileRoleForPath("src/a.cpp"));
	CPPUNIT_ASSERT_EQUAL(FileRole::Source, FileRoleForPath("a.cc"));
	CPPUNIT_ASSERT_EQUAL(FileRole::Source, FileRoleForPath("a.cxx"));
	CPPUNIT_ASSERT_EQUAL(FileRole::Header, FileRoleForPath("a.h"));
	CPPUNIT_ASSERT_EQUAL(FileRole::Header, FileRoleForPath("a.hpp"));
	CPPUNIT_ASSERT_EQUAL(FileRole::Header, FileRoleForPath("a.hh"));
	CPPUNIT_ASSERT_EQUAL(FileRole::Resource, FileRoleForPath("App.rdef"));
	CPPUNIT_ASSERT_EQUAL(FileRole::Other, FileRoleForPath("README"));
	CPPUNIT_ASSERT_EQUAL(FileRole::Other, FileRoleForPath("notes.txt"));
	CPPUNIT_ASSERT_EQUAL(FileRole::Other, FileRoleForPath("dir.cpp/README"));
}


void
ProjectEditTest::TestOpensInEditor()
{
	CPPUNIT_ASSERT(OpensInEditor(""));
	CPPUNIT_ASSERT(OpensInEditor("application/octet-stream"));
	CPPUNIT_ASSERT(OpensInEditor("text/x-source-code"));
	CPPUNIT_ASSERT(OpensInEditor("text/markdown"));
	CPPUNIT_ASSERT(OpensInEditor("text/x-vnd.Be.ResourceDef"));
	CPPUNIT_ASSERT(OpensInEditor("Application/JSON"));
	CPPUNIT_ASSERT(OpensInEditor("application/x-sh"));

	CPPUNIT_ASSERT(!OpensInEditor("application/x-vnd.Druware-issues"));
	CPPUNIT_ASSERT(!OpensInEditor("image/png"));
	CPPUNIT_ASSERT(!OpensInEditor("image/svg+xml"));
	CPPUNIT_ASSERT(!OpensInEditor("application/pdf"));
	CPPUNIT_ASSERT(!OpensInEditor("textual/plain"));
}


void
ProjectEditTest::TestRelativeProjectPath()
{
	Project project = SampleProject();
	std::string relative;
	CPPUNIT_ASSERT(RelativeProjectPath(project, "/boot/home/Sample/src/a.cpp",
		relative));
	CPPUNIT_ASSERT_EQUAL(std::string("src/a.cpp"), relative);
	CPPUNIT_ASSERT(RelativeProjectPath(project, "/boot/home/Sample/src/",
		relative));
	CPPUNIT_ASSERT_EQUAL(std::string("src"), relative);

	relative = "unchanged";
	CPPUNIT_ASSERT(!RelativeProjectPath(project, "/boot/home/Sample",
		relative));
	CPPUNIT_ASSERT(!RelativeProjectPath(project, "/boot/home/Sample/",
		relative));
	CPPUNIT_ASSERT(!RelativeProjectPath(project, "/boot/home/Sample/.",
		relative));
	CPPUNIT_ASSERT(!RelativeProjectPath(project, "/boot/home/SampleX/a.cpp",
		relative));
	CPPUNIT_ASSERT(!RelativeProjectPath(project, "/boot/home/a.cpp", relative));
	CPPUNIT_ASSERT_EQUAL(std::string("unchanged"), relative);

	project.directory.clear();
	CPPUNIT_ASSERT(!RelativeProjectPath(project, "/boot/home/Sample/a.cpp",
		relative));
}


void
ProjectEditTest::TestAddFile()
{
	Project project = SampleProject();
	std::string error;

	CPPUNIT_ASSERT(AddFile(project, "src/util.cpp", "App",
		{ "Sources", "Detail" }, error));
	CPPUNIT_ASSERT(AddFile(project, "src/util.cpp", "App",
		{ "Sources", "Detail" }, error));
	CPPUNIT_ASSERT(AddFile(project, "src/util.h", "App", { "Sources" },
		error));
	CPPUNIT_ASSERT(AddFile(project, "App.rdef", "App", {}, error));
	CPPUNIT_ASSERT(AddFile(project, "README", "App", {}, error));
	CPPUNIT_ASSERT(AddFile(project, "src/free.cpp", "", { "Sources" }, error));

	const Target& app = project.targets[0];
	CPPUNIT_ASSERT(app.sources == (Strings{ "src/main.cpp", "src/util.cpp" }));
	CPPUNIT_ASSERT(app.headers == Strings{ "src/util.h" });
	CPPUNIT_ASSERT(app.resources == Strings{ "App.rdef" });
	CPPUNIT_ASSERT(project.rootGroup.files
		== (Strings{ "App.rdef", "README" }));
	const Group& sources = project.rootGroup.groups[0];
	CPPUNIT_ASSERT(sources.files
		== (Strings{ "src/main.cpp", "src/util.h", "src/free.cpp" }));
	CPPUNIT_ASSERT(sources.groups[0].files == Strings{ "src/util.cpp" });
	CPPUNIT_ASSERT(TargetsContaining(project, "src/free.cpp").empty());
	CPPUNIT_ASSERT(RoundTrips(project));

	Project before = project;
	CPPUNIT_ASSERT(!AddFile(project, "src/x.cpp", "Missing", {}, error));
	CPPUNIT_ASSERT(Contains(error, "Missing"));
	CPPUNIT_ASSERT(!AddFile(project, "src/x.cpp", "App", { "Nope" }, error));
	CPPUNIT_ASSERT(Contains(error, "Nope"));
	CPPUNIT_ASSERT(!AddFile(project, "", "App", {}, error));
	CPPUNIT_ASSERT(project == before);
}


void
ProjectEditTest::TestRemoveFile()
{
	Project project = SampleProject();
	std::string error;
	CPPUNIT_ASSERT(AddFile(project, "src/main.cpp", "", { "Sources", "Detail" },
		error));
	CPPUNIT_ASSERT(SetTargetMembership(project, "src/main.cpp", "Lib", true,
		error));

	CPPUNIT_ASSERT(RemoveFile(project, "src/main.cpp"));
	CPPUNIT_ASSERT(TargetsContaining(project, "src/main.cpp").empty());
	CPPUNIT_ASSERT(project.rootGroup.groups[0].files.empty());
	CPPUNIT_ASSERT(project.rootGroup.groups[0].groups[0].files.empty());
	CPPUNIT_ASSERT(!RemoveFile(project, "src/main.cpp"));
	CPPUNIT_ASSERT(RoundTrips(project));
}


void
ProjectEditTest::TestGroups()
{
	Project project = SampleProject();
	std::string error;

	CPPUNIT_ASSERT(AddGroup(project, { "Sources" }, "New", error));
	CPPUNIT_ASSERT(AddGroup(project, {}, "Resources", error));
	CPPUNIT_ASSERT(!AddGroup(project, { "Sources" }, "New", error));
	CPPUNIT_ASSERT(!AddGroup(project, { "Sources" }, "", error));
	CPPUNIT_ASSERT(!AddGroup(project, { "Nope" }, "X", error));
	CPPUNIT_ASSERT_EQUAL(size_t(2), project.rootGroup.groups.size());
	CPPUNIT_ASSERT_EQUAL(size_t(2), project.rootGroup.groups[0].groups.size());
	CPPUNIT_ASSERT(RoundTrips(project));

	CPPUNIT_ASSERT(!RemoveGroup(project, { "Sources" }, error));
	CPPUNIT_ASSERT(Contains(error, "not empty"));
	CPPUNIT_ASSERT(!RemoveGroup(project, {}, error));
	CPPUNIT_ASSERT(!RemoveGroup(project, { "Sources", "Missing" }, error));
	CPPUNIT_ASSERT(!RemoveGroup(project, { "Missing", "New" }, error));
	CPPUNIT_ASSERT(RemoveGroup(project, { "Sources", "New" }, error));
	CPPUNIT_ASSERT(RemoveGroup(project, { "Resources" }, error));
	CPPUNIT_ASSERT_EQUAL(size_t(1), project.rootGroup.groups.size());
	CPPUNIT_ASSERT_EQUAL(size_t(1), project.rootGroup.groups[0].groups.size());
	CPPUNIT_ASSERT_EQUAL(std::string("Detail"),
		project.rootGroup.groups[0].groups[0].name);
	CPPUNIT_ASSERT(RoundTrips(project));
}


void
ProjectEditTest::TestTargetMembership()
{
	Project project = SampleProject();
	std::string error;

	CPPUNIT_ASSERT(TargetsContaining(project, "src/main.cpp")
		== Strings{ "App" });
	CPPUNIT_ASSERT(SetTargetMembership(project, "src/main.cpp", "Lib", true,
		error));
	CPPUNIT_ASSERT(SetTargetMembership(project, "src/main.cpp", "Lib", true,
		error));
	CPPUNIT_ASSERT(TargetsContaining(project, "src/main.cpp")
		== (Strings{ "App", "Lib" }));
	CPPUNIT_ASSERT(project.targets[1].sources == Strings{ "src/main.cpp" });

	CPPUNIT_ASSERT(SetTargetMembership(project, "src/main.cpp", "App", false,
		error));
	CPPUNIT_ASSERT(TargetsContaining(project, "src/main.cpp")
		== Strings{ "Lib" });
	CPPUNIT_ASSERT(SetTargetMembership(project, "include/lib.h", "Lib", true,
		error));
	CPPUNIT_ASSERT(project.targets[1].headers == Strings{ "include/lib.h" });
	CPPUNIT_ASSERT(RoundTrips(project));

	CPPUNIT_ASSERT(!SetTargetMembership(project, "README", "Lib", true, error));
	CPPUNIT_ASSERT(!error.empty());
	CPPUNIT_ASSERT(!SetTargetMembership(project, "a.cpp", "Missing", true,
		error));
	CPPUNIT_ASSERT(Contains(error, "Missing"));
}


void
ProjectEditTest::TestAllFiles()
{
	Project project;
	CPPUNIT_ASSERT(AllFiles(project).empty());

	std::string error;
	CPPUNIT_ASSERT(ProjectFile::Parse(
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
	CPPUNIT_ASSERT(AllFiles(project) == (Strings{ "LICENSE", "src/main.cpp",
		"src/util.cpp", "src/detail/a.cpp", "src/detail/c.cpp",
		"src/detail/deeper/b.cpp", "README.md" }));

	CPPUNIT_ASSERT(AllFiles(SampleProject()) == Strings{ "src/main.cpp" });
}


void
ProjectEditTest::TestPlaceNewFile()
{
	Project project;
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(error, ProjectFile::Parse(
		"project Placed\n"
		"configuration Debug\n"
		"end\n"
		"target App\n"
		"\ttype application\n"
		"\tsource src/main.cpp\n"
		"\tsource src/core/Model.cpp\n"
		"\tsource src/ui/View.cpp\n"
		"\theader src/ui/View.h\n"
		"\tresource App.rdef\n"
		"end\n"
		"target Tests\n"
		"\ttype unit-test\n"
		"\tsource src/core/Model.cpp\n"
		"\tsource tests/ModelTest.cpp\n"
		"end\n"
		"file Makefile\n"
		"group Sources\n"
		"\tfile src/main.cpp\n"
		"\tgroup UI\n"
		"\t\tfile src/ui/View.cpp\n"
		"\t\tfile src/ui/View.h\n"
		"\tend\n"
		"end\n"
		"group Tests\n"
		"\tfile tests/ModelTest.cpp\n"
		"end\n", project, error));

	// The targets of the neighbours in the same directory.
	CPPUNIT_ASSERT(TargetsForNewFile(project, "tests/ViewTest.cpp")
		== Strings({ "Tests" }));
	CPPUNIT_ASSERT(TargetsForNewFile(project, "src/core/Store.h")
		== Strings({ "App", "Tests" }));
	CPPUNIT_ASSERT(TargetsForNewFile(project, "src/ui/Dialog.cpp")
		== Strings({ "App" }));
	// Up to the nearest directory with a listed file.
	CPPUNIT_ASSERT(TargetsForNewFile(project, "src/net/Socket.cpp")
		== Strings({ "App" }));
	CPPUNIT_ASSERT(TargetsForNewFile(project, "tests/unit/More.cpp")
		== Strings({ "Tests" }));
	// The resource at the top counts for files at the top.
	CPPUNIT_ASSERT(TargetsForNewFile(project, "Other.rdef")
		== Strings({ "App" }));
	// Nothing on the way, or a file that no target lists: no target.
	CPPUNIT_ASSERT(TargetsForNewFile(project, "docs/notes.md").empty());
	Project twoTargets = project;
	twoTargets.targets[0].resources.clear();
	CPPUNIT_ASSERT(TargetsForNewFile(twoTargets, "tools/gen.cpp").empty());
	// With one target there is no doubt.
	Project oneTarget = twoTargets;
	oneTarget.targets.pop_back();
	CPPUNIT_ASSERT(TargetsForNewFile(oneTarget, "tools/gen.cpp")
		== Strings({ "App" }));
	// The file itself is no neighbour.
	Project alone = oneTarget;
	alone.targets[0].sources = { "lone/Only.cpp" };
	alone.targets.push_back(project.targets[1]);
	alone.targets[1].sources.clear();
	CPPUNIT_ASSERT(TargetsForNewFile(alone, "lone/Only.cpp").empty());

	// The group of the neighbours, or of the nearest directory's.
	CPPUNIT_ASSERT(GroupForNewFile(project, "tests/ViewTest.cpp")
		== Strings({ "Tests" }));
	CPPUNIT_ASSERT(GroupForNewFile(project, "src/ui/sub/Part.cpp")
		== Strings({ "Sources", "UI" }));
	CPPUNIT_ASSERT(GroupForNewFile(project, "src/net/Socket.cpp")
		== Strings({ "Sources" }));
	CPPUNIT_ASSERT(GroupForNewFile(project, "README.md").empty());
	CPPUNIT_ASSERT(GroupForNewFile(project, "tools/gen.py").empty());
}


void
ProjectEditTest::TestKnownBuildSettings()
{
	const std::vector<BuildSettingInfo>& settings = KnownBuildSettings();
	const char* names[] = { "OPTIMIZE", "DEBUG", "DEFINES", "CFLAGS",
		"CXXFLAGS", "LDFLAGS", "LIBPATHS", "CC", "CXX" };
	const char* defaults[] = { "0", "0", "", "", "", "", "", "gcc", "g++" };
	CPPUNIT_ASSERT_EQUAL(size_t(9), settings.size());
	for (size_t i = 0; i < settings.size(); i++) {
		CPPUNIT_ASSERT_EQUAL(std::string(settings[i].name),
			std::string(names[i]));
		CPPUNIT_ASSERT_EQUAL(std::string(settings[i].defaultValue),
			std::string(defaults[i]));
		CPPUNIT_ASSERT(strlen(settings[i].description) > 0);
	}
}


void
ProjectEditTest::TestSetDependencies()
{
	Project project = SampleProject();
	std::string error;
	CPPUNIT_ASSERT_EQUAL(1, project.formatVersion);
	CPPUNIT_ASSERT_MESSAGE(error, SetDependencies(project, "App",
		{ "Lib", "Lib" }, error));
	CPPUNIT_ASSERT(project.targets.at(0).dependencies == Strings{ "Lib" });
	CPPUNIT_ASSERT_EQUAL(4, project.formatVersion);
	CPPUNIT_ASSERT(RoundTrips(project));

	// Each rejected edit leaves the project as it was.
	const Project before = project;
	CPPUNIT_ASSERT(!SetDependencies(project, "App", { "Nope" }, error));
	CPPUNIT_ASSERT_EQUAL(
		std::string("target 'App' depends on unknown target 'Nope'"), error);
	CPPUNIT_ASSERT(!SetDependencies(project, "Lib", { "Lib" }, error));
	CPPUNIT_ASSERT_EQUAL(std::string("target 'Lib' depends on itself"),
		error);
	CPPUNIT_ASSERT(!SetDependencies(project, "Lib", { "App" }, error));
	CPPUNIT_ASSERT_EQUAL(std::string("dependency cycle: App -> Lib -> App"),
		error);
	CPPUNIT_ASSERT(!SetDependencies(project, "Gone", {}, error));
	CPPUNIT_ASSERT(Contains(error, "unknown target 'Gone'"));
	CPPUNIT_ASSERT(project == before);
	CPPUNIT_ASSERT_EQUAL(4, project.formatVersion);

	CPPUNIT_ASSERT(SetDependencies(project, "App", {}, error));
	CPPUNIT_ASSERT(project.targets.at(0).dependencies.empty());
	CPPUNIT_ASSERT_EQUAL(1, project.formatVersion);
}


CppUnit::Test*
ProjectEditTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("ProjectEditTest");
	suite->addTest(new CppUnit::TestCaller<ProjectEditTest>(
		"SetDependencies", &ProjectEditTest::TestSetDependencies));
	suite->addTest(new CppUnit::TestCaller<ProjectEditTest>("FileRoles",
		&ProjectEditTest::TestFileRoles));
	suite->addTest(new CppUnit::TestCaller<ProjectEditTest>("OpensInEditor",
		&ProjectEditTest::TestOpensInEditor));
	suite->addTest(new CppUnit::TestCaller<ProjectEditTest>(
		"RelativeProjectPath", &ProjectEditTest::TestRelativeProjectPath));
	suite->addTest(new CppUnit::TestCaller<ProjectEditTest>("AddFile",
		&ProjectEditTest::TestAddFile));
	suite->addTest(new CppUnit::TestCaller<ProjectEditTest>("RemoveFile",
		&ProjectEditTest::TestRemoveFile));
	suite->addTest(new CppUnit::TestCaller<ProjectEditTest>("Groups",
		&ProjectEditTest::TestGroups));
	suite->addTest(new CppUnit::TestCaller<ProjectEditTest>("TargetMembership",
		&ProjectEditTest::TestTargetMembership));
	suite->addTest(new CppUnit::TestCaller<ProjectEditTest>("AllFiles",
		&ProjectEditTest::TestAllFiles));
	suite->addTest(new CppUnit::TestCaller<ProjectEditTest>("PlaceNewFile",
		&ProjectEditTest::TestPlaceNewFile));
	suite->addTest(new CppUnit::TestCaller<ProjectEditTest>(
		"KnownBuildSettings", &ProjectEditTest::TestKnownBuildSettings));
	return suite;
}
