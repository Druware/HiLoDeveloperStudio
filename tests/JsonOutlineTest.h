/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef JSON_OUTLINE_TEST_H
#define JSON_OUTLINE_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class JsonOutlineTest : public CppUnit::TestCase {
public:
								JsonOutlineTest(std::string name = "");

			void				TestNested();
			void				TestScalars();
			void				TestRootArray();
			void				TestEmptyContainers();
			void				TestPathEscapes();
			void				TestWhitespace();

	static	CppUnit::Test*		suite();
};


#endif // JSON_OUTLINE_TEST_H
