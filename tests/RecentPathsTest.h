/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef RECENT_PATHS_TEST_H
#define RECENT_PATHS_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class RecentPathsTest : public CppUnit::TestCase {
public:
								RecentPathsTest(std::string name = "");

			void				TestAddToEmpty();
			void				TestMostRecentFirst();
			void				TestReopenMovesToFront();
			void				TestCapped();
			void				TestEmptyPathIgnored();
			void				TestTidy();
			void				TestExisting();
			void				TestLabels();
			void				TestLabelsSameName();

	static	CppUnit::Test*		suite();
};


#endif // RECENT_PATHS_TEST_H
