/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include <dirent.h>
#include <iostream>
#include <set>
#include <sstream>
#include <string>
#include <sys/stat.h>
#include <vector>

#include "MakefileGenerator.h"
#include "ProjectFile.h"
#include "TestHarness.h"
#include "TestUtilities.h"


using namespace HaikuCode;
using namespace HaikuCodeTest;


static const char* kProjectFile = "HaikuCode.hcproj";
static const char* kTargetName = "HaikuCode";
static const char* kSourceDirectories[] = {
	"src/app",
	"src/core",
	"src/ui",
	"third_party/markedly/haiku/src",
	"third_party/markedly/kit/src",
	"third_party/markedly/kit/third_party/md4c"
};


static bool
LoadProject(Project& project)
{
	std::string error;
	bool loaded = ProjectFile::Load(SourcePath(kProjectFile), project, error);
	if (!loaded)
		std::cout << "      error was: " << error << std::endl;
	return loaded;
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


// Returns the project-relative paths of the .cpp and .c files in the source
// directories.
static std::set<std::string>
SourcesOnDisk()
{
	std::set<std::string> sources;
	for (const char* directory : kSourceDirectories) {
		DIR* dir = opendir(SourcePath(directory).c_str());
		EXPECT_TRUE(dir != nullptr);
		if (dir == nullptr)
			continue;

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
	EXPECT_TRUE(dir != nullptr);
	if (dir == nullptr)
		return files;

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


TEST(DogfoodProjectSerializesByteForByte)
{
	Project project;
	EXPECT_TRUE(LoadProject(project));
	EXPECT_STREQ(ProjectFile::Serialize(project),
		ReadTextFile(SourcePath(kProjectFile)));
}


TEST(DogfoodProjectTargetValidates)
{
	Project project;
	EXPECT_TRUE(LoadProject(project));

	const Target* target = project.FindTarget(kTargetName);
	EXPECT_TRUE(target != nullptr);
	if (target == nullptr)
		return;

	std::string error;
	EXPECT_TRUE(MakefileGenerator::Validate(*target, error));
	EXPECT_STREQ(error, "");
}


TEST(DogfoodProjectFilesExist)
{
	Project project;
	EXPECT_TRUE(LoadProject(project));

	const Target* target = project.FindTarget(kTargetName);
	EXPECT_TRUE(target != nullptr);
	if (target == nullptr)
		return;

	for (const std::vector<std::string>* list
			: { &target->sources, &target->headers, &target->resources }) {
		for (const std::string& path : *list) {
			EXPECT_TRUE(IsRegularFile(SourcePath(path)));
			if (!IsRegularFile(SourcePath(path)))
				std::cout << "      missing: " << path << std::endl;
		}
	}
}


TEST(DogfoodProjectListsEverySource)
{
	Project project;
	EXPECT_TRUE(LoadProject(project));

	const Target* target = project.FindTarget(kTargetName);
	EXPECT_TRUE(target != nullptr);
	if (target == nullptr)
		return;

	std::set<std::string> listed(target->sources.begin(),
		target->sources.end());
	std::set<std::string> onDisk = SourcesOnDisk();
	EXPECT_EQ(listed.size(), target->sources.size());
	EXPECT_TRUE(listed == onDisk);

	for (const std::string& path : onDisk) {
		if (listed.count(path) == 0)
			std::cout << "      not in the project: " << path << std::endl;
	}
	for (const std::string& path : listed) {
		if (onDisk.count(path) == 0)
			std::cout << "      not on disk: " << path << std::endl;
	}
}


TEST(DogfoodMakefileListsEverySource)
{
	std::set<std::string> listed = MakefileSources();
	std::set<std::string> onDisk = SourcesOnDisk();
	EXPECT_FALSE(listed.empty());
	EXPECT_TRUE(listed == onDisk);

	for (const std::string& path : onDisk) {
		if (listed.count(path) == 0)
			std::cout << "      not in Makefile SRCS: " << path << std::endl;
	}
	for (const std::string& path : listed) {
		if (onDisk.count(path) == 0)
			std::cout << "      not on disk: " << path << std::endl;
	}
}


TEST(DogfoodProjectTestsGroupListsEveryTestFile)
{
	Project project;
	EXPECT_TRUE(LoadProject(project));

	std::set<std::string> listed;
	for (const Group& group : project.rootGroup.groups) {
		if (group.name == "Tests")
			listed.insert(group.files.begin(), group.files.end());
	}
	std::set<std::string> onDisk = TestFilesOnDisk();
	EXPECT_TRUE(listed == onDisk);

	for (const std::string& path : onDisk) {
		if (listed.count(path) == 0)
			std::cout << "      not in the Tests group: " << path << std::endl;
	}
	for (const std::string& path : listed) {
		if (onDisk.count(path) == 0)
			std::cout << "      not on disk: " << path << std::endl;
	}
}
