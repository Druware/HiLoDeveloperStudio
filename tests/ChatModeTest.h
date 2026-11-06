/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef CHAT_MODE_TEST_H
#define CHAT_MODE_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class ChatModeTest : public CppUnit::TestCase {
public:
								ChatModeTest(std::string name = "");

			void				TestNames();
			void				TestReadOnlyTools();
			void				TestActions();
			void				TestNotes();
			void				TestRefusalAndDenial();
			void				TestOutsideReadPredicate();
			void				TestReadDeniedResult();
			void				TestNoticeNotSentToModel();

	static	CppUnit::Test*		suite();
};


#endif // CHAT_MODE_TEST_H
