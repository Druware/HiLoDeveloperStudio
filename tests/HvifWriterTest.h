/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef HVIF_WRITER_TEST_H
#define HVIF_WRITER_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class HvifWriterTest : public CppUnit::TestCase {
public:
								HvifWriterTest(std::string name = "");

			void				TestSmallIconBytes();
			void				TestCoordinates();
			void				TestFloat24();
			void				TestGradientStyleBytes();
			void				TestLinearGradientGeometry();
			void				TestCurvedPathBytes();
			void				TestShapeBytes();
			void				TestRejectsInvalidIcons();
			void				TestRdefResource();
			void				TestNamedRdefResource();
			void				TestHaikuCodeIcon();
			void				TestHaikuCodeProjectIcon();

	static	CppUnit::Test*		suite();
};


#endif // HVIF_WRITER_TEST_H
