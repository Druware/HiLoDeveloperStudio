/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef GDB_MI_TEST_H
#define GDB_MI_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class GdbMiTest : public CppUnit::TestCase {
public:
								GdbMiTest(std::string name = "");

			void				TestBreakpointResult();
			void				TestNotifyAndExecRecords();
			void				TestStoppedRecords();
			void				TestListsOfResultsAndValues();
			void				TestStreamsAndEscapes();
			void				TestPromptExitAndOtherLines();

	static	CppUnit::Test*		suite();
};


#endif // GDB_MI_TEST_H
