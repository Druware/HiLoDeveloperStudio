/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef CHAT_READ_ACCESS_TEST_H
#define CHAT_READ_ACCESS_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class ChatReadAccessTest : public CppUnit::TestCase {
public:
								ChatReadAccessTest(std::string name = "");

			void				TestNormalizeAbsolutePath();
			void				TestIsPathWithin();
			void				TestResolveFileSystem();
			void				TestCheckInside();
			void				TestCheckOutside();
			void				TestCheckAuto();
			void				TestCheckListed();
			void				TestCheckRefuse();
			void				TestGrantsExact();
			void				TestGrantsInCheck();
			void				TestModeMatrix();

	static	CppUnit::Test*		suite();
};


#endif // CHAT_READ_ACCESS_TEST_H
