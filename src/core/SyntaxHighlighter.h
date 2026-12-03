/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef SYNTAX_HIGHLIGHTER_H
#define SYNTAX_HIGHLIGHTER_H


#include <cstdint>
#include <string>
#include <vector>


namespace HiLo {


// Rdef resource definitions are scanned with the C++ rules and an rdef
// keyword table. Markdown and JSON have scanners of their own.
enum class SourceLanguage {
	None,
	C,
	CPlusPlus,
	Rdef,
	Markdown,
	Json
};


// The language of a file by its extension: .c C; .cpp, .cc, .cxx, .h,
// .hpp and .hh C++; .rdef Rdef; .md and .markdown Markdown and .json
// JSON, in any letter case; None for anything else.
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
	Marker,
	Key,
	// Only from a language server's semantic tokens (LspSemanticTokens.h).
	Function,
	Member,
	Parameter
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
// Markdown is scanned line by line too: ATX and setext headings, list
// bullets, block quote markers, thematic breaks, fenced code blocks (which
// may span lines), emphasis and code spans within one line, inline links,
// autolinks and bare URLs. A setext heading is coloured on the paragraph's
// last line and on its underline only, with one line of look-ahead; Update()
// rescans the line before an edit when that line ends a paragraph. Indented
// code, HTML blocks, link reference definitions, headings and fences inside
// block quotes or list items, and block markers after a list bullet are not
// recognized; tables are followed only so that their rows and delimiter row
// do not become setext headings.
//
// JSON is scanned line by line with no state carried across lines, since a
// JSON string cannot span lines: the state after every line is the initial
// one, so Update() rescans the edited lines only. Strings are String, or Key
// when the next non-blank character after the closing quote on the same
// line is ':'; numbers are Number, true, false and null are Keyword, and
// the punctuation { } [ ] : , is Marker. Everything else, including what
// looks like a comment (JSON has none), is Plain. A key whose colon is on
// the next line is coloured as a string.
class SyntaxHighlighter {
public:
	explicit					SyntaxHighlighter(
									SourceLanguage language
										= SourceLanguage::None);

			// Forgets the line states; call Highlight() next.
			void				SetLanguage(SourceLanguage language);
			SourceLanguage		Language() const;

			// The tokens of the whole text, in order; remembers the state
			// at the end of each line for Update().
			std::vector<Token>	Highlight(const std::string& text);
			// Rescans after an edit, from the edit's first line until a
			// line after the edit ends in the state it had before; the
			// whole text when Highlight() has not run yet.
			// \param text The whole text after the edit.
			// \param firstLine The 0-based line where the edit starts.
			// \param lineDelta The lines the edit added, negative for
			// lines it removed.
			// \param outOffset The byte offset of the rescanned range.
			// \param outLength Its length in bytes.
			// \return The tokens of that range, which replace the old ones.
			std::vector<Token>	Update(const std::string& text,
									int32_t firstLine, int32_t lineDelta,
									int32_t& outOffset,
									int32_t& outLength);

			// The lines of the text last scanned.
			int32_t				LineCount() const;

private:
	enum class LineMode : uint8_t {
		Normal,
		InBlockComment,
		InPreprocessorContinuation,
		InRawString,
		InFence
	};

	// The Markdown block a line ends in, as far as the next line's setext
	// underline and table delimiter checks need it: a paragraph outside any
	// container after its first line (First) or later lines (Continued), a
	// paragraph in a block quote or list item (Nested, continued lazily but
	// never a setext heading here), or a table.
	enum class Paragraph : uint8_t {
		None,
		First,
		Continued,
		Nested,
		Table
	};

	struct LineState {
		LineMode		mode = LineMode::Normal;
		Paragraph		paragraph = Paragraph::None;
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
	static	Paragraph			ParagraphAfterLine(const std::string& text,
									size_t start, size_t end,
									Paragraph previous);
			bool				IsKeyword(const std::string& word) const;

			SourceLanguage		fLanguage;
			std::vector<LineState> fLineStates;
};


} // namespace HiLo


#endif // SYNTAX_HIGHLIGHTER_H
