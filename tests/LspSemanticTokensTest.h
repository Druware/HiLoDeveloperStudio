/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef LSP_SEMANTIC_TOKENS_TEST_H
#define LSP_SEMANTIC_TOKENS_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class LspSemanticTokensTest : public CppUnit::TestCase {
public:
								LspSemanticTokensTest(std::string name = "");

			void				TestKindsForTypes();
			void				TestDecodes();
			void				TestDecodesEncodings();
			void				TestDecodesEdgeCases();
			void				TestOverlays();
			void				TestOverlayEdgeCases();

	static	CppUnit::Test*		suite();
};


#endif // LSP_SEMANTIC_TOKENS_TEST_H
