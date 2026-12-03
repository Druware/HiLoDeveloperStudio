/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef LSP_CLIENT_TEST_H
#define LSP_CLIENT_TEST_H


#include <string>

#include <cppunit/TestCase.h>


// Against tools/mock-lsp-server.py; each test prints a note and passes
// without running when python3 is not on the PATH.
class LspClientTest : public CppUnit::TestCase {
public:
								LspClientTest(std::string name = "");

			void				TestRequestsAndNotifications();
			void				TestAnswersServerRequests();
			void				TestKeepsStderrApart();
			void				TestPendingRequestsOnExit();
			void				TestCancel();
			void				TestStopsBrokenServer();
			void				TestMissingProgram();
			void				TestStopAndRestart();

	static	CppUnit::Test*		suite();
};


#endif // LSP_CLIENT_TEST_H
