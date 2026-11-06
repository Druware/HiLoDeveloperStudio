/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef GIT_CHANGES_TEST_H
#define GIT_CHANGES_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class GitChangesTest : public CppUnit::TestCase {
public:
								GitChangesTest(std::string name = "");

			void				TestCommands();
			void				TestParseFileInfo();
			void				TestParseLog();
			void				TestWithGit();

	static	CppUnit::Test*		suite();
};


#endif // GIT_CHANGES_TEST_H
