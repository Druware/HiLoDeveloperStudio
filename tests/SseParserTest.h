/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef SSE_PARSER_TEST_H
#define SSE_PARSER_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class SseParserTest : public CppUnit::TestCase {
public:
								SseParserTest(std::string name = "");

			void				TestSingleEvent();
			void				TestMultiLineData();
			void				TestEventWithoutType();
			void				TestComments();
			void				TestIgnoredFields();
			void				TestCarriageReturn();
			void				TestFinishCompletesPending();
			void				TestEmptyEventDropped();
			void				TestStrayLines();
			void				TestAnthropicSample();

	static	CppUnit::Test*		suite();
};


#endif // SSE_PARSER_TEST_H
