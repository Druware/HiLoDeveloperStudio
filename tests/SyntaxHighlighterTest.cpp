/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "SyntaxHighlighterTest.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "SyntaxHighlighter.h"
#include "TestPrinters.h"
#include "TestUtilities.h"


using namespace HiLo;
using namespace HiLoTest;


static const char*
KindName(TokenKind kind)
{
	switch (kind) {
		case TokenKind::Plain:
			return "Plain";
		case TokenKind::Keyword:
			return "Keyword";
		case TokenKind::Type:
			return "Type";
		case TokenKind::Preprocessor:
			return "Preprocessor";
		case TokenKind::Comment:
			return "Comment";
		case TokenKind::String:
			return "String";
		case TokenKind::Number:
			return "Number";
		case TokenKind::Heading:
			return "Heading";
		case TokenKind::Emphasis:
			return "Emphasis";
		case TokenKind::Code:
			return "Code";
		case TokenKind::Link:
			return "Link";
		case TokenKind::Marker:
			return "Marker";
		case TokenKind::Key:
			return "Key";
		case TokenKind::Function:
			return "Function";
		case TokenKind::Member:
			return "Member";
		case TokenKind::Parameter:
			return "Parameter";
	}
	return "?";
}


// Checks that the tokens are contiguous, non-empty, merged and cover
// exactly [offset, offset + length).
static bool
CoversRange(const std::vector<Token>& tokens, int32_t offset, int32_t length)
{
	int32_t position = offset;
	for (size_t i = 0; i < tokens.size(); i++) {
		if (tokens[i].offset != position || tokens[i].length <= 0)
			return false;
		if (i > 0 && tokens[i].kind == tokens[i - 1].kind)
			return false;
		position += tokens[i].length;
	}
	return position == offset + length;
}


static bool
CoversText(const std::vector<Token>& tokens, const std::string& text)
{
	return CoversRange(tokens, 0, (int32_t)text.size());
}


// Returns the kind name of the bytes of the first occurrence of part at or
// after from, or "mixed" when those bytes have different kinds.
static std::string
KindOf(const std::vector<Token>& tokens, const std::string& text,
	const std::string& part, size_t from = 0)
{
	size_t start = text.find(part, from);
	if (start == std::string::npos)
		return "not found";

	std::string result;
	for (size_t offset = start; offset < start + part.size(); offset++) {
		std::string kind = "uncovered";
		for (const Token& token : tokens) {
			if ((int32_t)offset >= token.offset
				&& (int32_t)offset < token.offset + token.length)
				kind = KindName(token.kind);
		}
		if (result.empty())
			result = kind;
		else if (result != kind)
			return "mixed";
	}
	return result;
}


// The kind of every byte in [offset, offset + length).
static std::vector<TokenKind>
KindsPerByte(const std::vector<Token>& tokens, int32_t offset,
	int32_t length)
{
	std::vector<TokenKind> kinds;
	for (const Token& token : tokens) {
		for (int32_t i = 0; i < token.length; i++) {
			int32_t position = token.offset + i;
			if (position >= offset && position < offset + length)
				kinds.push_back(token.kind);
		}
	}
	return kinds;
}


static std::vector<Token>
HighlightCPlusPlus(const std::string& text)
{
	return SyntaxHighlighter(SourceLanguage::CPlusPlus).Highlight(text);
}


static std::vector<Token>
HighlightMarkdown(const std::string& text)
{
	return SyntaxHighlighter(SourceLanguage::Markdown).Highlight(text);
}


static std::vector<Token>
HighlightJson(const std::string& text)
{
	return SyntaxHighlighter(SourceLanguage::Json).Highlight(text);
}


// Update() must produce what a full Highlight() of the new text produces
// for the rescanned range.
static bool
MatchesFullHighlight(const std::vector<Token>& tokens, const std::string& text,
	int32_t offset, int32_t length,
	SourceLanguage language = SourceLanguage::CPlusPlus)
{
	return KindsPerByte(tokens, offset, length)
		== KindsPerByte(SyntaxHighlighter(language).Highlight(text), offset,
			length);
}


// Replaces [position, position + removeLength) of text by insert, as one
// insertion or one removal in the editor, and passes the edit to Update()
// with the editor's line arguments. kinds is what a view shows: the kind of
// each byte, shifted with the edit and overwritten in the rescanned range.
// Returns whether that equals a fresh Highlight() of the whole new text.
static bool
EditMatchesFullHighlight(SyntaxHighlighter& highlighter, std::string& text,
	std::vector<TokenKind>& kinds, size_t position, size_t removeLength,
	const std::string& insert)
{
	int32_t firstLine = (int32_t)std::count(text.begin(),
		text.begin() + position, '\n');
	int32_t lineDelta = (int32_t)std::count(insert.begin(), insert.end(),
		'\n') - (int32_t)std::count(text.begin() + position,
			text.begin() + position + removeLength, '\n');
	text.replace(position, removeLength, insert);
	kinds.erase(kinds.begin() + position,
		kinds.begin() + position + removeLength);
	kinds.insert(kinds.begin() + position, insert.size(), TokenKind::Plain);

	int32_t offset = -1;
	int32_t length = -1;
	std::vector<Token> tokens = highlighter.Update(text, firstLine,
		lineDelta, offset, length);
	if (!CoversRange(tokens, offset, length))
		return false;
	for (const Token& token : tokens) {
		std::fill(kinds.begin() + token.offset,
			kinds.begin() + token.offset + token.length, token.kind);
	}
	return kinds == KindsPerByte(
		SyntaxHighlighter(highlighter.Language()).Highlight(text), 0,
		(int32_t)text.size());
}


SyntaxHighlighterTest::SyntaxHighlighterTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
SyntaxHighlighterTest::TestSourceLanguageForPathCases()
{
	CPPUNIT_ASSERT_EQUAL(SourceLanguage::C, SourceLanguageForPath("main.c"));
	CPPUNIT_ASSERT_EQUAL(SourceLanguage::CPlusPlus,
		SourceLanguageForPath("src/a.cpp"));
	CPPUNIT_ASSERT_EQUAL(SourceLanguage::CPlusPlus,
		SourceLanguageForPath("a.cc"));
	CPPUNIT_ASSERT_EQUAL(SourceLanguage::CPlusPlus,
		SourceLanguageForPath("a.cxx"));
	CPPUNIT_ASSERT_EQUAL(SourceLanguage::CPlusPlus,
		SourceLanguageForPath("/x/y.h"));
	CPPUNIT_ASSERT_EQUAL(SourceLanguage::CPlusPlus,
		SourceLanguageForPath("y.hpp"));
	CPPUNIT_ASSERT_EQUAL(SourceLanguage::CPlusPlus,
		SourceLanguageForPath("y.hh"));
	CPPUNIT_ASSERT_EQUAL(SourceLanguage::Rdef,
		SourceLanguageForPath("App.rdef"));
	CPPUNIT_ASSERT_EQUAL(SourceLanguage::None,
		SourceLanguageForPath("Makefile"));
	CPPUNIT_ASSERT_EQUAL(SourceLanguage::None,
		SourceLanguageForPath("dir.c/README"));
	CPPUNIT_ASSERT_EQUAL(SourceLanguage::None, SourceLanguageForPath(""));
}


void
SyntaxHighlighterTest::TestTokensCoverText()
{
	const char* inputs[] = {
		"",
		"x",
		"\n\n\n",
		"int main() { return 0; }",
		"#include <stdio.h>\n/* a\n b */ int x = 0x1F; // c\n",
		"\t  \"unterminated\n'c' 1.5e3f\n#define A \\\n\tB\n",
		"const char* s = \"Gr\xc3\xbc\xc3\x9f!\"; // caf\xc3\xa9\n\xe2\x98\x95"
	};
	for (const char* input : inputs) {
		std::string text = input;
		SyntaxHighlighter highlighter(SourceLanguage::CPlusPlus);
		std::vector<Token> tokens = highlighter.Highlight(text);
		CPPUNIT_ASSERT_MESSAGE("input: " + text, CoversText(tokens, text));

		highlighter.SetLanguage(SourceLanguage::C);
		CPPUNIT_ASSERT(CoversText(highlighter.Highlight(text), text));
	}

	SyntaxHighlighter plain;
	CPPUNIT_ASSERT_EQUAL(SourceLanguage::None, plain.Language());
	CPPUNIT_ASSERT(plain.Highlight("").empty());
	CPPUNIT_ASSERT_EQUAL(1, plain.LineCount());
	std::vector<Token> tokens = plain.Highlight("int x; // y\nz");
	CPPUNIT_ASSERT_EQUAL(size_t(1), tokens.size());
	CPPUNIT_ASSERT(CoversText(tokens, "int x; // y\nz"));
	CPPUNIT_ASSERT_EQUAL(2, plain.LineCount());
}


