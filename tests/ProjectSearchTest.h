/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef PROJECT_SEARCH_TEST_H
#define PROJECT_SEARCH_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class ProjectSearchTest : public CppUnit::TestCase {
public:
								ProjectSearchTest(std::string name = "");

			void				TestSeveralMatchesOnOneLine();
			void				TestMatchCase();
			void				TestLastLineWithoutNewline();
			void				TestCrlfLineText();
			void				TestNoOverlap();
			void				TestEmptyOrMultilineQuery();
			void				TestFiles();
			void				TestRegex();
			void				TestRegexInvalid();
			void				TestReplacementEdits();

	static	CppUnit::Test*		suite();
};


#endif // PROJECT_SEARCH_TEST_H
