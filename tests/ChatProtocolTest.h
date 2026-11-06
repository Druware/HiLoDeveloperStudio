/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef CHAT_PROTOCOL_TEST_H
#define CHAT_PROTOCOL_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class ChatProtocolTest : public CppUnit::TestCase {
public:
								ChatProtocolTest(std::string name = "");

			void				TestBuildRequestShape();
			void				TestBuildRequestOmissions();
			void				TestBlocksToJson();
			void				TestAssembleTextReply();
			void				TestAssembleToolUse();
			void				TestAssembleTwoToolUses();
			void				TestAssembleThinkingReplay();
			void				TestAssembleInvalidToolInput();
			void				TestAssembleMaxTokens();
			void				TestAssembleRefusal();
			void				TestAssembleErrorEvent();
			void				TestUnknownEventsIgnored();
			void				TestModels();

	static	CppUnit::Test*		suite();
};


#endif // CHAT_PROTOCOL_TEST_H
