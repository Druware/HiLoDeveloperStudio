/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef CHAT_SESSION_TEST_H
#define CHAT_SESSION_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class ChatSessionTest : public CppUnit::TestCase {
public:
								ChatSessionTest(std::string name = "");

			void				TestUserTurn();
			void				TestAssistantEndsTurn();
			void				TestPendingToolCalls();
			void				TestToolResultError();
			void				TestUnknownResultIgnored();
			void				TestCancel();
			void				TestMaxTokensWithToolUse();
			void				TestRefusal();
			void				TestRequestReplaysThinking();
			void				TestFailure();
			void				TestNote();
			void				TestTranscript();
			void				TestTranscriptOneHeadingPerTurn();
			void				TestClear();
			void				TestContext();
			void				TestSaveAndRestore();
			void				TestHistoryFiles();
			void				TestContextTokens();
			void				TestCompaction();
			void				TestCompactionLimit();

	static	CppUnit::Test*		suite();
};


#endif // CHAT_SESSION_TEST_H