void
SyntaxHighlighterTest::TestTokenKinds()
{
	std::string text =
		"if (count) return nullptr;\n"
		"unsigned long value = 42 + 0x1Fu + 3.14f + 1'000 + .5 + 7ULL;\n"
		"const char* s = \"say \\\"hi\\\"\"; char c = '\\'';\n"
		"x = y; // note\n"
		"int /* inline */ z;\n";
	std::vector<Token> tokens = HighlightCPlusPlus(text);
	CPPUNIT_ASSERT(CoversText(tokens, text));

	CPPUNIT_ASSERT_EQUAL(std::string("Keyword"), KindOf(tokens, text, "if"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, "count"));
	CPPUNIT_ASSERT_EQUAL(std::string("Keyword"),
		KindOf(tokens, text, "return"));
	CPPUNIT_ASSERT_EQUAL(std::string("Keyword"),
		KindOf(tokens, text, "nullptr"));
	CPPUNIT_ASSERT_EQUAL(std::string("mixed"),
		KindOf(tokens, text, "unsigned long"));
	CPPUNIT_ASSERT_EQUAL(std::string("Type"), KindOf(tokens, text, "unsigned"));
	CPPUNIT_ASSERT_EQUAL(std::string("Type"), KindOf(tokens, text, "long"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, "value"));
	CPPUNIT_ASSERT_EQUAL(std::string("Number"), KindOf(tokens, text, "42"));
	CPPUNIT_ASSERT_EQUAL(std::string("Number"), KindOf(tokens, text, "0x1Fu"));
	CPPUNIT_ASSERT_EQUAL(std::string("Number"), KindOf(tokens, text, "3.14f"));
	CPPUNIT_ASSERT_EQUAL(std::string("Number"), KindOf(tokens, text, "1'000"));
	CPPUNIT_ASSERT_EQUAL(std::string("Number"), KindOf(tokens, text, ".5"));
	CPPUNIT_ASSERT_EQUAL(std::string("Number"), KindOf(tokens, text, "7ULL"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, " + "));
	CPPUNIT_ASSERT_EQUAL(std::string("Keyword"), KindOf(tokens, text, "const"));
	CPPUNIT_ASSERT_EQUAL(std::string("String"),
		KindOf(tokens, text, "\"say \\\"hi\\\"\""));
	CPPUNIT_ASSERT_EQUAL(std::string("mixed"), KindOf(tokens, text, "; char"));
	CPPUNIT_ASSERT_EQUAL(std::string("String"), KindOf(tokens, text, "'\\''"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, "x = y; "));
	CPPUNIT_ASSERT_EQUAL(std::string("Comment"),
		KindOf(tokens, text, "// note"));
	CPPUNIT_ASSERT_EQUAL(std::string("Comment"),
		KindOf(tokens, text, "/* inline */"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, " z;\n"));
}


void
SyntaxHighlighterTest::TestPreprocessor()
{
	// The "#include <" literals are split so that a grep for Haiku header
	// includes only finds real ones.
	std::string text =
		"#define MAX 10 // limit\n"
		"#include " "<Window.h>\n"
		"  #include \"Project.h\" /* local */\n"
		"#define TWICE(x) \\\n"
		"\t((x) * 2)\n"
		"int y;\n";
	std::vector<Token> tokens = HighlightCPlusPlus(text);
	CPPUNIT_ASSERT(CoversText(tokens, text));

	CPPUNIT_ASSERT_EQUAL(std::string("Preprocessor"),
		KindOf(tokens, text, "#define MAX 10 "));
	CPPUNIT_ASSERT_EQUAL(std::string("Comment"),
		KindOf(tokens, text, "// limit"));
	CPPUNIT_ASSERT_EQUAL(std::string("Preprocessor"),
		KindOf(tokens, text, "#include "));
	CPPUNIT_ASSERT_EQUAL(std::string("String"),
		KindOf(tokens, text, "<Window.h>"));
	CPPUNIT_ASSERT_EQUAL(std::string("String"),
		KindOf(tokens, text, "\"Project.h\""));
	CPPUNIT_ASSERT_EQUAL(std::string("Comment"),
		KindOf(tokens, text, "/* local */"));
	CPPUNIT_ASSERT_EQUAL(std::string("Preprocessor"),
		KindOf(tokens, text, "#define TWICE(x) \\\n\t((x) * 2)"));
	CPPUNIT_ASSERT_EQUAL(std::string("Type"), KindOf(tokens, text, "int"));

	SyntaxHighlighter highlighter(SourceLanguage::CPlusPlus);
	std::vector<Token> include = highlighter.Highlight(
		"#include " "<Window.h>\n");
	CPPUNIT_ASSERT_EQUAL(size_t(3), include.size());
	CPPUNIT_ASSERT_EQUAL(std::string("Preprocessor"),
		std::string(KindName(include[0].kind)));
	CPPUNIT_ASSERT_EQUAL(9, include[0].length);
	CPPUNIT_ASSERT_EQUAL(std::string("String"),
		std::string(KindName(include[1].kind)));
	CPPUNIT_ASSERT_EQUAL(10, include[1].length);
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		std::string(KindName(include[2].kind)));
	CPPUNIT_ASSERT_EQUAL(1, include[2].length);
}


void
SyntaxHighlighterTest::TestUnterminatedLiteralsAndUtf8()
{
	std::string text =
		"const char* s = \"open;\n"
		"int a = 'x;\n"
		"const char* t = \"Gr\xc3\xbc\xc3\x9f!\"; // caf\xc3\xa9 \xe2\x98\x95\n"
		"/* \xc3\xa9 */ int b = 2;\n";
	std::vector<Token> tokens = HighlightCPlusPlus(text);
	CPPUNIT_ASSERT(CoversText(tokens, text));

	CPPUNIT_ASSERT_EQUAL(std::string("String"),
		KindOf(tokens, text, "\"open;"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, text, "\n", text.find("\"open;")));
	CPPUNIT_ASSERT_EQUAL(std::string("mixed"), KindOf(tokens, text, "int a"));
	CPPUNIT_ASSERT_EQUAL(std::string("Type"), KindOf(tokens, text, "int"));
	CPPUNIT_ASSERT_EQUAL(std::string("String"), KindOf(tokens, text, "'x;"));
	CPPUNIT_ASSERT_EQUAL(std::string("String"),
		KindOf(tokens, text, "\"Gr\xc3\xbc\xc3\x9f!\""));
	CPPUNIT_ASSERT_EQUAL(std::string("Comment"),
		KindOf(tokens, text, "// caf\xc3\xa9 \xe2\x98\x95"));
	CPPUNIT_ASSERT_EQUAL(std::string("Comment"),
		KindOf(tokens, text, "/* \xc3\xa9 */"));
	CPPUNIT_ASSERT_EQUAL(std::string("Type"),
		KindOf(tokens, text, "int", text.find("*/")));
	CPPUNIT_ASSERT_EQUAL(std::string("Number"), KindOf(tokens, text, "2"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, " b = "));
}


void
SyntaxHighlighterTest::TestBlockCommentAcrossLines()
{
	std::string text = "int a; /* one\ntwo\nthree */ int b;";
	SyntaxHighlighter highlighter(SourceLanguage::CPlusPlus);
	std::vector<Token> tokens = highlighter.Highlight(text);
	CPPUNIT_ASSERT(CoversText(tokens, text));
	CPPUNIT_ASSERT_EQUAL(3, highlighter.LineCount());

	CPPUNIT_ASSERT_EQUAL(std::string("Comment"),
		KindOf(tokens, text, "/* one\ntwo\nthree */"));
	CPPUNIT_ASSERT_EQUAL(std::string("mixed"), KindOf(tokens, text, "int b"));
	CPPUNIT_ASSERT_EQUAL(std::string("Type"),
		KindOf(tokens, text, "int", text.find("*/")));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, "b;"));

	highlighter.Highlight(text + "\n");
	CPPUNIT_ASSERT_EQUAL(4, highlighter.LineCount());
}


