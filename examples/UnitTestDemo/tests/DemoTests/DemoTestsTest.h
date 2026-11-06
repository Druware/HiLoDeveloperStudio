/*
 * DemoTests
 * Created by HiLo Developer Studio.
 */
#ifndef DEMOTESTS_TEST_H
#define DEMOTESTS_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class DemoTestsTest : public CppUnit::TestCase {
public:
								DemoTestsTest(std::string name = "");

	virtual	void				setUp();
	virtual	void				tearDown();

			void				TestPasses();
			void				TestFails();
			void				TestCrashes();
			void				TestPassesToo();

	static	CppUnit::Test*		suite();
};


CppUnit::Test* addonTestFunc();


#endif // DEMOTESTS_TEST_H
