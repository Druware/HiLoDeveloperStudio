/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef HELP_PATHS_TEST_H
#define HELP_PATHS_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class HelpPathsTest : public CppUnit::TestCase {
public:
								HelpPathsTest(std::string name = "");

			void				TestOrder();
			void				TestSkipsEmptyArguments();
			void				TestAllEmpty();
			void				TestTrailingSlash();
			void				TestNoDuplicates();

	static	CppUnit::Test*		suite();
};


#endif // HELP_PATHS_TEST_H
