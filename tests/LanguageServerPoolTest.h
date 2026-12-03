/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef LANGUAGE_SERVER_POOL_TEST_H
#define LANGUAGE_SERVER_POOL_TEST_H


#include <string>

#include <cppunit/TestCase.h>


// Against tools/mock-lsp-server.py started as "clangd" from a scratch
// directory on the PATH; the tests that need it print a note and pass
// without running when python3 is not on the PATH.
class LanguageServerPoolTest : public CppUnit::TestCase {
public:
								LanguageServerPoolTest(std::string name = "");

			void				TestSharesServerAndCountsVersions();
			void				TestSkipsAndHints();
			void				TestRestartsFailedServer();
			void				TestNewRootShutsDown();
			void				TestChosenServers();

	static	CppUnit::Test*		suite();
};


#endif // LANGUAGE_SERVER_POOL_TEST_H
