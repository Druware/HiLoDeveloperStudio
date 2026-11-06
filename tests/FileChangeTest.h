/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef FILE_CHANGE_TEST_H
#define FILE_CHANGE_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class FileChangeTest : public CppUnit::TestCase {
public:
								FileChangeTest(std::string name = "");

			void				TestStampEquality();
			void				TestUnchanged();
			void				TestUnchangedModified();
			void				TestTimeOnlyUnmodifiedReloads();
			void				TestSizeOnlyUnmodifiedReloads();
			void				TestBothUnmodifiedReloads();
			void				TestTimeOnlyModifiedAsks();
			void				TestSizeOnlyModifiedAsks();
			void				TestBothModifiedAsks();
			void				TestDeletedUnmodified();
			void				TestDeletedModified();
			void				TestNeverStamped();

	static	CppUnit::Test*		suite();
};


#endif // FILE_CHANGE_TEST_H
