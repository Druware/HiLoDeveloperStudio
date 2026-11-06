/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef HVIF_SVG_TEST_H
#define HVIF_SVG_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class HvifSvgTest : public CppUnit::TestCase {
public:
								HvifSvgTest(std::string name = "");

			void				TestDocument();
			void				TestShapes();
			void				TestStroke();
			void				TestLevelOfDetail();
			void				TestGradients();
			void				TestRejectsInvalidIcons();
			void				TestHiLoIcon();

	static	CppUnit::Test*		suite();
};


#endif // HVIF_SVG_TEST_H
