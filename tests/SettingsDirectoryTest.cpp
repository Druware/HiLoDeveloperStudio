/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "SettingsDirectoryTest.h"

#include <algorithm>
#include <cstdio>
#include <fcntl.h>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "SettingsDirectory.h"
#include "TestUtilities.h"


using namespace HiLo;
using namespace HiLoTest;


static void
WriteFile(const std::string& path, const std::string& text, mode_t mode)
{
	FILE* file = fopen(path.c_str(), "wb");
	CPPUNIT_ASSERT_MESSAGE(path, file != nullptr);
	if (!text.empty()) {
		CPPUNIT_ASSERT_EQUAL(1u,
			(unsigned)fwrite(text.data(), text.size(), 1, file));
	}
	CPPUNIT_ASSERT_EQUAL(0, fclose(file));
	CPPUNIT_ASSERT_EQUAL(0, chmod(path.c_str(), mode));
}


static mode_t
Mode(const std::string& path)
{
	struct stat status;
	CPPUNIT_ASSERT_EQUAL_MESSAGE(path, 0, lstat(path.c_str(), &status));
	return status.st_mode;
}


static std::vector<std::string>
SortedEntries(const std::string& path)
{
	std::vector<std::string> names = DirectoryEntries(path);
	std::sort(names.begin(), names.end());
	return names;
}


// A settings directory as HaikuCode left it: the flattened settings
// message (binary), saved conversations, a nested directory and a link.
static void
MakeLegacyTree(const std::string& legacy)
{
	CPPUNIT_ASSERT_EQUAL(0, mkdir(legacy.c_str(), 0755));
	WriteFile(legacy + "/settings", std::string("1BOF\0\x01\xff", 7), 0600);
	CPPUNIT_ASSERT_EQUAL(0, mkdir((legacy + "/Conversations").c_str(),
		0700));
	WriteFile(legacy + "/Conversations/a.json", "{\"messages\":[]}\n", 0644);
	CPPUNIT_ASSERT_EQUAL(0, mkdir((legacy + "/Conversations/old").c_str(),
		0755));
	WriteFile(legacy + "/Conversations/old/b.json", "", 0644);
	CPPUNIT_ASSERT_EQUAL(0, symlink("Conversations/a.json",
		(legacy + "/latest").c_str()));
}


SettingsDirectoryTest::SettingsDirectoryTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
SettingsDirectoryTest::TestNames()
{
	CPPUNIT_ASSERT_EQUAL(std::string("HiLo"),
		std::string(kSettingsDirectoryName));
	CPPUNIT_ASSERT_EQUAL(std::string("HaikuCode"),
		std::string(kLegacySettingsDirectoryName));
	CPPUNIT_ASSERT_EQUAL(std::string("Conversations"),
		std::string(kConversationsDirectoryName));
}


void
SettingsDirectoryTest::TestCopiesLegacyTree()
{
	const std::string root = FreshDirectory("SettingsDirectoryCopies");
	CPPUNIT_ASSERT(!root.empty());
	const std::string legacy = root + "/HaikuCode";
	const std::string target = root + "/HiLo";
	MakeLegacyTree(legacy);

	bool migrated = false;
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(error, MigrateSettingsDirectory(root, migrated,
		error));
	CPPUNIT_ASSERT(migrated);
	CPPUNIT_ASSERT_EQUAL(std::string(""), error);

	// Both directories, and no temporary one left behind.
	CPPUNIT_ASSERT((std::vector<std::string>{"HaikuCode", "HiLo"}
		== SortedEntries(root)));
	CPPUNIT_ASSERT((SortedEntries(legacy) == SortedEntries(target)));
	CPPUNIT_ASSERT((SortedEntries(legacy + "/Conversations")
		== SortedEntries(target + "/Conversations")));

	CPPUNIT_ASSERT_EQUAL(std::string("1BOF\0\x01\xff", 7),
		ReadTextFile(target + "/settings"));
	CPPUNIT_ASSERT_EQUAL(std::string("{\"messages\":[]}\n"),
		ReadTextFile(target + "/Conversations/a.json"));
	CPPUNIT_ASSERT_EQUAL(std::string(""),
		ReadTextFile(target + "/Conversations/old/b.json"));
	CPPUNIT_ASSERT_EQUAL(0600u,
		(unsigned)(Mode(target + "/settings") & 07777));
	CPPUNIT_ASSERT_EQUAL(0700u,
		(unsigned)(Mode(target + "/Conversations") & 07777));
	CPPUNIT_ASSERT(S_ISDIR(Mode(target)));

	CPPUNIT_ASSERT(S_ISLNK(Mode(target + "/latest")));
	char link[64] = {};
	CPPUNIT_ASSERT(readlink((target + "/latest").c_str(), link,
		sizeof(link) - 1) > 0);
	CPPUNIT_ASSERT_EQUAL(std::string("Conversations/a.json"),
		std::string(link));

	// The legacy tree is as it was.
	CPPUNIT_ASSERT_EQUAL(std::string("1BOF\0\x01\xff", 7),
		ReadTextFile(legacy + "/settings"));
	CPPUNIT_ASSERT_EQUAL(std::string("{\"messages\":[]}\n"),
		ReadTextFile(legacy + "/Conversations/a.json"));

	// A second start copies nothing again.
	WriteFile(target + "/settings", "changed", 0600);
	CPPUNIT_ASSERT(MigrateSettingsDirectory(root, migrated, error));
	CPPUNIT_ASSERT(!migrated);
	CPPUNIT_ASSERT_EQUAL(std::string("changed"),
		ReadTextFile(target + "/settings"));
}