void
SyntaxHighlighterTest::TestLanguageKeywords()
{
	std::string text = "class restrict _Bool bool";
	std::vector<Token> cTokens
		= SyntaxHighlighter(SourceLanguage::C).Highlight(text);
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(cTokens, text, "class"));
	CPPUNIT_ASSERT_EQUAL(std::string("Keyword"),
		KindOf(cTokens, text, "restrict"));
	CPPUNIT_ASSERT_EQUAL(std::string("Keyword"),
		KindOf(cTokens, text, "_Bool"));
	CPPUNIT_ASSERT_EQUAL(std::string("Type"), KindOf(cTokens, text, "bool"));

	std::vector<Token> cppTokens = HighlightCPlusPlus(text);
	CPPUNIT_ASSERT_EQUAL(std::string("Keyword"),
		KindOf(cppTokens, text, "class"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(cppTokens, text, "restrict"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(cppTokens, text, "_Bool"));
}


void
SyntaxHighlighterTest::TestUpdateRescansUntilStateMatches()
{
	std::string text =
		"int a = 1;\nint b = 2;\nint c = 3;\nint d = 4;\nint e = 5;\n";
	SyntaxHighlighter highlighter(SourceLanguage::CPlusPlus);
	highlighter.Highlight(text);
	CPPUNIT_ASSERT_EQUAL(6, highlighter.LineCount());

	// "/*" opens a comment that runs to the end of the text.
	std::string commented = text;
	commented.insert(11, "/*");
	int32_t offset = -1;
	int32_t length = -1;
	std::vector<Token> tokens = highlighter.Update(commented, 1, 0, offset,
		length);
	CPPUNIT_ASSERT_EQUAL(11, offset);
	CPPUNIT_ASSERT_EQUAL(offset + length, (int32_t)commented.size());
	CPPUNIT_ASSERT(CoversRange(tokens, offset, length));
	CPPUNIT_ASSERT_EQUAL(std::string("Comment"),
		KindOf(tokens, commented, "int e = 5;"));
	CPPUNIT_ASSERT(MatchesFullHighlight(tokens, commented, offset, length));
	CPPUNIT_ASSERT_EQUAL(6, highlighter.LineCount());

	// A plain identifier only changes its own line.
	highlighter.Highlight(text);
	std::string renamed = text;
	renamed.insert(26, "x");
	tokens = highlighter.Update(renamed, 2, 0, offset, length);
	CPPUNIT_ASSERT_EQUAL(22, offset);
	CPPUNIT_ASSERT_EQUAL(length, (int32_t)std::string("int cx = 3;\n").size());
	CPPUNIT_ASSERT(CoversRange(tokens, offset, length));
	CPPUNIT_ASSERT(MatchesFullHighlight(tokens, renamed, offset, length));

	// Inserting a line rescans the edited line and the new one.
	highlighter.Highlight(text);
	std::string inserted = text;
	inserted.insert(10, "\nint q = 0;");
	tokens = highlighter.Update(inserted, 0, 1, offset, length);
	CPPUNIT_ASSERT_EQUAL(0, offset);
	CPPUNIT_ASSERT_EQUAL(length,
		(int32_t)std::string("int a = 1;\nint q = 0;\n").size());
	CPPUNIT_ASSERT(CoversRange(tokens, offset, length));
	CPPUNIT_ASSERT_EQUAL(7, highlighter.LineCount());
}


void
SyntaxHighlighterTest::TestUpdateAfterRemovingLines()
{
	std::string text =
		"int a;\n/* start\nstill */\nint b;\nint c;\n";
	SyntaxHighlighter highlighter(SourceLanguage::CPlusPlus);
	highlighter.Highlight(text);
	CPPUNIT_ASSERT_EQUAL(6, highlighter.LineCount());

	// Removing both comment lines leaves line 1 unchanged in state.
	std::string removed = "int a;\nint b;\nint c;\n";
	int32_t offset = -1;
	int32_t length = -1;
	std::vector<Token> tokens = highlighter.Update(removed, 1, -2, offset,
		length);
	CPPUNIT_ASSERT_EQUAL(4, highlighter.LineCount());
	CPPUNIT_ASSERT_EQUAL(7, offset);
	CPPUNIT_ASSERT_EQUAL(7, length);
	CPPUNIT_ASSERT(CoversRange(tokens, offset, length));
	CPPUNIT_ASSERT_EQUAL(std::string("Type"),
		KindOf(tokens, removed, "int", 7));

	// Removing only the closing line leaves the comment open to the end.
	highlighter.Highlight(text);
	std::string unclosed = "int a;\n/* start\nint b;\nint c;\n";
	tokens = highlighter.Update(unclosed, 2, -1, offset, length);
	CPPUNIT_ASSERT_EQUAL(5, highlighter.LineCount());
	CPPUNIT_ASSERT_EQUAL(16, offset);
	CPPUNIT_ASSERT_EQUAL(offset + length, (int32_t)unclosed.size());
	CPPUNIT_ASSERT(CoversRange(tokens, offset, length));
	CPPUNIT_ASSERT_EQUAL(std::string("Comment"),
		KindOf(tokens, unclosed, "int c;"));
	CPPUNIT_ASSERT(MatchesFullHighlight(tokens, unclosed, offset, length));
}


void
SyntaxHighlighterTest::TestUpdateWithoutHighlight()
{
	std::string text = "int a;\nint b;";
	SyntaxHighlighter highlighter(SourceLanguage::CPlusPlus);
	int32_t offset = -1;
	int32_t length = -1;
	std::vector<Token> tokens = highlighter.Update(text, 1, 0, offset,
		length);
	CPPUNIT_ASSERT_EQUAL(0, offset);
	CPPUNIT_ASSERT_EQUAL(length, (int32_t)text.size());
	CPPUNIT_ASSERT(CoversText(tokens, text));
	CPPUNIT_ASSERT_EQUAL(2, highlighter.LineCount());

	highlighter.SetLanguage(SourceLanguage::C);
	CPPUNIT_ASSERT_EQUAL(0, highlighter.LineCount());
	CPPUNIT_ASSERT_EQUAL(SourceLanguage::C, highlighter.Language());
}


void
SyntaxHighlighterTest::TestHelloHaikuSource()
{
	std::string path = SourcePath("examples/HelloHaiku/src/main.cpp");
	std::string text = ReadTextFile(path);
	CPPUNIT_ASSERT(!text.empty());

	SyntaxHighlighter highlighter(SourceLanguageForPath(path));
	CPPUNIT_ASSERT_EQUAL(SourceLanguage::CPlusPlus, highlighter.Language());
	std::vector<Token> tokens = highlighter.Highlight(text);
	CPPUNIT_ASSERT(CoversText(tokens, text));
	CPPUNIT_ASSERT(!tokens.empty());
	CPPUNIT_ASSERT_EQUAL(0, tokens[0].offset);
	CPPUNIT_ASSERT_EQUAL(std::string("Comment"),
		std::string(KindName(tokens[0].kind)));

	CPPUNIT_ASSERT_EQUAL(std::string("Comment"),
		KindOf(tokens, text, "Copyright 2026"));
	CPPUNIT_ASSERT_EQUAL(std::string("Comment"),
		KindOf(tokens, text, "MIT License.\n */"));
	CPPUNIT_ASSERT_EQUAL(std::string("Preprocessor"),
		KindOf(tokens, text, "#include "));
	CPPUNIT_ASSERT_EQUAL(std::string("String"),
		KindOf(tokens, text, "<Application.h>"));
	CPPUNIT_ASSERT_EQUAL(std::string("String"),
		KindOf(tokens, text, "<Window.h>"));
	CPPUNIT_ASSERT_EQUAL(std::string("Keyword"),
		KindOf(tokens, text, "static"));
	CPPUNIT_ASSERT_EQUAL(std::string("Keyword"),
		KindOf(tokens, text, "const", text.find("static")));
	CPPUNIT_ASSERT_EQUAL(std::string("Type"),
		KindOf(tokens, text, "char", text.find("static")));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, text, "kSignature"));
	CPPUNIT_ASSERT_EQUAL(std::string("String"), KindOf(tokens, text,
		"\"application/x-vnd.HiLo-HelloHaiku\""));
	CPPUNIT_ASSERT_EQUAL(std::string("mixed"),
		KindOf(tokens, text, "int\nmain"));
	CPPUNIT_ASSERT_EQUAL(std::string("mixed"), KindOf(tokens, text, "int\n"));
	CPPUNIT_ASSERT_EQUAL(std::string("Type"),
		KindOf(tokens, text, "int", text.find("\nint\n")));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, "main()"));
	CPPUNIT_ASSERT_EQUAL(std::string("Keyword"), KindOf(tokens, text, "new"));
	CPPUNIT_ASSERT_EQUAL(std::string("String"),
		KindOf(tokens, text, "\"Hello, Haiku!\""));
	CPPUNIT_ASSERT_EQUAL(std::string("Keyword"),
		KindOf(tokens, text, "return"));
	CPPUNIT_ASSERT_EQUAL(std::string("Number"), KindOf(tokens, text, "100"));
}


void
SyntaxHighlighterTest::TestRawStringSingleLine()
{
	std::string text = "auto s = R\"(a \"quoted\" \\n)\"; int x;";
	SyntaxHighlighter highlighter(SourceLanguage::CPlusPlus);
	std::vector<Token> tokens = highlighter.Highlight(text);
	CPPUNIT_ASSERT(CoversText(tokens, text));
	CPPUNIT_ASSERT_EQUAL(1, highlighter.LineCount());
	CPPUNIT_ASSERT_EQUAL(std::string("String"),
		KindOf(tokens, text, "R\"(a \"quoted\" \\n)\""));
	CPPUNIT_ASSERT_EQUAL(std::string("Keyword"), KindOf(tokens, text, "auto"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, "; "));
	CPPUNIT_ASSERT_EQUAL(std::string("Type"), KindOf(tokens, text, "int"));

	// A delimiter longer than 16 characters makes it an ordinary string.
	std::string invalid = "R\"12345678901234567(x)12345678901234567\" y";
	tokens = highlighter.Highlight(invalid);
	CPPUNIT_ASSERT(CoversText(tokens, invalid));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, invalid, "R"));
	CPPUNIT_ASSERT_EQUAL(std::string("String"),
		KindOf(tokens, invalid, invalid.substr(1, invalid.size() - 3)));
}


void
SyntaxHighlighterTest::TestRawStringAcrossLines()
{
	std::string text =
		"const char* s = u8R\"(one\n"
		"two // not a comment\n"
		"three)\"; int y;\n";
	SyntaxHighlighter highlighter(SourceLanguage::CPlusPlus);
	std::vector<Token> tokens = highlighter.Highlight(text);
	CPPUNIT_ASSERT(CoversText(tokens, text));
	CPPUNIT_ASSERT_EQUAL(4, highlighter.LineCount());
	CPPUNIT_ASSERT_EQUAL(std::string("String"), KindOf(tokens, text,
		"u8R\"(one\ntwo // not a comment\nthree)\""));
	CPPUNIT_ASSERT_EQUAL(std::string("String"),
		KindOf(tokens, text, "\n", text.find("one")));
	CPPUNIT_ASSERT_EQUAL(std::string("Type"), KindOf(tokens, text, "int"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, text, "\n", text.find("y;")));
}


void
SyntaxHighlighterTest::TestRawStringWithDelimiter()
{
	std::string text =
		"auto s = LR\"xy(body )\" still\n"
		"more )\" here)xy\"; int z;";
	std::vector<Token> tokens = HighlightCPlusPlus(text);
	CPPUNIT_ASSERT(CoversText(tokens, text));
	CPPUNIT_ASSERT_EQUAL(std::string("String"), KindOf(tokens, text,
		"LR\"xy(body )\" still\nmore )\" here)xy\""));
	CPPUNIT_ASSERT_EQUAL(std::string("Type"), KindOf(tokens, text, "int"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, " z;"));
}


void
SyntaxHighlighterTest::TestUpdateOpensRawString()
{
	std::string text = "int a;\nint b;\nint c;\nint d;\nint e;\n";
	SyntaxHighlighter highlighter(SourceLanguage::CPlusPlus);
	highlighter.Highlight(text);

	std::string opened = text;
	opened.insert(7, "R\"(");
	int32_t offset = -1;
	int32_t length = -1;
	std::vector<Token> tokens = highlighter.Update(opened, 1, 0, offset,
		length);
	CPPUNIT_ASSERT_EQUAL(7, offset);
	CPPUNIT_ASSERT_EQUAL(offset + length, (int32_t)opened.size());
	CPPUNIT_ASSERT(CoversRange(tokens, offset, length));
	CPPUNIT_ASSERT_EQUAL(std::string("String"),
		KindOf(tokens, opened, "int e;\n"));
	CPPUNIT_ASSERT(MatchesFullHighlight(tokens, opened, offset, length));

	// Closing it again rescans to the end and restores the code.
	std::string closed = opened;
	closed.insert(opened.find("int b;") + 6, ")\"");
	tokens = highlighter.Update(closed, 1, 0, offset, length);
	CPPUNIT_ASSERT_EQUAL(7, offset);
	CPPUNIT_ASSERT_EQUAL(offset + length, (int32_t)closed.size());
	CPPUNIT_ASSERT_EQUAL(std::string("Type"),
		KindOf(tokens, closed, "int", closed.find("c;") - 4));
	CPPUNIT_ASSERT(MatchesFullHighlight(tokens, closed, offset, length));
}


