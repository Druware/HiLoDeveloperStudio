/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef LINE_DIFF_TEST_H
#define LINE_DIFF_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class LineDiffTest : public CppUnit::TestCase {
public:
								LineDiffTest(std::string name = "");

			void				TestSplitLines();
			void				TestIdentical();
			void				TestEmptyOld();
			void				TestEmptyNew();
			void				TestBothEmpty();
			void				TestInsertion();
			void				TestDeletion();
			void				TestReplacement();
			void				TestFarApartChanges();
			void				TestMergeDistance();
			void				TestClipping();
			void				TestOneLineFile();
			void				TestFormatUnifiedDiff();
			void				TestZeroContext();
			void				TestEditDistanceCap();
			void				TestFixtures();

	static	CppUnit::Test*		suite();
};


#endif // LINE_DIFF_TEST_H
