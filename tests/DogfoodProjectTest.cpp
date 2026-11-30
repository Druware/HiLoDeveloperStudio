/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "DogfoodProjectTest.h"

#include <dirent.h>
#include <set>
#include <sstream>
#include <string>
#include <sys/stat.h>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "MakefileGenerator.h"
#include "ProjectFile.h"
#include "ProjectTemplates.h"
#include "TestPrinters.h"
#include "TestUtilities.h"


using namespace HiLo;
using namespace HiLoTest;


static const char* kProjectFile = "HiLo.hiloproj";
static const char* kTargetName = "HiLo";
static const char* kTestsTargetName = "CoreTests";
static const std::vector<const char*> kSourceDirectories = {
	"src/app",
	"src/core",
	"src/plugins",
	"src/plugins/issues",
	"src/plugins/patchwork",
	"src/ui",
	"third_party/ihaveissues/haiku/src/ui",
	"third_party/ihaveissues/kit/src",
	"third_party/markedly/haiku/src",
	"third_party/markedly/kit/src",
	"third_party/markedly/kit/third_party/md4c",
	"third_party/patchwork/src"
};
// The sources of the CoreTests target: the tests and what tests/Makefile
// builds them with.
static const std::vector<const char*> kTestsSourceDirectories = {
	"src/core",
	"tests",
	"third_party/ihaveissues/kit/src",
	"third_party/markedly/kit/src",
	"third_party/markedly/kit/third_party/md4c",
	"third_party/patchwork/src"
};


static void
LoadProject(Project& project)
{
	std::string error;
	bool loaded = ProjectFile::Load(SourcePath(kProjectFile), project, error);
	CPPUNIT_ASSERT_MESSAGE(error, loaded);
}


static bool
IsRegularFile(const std::string& path)
{
	struct stat status;
	return stat(path.c_str(), &status) == 0 && S_ISREG(status.st_mode);
}


static bool
HasSuffix(const std::string& text, const std::string& suffix)
{
	return text.size() >= suffix.size()
		&& text.compare(text.size() - suffix.size(), suffix.size(), suffix)
			== 0;
}


// Returns the project-relative paths of the .cpp and .c files in the given
// directories.
static std::set<std::string>
SourcesOnDisk(const std::vector<const char*>& directories)
{
	std::set<std::string> sources;
	for (const char* directory : directories) {
		DIR* dir = opendir(SourcePath(directory).c_str());
		CPPUNIT_ASSERT_MESSAGE(directory, dir != nullptr);

		while (dirent* entry = readdir(dir)) {
			std::string name = entry->d_name;
			std::string path = std::string(directory) + "/" + name;
			if ((HasSuffix(name, ".cpp") || HasSuffix(name, ".c"))
				&& IsRegularFile(SourcePath(path)))
				sources.insert(path);
		}
		closedir(dir);
	}
	return sources;
}


// Describes how a listed set of files differs from the files on disk, for
// a failure message.
static std::string
Differences(const std::set<std::string>& listed,
	const std::set<std::string>& onDisk, const std::string& where)
{
	std::string text;
	for (const std::string& path : onDisk) {
		if (listed.count(path) == 0)
			text += "not in " + where + ": " + path + "; ";
	}
	for (const std::string& path : listed) {
		if (onDisk.count(path) == 0)
			text += "not on disk: " + path + "; ";
	}
	return text;
}


static std::string
TrimTrailingWhitespace(const std::string& text)
{
	size_t end = text.find_last_not_of(" \t\r");
	return end == std::string::npos ? std::string() : text.substr(0, end + 1);
}


// Returns the files listed in the SRCS variable of the top-level Makefile:
// the lines after "SRCS = \" up to the first line without a trailing
// backslash.
static std::set<std::string>
MakefileSources()
{
	std::istringstream makefile(ReadTextFile(SourcePath("Makefile")));
	std::set<std::string> sources;
	bool inList = false;
	std::string line;
	while (std::getline(makefile, line)) {
		line = TrimTrailingWhitespace(line);
		if (!inList) {
			inList = line == "SRCS = \\";
			continue;
		}

		bool continues = !line.empty() && line.back() == '\\';
		if (continues)
			line.pop_back();
		std::istringstream words(line);
		std::string word;
		while (words >> word)
			sources.insert(word);
		if (!continues)
			break;
	}
	return sources;
}


