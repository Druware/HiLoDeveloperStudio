/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef SYNTAX_HIGHLIGHTER_H
#define SYNTAX_HIGHLIGHTER_H


#include <cstdint>
#include <string>
#include <vector>


namespace HaikuCode {


// Rdef resource definitions are scanned with the C++ rules and an rdef
// keyword table. Markdown has a scanner of its own.
enum class SourceLanguage {
	None,
	C,
	CPlusPlus,
	Rdef,
	Markdown
};


SourceLanguage	SourceLanguageForPath(const std::string& path);


enum class TokenKind {
	Plain,
	Keyword,
	Type,
	Preprocessor,
	Comment,
	String,
	Number,
	Heading,
	Emphasis,
	Code,
	Link,
	Marker
};


struct Token {
	int32_t			offset;
	int32_t			length;
	TokenKind		kind;
};


// A line-based C/C++ scanner. Lines are separated by '\n', so a text ending
// in '\n' has an empty last line. Raw string literals may span lines.
// Limitations: a block comment that starts inside a preprocessor directive
// ends the directive, and raw string literals inside a directive are scanned
// as directive text.
//
// Markdown is scanned line by line too: ATX headings, list bullets, block
// quote markers, thematic breaks, fenced code blocks (which may span lines),
// emphasis and code spans within one line, inline links, autolinks and bare
// URLs. Setext headings, indented code, HTML blocks, tables, headings and
// fences inside block quotes or list items, and block markers after a list
// bullet are not recognized.
class SyntaxHighlighter {
public:
	explicit					SyntaxHighlighter(
									SourceLanguage language
										= SourceLanguage::None);

			void				SetLanguage(SourceLanguage language);
			SourceLanguage		Language() const;

			std::vector<Token>	Highlight(const std::string& text);
			std::vector<Token>	Update(const std::string& text,
									int32_t firstLine, int32_t lineDelta,
									int32_t& outOffset,
									int32_t& outLength);

			int32_t				LineCount() const;

private:
	enum class LineMode : uint8_t {
		Normal,
		InBlockComment,
		InPreprocessorContinuation,
		InRawString,
		InFence
	};

	struct LineState {
		LineMode		mode = LineMode::Normal;
		std::string		delimiter;
							// The raw string delimiter, or the opening
							// fence (its backticks or tildes) of a fenced
							// code block.

		bool			operator==(const LineState& other) const;
	};

			LineState			ScanLine(const std::string& text,
									size_t start, size_t end,
									const LineState& state,
									std::vector<Token>& tokens) const;
			LineState			ScanMarkdownLine(const std::string& text,
									size_t start, size_t end,
									const LineState& state,
									std::vector<Token>& tokens) const;
			bool				IsKeyword(const std::string& word) const;

			SourceLanguage		fLanguage;
			std::vector<LineState> fLineStates;
};


} // namespace HaikuCode


#endif // SYNTAX_HIGHLIGHTER_H
