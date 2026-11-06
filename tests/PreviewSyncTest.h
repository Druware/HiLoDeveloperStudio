/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef PREVIEW_SYNC_TEST_H
#define PREVIEW_SYNC_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class PreviewSyncTest : public CppUnit::TestCase {
public:
								PreviewSyncTest(std::string name = "");

			void				TestAtAnchors();
			void				TestBetweenAnchors();
			void				TestEdges();
			void				TestNoAnchors();
			void				TestOutOfOrderAnchors();
			void				TestFindAnchors();
			void				TestDuplicateHeadings();
			void				TestMissingHeading();
			void				TestEmptyPreview();

	static	CppUnit::Test*		suite();
};


#endif // PREVIEW_SYNC_TEST_H
