/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef TEXT_DIFF_TEST_H
#define TEXT_DIFF_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class TextDiffTest : public CppUnit::TestCase {
public:
								TextDiffTest(std::string name = "");

			void				TestApplyEdits();
			void				TestApplyInOrder();
			void				TestApplyMissing();
			void				TestApplyAmbiguous();
			void				TestApplyToEmpty();
			void				TestApplyEmptyOldTextOnNonEmpty();
			void				TestDiffEqual();
			void				TestDiffInsert();
			void				TestDiffDelete();
			void				TestDiffReplaceMiddle();
			void				TestDiffMultipleHunks();
			void				TestDiffHunksMerged();
			void				TestDiffNoTrailingNewline();
			void				TestDiffEmptyOld();
			void				TestDiffAgainstSystemDiff();
			void				TestCountLines();
			void				TestChangedRegion();

	static	CppUnit::Test*		suite();
};


#endif // TEXT_DIFF_TEST_H
