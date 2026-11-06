/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef SETTINGS_DIRECTORY_TEST_H
#define SETTINGS_DIRECTORY_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class SettingsDirectoryTest : public CppUnit::TestCase {
public:
								SettingsDirectoryTest(std::string name = "");

			void				TestNames();
			void				TestCopiesLegacyTree();
			void				TestKeepsExistingDirectory();
			void				TestNothingToCopy();
			void				TestLegacyLink();
			void				TestFailedCopyLeavesNothing();

	static	CppUnit::Test*		suite();
};


#endif // SETTINGS_DIRECTORY_TEST_H