void
SyntaxHighlighterTest::TestUpdateComparesRawDelimiters()
{
	std::string text = "auto s = R\"a(\nx )b\" y\nint z;\n";
	SyntaxHighlighter highlighter(SourceLanguage::CPlusPlus);
	std::vector<Token> tokens = highlighter.Highlight(text);
	CPPUNIT_ASSERT_EQUAL(std::string("String"), KindOf(tokens, text, "int z;"));

	// Both versions of line 0 end inside a raw string, but with different
	// delimiters, so the following lines must be rescanned.
	std::string changed = text;
	changed[11] = 'b';
	int32_t offset = -1;
	int32_t length = -1;
	tokens = highlighter.Update(changed, 0, 0, offset, length);
	CPPUNIT_ASSERT_EQUAL(0, offset);
	CPPUNIT_ASSERT_EQUAL(offset + length, (int32_t)changed.size());
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, changed, " y"));
	CPPUNIT_ASSERT_EQUAL(std::string("Type"), KindOf(tokens, changed, "int"));
	CPPUNIT_ASSERT(MatchesFullHighlight(tokens, changed, offset, length));
}


void
SyntaxHighlighterTest::TestRdef()
{
	std::string text =
		"/* Resources. */\n"
		"#include \"Constants.h\"\n"
		"resource app_signature \"application/x-vnd.Test\";\n"
		"resource app_version {\n"
		"\tmajor = 0,\n"
		"\tvariety = B_APPV_DEVELOPMENT,\n"
		"\tshort_info = \"Test\"\n"
		"};\n"
		"resource(1, \"icon\") array { $\"6E6369660\" };\n"
		"type class int32 flags = true;\n";
	SyntaxHighlighter highlighter(SourceLanguageForPath("Test.rdef"));
	CPPUNIT_ASSERT_EQUAL(SourceLanguage::Rdef, highlighter.Language());
	std::vector<Token> tokens = highlighter.Highlight(text);
	CPPUNIT_ASSERT(CoversText(tokens, text));

	CPPUNIT_ASSERT_EQUAL(std::string("Comment"),
		KindOf(tokens, text, "/* Resources. */"));
	CPPUNIT_ASSERT_EQUAL(std::string("Preprocessor"),
		KindOf(tokens, text, "#include "));
	CPPUNIT_ASSERT_EQUAL(std::string("String"),
		KindOf(tokens, text, "\"Constants.h\""));
	CPPUNIT_ASSERT_EQUAL(std::string("Keyword"),
		KindOf(tokens, text, "resource"));
	CPPUNIT_ASSERT_EQUAL(std::string("Keyword"),
		KindOf(tokens, text, "app_signature"));
	CPPUNIT_ASSERT_EQUAL(std::string("String"),
		KindOf(tokens, text, "\"application/x-vnd.Test\""));
	CPPUNIT_ASSERT_EQUAL(std::string("Keyword"),
		KindOf(tokens, text, "app_version"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, "major"));
	CPPUNIT_ASSERT_EQUAL(std::string("mixed"), KindOf(tokens, text, "0,"));
	CPPUNIT_ASSERT_EQUAL(std::string("Number"), KindOf(tokens, text, "0"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, text, "B_APPV_DEVELOPMENT"));
	CPPUNIT_ASSERT_EQUAL(std::string("Keyword"), KindOf(tokens, text, "array"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, "$"));
	CPPUNIT_ASSERT_EQUAL(std::string("String"),
		KindOf(tokens, text, "\"6E6369660\""));
	CPPUNIT_ASSERT_EQUAL(std::string("Keyword"), KindOf(tokens, text, "type"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, "class"));
	CPPUNIT_ASSERT_EQUAL(std::string("Type"), KindOf(tokens, text, "int32"));
	CPPUNIT_ASSERT_EQUAL(std::string("Keyword"), KindOf(tokens, text, "true"));
}


void
SyntaxHighlighterTest::TestSourceLanguageForPathMarkdown()
{
	CPPUNIT_ASSERT_EQUAL(SourceLanguage::Markdown,
		SourceLanguageForPath("README.md"));
	CPPUNIT_ASSERT_EQUAL(SourceLanguage::Markdown,
		SourceLanguageForPath("docs/roadmap.markdown"));
	CPPUNIT_ASSERT_EQUAL(SourceLanguage::Markdown,
		SourceLanguageForPath("NOTES.MD"));
	CPPUNIT_ASSERT_EQUAL(SourceLanguage::Markdown,
		SourceLanguageForPath("a.Markdown"));
	CPPUNIT_ASSERT_EQUAL(SourceLanguage::None, SourceLanguageForPath("a.mdx"));
	CPPUNIT_ASSERT_EQUAL(SourceLanguage::None, SourceLanguageForPath("md"));
	CPPUNIT_ASSERT_EQUAL(SourceLanguage::None,
		SourceLanguageForPath("dir.md/README"));
	CPPUNIT_ASSERT_EQUAL(SourceLanguage::None, SourceLanguageForPath("A.CPP"));
}


void
SyntaxHighlighterTest::TestMarkdownHeadings()
{
	std::string text =
		"# Title\n"
		"###### Six *em* ######\n"
		"####### Seven\n"
		"#hashtag\n"
		"   ## Indented\n"
		"    # Code\n"
		"#\tTab\n"
		"#\n"
		"Text # not";
	std::vector<Token> tokens = HighlightMarkdown(text);
	CPPUNIT_ASSERT(CoversText(tokens, text));

	CPPUNIT_ASSERT_EQUAL(std::string("Heading"),
		KindOf(tokens, text, "# Title"));
	CPPUNIT_ASSERT_EQUAL(std::string("mixed"), KindOf(tokens, text, "Title\n"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, "\n"));
	CPPUNIT_ASSERT_EQUAL(std::string("Heading"),
		KindOf(tokens, text, "###### Six *em* ######"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, text, "####### Seven"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, text, "#hashtag"));
	CPPUNIT_ASSERT_EQUAL(std::string("Heading"),
		KindOf(tokens, text, "   ## Indented"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, text, "    # Code"));
	CPPUNIT_ASSERT_EQUAL(std::string("Heading"),
		KindOf(tokens, text, "#\tTab"));
	CPPUNIT_ASSERT_EQUAL(std::string("Heading"),
		KindOf(tokens, text, "#", text.find("#\nText")));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, text, "Text # not"));
}


void
SyntaxHighlighterTest::TestMarkdownBulletsAndQuotes()
{
	std::string text =
		"- one\n"
		"* two\n"
		"+ three\n"
		"  - nested\n"
		"12. twelve\n"
		"3) three\n"
		"-not\n"
		"2019 was\n"
		"> quoted\n"
		"> > nested quote\n"
		"> - quoted item\n"
		"---\n"
		"* * *\n"
		" ___ \n"
		"--- text\n";
	std::vector<Token> tokens = HighlightMarkdown(text);
	CPPUNIT_ASSERT(CoversText(tokens, text));

	CPPUNIT_ASSERT_EQUAL(std::string("Marker"), KindOf(tokens, text, "-"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, " one\n"));
	CPPUNIT_ASSERT_EQUAL(std::string("Marker"), KindOf(tokens, text, "*"));
	CPPUNIT_ASSERT_EQUAL(std::string("Marker"), KindOf(tokens, text, "+"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, text, "  ", text.find("  - nested")));
	CPPUNIT_ASSERT_EQUAL(std::string("Marker"),
		KindOf(tokens, text, "-", text.find("- nested")));
	CPPUNIT_ASSERT_EQUAL(std::string("Marker"), KindOf(tokens, text, "12."));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, " twelve"));
	CPPUNIT_ASSERT_EQUAL(std::string("Marker"), KindOf(tokens, text, "3)"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, "-not"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, text, "2019 was"));

	CPPUNIT_ASSERT_EQUAL(std::string("Marker"), KindOf(tokens, text, ">"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, text, " quoted\n"));
	size_t nested = text.find("> > ");
	CPPUNIT_ASSERT_EQUAL(std::string("Marker"),
		KindOf(tokens, text, ">", nested));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, text, " ", nested + 1));
	CPPUNIT_ASSERT_EQUAL(std::string("Marker"),
		KindOf(tokens, text, ">", nested + 2));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, text, " nested quote"));
	CPPUNIT_ASSERT_EQUAL(std::string("Marker"),
		KindOf(tokens, text, "-", text.find("- quoted")));

	CPPUNIT_ASSERT_EQUAL(std::string("Marker"),
		KindOf(tokens, text, "---", text.find("---\n")));
	CPPUNIT_ASSERT_EQUAL(std::string("Marker"), KindOf(tokens, text, "* * *"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, text, " ", text.find(" ___")));
	CPPUNIT_ASSERT_EQUAL(std::string("Marker"), KindOf(tokens, text, "___ "));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, text, "--- text"));
}


