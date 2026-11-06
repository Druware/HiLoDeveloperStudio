/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef SYMBOL_SCANNER_TEST_H
#define SYMBOL_SCANNER_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class SymbolScannerTest : public CppUnit::TestCase {
public:
								SymbolScannerTest(std::string name = "");

			void				TestHaikuStyleFunctions();
			void				TestIgnoresCommentsAndStrings();
			void				TestTypes();
			void				TestMacros();
			void				TestLanguages();
			void				TestMarkdownHeadings();
			void				TestMarkdownSetextHeadings();
			void				TestHelloHaikuSource();
			void				TestMainWindowSource();

	static	CppUnit::Test*		suite();
};


#endif // SYMBOL_SCANNER_TEST_H
