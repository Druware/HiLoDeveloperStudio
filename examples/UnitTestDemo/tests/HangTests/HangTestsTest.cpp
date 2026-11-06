/*
 * HangTests
 * Created by HiLo Developer Studio.
 */


#include "HangTestsTest.h"

#include <chrono>
#include <csignal>
#include <thread>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>


HangTestsTest::HangTestsTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
HangTestsTest::setUp()
{
}


void
HangTestsTest::tearDown()
{
}


void
HangTestsTest::TestPasses()
{
	CPPUNIT_ASSERT_EQUAL(4, 2 + 2);
}


// Never returns: the run only ends when it is stopped. It sleeps instead of
// spinning so it does not burn CPU while it waits.
void
HangTestsTest::TestHangsForever()
{
	// Ignores SIGTERM so that Stop has to escalate to SIGKILL.
	signal(SIGTERM, SIG_IGN);
	while (true)
		std::this_thread::sleep_for(std::chrono::milliseconds(100));
}


CppUnit::Test*
HangTestsTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("HangTestsTest");
	suite->addTest(new CppUnit::TestCaller<HangTestsTest>("Passes",
		&HangTestsTest::TestPasses));
	suite->addTest(new CppUnit::TestCaller<HangTestsTest>("HangsForever",
		&HangTestsTest::TestHangsForever));
	return suite;
}


// The root suite. TestRunner.cpp runs it; the same sources also build as a
// Haiku test add-on.
CppUnit::Test*
addonTestFunc()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("HangTests");
	suite->addTest(HangTestsTest::suite());
	return suite;
}