void
SyntaxHighlighterTest::TestMarkdownEmphasis()
{
	std::string text =
		"*italic* and _also_ and **bold** and __strong__\n"
		"**bold** with *italic* on one line\n"
		"***both*** and snake_case_name and 2 * 3 * 4\n"
		"*unclosed and ** spaced **\n"
		"\\*escaped\\*\n";
	std::vector<Token> tokens = HighlightMarkdown(text);
	CPPUNIT_ASSERT(CoversText(tokens, text));

	CPPUNIT_ASSERT_EQUAL(std::string("Emphasis"),
		KindOf(tokens, text, "*italic*"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, " and "));
	CPPUNIT_ASSERT_EQUAL(std::string("Emphasis"),
		KindOf(tokens, text, "_also_"));
	CPPUNIT_ASSERT_EQUAL(std::string("Emphasis"),
		KindOf(tokens, text, "**bold**"));
	CPPUNIT_ASSERT_EQUAL(std::string("Emphasis"),
		KindOf(tokens, text, "__strong__"));

	size_t both = text.find("**bold** with");
	CPPUNIT_ASSERT_EQUAL(std::string("Emphasis"),
		KindOf(tokens, text, "**bold**", both));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, " with "));
	CPPUNIT_ASSERT_EQUAL(std::string("Emphasis"),
		KindOf(tokens, text, "*italic*", both));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, text, " on one line"));

	CPPUNIT_ASSERT_EQUAL(std::string("Emphasis"),
		KindOf(tokens, text, "***both***"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, text, "snake_case_name"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, text, "2 * 3 * 4"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, text, "*unclosed and ** spaced **"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, text, "\\*escaped\\*"));
}


void
SyntaxHighlighterTest::TestMarkdownCodeSpans()
{
	std::string text =
		"Use `make test` or ``a ` b`` and `*not em*`, not `unclosed\n";
	std::vector<Token> tokens = HighlightMarkdown(text);
	CPPUNIT_ASSERT(CoversText(tokens, text));

	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, "Use "));
	CPPUNIT_ASSERT_EQUAL(std::string("Code"),
		KindOf(tokens, text, "`make test`"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, " or "));
	CPPUNIT_ASSERT_EQUAL(std::string("Code"),
		KindOf(tokens, text, "``a ` b``"));
	CPPUNIT_ASSERT_EQUAL(std::string("Code"),
		KindOf(tokens, text, "`*not em*`"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, text, ", not `unclosed\n"));
}


void
SyntaxHighlighterTest::TestMarkdownFencedBlocks()
{
	std::string text =
		"Text\n"
		"~~~~ info\n"
		"inside ~~~ not closed\n"
		"~~~\n"
		"# not a heading\n"
		"```\n"
		"~~~~~\n"
		"after *em*\n"
		"```cpp\n"
		"int x; // `x`\n"
		"```\n"
		"tail\n"
		"``` not `a fence`\n"
		"~~~\n"
		"open to the end";
	SyntaxHighlighter highlighter(SourceLanguage::Markdown);
	std::vector<Token> tokens = highlighter.Highlight(text);
	CPPUNIT_ASSERT(CoversText(tokens, text));
	CPPUNIT_ASSERT_EQUAL(15, highlighter.LineCount());

	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, "Text\n"));
	CPPUNIT_ASSERT_EQUAL(std::string("Marker"),
		KindOf(tokens, text, "~~~~ info"));
	CPPUNIT_ASSERT_EQUAL(std::string("Code"),
		KindOf(tokens, text, "\ninside ~~~ not closed\n"));
	CPPUNIT_ASSERT_EQUAL(std::string("Code"),
		KindOf(tokens, text, "~~~\n# not a heading\n```\n"));
	CPPUNIT_ASSERT_EQUAL(std::string("Marker"), KindOf(tokens, text, "~~~~~"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, text, "\nafter "));
	CPPUNIT_ASSERT_EQUAL(std::string("Emphasis"), KindOf(tokens, text, "*em*"));
	CPPUNIT_ASSERT_EQUAL(std::string("Marker"), KindOf(tokens, text, "```cpp"));
	CPPUNIT_ASSERT_EQUAL(std::string("Code"),
		KindOf(tokens, text, "\nint x; // `x`\n"));
	CPPUNIT_ASSERT_EQUAL(std::string("Marker"),
		KindOf(tokens, text, "```", text.find("```\ntail")));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, text, "\ntail\n"));

	// A backtick fence's info string may not contain a backtick.
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, text, "``` not "));
	CPPUNIT_ASSERT_EQUAL(std::string("Code"),
		KindOf(tokens, text, "`a fence`"));

	// An unclosed fence runs to the end of the text.
	CPPUNIT_ASSERT_EQUAL(std::string("Marker"),
		KindOf(tokens, text, "~~~", text.find("~~~\nopen")));
	CPPUNIT_ASSERT_EQUAL(std::string("Code"),
		KindOf(tokens, text, "\nopen to the end"));
}


void
SyntaxHighlighterTest::TestMarkdownLinks()
{
	std::string text =
		"See [the docs](https://example.com/a_(b)) and [x](y).\n"
		"Mail <mailto:dev@example.com> or <https://haiku-os.org>, not <b>.\n"
		"Bare https://example.com/path, and (http://x.org/a_b_c).\n"
		"[not a link] (spaced) and nohttps://x and <https://a b>\n"
		"![image](icon.png)\n";
	std::vector<Token> tokens = HighlightMarkdown(text);
	CPPUNIT_ASSERT(CoversText(tokens, text));

	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, "See "));
	CPPUNIT_ASSERT_EQUAL(std::string("Link"),
		KindOf(tokens, text, "[the docs](https://example.com/a_(b))"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, " and "));
	CPPUNIT_ASSERT_EQUAL(std::string("Link"), KindOf(tokens, text, "[x](y)"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, ".\n"));

	CPPUNIT_ASSERT_EQUAL(std::string("Link"),
		KindOf(tokens, text, "<mailto:dev@example.com>"));
	CPPUNIT_ASSERT_EQUAL(std::string("Link"),
		KindOf(tokens, text, "<https://haiku-os.org>"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, text, ", not <b>."));

	CPPUNIT_ASSERT_EQUAL(std::string("Link"),
		KindOf(tokens, text, "https://example.com/path"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, ", and ("));
	CPPUNIT_ASSERT_EQUAL(std::string("Link"),
		KindOf(tokens, text, "http://x.org/a_b_c"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, text, ").", text.find("a_b_c")));

	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, text, "[not a link] (spaced)"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, text, "nohttps://x"));
	size_t open = text.find("<https://a b>");
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, "<", open));
	CPPUNIT_ASSERT_EQUAL(std::string("Link"),
		KindOf(tokens, text, "https://a", open));

	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, "!"));
	CPPUNIT_ASSERT_EQUAL(std::string("Link"),
		KindOf(tokens, text, "[image](icon.png)"));
}


void
SyntaxHighlighterTest::TestMarkdownUpdate()
{
	std::string text = "# Title\n```\ncode\n```\n*after*\n";
	SyntaxHighlighter highlighter(SourceLanguage::Markdown);
	highlighter.Highlight(text);
	CPPUNIT_ASSERT_EQUAL(6, highlighter.LineCount());

	// An edit inside the fence only rescans its own line.
	std::string edited = text;
	edited.insert(14, "`*");
	int32_t offset = -1;
	int32_t length = -1;
	std::vector<Token> tokens = highlighter.Update(edited, 2, 0, offset,
		length);
	CPPUNIT_ASSERT_EQUAL(12, offset);
	CPPUNIT_ASSERT_EQUAL(length, (int32_t)std::string("co`*de\n").size());
	CPPUNIT_ASSERT(CoversRange(tokens, offset, length));
	CPPUNIT_ASSERT_EQUAL(std::string("Code"), KindOf(tokens, edited, "co`*de"));
	CPPUNIT_ASSERT(MatchesFullHighlight(tokens, edited, offset, length,
		SourceLanguage::Markdown));

	// Removing the closing fence leaves the block open to the end.
	highlighter.Highlight(text);
	std::string unclosed = "# Title\n```\ncode\n*after*\n";
	tokens = highlighter.Update(unclosed, 3, -1, offset, length);
	CPPUNIT_ASSERT_EQUAL(5, highlighter.LineCount());
	CPPUNIT_ASSERT_EQUAL(17, offset);
	CPPUNIT_ASSERT_EQUAL(offset + length, (int32_t)unclosed.size());
	CPPUNIT_ASSERT(CoversRange(tokens, offset, length));
	CPPUNIT_ASSERT_EQUAL(std::string("Code"),
		KindOf(tokens, unclosed, "*after*"));
	CPPUNIT_ASSERT(MatchesFullHighlight(tokens, unclosed, offset, length,
		SourceLanguage::Markdown));

	// Putting it back closes the block again.
	tokens = highlighter.Update(text, 3, 1, offset, length);
	CPPUNIT_ASSERT_EQUAL(6, highlighter.LineCount());
	CPPUNIT_ASSERT_EQUAL(17, offset);
	CPPUNIT_ASSERT_EQUAL(offset + length, (int32_t)text.size());
	CPPUNIT_ASSERT_EQUAL(std::string("Emphasis"),
		KindOf(tokens, text, "*after*"));
	CPPUNIT_ASSERT(MatchesFullHighlight(tokens, text, offset, length,
		SourceLanguage::Markdown));

	// Inserting a fence line before the code closes the block early, so
	// the old closing fence opens a new one.
	highlighter.Highlight(text);
	std::string inserted = text;
	inserted.insert(12, "```\n");
	tokens = highlighter.Update(inserted, 2, 1, offset, length);
	CPPUNIT_ASSERT_EQUAL(7, highlighter.LineCount());
	CPPUNIT_ASSERT_EQUAL(12, offset);
	CPPUNIT_ASSERT_EQUAL(offset + length, (int32_t)inserted.size());
	CPPUNIT_ASSERT(CoversRange(tokens, offset, length));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, inserted, "code\n"));
	CPPUNIT_ASSERT_EQUAL(std::string("Code"),
		KindOf(tokens, inserted, "*after*"));
	CPPUNIT_ASSERT(MatchesFullHighlight(tokens, inserted, offset, length,
		SourceLanguage::Markdown));
}