void
SettingsDirectoryTest::TestKeepsExistingDirectory()
{
	const std::string root = FreshDirectory("SettingsDirectoryKeeps");
	CPPUNIT_ASSERT(!root.empty());
	MakeLegacyTree(root + "/HaikuCode");
	CPPUNIT_ASSERT_EQUAL(0, mkdir((root + "/HiLo").c_str(), 0755));
	WriteFile(root + "/HiLo/settings", "mine", 0600);

	bool migrated = true;
	std::string error;
	CPPUNIT_ASSERT(MigrateSettingsDirectory(root, migrated, error));
	CPPUNIT_ASSERT(!migrated);
	CPPUNIT_ASSERT((std::vector<std::string>{"settings"}
		== SortedEntries(root + "/HiLo")));
	CPPUNIT_ASSERT_EQUAL(std::string("mine"),
		ReadTextFile(root + "/HiLo/settings"));
}


void
SettingsDirectoryTest::TestNothingToCopy()
{
	const std::string root = FreshDirectory("SettingsDirectoryNothing");
	CPPUNIT_ASSERT(!root.empty());

	bool migrated = true;
	std::string error;
	CPPUNIT_ASSERT(MigrateSettingsDirectory(root, migrated, error));
	CPPUNIT_ASSERT(!migrated);
	CPPUNIT_ASSERT(DirectoryEntries(root).empty());

	// A file named like the legacy directory is no settings directory.
	WriteFile(root + "/HaikuCode", "not a directory", 0644);
	CPPUNIT_ASSERT(MigrateSettingsDirectory(root, migrated, error));
	CPPUNIT_ASSERT(!migrated);
	CPPUNIT_ASSERT((std::vector<std::string>{"HaikuCode"}
		== SortedEntries(root)));

	// Nor is there anything to do in a root that does not exist.
	CPPUNIT_ASSERT(MigrateSettingsDirectory(root + "/missing", migrated,
		error));
	CPPUNIT_ASSERT(!migrated);
}


// A legacy directory that is a link is copied from where it leads; the copy
// is a directory of its own.
void
SettingsDirectoryTest::TestLegacyLink()
{
	const std::string root = FreshDirectory("SettingsDirectoryLink");
	CPPUNIT_ASSERT(!root.empty());
	MakeLegacyTree(root + "/elsewhere");
	CPPUNIT_ASSERT_EQUAL(0, symlink((root + "/elsewhere").c_str(),
		(root + "/HaikuCode").c_str()));

	bool migrated = false;
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(error, MigrateSettingsDirectory(root, migrated,
		error));
	CPPUNIT_ASSERT(migrated);
	CPPUNIT_ASSERT(S_ISDIR(Mode(root + "/HiLo")));
	CPPUNIT_ASSERT_EQUAL(std::string("1BOF\0\x01\xff", 7),
		ReadTextFile(root + "/HiLo/settings"));

	WriteFile(root + "/HiLo/settings", "changed", 0600);
	CPPUNIT_ASSERT_EQUAL(std::string("1BOF\0\x01\xff", 7),
		ReadTextFile(root + "/elsewhere/settings"));
}


// A file that cannot be read stops the copy: there is no HiLo directory
// and no temporary one afterwards, so that the next start tries again.
void
SettingsDirectoryTest::TestFailedCopyLeavesNothing()
{
	const std::string root = FreshDirectory("SettingsDirectoryFails");
	CPPUNIT_ASSERT(!root.empty());
	const std::string legacy = root + "/HaikuCode";
	MakeLegacyTree(legacy);
	WriteFile(legacy + "/Conversations/old/locked.json", "{}", 0000);

	// Permissions do not hold for root, as on Haiku; then there is no
	// failure to provoke this way.
	int probe = open((legacy + "/Conversations/old/locked.json").c_str(),
		O_RDONLY);
	if (probe >= 0) {
		close(probe);
		chmod((legacy + "/Conversations/old/locked.json").c_str(), 0644);
		return;
	}

	bool migrated = true;
	std::string error;
	CPPUNIT_ASSERT(!MigrateSettingsDirectory(root, migrated, error));
	CPPUNIT_ASSERT(!migrated);
	CPPUNIT_ASSERT_MESSAGE(error, Contains(error, "locked.json"));
	CPPUNIT_ASSERT((std::vector<std::string>{"HaikuCode"}
		== SortedEntries(root)));

	chmod((legacy + "/Conversations/old/locked.json").c_str(), 0644);
}


CppUnit::Test*
SettingsDirectoryTest::suite()
{
	CppUnit::TestSuite* suite
		= new CppUnit::TestSuite("SettingsDirectoryTest");
	suite->addTest(new CppUnit::TestCaller<SettingsDirectoryTest>("Names",
		&SettingsDirectoryTest::TestNames));
	suite->addTest(new CppUnit::TestCaller<SettingsDirectoryTest>(
		"CopiesLegacyTree", &SettingsDirectoryTest::TestCopiesLegacyTree));
	suite->addTest(new CppUnit::TestCaller<SettingsDirectoryTest>(
		"KeepsExistingDirectory",
		&SettingsDirectoryTest::TestKeepsExistingDirectory));
	suite->addTest(new CppUnit::TestCaller<SettingsDirectoryTest>(
		"NothingToCopy", &SettingsDirectoryTest::TestNothingToCopy));
	suite->addTest(new CppUnit::TestCaller<SettingsDirectoryTest>(
		"LegacyLink", &SettingsDirectoryTest::TestLegacyLink));
	suite->addTest(new CppUnit::TestCaller<SettingsDirectoryTest>(
		"FailedCopyLeavesNothing",
		&SettingsDirectoryTest::TestFailedCopyLeavesNothing));
	return suite;
}
