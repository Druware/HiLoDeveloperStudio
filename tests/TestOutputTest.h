/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef TEST_OUTPUT_TEST_H
#define TEST_OUTPUT_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class TestOutputTest : public CppUnit::TestCase {
public:
								TestOutputTest(std::string name = "");

			void				TestSplitTestNameWithoutSlash();
			void				TestSplitTestNameWithOneSlash();
			void				TestSplitTestNameWithTwoSlashes();
			void				TestParseTestListSkipsBlankAndStrayLines();
			void				TestParserFullRun();
			void				TestParserAddLineReportsUnderstoodLines();
			void				TestParserExpectThenResults();
			void				TestParserReset();
			void				TestParserProcessEnded();
			void				TestCommands();

	static	CppUnit::Test*		suite();
};


#endif // TEST_OUTPUT_TEST_H