void
SyntaxHighlighterTest::TestMarkdownSetextHeadings()
{
	std::string text =
		"Title\n"
		"=====\n"
		"\n"
		"Sub *em*\n"
		"---\n"
		"\n"
		"First line\n"
		"last line\n"
		"  ===  \n"
		"\n"
		"Short\n"
		"-\n"
		"\n"
		"Four\n"
		"    ---\n"
		"\n"
		"===\n"
		"\n"
		"Not an\n"
		"== =\n";
	std::vector<Token> tokens = HighlightMarkdown(text);
	CPPUNIT_ASSERT(CoversText(tokens, text));

	CPPUNIT_ASSERT_EQUAL(std::string("Heading"), KindOf(tokens, text, "Title"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, text, "\n", text.find("Title")));
	CPPUNIT_ASSERT_EQUAL(std::string("Heading"), KindOf(tokens, text, "====="));
	CPPUNIT_ASSERT_EQUAL(std::string("Heading"),
		KindOf(tokens, text, "Sub *em*"));
	CPPUNIT_ASSERT_EQUAL(std::string("Heading"), KindOf(tokens, text, "---"));

	// Only the paragraph's last line is coloured.
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, text, "First line"));
	CPPUNIT_ASSERT_EQUAL(std::string("Heading"),
		KindOf(tokens, text, "last line"));
	CPPUNIT_ASSERT_EQUAL(std::string("Heading"),
		KindOf(tokens, text, "  ===  "));

	CPPUNIT_ASSERT_EQUAL(std::string("Heading"), KindOf(tokens, text, "Short"));
	CPPUNIT_ASSERT_EQUAL(std::string("Heading"),
		KindOf(tokens, text, "-", text.find("Short")));

	// Four spaces make a lazy continuation line, not an underline.
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, "Four"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, text, "    ---"));

	// "===" without a paragraph above is text.
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, text, "===", text.find("\n===\n") + 1));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, "Not an"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, "== ="));
}


void
SyntaxHighlighterTest::TestMarkdownSetextBreaks()
{
	std::string text =
		"---\n"
		"Text\n"
		"\n"
		"---\n"
		"- item\n"
		"---\n"
		"> quote\n"
		"---\n"
		"# ATX\n"
		"---\n"
		"```\n"
		"Fenced\n"
		"---\n"
		"```\n"
		"- list\n"
		"lazy\n"
		"---\n"
		"Para\n"
		"***\n"
		"Foo\n"
		"1. one\n"
		"---\n"
		"Bar\n"
		"2. two\n"
		"---\n";
	std::vector<Token> tokens = HighlightMarkdown(text);
	CPPUNIT_ASSERT(CoversText(tokens, text));

	// A thematic break as the first line, after a blank line, a list item
	// and a block quote; and after an ATX heading.
	size_t from = 0;
	for (int i = 0; i < 4; i++) {
		size_t dashes = text.find("---\n", from);
		CPPUNIT_ASSERT_EQUAL(std::string("Marker"),
			KindOf(tokens, text, "---", dashes));
		from = dashes + 1;
	}
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, "Text"));
	CPPUNIT_ASSERT_EQUAL(std::string("Heading"), KindOf(tokens, text, "# ATX"));
	CPPUNIT_ASSERT_EQUAL(std::string("Marker"),
		KindOf(tokens, text, "---", text.find("# ATX")));

	CPPUNIT_ASSERT_EQUAL(std::string("Code"), KindOf(tokens, text, "Fenced"));
	CPPUNIT_ASSERT_EQUAL(std::string("Code"),
		KindOf(tokens, text, "---", text.find("Fenced")));

	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, "lazy"));
	CPPUNIT_ASSERT_EQUAL(std::string("Marker"),
		KindOf(tokens, text, "---", text.find("lazy")));

	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, "Para"));
	CPPUNIT_ASSERT_EQUAL(std::string("Marker"), KindOf(tokens, text, "***"));

	// "1." starts a list after a paragraph; "2." does not, so that line
	// is the paragraph's last line and the dashes underline it.
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, "Foo"));
	CPPUNIT_ASSERT_EQUAL(std::string("Marker"), KindOf(tokens, text, "1."));
	CPPUNIT_ASSERT_EQUAL(std::string("Marker"),
		KindOf(tokens, text, "---", text.find("1. one")));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, "Bar"));
	CPPUNIT_ASSERT_EQUAL(std::string("Heading"),
		KindOf(tokens, text, "2. two"));
	CPPUNIT_ASSERT_EQUAL(std::string("Heading"),
		KindOf(tokens, text, "---", text.find("2. two")));
}


void
SyntaxHighlighterTest::TestMarkdownSetextTables()
{
	std::string text =
		"| a | b |\n"
		"|---|---|\n"
		"| c | d |\n"
		"===\n"
		"---\n"
		"\n"
		"a | b\n"
		"--- | ---\n"
		"\n"
		"Text\n"
		"| e | f |\n"
		"|---|---|\n"
		"---\n"
		"\n"
		"| g | h |\n"
		"---\n";
	std::vector<Token> tokens = HighlightMarkdown(text);
	CPPUNIT_ASSERT(CoversText(tokens, text));

	// The delimiter row makes a table; "===" in it is a row, and "---"
	// ends it as a thematic break.
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, text, "| a | b |"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, text, "|---|---|"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, text, "| c | d |"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, "==="));
	CPPUNIT_ASSERT_EQUAL(std::string("Marker"),
		KindOf(tokens, text, "---", text.find("===")));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, "a | b"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, text, "--- | ---"));

	// A delimiter row after a two-line paragraph is paragraph text, so the
	// dashes below it underline it.
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, text, "| e | f |"));
	CPPUNIT_ASSERT_EQUAL(std::string("Heading"),
		KindOf(tokens, text, "|---|---|", text.find("| e | f |")));

	// Without a delimiter row a row is paragraph text and md4c makes it a
	// setext heading.
	CPPUNIT_ASSERT_EQUAL(std::string("Heading"),
		KindOf(tokens, text, "| g | h |"));
	CPPUNIT_ASSERT_EQUAL(std::string("Heading"),
		KindOf(tokens, text, "---", text.find("| g | h |")));
}


void
SyntaxHighlighterTest::TestMarkdownSetextUpdate()
{
	std::string text = "# Top\n\nTitle\n";
	SyntaxHighlighter highlighter(SourceLanguage::Markdown);
	highlighter.Highlight(text);

	// Typing the underline recolours the line above it.
	std::string underlined = text + "=";
	int32_t offset = -1;
	int32_t length = -1;
	std::vector<Token> tokens = highlighter.Update(underlined, 3, 0, offset,
		length);
	CPPUNIT_ASSERT_EQUAL((int32_t)text.find("Title"), offset);
	CPPUNIT_ASSERT_EQUAL(offset + length, (int32_t)underlined.size());
	CPPUNIT_ASSERT(CoversRange(tokens, offset, length));
	CPPUNIT_ASSERT_EQUAL(std::string("Heading"),
		KindOf(tokens, underlined, "Title"));
	CPPUNIT_ASSERT_EQUAL(std::string("Heading"),
		KindOf(tokens, underlined, "=", offset));
	CPPUNIT_ASSERT(MatchesFullHighlight(tokens, underlined, offset, length,
		SourceLanguage::Markdown));

	// Deleting it again makes the line text.
	tokens = highlighter.Update(text, 3, 0, offset, length);
	CPPUNIT_ASSERT_EQUAL((int32_t)text.find("Title"), offset);
	CPPUNIT_ASSERT_EQUAL(offset + length, (int32_t)text.size());
	CPPUNIT_ASSERT(CoversRange(tokens, offset, length));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, "Title"));
	CPPUNIT_ASSERT(MatchesFullHighlight(tokens, text, offset, length,
		SourceLanguage::Markdown));

	// After a line that ends no paragraph the rescan starts at the edited
	// line.
	std::string typed = "# Top\nx\nTitle\n";
	tokens = highlighter.Update(typed, 1, 0, offset, length);
	CPPUNIT_ASSERT_EQUAL((int32_t)typed.find("x"), offset);
	CPPUNIT_ASSERT(MatchesFullHighlight(tokens, typed, offset, length,
		SourceLanguage::Markdown));

	// Typing a paragraph line between a paragraph and its underline moves
	// the heading down to it.
	std::string heading = "Title\n---\n";
	highlighter.Highlight(heading);
	std::string longer = "Title\nmore\n---\n";
	tokens = highlighter.Update(longer, 1, 1, offset, length);
	CPPUNIT_ASSERT_EQUAL(0, offset);
	CPPUNIT_ASSERT(CoversRange(tokens, offset, length));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, longer, "Title"));
	CPPUNIT_ASSERT_EQUAL(std::string("Heading"),
		KindOf(tokens, longer, "more"));
	CPPUNIT_ASSERT(MatchesFullHighlight(tokens, longer, offset, length,
		SourceLanguage::Markdown));
}


