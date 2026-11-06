/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "GitChangesTest.h"

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <limits.h>
#include <stdlib.h>
#include <string>
#include <unistd.h>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "GitChanges.h"
#include "ProcessRunner.h"
#include "TestUtilities.h"


using namespace HiLo;
using namespace HiLoTest;


typedef std::vector<std::string> Strings;


static std::string
FindOnPath(const char* name)
{
	const char* path = getenv("PATH");
	if (path == nullptr)
		return std::string();

	std::string directories = path;
	size_t start = 0;
	while (start <= directories.size()) {
		size_t end = directories.find(':', start);
		if (end == std::string::npos)
			end = directories.size();
		std::string directory = directories.substr(start, end - start);
		std::string candidate = (directory.empty() ? "." : directory) + "/"
			+ name;
		if (access(candidate.c_str(), X_OK) == 0)
			return candidate;
		start = end + 1;
	}
	return std::string();
}


// The path with every symbolic link resolved, or the path itself when it
// cannot be: macOS reaches its temporary directories through /private.
static std::string
RealPath(const std::string& path)
{
	char resolved[PATH_MAX];
	if (realpath(path.c_str(), resolved) == nullptr)
		return path;
	return resolved;
}


// Runs the command to its end, collecting its output lines.
static int
Run(const Command& command, Strings& lines)
{
	lines.clear();
	ProcessRunner runner;
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(error, runner.Start(command, error));
	return runner.Wait([&lines](const std::string& line) {
		lines.push_back(line);
	});
}


static void
AssertParses(const std::string& output, const std::string& root,
	const std::string& prefix)
{
	std::string parsedRoot = "unset";
	std::string parsedPrefix = "unset";
	CPPUNIT_ASSERT_MESSAGE(output,
		ParseGitFileInfo(output, parsedRoot, parsedPrefix));
	CPPUNIT_ASSERT_EQUAL(root, parsedRoot);
	CPPUNIT_ASSERT_EQUAL(prefix, parsedPrefix);
}


GitChangesTest::GitChangesTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
GitChangesTest::TestCommands()
{
	Command info = GitFileInfoCommand("/repo/sub");
	CPPUNIT_ASSERT_EQUAL(std::string("/repo/sub"), info.workingDirectory);
	CPPUNIT_ASSERT(info.arguments
		== Strings({"git", "rev-parse", "--show-toplevel", "--show-prefix"}));

	Command show = GitShowHeadCommand("/repo", "sub/b.txt");
	CPPUNIT_ASSERT_EQUAL(std::string("/repo"), show.workingDirectory);
	CPPUNIT_ASSERT(show.arguments
		== Strings({"git", "show", "HEAD:sub/b.txt"}));
}


void
GitChangesTest::TestParseFileInfo()
{
	AssertParses("/repo\nsub/dir/\n", "/repo", "sub/dir/");
	AssertParses("/repo\n\n", "/repo", "");
	AssertParses("/repo\n", "/repo", "");
	AssertParses("/repo\r\nsub/\r\n", "/repo", "sub/");

	std::string root;
	std::string prefix;
	CPPUNIT_ASSERT(!ParseGitFileInfo("", root, prefix));
	CPPUNIT_ASSERT(!ParseGitFileInfo("\n", root, prefix));
}


void
GitChangesTest::TestWithGit()
{
	if (FindOnPath("git").empty()) {
		// Not indented, so that the runner's reader does not take it for a
		// failure detail of the test before.
		std::cout << "note: git is not on the PATH, skipping the git "
			"changes integration test" << std::endl;
		return;
	}

	std::string directory = FreshDirectory("git-changes");
	CPPUNIT_ASSERT(!directory.empty());
	std::string quoted = "'" + directory + "'";
	CPPUNIT_ASSERT_EQUAL(0, std::system(("mkdir " + quoted + "/sub").c_str()));
	std::ofstream(directory + "/a.txt") << "one\ntwo\n";
	std::ofstream(directory + "/sub/b.txt") << "x\ny\nz\n";

	// Signing is turned off in case the user's configuration asks for it.
	std::string setup = "cd " + quoted + " && git init -q"
		" && git add a.txt sub/b.txt"
		" && git -c user.name=t -c user.email=t@example.com"
		" -c commit.gpgsign=false commit -q -m initial";
	CPPUNIT_ASSERT_EQUAL(0, std::system(setup.c_str()));

	Strings lines;
	CPPUNIT_ASSERT_EQUAL(0, Run(GitFileInfoCommand(directory + "/sub"),
		lines));
	std::string output;
	for (const std::string& line : lines)
		output += line + "\n";
	std::string root;
	std::string prefix;
	CPPUNIT_ASSERT_MESSAGE(output, ParseGitFileInfo(output, root, prefix));
	CPPUNIT_ASSERT_EQUAL(RealPath(directory), RealPath(root));
	CPPUNIT_ASSERT_EQUAL(std::string("sub/"), prefix);

	CPPUNIT_ASSERT_EQUAL(0, Run(GitShowHeadCommand(root, prefix + "b.txt"),
		lines));
	CPPUNIT_ASSERT(lines == Strings({"x", "y", "z"}));

	CPPUNIT_ASSERT_EQUAL(128, Run(GitShowHeadCommand(root, "missing.txt"),
		lines));
}


CppUnit::Test*
GitChangesTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("GitChangesTest");
	suite->addTest(new CppUnit::TestCaller<GitChangesTest>("Commands",
		&GitChangesTest::TestCommands));
	suite->addTest(new CppUnit::TestCaller<GitChangesTest>("ParseFileInfo",
		&GitChangesTest::TestParseFileInfo));
	suite->addTest(new CppUnit::TestCaller<GitChangesTest>("WithGit",
		&GitChangesTest::TestWithGit));
	return suite;
}
