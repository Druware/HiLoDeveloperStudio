/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "CompareCommandsTest.h"

#include <cstdlib>
#include <fstream>
#include <string>
#include <sys/stat.h>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "CompareCommands.h"
#include "TestUtilities.h"


using namespace HiLo;
using namespace HiLoTest;


typedef std::vector<std::string> Arguments;


static void
WriteBytes(const std::string& path, const std::string& bytes)
{
	std::ofstream(path, std::ios::binary) << bytes;
}


static bool
Exists(const std::string& path)
{
	struct stat status;
	return stat(path.c_str(), &status) == 0;
}


// A repository with "dir/it's here.txt" committed as committed, then
// changed in the work tree; returns its root, or "" when git failed.
static std::string
MakeRepository(const std::string& name, const std::string& committed)
{
	const std::string root = FreshDirectory(name);
	if (root.empty())
		return root;
	if (system(("mkdir '" + root + "/dir'").c_str()) != 0)
		return std::string();
	const std::string file = root + "/dir/it's here.txt";
	WriteBytes(file, committed);
	const std::string git = "git -C '" + root + "' -c core.autocrlf=false"
		" -c user.name=Test -c user.email=test@example.com ";
	if (system((git + "init -q").c_str()) != 0
		|| system((git + "add -A").c_str()) != 0
		|| system((git + "commit -q -m initial").c_str()) != 0)
		return std::string();
	WriteBytes(file, "changed\n");
	return root;
}


CompareCommandsTest::CompareCommandsTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
CompareCommandsTest::TestPatchArguments()
{
	CPPUNIT_ASSERT(DiffPatchArguments("/l", "/r", "", "")
		== Arguments({"diff", "-u", "--", "/l", "/r"}));
	CPPUNIT_ASSERT(DiffPatchArguments("/tmp/x@HEAD", "/repo/src/x.cpp",
			GitPatchLabel("src/x.cpp", true),
			GitPatchLabel("src/x.cpp", false))
		== Arguments({"diff", "-u", "--label", "a/src/x.cpp", "--label",
			"b/src/x.cpp", "--", "/tmp/x@HEAD", "/repo/src/x.cpp"}));
	CPPUNIT_ASSERT(ApplyPatchArguments("/a b/t.txt", "/p.patch")
		== Arguments({"patch", "-N", "/a b/t.txt", "/p.patch"}));
}


// The headers name the file as git would, not the temporary file.
void
CompareCommandsTest::TestLabelledPatchNamesTheFile()
{
	const std::string dir = FreshDirectory("CompareCommandsLabels");
	CPPUNIT_ASSERT(!dir.empty());
	WriteBytes(dir + "/x@HEAD", "one\ntwo\n");
	WriteBytes(dir + "/x.cpp", "one\n2\n");

	std::string out;
	std::string err;
	CPPUNIT_ASSERT_EQUAL(1, RunArguments(DiffPatchArguments(dir + "/x@HEAD",
		dir + "/x.cpp", "a/src/x.cpp", "b/src/x.cpp"), out, err));
	CPPUNIT_ASSERT_EQUAL(0, (int)out.find("--- a/src/x.cpp\n+++ b/src/x.cpp\n"));
	CPPUNIT_ASSERT(Contains(out, "-two\n+2\n"));
	CPPUNIT_ASSERT(!Contains(out, "@HEAD"));
}


// CRLF and a missing final newline survive, which line-wise output would
// lose; the file goes with its directory.
void
CompareCommandsTest::TestWritesHeadFileByteForByte()
{
	const std::string committed = "a\r\nb\r\nno newline";
	const std::string root = MakeRepository("CompareCommandsHead", committed);
	CPPUNIT_ASSERT(!root.empty());
	const std::string temp = FreshDirectory("CompareCommandsTemp");
	CPPUNIT_ASSERT(!temp.empty());

	std::string error;
	const std::string file = WriteGitHeadFile(root, "dir/it's here.txt",
		temp, error);
	CPPUNIT_ASSERT_MESSAGE(error, !file.empty());
	CPPUNIT_ASSERT_EQUAL(std::string("it's here.txt@HEAD"),
		file.substr(file.rfind('/') + 1));
	CPPUNIT_ASSERT_EQUAL(0, (int)file.find(temp + "/hilo-compare-"));
	CPPUNIT_ASSERT_EQUAL(committed, ReadTextFile(file));

	const std::string directory = file.substr(0, file.rfind('/'));
	RemoveGitHeadFile(file);
	CPPUNIT_ASSERT(!Exists(file));
	CPPUNIT_ASSERT(!Exists(directory));
}


void
CompareCommandsTest::TestHeadFileOfUntrackedPathFails()
{
	const std::string root = MakeRepository("CompareCommandsUntracked",
		"x\n");
	CPPUNIT_ASSERT(!root.empty());
	const std::string temp = FreshDirectory("CompareCommandsTemp2");
	CPPUNIT_ASSERT(!temp.empty());

	std::string error;
	CPPUNIT_ASSERT(WriteGitHeadFile(root, "dir/missing.txt", temp, error)
		.empty());
	CPPUNIT_ASSERT(!error.empty());
	CPPUNIT_ASSERT(DirectoryEntries(temp).empty());
}


CppUnit::Test*
CompareCommandsTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("CompareCommandsTest");
	suite->addTest(new CppUnit::TestCaller<CompareCommandsTest>(
		"PatchArguments", &CompareCommandsTest::TestPatchArguments));
	suite->addTest(new CppUnit::TestCaller<CompareCommandsTest>(
		"LabelledPatchNamesTheFile",
		&CompareCommandsTest::TestLabelledPatchNamesTheFile));
	suite->addTest(new CppUnit::TestCaller<CompareCommandsTest>(
		"WritesHeadFileByteForByte",
		&CompareCommandsTest::TestWritesHeadFileByteForByte));
	suite->addTest(new CppUnit::TestCaller<CompareCommandsTest>(
		"HeadFileOfUntrackedPathFails",
		&CompareCommandsTest::TestHeadFileOfUntrackedPathFails));
	return suite;
}