void
SyntaxHighlighterTest::TestMarkdownUpdateMatchesHighlight()
{
	const std::string document =
		"# Title\n"
		"Para\n"
		"===\n"
		"\n"
		"| a | b |\n"
		"|---|---|\n"
		"| c | d |\n"
		"---\n"
		"Text\n"
		"- item\n"
		"lazy\n"
		"---\n"
		"```\n"
		"code\n"
		"---\n"
		"```\n"
		"Foo\n"
		"2. bar\n"
		"-\n"
		"> quote\n"
		"Sub\n"
		"  ---  \n"
		"    indented\n"
		"===\n";

	// Typing the document character by character.
	SyntaxHighlighter highlighter(SourceLanguage::Markdown);
	std::string text;
	highlighter.Highlight(text);
	std::vector<TokenKind> kinds;
	for (size_t i = 0; i < document.size(); i++) {
		CPPUNIT_ASSERT_MESSAGE("typing byte " + std::to_string(i),
			EditMatchesFullHighlight(highlighter, text, kinds, i, 0,
				document.substr(i, 1)));
	}
	CPPUNIT_ASSERT_EQUAL(document, text);

	// Inserting and removing a character and a line break everywhere.
	for (size_t i = 0; i <= document.size(); i++) {
		for (const char* insert : { "x", "-", "\n" }) {
			std::string where = std::to_string(i) + " " + insert;
			CPPUNIT_ASSERT_MESSAGE("inserting at " + where,
				EditMatchesFullHighlight(highlighter, text, kinds, i, 0,
					insert));
			CPPUNIT_ASSERT_MESSAGE("removing at " + where,
				EditMatchesFullHighlight(highlighter, text, kinds, i, 1,
					""));
		}
	}

	// Removing every line break once, and the document from the front.
	for (size_t i = 0; i < document.size(); i++) {
		if (document[i] != '\n')
			continue;
		CPPUNIT_ASSERT_MESSAGE("joining at " + std::to_string(i),
			EditMatchesFullHighlight(highlighter, text, kinds, i, 1, ""));
		CPPUNIT_ASSERT_MESSAGE("splitting at " + std::to_string(i),
			EditMatchesFullHighlight(highlighter, text, kinds, i, 0, "\n"));
	}
	while (!text.empty()) {
		CPPUNIT_ASSERT_MESSAGE("removing the first of "
				+ std::to_string(text.size()),
			EditMatchesFullHighlight(highlighter, text, kinds, 0, 1, ""));
	}
}


void
SyntaxHighlighterTest::TestSourceLanguageForPathJson()
{
	CPPUNIT_ASSERT_EQUAL(SourceLanguage::Json,
		SourceLanguageForPath("package.json"));
	CPPUNIT_ASSERT_EQUAL(SourceLanguage::Json,
		SourceLanguageForPath("config/SETTINGS.JSON"));
	CPPUNIT_ASSERT_EQUAL(SourceLanguage::Json, SourceLanguageForPath("a.Json"));
	CPPUNIT_ASSERT_EQUAL(SourceLanguage::Json,
		SourceLanguageForPath("HaikuCode.issues"));
	CPPUNIT_ASSERT_EQUAL(SourceLanguage::None,
		SourceLanguageForPath("a.jsonc"));
	CPPUNIT_ASSERT_EQUAL(SourceLanguage::None,
		SourceLanguageForPath("a.json5"));
	CPPUNIT_ASSERT_EQUAL(SourceLanguage::None, SourceLanguageForPath("json"));
	CPPUNIT_ASSERT_EQUAL(SourceLanguage::None,
		SourceLanguageForPath("dir.json/README"));
}


void
SyntaxHighlighterTest::TestJsonTokenKinds()
{
	std::string text =
		"{\n"
		"\t\"name\": \"HiLo\",\n"
		"\t\"version\": { \"major\": 1, \"scale\": -1.5e+3 },\n"
		"\t\"tags\": [\"ide\", true, false, null],\n"
		"\t\"other\" : word\n"
		"}\n";
	std::vector<Token> tokens = HighlightJson(text);
	CPPUNIT_ASSERT(CoversText(tokens, text));

	CPPUNIT_ASSERT_EQUAL(std::string("Marker"), KindOf(tokens, text, "{"));
	CPPUNIT_ASSERT_EQUAL(std::string("Key"), KindOf(tokens, text, "\"name\""));
	CPPUNIT_ASSERT_EQUAL(std::string("Marker"), KindOf(tokens, text, ":"));
	CPPUNIT_ASSERT_EQUAL(std::string("String"),
		KindOf(tokens, text, "\"HiLo\""));
	CPPUNIT_ASSERT_EQUAL(std::string("Marker"), KindOf(tokens, text, ","));
	CPPUNIT_ASSERT_EQUAL(std::string("Key"),
		KindOf(tokens, text, "\"version\""));
	CPPUNIT_ASSERT_EQUAL(std::string("Marker"),
		KindOf(tokens, text, "{", text.find("\"version\"")));
	CPPUNIT_ASSERT_EQUAL(std::string("Key"),
		KindOf(tokens, text, "\"major\""));
	CPPUNIT_ASSERT_EQUAL(std::string("Number"),
		KindOf(tokens, text, "1", text.find("\"major\"")));
	CPPUNIT_ASSERT_EQUAL(std::string("Key"),
		KindOf(tokens, text, "\"scale\""));
	CPPUNIT_ASSERT_EQUAL(std::string("Number"),
		KindOf(tokens, text, "-1.5e+3"));
	CPPUNIT_ASSERT_EQUAL(std::string("Marker"), KindOf(tokens, text, "},"));
	CPPUNIT_ASSERT_EQUAL(std::string("Key"), KindOf(tokens, text, "\"tags\""));
	CPPUNIT_ASSERT_EQUAL(std::string("Marker"), KindOf(tokens, text, "["));
	CPPUNIT_ASSERT_EQUAL(std::string("String"),
		KindOf(tokens, text, "\"ide\""));
	CPPUNIT_ASSERT_EQUAL(std::string("Keyword"), KindOf(tokens, text, "true"));
	CPPUNIT_ASSERT_EQUAL(std::string("Keyword"),
		KindOf(tokens, text, "false"));
	CPPUNIT_ASSERT_EQUAL(std::string("Keyword"), KindOf(tokens, text, "null"));
	CPPUNIT_ASSERT_EQUAL(std::string("Marker"), KindOf(tokens, text, "],"));
	CPPUNIT_ASSERT_EQUAL(std::string("Key"),
		KindOf(tokens, text, "\"other\""));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, "word"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, "\t"));
	CPPUNIT_ASSERT_EQUAL(std::string("Marker"),
		KindOf(tokens, text, "}", text.find("word")));
}


void
SyntaxHighlighterTest::TestJsonCoversText()
{
	std::string text =
		"// not a comment\r\n"
		"/* nor this */ [ -, -x, 2-3, .5, truex, \"\\u00e9 caf\xc3\xa9\" ]\r\n"
		"\n"
		"\t{\"a\":{\"b\":[[]]}}";
	std::vector<Token> tokens = HighlightJson(text);
	CPPUNIT_ASSERT(CoversText(tokens, text));
	CPPUNIT_ASSERT(CoversText(HighlightJson(text + "\n"), text + "\n"));
	CPPUNIT_ASSERT(HighlightJson("").empty());

	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, text, "// not a comment\r\n"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, text, "/* nor this */ "));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, "-x"));
	CPPUNIT_ASSERT_EQUAL(std::string("Number"), KindOf(tokens, text, "2-3"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, text, ".", text.find(".5")));
	CPPUNIT_ASSERT_EQUAL(std::string("Number"),
		KindOf(tokens, text, "5", text.find(".5")));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, "truex"));
	CPPUNIT_ASSERT_EQUAL(std::string("String"),
		KindOf(tokens, text, "\"\\u00e9 caf\xc3\xa9\""));
	CPPUNIT_ASSERT_EQUAL(std::string("Key"), KindOf(tokens, text, "\"a\""));
	CPPUNIT_ASSERT_EQUAL(std::string("Key"), KindOf(tokens, text, "\"b\""));
	CPPUNIT_ASSERT_EQUAL(std::string("Marker"),
		KindOf(tokens, text, "[[]]}}"));
}


