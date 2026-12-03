/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef CHAT_INSTRUCTIONS_TEST_H
#define CHAT_INSTRUCTIONS_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class ChatInstructionsTest : public CppUnit::TestCase {
public:
								ChatInstructionsTest(std::string name = "");

			void				TestLoad();
			void				TestTruncation();
			void				TestPrompt();

	static	CppUnit::Test*		suite();
};


#endif // CHAT_INSTRUCTIONS_TEST_H
