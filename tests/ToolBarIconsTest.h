/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef TOOL_BAR_ICONS_TEST_H
#define TOOL_BAR_ICONS_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class ToolBarIconsTest : public CppUnit::TestCase {
public:
								ToolBarIconsTest(std::string name = "");

			void				TestEncode();
			void				TestDebugIsTheNavigatorLadybug();
			void				TestNames();
			void				TestDebugGlyphsHaveBothOutlines();

	static	CppUnit::Test*		suite();
};


#endif // TOOL_BAR_ICONS_TEST_H
