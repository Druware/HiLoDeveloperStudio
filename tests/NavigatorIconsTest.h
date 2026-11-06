/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef NAVIGATOR_ICONS_TEST_H
#define NAVIGATOR_ICONS_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class NavigatorIconsTest : public CppUnit::TestCase {
public:
								NavigatorIconsTest(std::string name = "");

			void				TestEncode();
			void				TestNames();
			void				TestTestsDiamond();
			void				TestInspectorIcons();

	static	CppUnit::Test*		suite();
};


#endif // NAVIGATOR_ICONS_TEST_H
