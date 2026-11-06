/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef SYNTAX_HIGHLIGHTER_TEST_H
#define SYNTAX_HIGHLIGHTER_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class SyntaxHighlighterTest : public CppUnit::TestCase {
public:
								SyntaxHighlighterTest(std::string name = "");

			void				TestSourceLanguageForPathCases();
			void				TestTokensCoverText();
			void				TestTokenKinds();
			void				TestPreprocessor();
			void				TestUnterminatedLiteralsAndUtf8();
			void				TestBlockCommentAcrossLines();
			void				TestLanguageKeywords();
			void				TestUpdateRescansUntilStateMatches();
			void				TestUpdateAfterRemovingLines();
			void				TestUpdateWithoutHighlight();
			void				TestHelloHaikuSource();
			void				TestRawStringSingleLine();
			void				TestRawStringAcrossLines();
			void				TestRawStringWithDelimiter();
			void				TestUpdateOpensRawString();
			void				TestUpdateComparesRawDelimiters();
			void				TestRdef();
			void				TestSourceLanguageForPathMarkdown();
			void				TestMarkdownHeadings();
			void				TestMarkdownBulletsAndQuotes();
			void				TestMarkdownEmphasis();
			void				TestMarkdownCodeSpans();
			void				TestMarkdownFencedBlocks();
			void				TestMarkdownLinks();
			void				TestMarkdownUpdate();
			void				TestMarkdownSetextHeadings();
			void				TestMarkdownSetextBreaks();
			void				TestMarkdownSetextTables();
			void				TestMarkdownSetextUpdate();
			void				TestMarkdownUpdateMatchesHighlight();
			void				TestSourceLanguageForPathJson();
			void				TestJsonTokenKinds();
			void				TestJsonCoversText();
			void				TestJsonUnterminatedString();
			void				TestJsonKeyNeedsColonOnLine();
			void				TestJsonUpdateMatchesHighlight();

	static	CppUnit::Test*		suite();
};


#endif // SYNTAX_HIGHLIGHTER_TEST_H
