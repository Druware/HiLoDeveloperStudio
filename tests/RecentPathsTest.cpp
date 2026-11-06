/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "RecentPathsTest.h"

#include <set>
#include <string>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "RecentPaths.h"


using namespace HiLo;


typedef std::vector<std::string> Paths;


RecentPathsTest::RecentPathsTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
RecentPathsTest::TestAddToEmpty()
{
	CPPUNIT_ASSERT(Paths({ "/p/App.hiloproj" })
		== AddRecentPath(Paths(), "/p/App.hiloproj"));
}


void
RecentPathsTest::TestMostRecentFirst()
{
	Paths paths;
	paths = AddRecentPath(paths, "/a/A.hiloproj");
	paths = AddRecentPath(paths, "/b/notes.md");
	paths = AddRecentPath(paths, "/c/C.hiloproj");
	CPPUNIT_ASSERT(Paths({ "/c/C.hiloproj", "/b/notes.md", "/a/A.hiloproj" })
		== paths);
}


// Opening an entry again, as reopening the last project at launch does,
// moves it to the front instead of adding it twice.
void
RecentPathsTest::TestReopenMovesToFront()
{
	const Paths paths = { "/c/C.hiloproj", "/b/notes.md", "/a/A.hiloproj" };
	CPPUNIT_ASSERT(Paths({ "/a/A.hiloproj", "/c/C.hiloproj", "/b/notes.md" })
		== AddRecentPath(paths, "/a/A.hiloproj"));
	CPPUNIT_ASSERT(paths == AddRecentPath(paths, "/c/C.hiloproj"));
}


void
RecentPathsTest::TestCapped()
{
	Paths paths;
	for (int i = 0; i < 12; i++)
		paths = AddRecentPath(paths, "/p/" + std::to_string(i));
	CPPUNIT_ASSERT_EQUAL(kMaxRecentPaths, paths.size());
	CPPUNIT_ASSERT_EQUAL(std::string("/p/11"), paths.front());
	CPPUNIT_ASSERT_EQUAL(std::string("/p/2"), paths.back());

	CPPUNIT_ASSERT(Paths({ "/n", "/a" })
		== AddRecentPath(Paths({ "/a", "/b", "/c" }), "/n", 2));
	CPPUNIT_ASSERT(Paths({ "/c", "/a" })
		== AddRecentPath(Paths({ "/a", "/b", "/c" }), "/c", 2));
}


void
RecentPathsTest::TestEmptyPathIgnored()
{
	const Paths paths = { "/a", "/b" };
	CPPUNIT_ASSERT(paths == AddRecentPath(paths, ""));
}


// A settings file written by hand or by an older build.
void
RecentPathsTest::TestTidy()
{
	CPPUNIT_ASSERT(Paths({ "/a", "/b", "/c" })
		== TidyRecentPaths(Paths({ "/a", "", "/b", "/a", "/c", "/b" })));
	CPPUNIT_ASSERT(Paths({ "/a", "/b" })
		== TidyRecentPaths(Paths({ "/a", "/b", "/c" }), 2));
	CPPUNIT_ASSERT(TidyRecentPaths(Paths()).empty());
}


void
RecentPathsTest::TestExisting()
{
	const std::set<std::string> present = { "/a", "/c" };
	RecentPathExists exists = [&present](const std::string& path) {
		return present.count(path) > 0;
	};
	CPPUNIT_ASSERT(Paths({ "/a", "/c" })
		== ExistingRecentPaths(Paths({ "/a", "/b", "/c", "/d" }), exists));
	CPPUNIT_ASSERT(ExistingRecentPaths(Paths({ "/b" }), exists).empty());
}


void
RecentPathsTest::TestLabels()
{
	CPPUNIT_ASSERT(Paths({ "App.hiloproj", "notes.md", "root.md", "bare" })
		== RecentPathLabels(Paths({ "/boot/home/App/App.hiloproj",
			"/boot/home/notes.md", "/root.md", "bare" })));
	CPPUNIT_ASSERT(RecentPathLabels(Paths()).empty());
}


// Two checkouts of the same project.
void
RecentPathsTest::TestLabelsSameName()
{
	CPPUNIT_ASSERT(Paths({
			"HiLo.hiloproj \xE2\x80\x93 /boot/home/repos/HiLo",
			"notes.md",
			"HiLo.hiloproj \xE2\x80\x93 /boot/home/wip/HiLo",
			"x.md \xE2\x80\x93 /",
			"x.md \xE2\x80\x93 /x" })
		== RecentPathLabels(Paths({
			"/boot/home/repos/HiLo/HiLo.hiloproj",
			"/boot/home/notes.md",
			"/boot/home/wip/HiLo/HiLo.hiloproj",
			"/x.md", "/x/x.md" })));
}


/*static*/ CppUnit::Test*
RecentPathsTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("RecentPathsTest");
	suite->addTest(new CppUnit::TestCaller<RecentPathsTest>("AddToEmpty",
		&RecentPathsTest::TestAddToEmpty));
	suite->addTest(new CppUnit::TestCaller<RecentPathsTest>(
		"MostRecentFirst", &RecentPathsTest::TestMostRecentFirst));
	suite->addTest(new CppUnit::TestCaller<RecentPathsTest>(
		"ReopenMovesToFront", &RecentPathsTest::TestReopenMovesToFront));
	suite->addTest(new CppUnit::TestCaller<RecentPathsTest>("Capped",
		&RecentPathsTest::TestCapped));
	suite->addTest(new CppUnit::TestCaller<RecentPathsTest>(
		"EmptyPathIgnored", &RecentPathsTest::TestEmptyPathIgnored));
	suite->addTest(new CppUnit::TestCaller<RecentPathsTest>("Tidy",
		&RecentPathsTest::TestTidy));
	suite->addTest(new CppUnit::TestCaller<RecentPathsTest>("Existing",
		&RecentPathsTest::TestExisting));
	suite->addTest(new CppUnit::TestCaller<RecentPathsTest>("Labels",
		&RecentPathsTest::TestLabels));
	suite->addTest(new CppUnit::TestCaller<RecentPathsTest>(
		"LabelsSameName", &RecentPathsTest::TestLabelsSameName));
	return suite;
}
