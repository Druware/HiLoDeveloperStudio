/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef CHAT_COMPLETIONS_TEST_H
#define CHAT_COMPLETIONS_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class ChatCompletionsTest : public CppUnit::TestCase {
public:
								ChatCompletionsTest(std::string name = "");

			void				TestTools();
			void				TestMessages();
			void				TestBuildRequest();
			void				TestAssembleTextReply();
			void				TestAssembleToolCalls();
			void				TestLenientToolCalls();
			void				TestFinishReasons();
			void				TestErrors();
			void				TestSessionConversation();

	static	CppUnit::Test*		suite();
};


#endif // CHAT_COMPLETIONS_TEST_H
