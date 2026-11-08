/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef BREAKPOINT_TABLE_TEST_H
#define BREAKPOINT_TABLE_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class BreakpointTableTest : public CppUnit::TestCase {
public:
								BreakpointTableTest(std::string name = "");

			void				TestToggle();
			void				TestKeyedByProject();
			void				TestNoProject();
			void				TestSetLinesAndRemove();
			void				TestClearOnlyOpenProject();
			void				TestAddAndStored();
			void				TestConditions();
			void				TestConditionsFollowLines();
			void				TestMovedLineRule();
			void				TestTidyCondition();
			void				TestDisplayPathInside();
			void				TestDisplayPathOutside();
			void				TestDisplayPathDirectoryForms();

	static	CppUnit::Test*		suite();
};


#endif // BREAKPOINT_TABLE_TEST_H
