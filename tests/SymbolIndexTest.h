/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef SYMBOL_INDEX_TEST_H
#define SYMBOL_INDEX_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class SymbolIndexTest : public CppUnit::TestCase {
public:
								SymbolIndexTest(std::string name = "");

			void				TestParsesUniversalCtagsLines();
			void				TestAnonymousScopeIsEmpty();
			void				TestParsesExuberantCtagsLines();
			void				TestLineNumberSources();
			void				TestScopeField();
			void				TestDropsAnonymousSymbols();
			void				TestRejectsMalformedLines();
			void				TestParsesWholeOutput();
			void				TestSourceFiles();
			void				TestCtagsCommand();
			void				TestFilter();
			void				TestSort();
			void				TestScanFilesFallback();
			void				TestOutline();

	static	CppUnit::Test*		suite();
};


#endif // SYMBOL_INDEX_TEST_H