void
SyntaxHighlighterTest::TestJsonUnterminatedString()
{
	std::string text =
		"\"open \\\" still: open\n"
		"\"key\": \"value\n"
		"next \"ends in \\\n"
		"\"a\\\\\": 1";
	std::vector<Token> tokens = HighlightJson(text);
	CPPUNIT_ASSERT(CoversText(tokens, text));

	CPPUNIT_ASSERT_EQUAL(std::string("String"),
		KindOf(tokens, text, "\"open \\\" still: open"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"), KindOf(tokens, text, "\n"));
	CPPUNIT_ASSERT_EQUAL(std::string("Key"), KindOf(tokens, text, "\"key\""));
	CPPUNIT_ASSERT_EQUAL(std::string("String"),
		KindOf(tokens, text, "\"value"));
	CPPUNIT_ASSERT_EQUAL(std::string("Plain"),
		KindOf(tokens, text, "\nnext "));
	CPPUNIT_ASSERT_EQUAL(std::string("String"),
		KindOf(tokens, text, "\"ends in \\"));
	CPPUNIT_ASSERT_EQUAL(std::string("Key"),
		KindOf(tokens, text, "\"a\\\\\""));
	CPPUNIT_ASSERT_EQUAL(std::string("Number"),
		KindOf(tokens, text, "1", text.find("\"a\\\\\"")));
}


void
SyntaxHighlighterTest::TestJsonKeyNeedsColonOnLine()
{
	std::string text =
		"{ \"split\"\n"
		"\t: 1, \"spaced\" \t : 2, \"value\": \"x\" ,\n"
		"\"a\" \"b\": 3, \"last\":\n"
		"\"colon \\\":\" }";
	std::vector<Token> tokens = HighlightJson(text);
	CPPUNIT_ASSERT(CoversText(tokens, text));

	CPPUNIT_ASSERT_EQUAL(std::string("String"),
		KindOf(tokens, text, "\"split\""));
	CPPUNIT_ASSERT_EQUAL(std::string("Key"),
		KindOf(tokens, text, "\"spaced\""));
	CPPUNIT_ASSERT_EQUAL(std::string("Key"),
		KindOf(tokens, text, "\"value\""));
	CPPUNIT_ASSERT_EQUAL(std::string("String"),
		KindOf(tokens, text, "\"x\""));
	CPPUNIT_ASSERT_EQUAL(std::string("String"),
		KindOf(tokens, text, "\"a\""));
	CPPUNIT_ASSERT_EQUAL(std::string("Key"), KindOf(tokens, text, "\"b\""));
	CPPUNIT_ASSERT_EQUAL(std::string("Key"),
		KindOf(tokens, text, "\"last\""));
	CPPUNIT_ASSERT_EQUAL(std::string("String"),
		KindOf(tokens, text, "\"colon \\\":\""));
}


void
SyntaxHighlighterTest::TestJsonUpdateMatchesHighlight()
{
	const std::string document =
		"{\n"
		"\t\"name\": \"HiLo\",\n"
		"\t\"list\": [1, -2.5e-3, true, false, null],\n"
		"\t\"nested\": { \"escaped \\\" quote\": \"a\\\\b\" },\n"
		"\t\"open\": \"unterminated\n"
		"\t\"split\"\n"
		"\t: 0\n"
		"}\n";

	// Typing the document character by character.
	SyntaxHighlighter highlighter(SourceLanguage::Json);
	std::string text;
	highlighter.Highlight(text);
	std::vector<TokenKind> kinds;
	for (size_t i = 0; i < document.size(); i++) {
		CPPUNIT_ASSERT_MESSAGE("typing byte " + std::to_string(i),
			EditMatchesFullHighlight(highlighter, text, kinds, i, 0,
				document.substr(i, 1)));
	}
	CPPUNIT_ASSERT_EQUAL(document, text);

	// Inserting and removing a character and a line break everywhere.
	for (size_t i = 0; i <= document.size(); i++) {
		for (const char* insert : { "x", "\"", ":", "\n" }) {
			std::string where = std::to_string(i) + " " + insert;
			CPPUNIT_ASSERT_MESSAGE("inserting at " + where,
				EditMatchesFullHighlight(highlighter, text, kinds, i, 0,
					insert));
			CPPUNIT_ASSERT_MESSAGE("removing at " + where,
				EditMatchesFullHighlight(highlighter, text, kinds, i, 1,
					""));
		}
	}

	// Removing every line break once, and the document from the front.
	for (size_t i = 0; i < document.size(); i++) {
		if (document[i] != '\n')
			continue;
		CPPUNIT_ASSERT_MESSAGE("joining at " + std::to_string(i),
			EditMatchesFullHighlight(highlighter, text, kinds, i, 1, ""));
		CPPUNIT_ASSERT_MESSAGE("splitting at " + std::to_string(i),
			EditMatchesFullHighlight(highlighter, text, kinds, i, 0, "\n"));
	}
	while (!text.empty()) {
		CPPUNIT_ASSERT_MESSAGE("removing the first of "
				+ std::to_string(text.size()),
			EditMatchesFullHighlight(highlighter, text, kinds, 0, 1, ""));
	}
}


CppUnit::Test*
SyntaxHighlighterTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("SyntaxHighlighterTest");
	suite->addTest(new CppUnit::TestCaller<SyntaxHighlighterTest>(
		"SourceLanguageForPathCases",
		&SyntaxHighlighterTest::TestSourceLanguageForPathCases));
	suite->addTest(new CppUnit::TestCaller<SyntaxHighlighterTest>(
		"TokensCoverText", &SyntaxHighlighterTest::TestTokensCoverText));
	suite->addTest(new CppUnit::TestCaller<SyntaxHighlighterTest>("TokenKinds",
		&SyntaxHighlighterTest::TestTokenKinds));
	suite->addTest(new CppUnit::TestCaller<SyntaxHighlighterTest>(
		"Preprocessor", &SyntaxHighlighterTest::TestPreprocessor));
	suite->addTest(new CppUnit::TestCaller<SyntaxHighlighterTest>(
		"UnterminatedLiteralsAndUtf8",
		&SyntaxHighlighterTest::TestUnterminatedLiteralsAndUtf8));
	suite->addTest(new CppUnit::TestCaller<SyntaxHighlighterTest>(
		"BlockCommentAcrossLines",
		&SyntaxHighlighterTest::TestBlockCommentAcrossLines));
	suite->addTest(new CppUnit::TestCaller<SyntaxHighlighterTest>(
		"LanguageKeywords", &SyntaxHighlighterTest::TestLanguageKeywords));
	suite->addTest(new CppUnit::TestCaller<SyntaxHighlighterTest>(
		"UpdateRescansUntilStateMatches",
		&SyntaxHighlighterTest::TestUpdateRescansUntilStateMatches));
	suite->addTest(new CppUnit::TestCaller<SyntaxHighlighterTest>(
		"UpdateAfterRemovingLines",
		&SyntaxHighlighterTest::TestUpdateAfterRemovingLines));
	suite->addTest(new CppUnit::TestCaller<SyntaxHighlighterTest>(
		"UpdateWithoutHighlight",
		&SyntaxHighlighterTest::TestUpdateWithoutHighlight));
	suite->addTest(new CppUnit::TestCaller<SyntaxHighlighterTest>(
		"HelloHaikuSource", &SyntaxHighlighterTest::TestHelloHaikuSource));
	suite->addTest(new CppUnit::TestCaller<SyntaxHighlighterTest>(
		"RawStringSingleLine",
		&SyntaxHighlighterTest::TestRawStringSingleLine));
	suite->addTest(new CppUnit::TestCaller<SyntaxHighlighterTest>(
		"RawStringAcrossLines",
		&SyntaxHighlighterTest::TestRawStringAcrossLines));
	suite->addTest(new CppUnit::TestCaller<SyntaxHighlighterTest>(
		"RawStringWithDelimiter",
		&SyntaxHighlighterTest::TestRawStringWithDelimiter));
	suite->addTest(new CppUnit::TestCaller<SyntaxHighlighterTest>(
		"UpdateOpensRawString",
		&SyntaxHighlighterTest::TestUpdateOpensRawString));
	suite->addTest(new CppUnit::TestCaller<SyntaxHighlighterTest>(
		"UpdateComparesRawDelimiters",
		&SyntaxHighlighterTest::TestUpdateComparesRawDelimiters));
	suite->addTest(new CppUnit::TestCaller<SyntaxHighlighterTest>("Rdef",
		&SyntaxHighlighterTest::TestRdef));
	suite->addTest(new CppUnit::TestCaller<SyntaxHighlighterTest>(
		"SourceLanguageForPathMarkdown",
		&SyntaxHighlighterTest::TestSourceLanguageForPathMarkdown));
	suite->addTest(new CppUnit::TestCaller<SyntaxHighlighterTest>(
		"MarkdownHeadings", &SyntaxHighlighterTest::TestMarkdownHeadings));
	suite->addTest(new CppUnit::TestCaller<SyntaxHighlighterTest>(
		"MarkdownBulletsAndQuotes",
		&SyntaxHighlighterTest::TestMarkdownBulletsAndQuotes));
	suite->addTest(new CppUnit::TestCaller<SyntaxHighlighterTest>(
		"MarkdownEmphasis", &SyntaxHighlighterTest::TestMarkdownEmphasis));
	suite->addTest(new CppUnit::TestCaller<SyntaxHighlighterTest>(
		"MarkdownCodeSpans", &SyntaxHighlighterTest::TestMarkdownCodeSpans));
	suite->addTest(new CppUnit::TestCaller<SyntaxHighlighterTest>(
		"MarkdownFencedBlocks",
		&SyntaxHighlighterTest::TestMarkdownFencedBlocks));
	suite->addTest(new CppUnit::TestCaller<SyntaxHighlighterTest>(
		"MarkdownLinks", &SyntaxHighlighterTest::TestMarkdownLinks));
	suite->addTest(new CppUnit::TestCaller<SyntaxHighlighterTest>(
		"MarkdownUpdate", &SyntaxHighlighterTest::TestMarkdownUpdate));
	suite->addTest(new CppUnit::TestCaller<SyntaxHighlighterTest>(
		"MarkdownSetextHeadings",
		&SyntaxHighlighterTest::TestMarkdownSetextHeadings));
	suite->addTest(new CppUnit::TestCaller<SyntaxHighlighterTest>(
		"MarkdownSetextBreaks",
		&SyntaxHighlighterTest::TestMarkdownSetextBreaks));
	suite->addTest(new CppUnit::TestCaller<SyntaxHighlighterTest>(
		"MarkdownSetextTables",
		&SyntaxHighlighterTest::TestMarkdownSetextTables));
	suite->addTest(new CppUnit::TestCaller<SyntaxHighlighterTest>(
		"MarkdownSetextUpdate",
		&SyntaxHighlighterTest::TestMarkdownSetextUpdate));
	suite->addTest(new CppUnit::TestCaller<SyntaxHighlighterTest>(
		"MarkdownUpdateMatchesHighlight",
		&SyntaxHighlighterTest::TestMarkdownUpdateMatchesHighlight));
	suite->addTest(new CppUnit::TestCaller<SyntaxHighlighterTest>(
		"SourceLanguageForPathJson",
		&SyntaxHighlighterTest::TestSourceLanguageForPathJson));
	suite->addTest(new CppUnit::TestCaller<SyntaxHighlighterTest>(
		"JsonTokenKinds", &SyntaxHighlighterTest::TestJsonTokenKinds));
	suite->addTest(new CppUnit::TestCaller<SyntaxHighlighterTest>(
		"JsonCoversText", &SyntaxHighlighterTest::TestJsonCoversText));
	suite->addTest(new CppUnit::TestCaller<SyntaxHighlighterTest>(
		"JsonUnterminatedString",
		&SyntaxHighlighterTest::TestJsonUnterminatedString));
	suite->addTest(new CppUnit::TestCaller<SyntaxHighlighterTest>(
		"JsonKeyNeedsColonOnLine",
		&SyntaxHighlighterTest::TestJsonKeyNeedsColonOnLine));
	suite->addTest(new CppUnit::TestCaller<SyntaxHighlighterTest>(
		"JsonUpdateMatchesHighlight",
		&SyntaxHighlighterTest::TestJsonUpdateMatchesHighlight));
	return suite;
}
