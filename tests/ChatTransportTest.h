/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef CHAT_TRANSPORT_TEST_H
#define CHAT_TRANSPORT_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class ChatTransportTest : public CppUnit::TestCase {
public:
								ChatTransportTest(std::string name = "");

			void				TestWritesFiles();
			void				TestNoFallbackBeta();
			void				TestQuotingInValues();
			void				TestCompletionsFiles();
			void				TestModelsFiles();
			void				TestOpenAiErrorTexts();
			void				TestCompletionsWithCurl();
			void				TestStatusLine();
			void				TestErrorTexts();
			void				TestRemoveFiles();
			void				TestWithCurl();

	static	CppUnit::Test*		suite();
};


#endif // CHAT_TRANSPORT_TEST_H
