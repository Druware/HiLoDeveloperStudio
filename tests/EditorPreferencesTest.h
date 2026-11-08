/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef EDITOR_PREFERENCES_TEST_H
#define EDITOR_PREFERENCES_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class EditorPreferencesTest : public CppUnit::TestCase {
public:
								EditorPreferencesTest(std::string name = "");

			void				TestDefaults();
			void				TestColumnClamped();
			void				TestFontSize();
			void				TestStyleWithoutFamily();
			void				TestEquality();

	static	CppUnit::Test*		suite();
};


#endif // EDITOR_PREFERENCES_TEST_H
