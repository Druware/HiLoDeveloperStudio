/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef LSP_SESSION_TEST_H
#define LSP_SESSION_TEST_H


#include <string>

#include <cppunit/TestCase.h>


// Against tools/mock-lsp-server.py; each test that needs it prints a note
// and passes without running when python3 is not on the PATH. WithClangd
// runs the real clangd, and likewise passes with a note without it.
class LspSessionTest : public CppUnit::TestCase {
public:
								LspSessionTest(std::string name = "");

			void				TestLifecycle();
			void				TestQueuesUntilReady();
			void				TestDiagnosticPositions();
			void				TestDocumentRules();
			void				TestLeavesOutUnwantedNotifications();
			void				TestSemanticTokens();
			void				TestAnswersServerRequests();
			void				TestRefusedInitialize();
			void				TestUnexpectedExit();
			void				TestMissingServer();
			void				TestWithClangd();

	static	CppUnit::Test*		suite();
};


#endif // LSP_SESSION_TEST_H
