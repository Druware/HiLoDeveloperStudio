/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef QUICK_REFERENCE_TEST_H
#define QUICK_REFERENCE_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class QuickReferenceTest : public CppUnit::TestCase {
public:
								QuickReferenceTest(std::string name = "");

			void				TestReferenceAt();
			void				TestDeclarations();
			void				TestParameters();
			void				TestLinks();
			void				TestFind();
			void				TestEscape();

	static	CppUnit::Test*		suite();
};


#endif // QUICK_REFERENCE_TEST_H
