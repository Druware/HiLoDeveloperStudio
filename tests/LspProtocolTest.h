/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef LSP_PROTOCOL_TEST_H
#define LSP_PROTOCOL_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class LspProtocolTest : public CppUnit::TestCase {
public:
								LspProtocolTest(std::string name = "");

			void				TestFileUris();
			void				TestRejectsOtherUris();
			void				TestInitializeParams();
			void				TestParsesClangdCapabilities();
			void				TestParsesOtherCapabilities();
			void				TestParsesDiagnostics();
			void				TestParsesSemanticTokens();
			void				TestConvertsPositions();
			void				TestConvertsOffsets();
			void				TestParsesAnswers();

	static	CppUnit::Test*		suite();
};


#endif // LSP_PROTOCOL_TEST_H
