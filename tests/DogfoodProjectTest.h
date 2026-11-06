/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef DOGFOOD_PROJECT_TEST_H
#define DOGFOOD_PROJECT_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class DogfoodProjectTest : public CppUnit::TestCase {
public:
								DogfoodProjectTest(std::string name = "");

			void				TestSerializesByteForByte();
			void				TestTargetValidates();
			void				TestFilesExist();
			void				TestListsEverySource();
			void				TestMakefileListsEverySource();
			void				TestTestsGroupListsEveryTestFile();
			void				TestTestRunnerMatchesTemplate();
			void				TestNoDuplicateEntries();

	static	CppUnit::Test*		suite();
};


#endif // DOGFOOD_PROJECT_TEST_H