// Returns the project-relative paths of the .cpp and .h files in tests/.
static std::set<std::string>
TestFilesOnDisk()
{
	std::set<std::string> files;
	DIR* dir = opendir(SourcePath("tests").c_str());
	CPPUNIT_ASSERT(dir != nullptr);

	while (dirent* entry = readdir(dir)) {
		std::string name = entry->d_name;
		std::string path = "tests/" + name;
		if ((HasSuffix(name, ".cpp") || HasSuffix(name, ".h"))
			&& IsRegularFile(SourcePath(path)))
			files.insert(path);
	}
	closedir(dir);
	return files;
}


DogfoodProjectTest::DogfoodProjectTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
DogfoodProjectTest::TestSerializesByteForByte()
{
	Project project;
	LoadProject(project);
	CPPUNIT_ASSERT_EQUAL(ReadTextFile(SourcePath(kProjectFile)),
		ProjectFile::Serialize(project));
}


// Every target, the application and CoreTests.
void
DogfoodProjectTest::TestTargetValidates()
{
	Project project;
	LoadProject(project);
	CPPUNIT_ASSERT(project.FindTarget(kTargetName) != nullptr);
	CPPUNIT_ASSERT(project.FindTarget(kTestsTargetName) != nullptr);

	for (const Target& target : project.targets) {
		std::string error;
		bool valid = MakefileGenerator::Validate(target, error);
		CPPUNIT_ASSERT_MESSAGE(target.name + ": " + error, valid);
		CPPUNIT_ASSERT_EQUAL(std::string(""), error);
	}
}


void
DogfoodProjectTest::TestFilesExist()
{
	Project project;
	LoadProject(project);
	CPPUNIT_ASSERT(project.FindTarget(kTargetName) != nullptr);
	CPPUNIT_ASSERT(project.FindTarget(kTestsTargetName) != nullptr);

	for (const Target& target : project.targets) {
		for (const std::vector<std::string>* list
				: { &target.sources, &target.headers, &target.resources }) {
			for (const std::string& path : *list) {
				CPPUNIT_ASSERT_MESSAGE(target.name + " lists a missing file: "
					+ path, IsRegularFile(SourcePath(path)));
			}
		}
	}
}


// The application target lists exactly the sources in kSourceDirectories,
// so no test file, and CoreTests exactly those in kTestsSourceDirectories,
// so every test file.
void
DogfoodProjectTest::TestListsEverySource()
{
	Project project;
	LoadProject(project);

	const Target* target = project.FindTarget(kTargetName);
	CPPUNIT_ASSERT(target != nullptr);

	std::set<std::string> listed(target->sources.begin(),
		target->sources.end());
	std::set<std::string> onDisk = SourcesOnDisk(kSourceDirectories);
	CPPUNIT_ASSERT_EQUAL(target->sources.size(), listed.size());
	CPPUNIT_ASSERT_MESSAGE(Differences(listed, onDisk, "the project"),
		listed == onDisk);

	const Target* tests = project.FindTarget(kTestsTargetName);
	CPPUNIT_ASSERT(tests != nullptr);
	CPPUNIT_ASSERT_EQUAL(TargetType::UnitTest, tests->type);

	listed = std::set<std::string>(tests->sources.begin(),
		tests->sources.end());
	onDisk = SourcesOnDisk(kTestsSourceDirectories);
	CPPUNIT_ASSERT_EQUAL(tests->sources.size(), listed.size());
	CPPUNIT_ASSERT_MESSAGE(Differences(listed, onDisk, kTestsTargetName),
		listed == onDisk);
}


// No test file either: SRCS lists exactly the sources in kSourceDirectories.
void
DogfoodProjectTest::TestMakefileListsEverySource()
{
	std::set<std::string> listed = MakefileSources();
	std::set<std::string> onDisk = SourcesOnDisk(kSourceDirectories);
	CPPUNIT_ASSERT(!listed.empty());
	CPPUNIT_ASSERT_MESSAGE(Differences(listed, onDisk, "Makefile SRCS"),
		listed == onDisk);
}


