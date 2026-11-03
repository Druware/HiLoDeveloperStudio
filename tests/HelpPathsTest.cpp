/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "HelpPathsTest.h"

#include <string>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "HelpPaths.h"


using namespace HaikuCode;


typedef std::vector<std::string> Paths;


HelpPathsTest::HelpPathsTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


// The directories find_directory() returns on Haiku and a binary in a
// source checkout.
void
HelpPathsTest::TestOrder()
{
	const Paths expected = {
		"/boot/system/documentation/packages/haikucode/user-guide.md",
		"/boot/home/config/non-packaged/documentation/haikucode/"
			"user-guide.md",
		"/boot/home/HaikuCode/objects.x86_64-cc13-debug/../docs/"
			"user-guide.md",
		"/boot/home/HaikuCode/objects.x86_64-cc13-debug/docs/user-guide.md"
	};
	CPPUNIT_ASSERT(expected == HelpSearchPaths("/boot/system/documentation",
		"/boot/home/config/non-packaged/documentation",
		"/boot/home/HaikuCode/objects.x86_64-cc13-debug"));
}


void
HelpPathsTest::TestSkipsEmptyArguments()
{
	CPPUNIT_ASSERT(Paths({ "/u/haikucode/user-guide.md",
			"/e/../docs/user-guide.md", "/e/docs/user-guide.md" })
		== HelpSearchPaths("", "/u", "/e"));
	CPPUNIT_ASSERT(Paths({ "/s/packages/haikucode/user-guide.md",
			"/e/../docs/user-guide.md", "/e/docs/user-guide.md" })
		== HelpSearchPaths("/s", "", "/e"));
	CPPUNIT_ASSERT(Paths({ "/s/packages/haikucode/user-guide.md",
			"/u/haikucode/user-guide.md" })
		== HelpSearchPaths("/s", "/u", ""));
}


void
HelpPathsTest::TestAllEmpty()
{
	CPPUNIT_ASSERT(HelpSearchPaths("", "", "").empty());
}


// No doubled slash, as for the root directory.
void
HelpPathsTest::TestTrailingSlash()
{
	CPPUNIT_ASSERT(Paths({ "/s/packages/haikucode/user-guide.md",
			"/u/haikucode/user-guide.md", "/../docs/user-guide.md",
			"/docs/user-guide.md" })
		== HelpSearchPaths("/s/", "/u/", "/"));
}


// A path that two arguments lead to is tried once, where it first appears.
void
HelpPathsTest::TestNoDuplicates()
{
	CPPUNIT_ASSERT(Paths({ "/s/packages/haikucode/user-guide.md",
			"/e/../docs/user-guide.md", "/e/docs/user-guide.md" })
		== HelpSearchPaths("/s", "/s/packages", "/e"));
}


CppUnit::Test*
HelpPathsTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("HelpPathsTest");
	suite->addTest(new CppUnit::TestCaller<HelpPathsTest>("Order",
		&HelpPathsTest::TestOrder));
	suite->addTest(new CppUnit::TestCaller<HelpPathsTest>(
		"SkipsEmptyArguments", &HelpPathsTest::TestSkipsEmptyArguments));
	suite->addTest(new CppUnit::TestCaller<HelpPathsTest>("AllEmpty",
		&HelpPathsTest::TestAllEmpty));
	suite->addTest(new CppUnit::TestCaller<HelpPathsTest>("TrailingSlash",
		&HelpPathsTest::TestTrailingSlash));
	suite->addTest(new CppUnit::TestCaller<HelpPathsTest>("NoDuplicates",
		&HelpPathsTest::TestNoDuplicates));
	return suite;
}
