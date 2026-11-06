/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef JSON_TEST_H
#define JSON_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class JsonTest : public CppUnit::TestCase {
public:
								JsonTest(std::string name = "");

			void				TestParseObject();
			void				TestParseArray();
			void				TestParseScalars();
			void				TestParseStrings();
			void				TestParseErrors();
			void				TestErrorLineColumn();
			void				TestMemberOrder();
			void				TestDuplicateKeys();
			void				TestSerializeEscapes();
			void				TestSerializeNumbers();
			void				TestNumberText();
			void				TestRoundTrip();
			void				TestBuilders();
			void				TestValueOffsets();
			void				TestMemberKeyOffsets();
			void				TestBuilderOffsetsAreZero();
			void				TestDepthLimit();

	static	CppUnit::Test*		suite();
};


#endif // JSON_TEST_H
