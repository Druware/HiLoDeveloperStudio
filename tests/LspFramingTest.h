/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef LSP_FRAMING_TEST_H
#define LSP_FRAMING_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class LspFramingTest : public CppUnit::TestCase {
public:
								LspFramingTest(std::string name = "");

			void				TestFramesByByteLength();
			void				TestReadsByteByByte();
			void				TestReadsSeveralMessagesAtOnce();
			void				TestHeaderFields();
			void				TestRejectsInvalidHeaders();
			void				TestInvalidForGood();

	static	CppUnit::Test*		suite();
};


#endif // LSP_FRAMING_TEST_H