void
DogfoodProjectTest::TestTestsGroupListsEveryTestFile()
{
	Project project;
	LoadProject(project);

	std::set<std::string> listed;
	for (const Group& group : project.rootGroup.groups) {
		if (group.name == "Tests")
			listed.insert(group.files.begin(), group.files.end());
	}
	std::set<std::string> onDisk = TestFilesOnDisk();
	CPPUNIT_ASSERT_MESSAGE(Differences(listed, onDisk, "the Tests group"),
		listed == onDisk);
}


// tests/TestRunner.cpp is the runner HiLo generates for every
// unit-test target, not a fork of it.
void
DogfoodProjectTest::TestTestRunnerMatchesTemplate()
{
	std::string directory = FreshDirectory("dogfood-test-runner");
	CPPUNIT_ASSERT(!directory.empty());

	Project project;
	project.name = "Runner";
	project.directory = directory;
	std::string error;
	bool created = CreateUnitTestTarget(project, "Runner", error);
	CPPUNIT_ASSERT_MESSAGE(error, created);
	CPPUNIT_ASSERT_EQUAL(
		ReadTextFile(directory + "/tests/Runner/TestRunner.cpp"),
		ReadTextFile(SourcePath("tests/TestRunner.cpp")));
}


// Describes the paths a list holds more than once, for a failure message.
static std::string
Duplicates(const std::vector<std::string>& list, const std::string& where)
{
	std::string text;
	std::set<std::string> seen;
	std::set<std::string> reported;
	for (const std::string& path : list) {
		if (!seen.insert(path).second && reported.insert(path).second)
			text += where + " lists " + path + " twice; ";
	}
	return text;
}


static std::string
GroupDuplicates(const Group& group, const std::string& where)
{
	std::string text = Duplicates(group.files, where);
	for (const Group& child : group.groups) {
		text += GroupDuplicates(child,
			(where == "the root group" ? "group " : where + "/") + child.name);
	}
	return text;
}


// No target list and no group holds the same entry twice.
void
DogfoodProjectTest::TestNoDuplicateEntries()
{
	Project project;
	LoadProject(project);

	std::string text;
	for (const Target& target : project.targets) {
		const std::string where = "target " + target.name;
		text += Duplicates(target.sources, where + " sources");
		text += Duplicates(target.headers, where + " headers");
		text += Duplicates(target.resources, where + " resources");
		text += Duplicates(target.libraries, where + " libraries");
		text += Duplicates(target.includePaths, where + " includes");
	}
	text += GroupDuplicates(project.rootGroup, "the root group");
	CPPUNIT_ASSERT_MESSAGE(text, text.empty());
}


CppUnit::Test*
DogfoodProjectTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("DogfoodProjectTest");
	suite->addTest(new CppUnit::TestCaller<DogfoodProjectTest>(
		"SerializesByteForByte",
		&DogfoodProjectTest::TestSerializesByteForByte));
	suite->addTest(new CppUnit::TestCaller<DogfoodProjectTest>(
		"TargetValidates", &DogfoodProjectTest::TestTargetValidates));
	suite->addTest(new CppUnit::TestCaller<DogfoodProjectTest>("FilesExist",
		&DogfoodProjectTest::TestFilesExist));
	suite->addTest(new CppUnit::TestCaller<DogfoodProjectTest>(
		"ListsEverySource", &DogfoodProjectTest::TestListsEverySource));
	suite->addTest(new CppUnit::TestCaller<DogfoodProjectTest>(
		"MakefileListsEverySource",
		&DogfoodProjectTest::TestMakefileListsEverySource));
	suite->addTest(new CppUnit::TestCaller<DogfoodProjectTest>(
		"TestsGroupListsEveryTestFile",
		&DogfoodProjectTest::TestTestsGroupListsEveryTestFile));
	suite->addTest(new CppUnit::TestCaller<DogfoodProjectTest>(
		"TestRunnerMatchesTemplate",
		&DogfoodProjectTest::TestTestRunnerMatchesTemplate));
	suite->addTest(new CppUnit::TestCaller<DogfoodProjectTest>(
		"NoDuplicateEntries", &DogfoodProjectTest::TestNoDuplicateEntries));
	return suite;
}
