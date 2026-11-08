/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef KEY_BINDINGS_TEST_H
#define KEY_BINDINGS_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class KeyBindingsTest : public CppUnit::TestCase {
public:
								KeyBindingsTest(std::string name = "");

			void				TestParseAndFormat();
			void				TestParseErrors();
			void				TestUsable();
			void				TestHiLoPreset();
			void				TestPresetsWithoutConflicts();
			void				TestOtherPresets();
			void				TestTextRoundTrip();
			void				TestTextWarnings();
			void				TestConflicts();

	static	CppUnit::Test*		suite();
};


#endif // KEY_BINDINGS_TEST_H
