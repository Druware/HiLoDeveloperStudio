/*
 * DemoTests
 * Created by HiLo Developer Studio.
 */


#include "DemoTestsTest.h"

#include <cstddef>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>


// Read through a volatile so the compiler cannot prove the pointer is NULL
// and drop or rewrite the store in TestCrashes().
static int* volatile sNullPointer = NULL;


static volatile int*
NullPointer()
{
	return sNullPointer;
}


DemoTestsTest::DemoTestsTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
DemoTestsTest::setUp()
{
}


void
DemoTestsTest::tearDown()
{
}


void
DemoTestsTest::TestPasses()
{
	CPPUNIT_ASSERT_EQUAL(4, 2 + 2);
}


void
DemoTestsTest::TestFails()
{
	CPPUNIT_ASSERT_EQUAL_MESSAGE("this test fails on purpose", 5, 2 + 2);
}


// Writes through a NULL pointer: the runner process dies with a
// segmentation fault, which the Tests navigator reports as an ERROR.
void
DemoTestsTest::TestCrashes()
{
	volatile int* pointer = NullPointer();
	*pointer = 42;
}


void
DemoTestsTest::TestPassesToo()
{
	CPPUNIT_ASSERT(true);
}


CppUnit::Test*
DemoTestsTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("DemoTestsTest");
	suite->addTest(new CppUnit::TestCaller<DemoTestsTest>("Passes",
		&DemoTestsTest::TestPasses));
	suite->addTest(new CppUnit::TestCaller<DemoTestsTest>("Fails",
		&DemoTestsTest::TestFails));
	suite->addTest(new CppUnit::TestCaller<DemoTestsTest>("Crashes",
		&DemoTestsTest::TestCrashes));
	suite->addTest(new CppUnit::TestCaller<DemoTestsTest>("PassesToo",
		&DemoTestsTest::TestPassesToo));
	return suite;
}


// The root suite. TestRunner.cpp runs it; the same sources also build as a
// Haiku test add-on.
CppUnit::Test*
addonTestFunc()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("DemoTests");
	suite->addTest(DemoTestsTest::suite());
	return suite;
}
