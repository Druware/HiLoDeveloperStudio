/*
 * HangTests
 * Created by HiLo Developer Studio.
 */
#ifndef HANGTESTS_TEST_H
#define HANGTESTS_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class HangTestsTest : public CppUnit::TestCase {
public:
								HangTestsTest(std::string name = "");

	virtual	void				setUp();
	virtual	void				tearDown();

			void				TestPasses();
			void				TestHangsForever();

	static	CppUnit::Test*		suite();
};


CppUnit::Test* addonTestFunc();


#endif // HANGTESTS_TEST_H
