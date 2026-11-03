/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include <cstdint>
#include <string>
#include <vector>

#include "SyntaxHighlighter.h"
#include "TestHarness.h"
#include "TestUtilities.h"


using namespace HaikuCode;
using namespace HaikuCodeTest;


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


TEST(SourceLanguageForPathCases)
{
	EXPECT_TRUE(SourceLanguageForPath("main.c") == SourceLanguage::C);
	EXPECT_TRUE(SourceLanguageForPath("src/a.cpp")
		== SourceLanguage::CPlusPlus);
	EXPECT_TRUE(SourceLanguageForPath("a.cc") == SourceLanguage::CPlusPlus);
	EXPECT_TRUE(SourceLanguageForPath("a.cxx") == SourceLanguage::CPlusPlus);
	EXPECT_TRUE(SourceLanguageForPath("/x/y.h") == SourceLanguage::CPlusPlus);
	EXPECT_TRUE(SourceLanguageForPath("y.hpp") == SourceLanguage::CPlusPlus);
	EXPECT_TRUE(SourceLanguageForPath("y.hh") == SourceLanguage::CPlusPlus);
	EXPECT_TRUE(SourceLanguageForPath("App.rdef") == SourceLanguage::Rdef);
	EXPECT_TRUE(SourceLanguageForPath("Makefile") == SourceLanguage::None);
	EXPECT_TRUE(SourceLanguageForPath("dir.c/README")
		== SourceLanguage::None);
	EXPECT_TRUE(SourceLanguageForPath("") == SourceLanguage::None);
}


TEST(SyntaxHighlighterTokensCoverText)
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
		EXPECT_TRUE(CoversText(tokens, text));
		if (!CoversText(tokens, text))
			std::cout << "      input: " << text << std::endl;

		highlighter.SetLanguage(SourceLanguage::C);
		EXPECT_TRUE(CoversText(highlighter.Highlight(text), text));
	}

	SyntaxHighlighter plain;
	EXPECT_TRUE(plain.Language() == SourceLanguage::None);
	EXPECT_TRUE(plain.Highlight("").empty());
	EXPECT_EQ(plain.LineCount(), 1);
	std::vector<Token> tokens = plain.Highlight("int x; // y\nz");
	EXPECT_EQ(tokens.size(), 1u);
	EXPECT_TRUE(CoversText(tokens, "int x; // y\nz"));
	EXPECT_EQ(plain.LineCount(), 2);
}


TEST(SyntaxHighlighterTokenKinds)
{
	std::string text =
		"if (count) return nullptr;\n"
		"unsigned long value = 42 + 0x1Fu + 3.14f + 1'000 + .5 + 7ULL;\n"
		"const char* s = \"say \\\"hi\\\"\"; char c = '\\'';\n"
		"x = y; // note\n"
		"int /* inline */ z;\n";
	std::vector<Token> tokens = HighlightCPlusPlus(text);
	EXPECT_TRUE(CoversText(tokens, text));

	EXPECT_EQ(KindOf(tokens, text, "if"), "Keyword");
	EXPECT_EQ(KindOf(tokens, text, "count"), "Plain");
	EXPECT_EQ(KindOf(tokens, text, "return"), "Keyword");
	EXPECT_EQ(KindOf(tokens, text, "nullptr"), "Keyword");
	EXPECT_EQ(KindOf(tokens, text, "unsigned long"), "mixed");
	EXPECT_EQ(KindOf(tokens, text, "unsigned"), "Type");
	EXPECT_EQ(KindOf(tokens, text, "long"), "Type");
	EXPECT_EQ(KindOf(tokens, text, "value"), "Plain");
	EXPECT_EQ(KindOf(tokens, text, "42"), "Number");
	EXPECT_EQ(KindOf(tokens, text, "0x1Fu"), "Number");
	EXPECT_EQ(KindOf(tokens, text, "3.14f"), "Number");
	EXPECT_EQ(KindOf(tokens, text, "1'000"), "Number");
	EXPECT_EQ(KindOf(tokens, text, ".5"), "Number");
	EXPECT_EQ(KindOf(tokens, text, "7ULL"), "Number");
	EXPECT_EQ(KindOf(tokens, text, " + "), "Plain");
	EXPECT_EQ(KindOf(tokens, text, "const"), "Keyword");
	EXPECT_EQ(KindOf(tokens, text, "\"say \\\"hi\\\"\""), "String");
	EXPECT_EQ(KindOf(tokens, text, "; char"), "mixed");
	EXPECT_EQ(KindOf(tokens, text, "'\\''"), "String");
	EXPECT_EQ(KindOf(tokens, text, "x = y; "), "Plain");
	EXPECT_EQ(KindOf(tokens, text, "// note"), "Comment");
	EXPECT_EQ(KindOf(tokens, text, "/* inline */"), "Comment");
	EXPECT_EQ(KindOf(tokens, text, " z;\n"), "Plain");
}


TEST(SyntaxHighlighterPreprocessor)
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
	EXPECT_TRUE(CoversText(tokens, text));

	EXPECT_EQ(KindOf(tokens, text, "#define MAX 10 "), "Preprocessor");
	EXPECT_EQ(KindOf(tokens, text, "// limit"), "Comment");
	EXPECT_EQ(KindOf(tokens, text, "#include "), "Preprocessor");
	EXPECT_EQ(KindOf(tokens, text, "<Window.h>"), "String");
	EXPECT_EQ(KindOf(tokens, text, "\"Project.h\""), "String");
	EXPECT_EQ(KindOf(tokens, text, "/* local */"), "Comment");
	EXPECT_EQ(KindOf(tokens, text, "#define TWICE(x) \\\n\t((x) * 2)"),
		"Preprocessor");
	EXPECT_EQ(KindOf(tokens, text, "int"), "Type");

	SyntaxHighlighter highlighter(SourceLanguage::CPlusPlus);
	std::vector<Token> include = highlighter.Highlight(
		"#include " "<Window.h>\n");
	EXPECT_EQ(include.size(), 3u);
	if (include.size() == 3) {
		EXPECT_STREQ(KindName(include[0].kind), "Preprocessor");
		EXPECT_EQ(include[0].length, 9);
		EXPECT_STREQ(KindName(include[1].kind), "String");
		EXPECT_EQ(include[1].length, 10);
		EXPECT_STREQ(KindName(include[2].kind), "Plain");
		EXPECT_EQ(include[2].length, 1);
	}
}


TEST(SyntaxHighlighterUnterminatedLiteralsAndUtf8)
{
	std::string text =
		"const char* s = \"open;\n"
		"int a = 'x;\n"
		"const char* t = \"Gr\xc3\xbc\xc3\x9f!\"; // caf\xc3\xa9 \xe2\x98\x95\n"
		"/* \xc3\xa9 */ int b = 2;\n";
	std::vector<Token> tokens = HighlightCPlusPlus(text);
	EXPECT_TRUE(CoversText(tokens, text));

	EXPECT_EQ(KindOf(tokens, text, "\"open;"), "String");
	EXPECT_EQ(KindOf(tokens, text, "\n", text.find("\"open;")), "Plain");
	EXPECT_EQ(KindOf(tokens, text, "int a"), "mixed");
	EXPECT_EQ(KindOf(tokens, text, "int"), "Type");
	EXPECT_EQ(KindOf(tokens, text, "'x;"), "String");
	EXPECT_EQ(KindOf(tokens, text, "\"Gr\xc3\xbc\xc3\x9f!\""), "String");
	EXPECT_EQ(KindOf(tokens, text, "// caf\xc3\xa9 \xe2\x98\x95"), "Comment");
	EXPECT_EQ(KindOf(tokens, text, "/* \xc3\xa9 */"), "Comment");
	EXPECT_EQ(KindOf(tokens, text, "int", text.find("*/")), "Type");
	EXPECT_EQ(KindOf(tokens, text, "2"), "Number");
	EXPECT_EQ(KindOf(tokens, text, " b = "), "Plain");
}


TEST(SyntaxHighlighterBlockCommentAcrossLines)
{
	std::string text = "int a; /* one\ntwo\nthree */ int b;";
	SyntaxHighlighter highlighter(SourceLanguage::CPlusPlus);
	std::vector<Token> tokens = highlighter.Highlight(text);
	EXPECT_TRUE(CoversText(tokens, text));
	EXPECT_EQ(highlighter.LineCount(), 3);

	EXPECT_EQ(KindOf(tokens, text, "/* one\ntwo\nthree */"), "Comment");
	EXPECT_EQ(KindOf(tokens, text, "int b"), "mixed");
	EXPECT_EQ(KindOf(tokens, text, "int", text.find("*/")), "Type");
	EXPECT_EQ(KindOf(tokens, text, "b;"), "Plain");

	highlighter.Highlight(text + "\n");
	EXPECT_EQ(highlighter.LineCount(), 4);
}


TEST(SyntaxHighlighterLanguageKeywords)
{
	std::string text = "class restrict _Bool bool";
	std::vector<Token> cTokens
		= SyntaxHighlighter(SourceLanguage::C).Highlight(text);
	EXPECT_EQ(KindOf(cTokens, text, "class"), "Plain");
	EXPECT_EQ(KindOf(cTokens, text, "restrict"), "Keyword");
	EXPECT_EQ(KindOf(cTokens, text, "_Bool"), "Keyword");
	EXPECT_EQ(KindOf(cTokens, text, "bool"), "Type");

	std::vector<Token> cppTokens = HighlightCPlusPlus(text);
	EXPECT_EQ(KindOf(cppTokens, text, "class"), "Keyword");
	EXPECT_EQ(KindOf(cppTokens, text, "restrict"), "Plain");
	EXPECT_EQ(KindOf(cppTokens, text, "_Bool"), "Plain");
}


TEST(SyntaxHighlighterUpdateRescansUntilStateMatches)
{
	std::string text =
		"int a = 1;\nint b = 2;\nint c = 3;\nint d = 4;\nint e = 5;\n";
	SyntaxHighlighter highlighter(SourceLanguage::CPlusPlus);
	highlighter.Highlight(text);
	EXPECT_EQ(highlighter.LineCount(), 6);

	// "/*" opens a comment that runs to the end of the text.
	std::string commented = text;
	commented.insert(11, "/*");
	int32_t offset = -1;
	int32_t length = -1;
	std::vector<Token> tokens = highlighter.Update(commented, 1, 0, offset,
		length);
	EXPECT_EQ(offset, 11);
	EXPECT_EQ(offset + length, (int32_t)commented.size());
	EXPECT_TRUE(CoversRange(tokens, offset, length));
	EXPECT_EQ(KindOf(tokens, commented, "int e = 5;"), "Comment");
	EXPECT_TRUE(MatchesFullHighlight(tokens, commented, offset, length));
	EXPECT_EQ(highlighter.LineCount(), 6);

	// A plain identifier only changes its own line.
	highlighter.Highlight(text);
	std::string renamed = text;
	renamed.insert(26, "x");
	tokens = highlighter.Update(renamed, 2, 0, offset, length);
	EXPECT_EQ(offset, 22);
	EXPECT_EQ(length, (int32_t)std::string("int cx = 3;\n").size());
	EXPECT_TRUE(CoversRange(tokens, offset, length));
	EXPECT_TRUE(MatchesFullHighlight(tokens, renamed, offset, length));

	// Inserting a line rescans the edited line and the new one.
	highlighter.Highlight(text);
	std::string inserted = text;
	inserted.insert(10, "\nint q = 0;");
	tokens = highlighter.Update(inserted, 0, 1, offset, length);
	EXPECT_EQ(offset, 0);
	EXPECT_EQ(length, (int32_t)std::string("int a = 1;\nint q = 0;\n").size());
	EXPECT_TRUE(CoversRange(tokens, offset, length));
	EXPECT_EQ(highlighter.LineCount(), 7);
}


TEST(SyntaxHighlighterUpdateAfterRemovingLines)
{
	std::string text =
		"int a;\n/* start\nstill */\nint b;\nint c;\n";
	SyntaxHighlighter highlighter(SourceLanguage::CPlusPlus);
	highlighter.Highlight(text);
	EXPECT_EQ(highlighter.LineCount(), 6);

	// Removing both comment lines leaves line 1 unchanged in state.
	std::string removed = "int a;\nint b;\nint c;\n";
	int32_t offset = -1;
	int32_t length = -1;
	std::vector<Token> tokens = highlighter.Update(removed, 1, -2, offset,
		length);
	EXPECT_EQ(highlighter.LineCount(), 4);
	EXPECT_EQ(offset, 7);
	EXPECT_EQ(length, 7);
	EXPECT_TRUE(CoversRange(tokens, offset, length));
	EXPECT_EQ(KindOf(tokens, removed, "int", 7), "Type");

	// Removing only the closing line leaves the comment open to the end.
	highlighter.Highlight(text);
	std::string unclosed = "int a;\n/* start\nint b;\nint c;\n";
	tokens = highlighter.Update(unclosed, 2, -1, offset, length);
	EXPECT_EQ(highlighter.LineCount(), 5);
	EXPECT_EQ(offset, 16);
	EXPECT_EQ(offset + length, (int32_t)unclosed.size());
	EXPECT_TRUE(CoversRange(tokens, offset, length));
	EXPECT_EQ(KindOf(tokens, unclosed, "int c;"), "Comment");
	EXPECT_TRUE(MatchesFullHighlight(tokens, unclosed, offset, length));
}


TEST(SyntaxHighlighterUpdateWithoutHighlight)
{
	std::string text = "int a;\nint b;";
	SyntaxHighlighter highlighter(SourceLanguage::CPlusPlus);
	int32_t offset = -1;
	int32_t length = -1;
	std::vector<Token> tokens = highlighter.Update(text, 1, 0, offset,
		length);
	EXPECT_EQ(offset, 0);
	EXPECT_EQ(length, (int32_t)text.size());
	EXPECT_TRUE(CoversText(tokens, text));
	EXPECT_EQ(highlighter.LineCount(), 2);

	highlighter.SetLanguage(SourceLanguage::C);
	EXPECT_EQ(highlighter.LineCount(), 0);
	EXPECT_TRUE(highlighter.Language() == SourceLanguage::C);
}


TEST(SyntaxHighlighterHelloHaikuSource)
{
	std::string path = SourcePath("examples/HelloHaiku/src/main.cpp");
	std::string text = ReadTextFile(path);
	EXPECT_FALSE(text.empty());

	SyntaxHighlighter highlighter(SourceLanguageForPath(path));
	EXPECT_TRUE(highlighter.Language() == SourceLanguage::CPlusPlus);
	std::vector<Token> tokens = highlighter.Highlight(text);
	EXPECT_TRUE(CoversText(tokens, text));
	EXPECT_FALSE(tokens.empty());
	if (!tokens.empty()) {
		EXPECT_EQ(tokens[0].offset, 0);
		EXPECT_STREQ(KindName(tokens[0].kind), "Comment");
	}

	EXPECT_EQ(KindOf(tokens, text, "Copyright 2026"), "Comment");
	EXPECT_EQ(KindOf(tokens, text, "MIT License.\n */"), "Comment");
	EXPECT_EQ(KindOf(tokens, text, "#include "), "Preprocessor");
	EXPECT_EQ(KindOf(tokens, text, "<Application.h>"), "String");
	EXPECT_EQ(KindOf(tokens, text, "<Window.h>"), "String");
	EXPECT_EQ(KindOf(tokens, text, "static"), "Keyword");
	EXPECT_EQ(KindOf(tokens, text, "const", text.find("static")),
		"Keyword");
	EXPECT_EQ(KindOf(tokens, text, "char", text.find("static")), "Type");
	EXPECT_EQ(KindOf(tokens, text, "kSignature"), "Plain");
	EXPECT_EQ(KindOf(tokens, text,
		"\"application/x-vnd.HaikuCode-HelloHaiku\""), "String");
	EXPECT_EQ(KindOf(tokens, text, "int\nmain"), "mixed");
	EXPECT_EQ(KindOf(tokens, text, "int\n"), "mixed");
	EXPECT_EQ(KindOf(tokens, text, "int", text.find("\nint\n")), "Type");
	EXPECT_EQ(KindOf(tokens, text, "main()"), "Plain");
	EXPECT_EQ(KindOf(tokens, text, "new"), "Keyword");
	EXPECT_EQ(KindOf(tokens, text, "\"Hello, Haiku!\""), "String");
	EXPECT_EQ(KindOf(tokens, text, "return"), "Keyword");
	EXPECT_EQ(KindOf(tokens, text, "100"), "Number");
}


TEST(SyntaxHighlighterRawStringSingleLine)
{
	std::string text = "auto s = R\"(a \"quoted\" \\n)\"; int x;";
	SyntaxHighlighter highlighter(SourceLanguage::CPlusPlus);
	std::vector<Token> tokens = highlighter.Highlight(text);
	EXPECT_TRUE(CoversText(tokens, text));
	EXPECT_EQ(highlighter.LineCount(), 1);
	EXPECT_EQ(KindOf(tokens, text, "R\"(a \"quoted\" \\n)\""), "String");
	EXPECT_EQ(KindOf(tokens, text, "auto"), "Keyword");
	EXPECT_EQ(KindOf(tokens, text, "; "), "Plain");
	EXPECT_EQ(KindOf(tokens, text, "int"), "Type");

	// A delimiter longer than 16 characters makes it an ordinary string.
	std::string invalid = "R\"12345678901234567(x)12345678901234567\" y";
	tokens = highlighter.Highlight(invalid);
	EXPECT_TRUE(CoversText(tokens, invalid));
	EXPECT_EQ(KindOf(tokens, invalid, "R"), "Plain");
	EXPECT_EQ(KindOf(tokens, invalid, invalid.substr(1, invalid.size() - 3)),
		"String");
}


TEST(SyntaxHighlighterRawStringAcrossLines)
{
	std::string text =
		"const char* s = u8R\"(one\n"
		"two // not a comment\n"
		"three)\"; int y;\n";
	SyntaxHighlighter highlighter(SourceLanguage::CPlusPlus);
	std::vector<Token> tokens = highlighter.Highlight(text);
	EXPECT_TRUE(CoversText(tokens, text));
	EXPECT_EQ(highlighter.LineCount(), 4);
	EXPECT_EQ(KindOf(tokens, text,
		"u8R\"(one\ntwo // not a comment\nthree)\""), "String");
	EXPECT_EQ(KindOf(tokens, text, "\n", text.find("one")), "String");
	EXPECT_EQ(KindOf(tokens, text, "int"), "Type");
	EXPECT_EQ(KindOf(tokens, text, "\n", text.find("y;")), "Plain");
}


TEST(SyntaxHighlighterRawStringWithDelimiter)
{
	std::string text =
		"auto s = LR\"xy(body )\" still\n"
		"more )\" here)xy\"; int z;";
	std::vector<Token> tokens = HighlightCPlusPlus(text);
	EXPECT_TRUE(CoversText(tokens, text));
	EXPECT_EQ(KindOf(tokens, text,
		"LR\"xy(body )\" still\nmore )\" here)xy\""), "String");
	EXPECT_EQ(KindOf(tokens, text, "int"), "Type");
	EXPECT_EQ(KindOf(tokens, text, " z;"), "Plain");
}


TEST(SyntaxHighlighterUpdateOpensRawString)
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
	EXPECT_EQ(offset, 7);
	EXPECT_EQ(offset + length, (int32_t)opened.size());
	EXPECT_TRUE(CoversRange(tokens, offset, length));
	EXPECT_EQ(KindOf(tokens, opened, "int e;\n"), "String");
	EXPECT_TRUE(MatchesFullHighlight(tokens, opened, offset, length));

	// Closing it again rescans to the end and restores the code.
	std::string closed = opened;
	closed.insert(opened.find("int b;") + 6, ")\"");
	tokens = highlighter.Update(closed, 1, 0, offset, length);
	EXPECT_EQ(offset, 7);
	EXPECT_EQ(offset + length, (int32_t)closed.size());
	EXPECT_EQ(KindOf(tokens, closed, "int", closed.find("c;") - 4), "Type");
	EXPECT_TRUE(MatchesFullHighlight(tokens, closed, offset, length));
}


TEST(SyntaxHighlighterUpdateComparesRawDelimiters)
{
	std::string text = "auto s = R\"a(\nx )b\" y\nint z;\n";
	SyntaxHighlighter highlighter(SourceLanguage::CPlusPlus);
	std::vector<Token> tokens = highlighter.Highlight(text);
	EXPECT_EQ(KindOf(tokens, text, "int z;"), "String");

	// Both versions of line 0 end inside a raw string, but with different
	// delimiters, so the following lines must be rescanned.
	std::string changed = text;
	changed[11] = 'b';
	int32_t offset = -1;
	int32_t length = -1;
	tokens = highlighter.Update(changed, 0, 0, offset, length);
	EXPECT_EQ(offset, 0);
	EXPECT_EQ(offset + length, (int32_t)changed.size());
	EXPECT_EQ(KindOf(tokens, changed, " y"), "Plain");
	EXPECT_EQ(KindOf(tokens, changed, "int"), "Type");
	EXPECT_TRUE(MatchesFullHighlight(tokens, changed, offset, length));
}


TEST(SyntaxHighlighterRdef)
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
	EXPECT_TRUE(highlighter.Language() == SourceLanguage::Rdef);
	std::vector<Token> tokens = highlighter.Highlight(text);
	EXPECT_TRUE(CoversText(tokens, text));

	EXPECT_EQ(KindOf(tokens, text, "/* Resources. */"), "Comment");
	EXPECT_EQ(KindOf(tokens, text, "#include "), "Preprocessor");
	EXPECT_EQ(KindOf(tokens, text, "\"Constants.h\""), "String");
	EXPECT_EQ(KindOf(tokens, text, "resource"), "Keyword");
	EXPECT_EQ(KindOf(tokens, text, "app_signature"), "Keyword");
	EXPECT_EQ(KindOf(tokens, text, "\"application/x-vnd.Test\""),
		"String");
	EXPECT_EQ(KindOf(tokens, text, "app_version"), "Keyword");
	EXPECT_EQ(KindOf(tokens, text, "major"), "Plain");
	EXPECT_EQ(KindOf(tokens, text, "0,"), "mixed");
	EXPECT_EQ(KindOf(tokens, text, "0"), "Number");
	EXPECT_EQ(KindOf(tokens, text, "B_APPV_DEVELOPMENT"), "Plain");
	EXPECT_EQ(KindOf(tokens, text, "array"), "Keyword");
	EXPECT_EQ(KindOf(tokens, text, "$"), "Plain");
	EXPECT_EQ(KindOf(tokens, text, "\"6E6369660\""), "String");
	EXPECT_EQ(KindOf(tokens, text, "type"), "Keyword");
	EXPECT_EQ(KindOf(tokens, text, "class"), "Plain");
	EXPECT_EQ(KindOf(tokens, text, "int32"), "Type");
	EXPECT_EQ(KindOf(tokens, text, "true"), "Keyword");
}


TEST(SourceLanguageForPathMarkdown)
{
	EXPECT_TRUE(SourceLanguageForPath("README.md")
		== SourceLanguage::Markdown);
	EXPECT_TRUE(SourceLanguageForPath("docs/roadmap.markdown")
		== SourceLanguage::Markdown);
	EXPECT_TRUE(SourceLanguageForPath("NOTES.MD") == SourceLanguage::Markdown);
	EXPECT_TRUE(SourceLanguageForPath("a.Markdown")
		== SourceLanguage::Markdown);
	EXPECT_TRUE(SourceLanguageForPath("a.mdx") == SourceLanguage::None);
	EXPECT_TRUE(SourceLanguageForPath("md") == SourceLanguage::None);
	EXPECT_TRUE(SourceLanguageForPath("dir.md/README")
		== SourceLanguage::None);
	EXPECT_TRUE(SourceLanguageForPath("A.CPP") == SourceLanguage::None);
}


TEST(SyntaxHighlighterMarkdownHeadings)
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
	EXPECT_TRUE(CoversText(tokens, text));

	EXPECT_EQ(KindOf(tokens, text, "# Title"), "Heading");
	EXPECT_EQ(KindOf(tokens, text, "Title\n"), "mixed");
	EXPECT_EQ(KindOf(tokens, text, "\n"), "Plain");
	EXPECT_EQ(KindOf(tokens, text, "###### Six *em* ######"), "Heading");
	EXPECT_EQ(KindOf(tokens, text, "####### Seven"), "Plain");
	EXPECT_EQ(KindOf(tokens, text, "#hashtag"), "Plain");
	EXPECT_EQ(KindOf(tokens, text, "   ## Indented"), "Heading");
	EXPECT_EQ(KindOf(tokens, text, "    # Code"), "Plain");
	EXPECT_EQ(KindOf(tokens, text, "#\tTab"), "Heading");
	EXPECT_EQ(KindOf(tokens, text, "#", text.find("#\nText")), "Heading");
	EXPECT_EQ(KindOf(tokens, text, "Text # not"), "Plain");
}


TEST(SyntaxHighlighterMarkdownBulletsAndQuotes)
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
	EXPECT_TRUE(CoversText(tokens, text));

	EXPECT_EQ(KindOf(tokens, text, "-"), "Marker");
	EXPECT_EQ(KindOf(tokens, text, " one\n"), "Plain");
	EXPECT_EQ(KindOf(tokens, text, "*"), "Marker");
	EXPECT_EQ(KindOf(tokens, text, "+"), "Marker");
	EXPECT_EQ(KindOf(tokens, text, "  ", text.find("  - nested")), "Plain");
	EXPECT_EQ(KindOf(tokens, text, "-", text.find("- nested")), "Marker");
	EXPECT_EQ(KindOf(tokens, text, "12."), "Marker");
	EXPECT_EQ(KindOf(tokens, text, " twelve"), "Plain");
	EXPECT_EQ(KindOf(tokens, text, "3)"), "Marker");
	EXPECT_EQ(KindOf(tokens, text, "-not"), "Plain");
	EXPECT_EQ(KindOf(tokens, text, "2019 was"), "Plain");

	EXPECT_EQ(KindOf(tokens, text, ">"), "Marker");
	EXPECT_EQ(KindOf(tokens, text, " quoted\n"), "Plain");
	size_t nested = text.find("> > ");
	EXPECT_EQ(KindOf(tokens, text, ">", nested), "Marker");
	EXPECT_EQ(KindOf(tokens, text, " ", nested + 1), "Plain");
	EXPECT_EQ(KindOf(tokens, text, ">", nested + 2), "Marker");
	EXPECT_EQ(KindOf(tokens, text, " nested quote"), "Plain");
	EXPECT_EQ(KindOf(tokens, text, "-", text.find("- quoted")), "Marker");

	EXPECT_EQ(KindOf(tokens, text, "---", text.find("---\n")), "Marker");
	EXPECT_EQ(KindOf(tokens, text, "* * *"), "Marker");
	EXPECT_EQ(KindOf(tokens, text, " ", text.find(" ___")), "Plain");
	EXPECT_EQ(KindOf(tokens, text, "___ "), "Marker");
	EXPECT_EQ(KindOf(tokens, text, "--- text"), "Plain");
}


TEST(SyntaxHighlighterMarkdownEmphasis)
{
	std::string text =
		"*italic* and _also_ and **bold** and __strong__\n"
		"**bold** with *italic* on one line\n"
		"***both*** and snake_case_name and 2 * 3 * 4\n"
		"*unclosed and ** spaced **\n"
		"\\*escaped\\*\n";
	std::vector<Token> tokens = HighlightMarkdown(text);
	EXPECT_TRUE(CoversText(tokens, text));

	EXPECT_EQ(KindOf(tokens, text, "*italic*"), "Emphasis");
	EXPECT_EQ(KindOf(tokens, text, " and "), "Plain");
	EXPECT_EQ(KindOf(tokens, text, "_also_"), "Emphasis");
	EXPECT_EQ(KindOf(tokens, text, "**bold**"), "Emphasis");
	EXPECT_EQ(KindOf(tokens, text, "__strong__"), "Emphasis");

	size_t both = text.find("**bold** with");
	EXPECT_EQ(KindOf(tokens, text, "**bold**", both), "Emphasis");
	EXPECT_EQ(KindOf(tokens, text, " with "), "Plain");
	EXPECT_EQ(KindOf(tokens, text, "*italic*", both), "Emphasis");
	EXPECT_EQ(KindOf(tokens, text, " on one line"), "Plain");

	EXPECT_EQ(KindOf(tokens, text, "***both***"), "Emphasis");
	EXPECT_EQ(KindOf(tokens, text, "snake_case_name"), "Plain");
	EXPECT_EQ(KindOf(tokens, text, "2 * 3 * 4"), "Plain");
	EXPECT_EQ(KindOf(tokens, text, "*unclosed and ** spaced **"), "Plain");
	EXPECT_EQ(KindOf(tokens, text, "\\*escaped\\*"), "Plain");
}


TEST(SyntaxHighlighterMarkdownCodeSpans)
{
	std::string text =
		"Use `make test` or ``a ` b`` and `*not em*`, not `unclosed\n";
	std::vector<Token> tokens = HighlightMarkdown(text);
	EXPECT_TRUE(CoversText(tokens, text));

	EXPECT_EQ(KindOf(tokens, text, "Use "), "Plain");
	EXPECT_EQ(KindOf(tokens, text, "`make test`"), "Code");
	EXPECT_EQ(KindOf(tokens, text, " or "), "Plain");
	EXPECT_EQ(KindOf(tokens, text, "``a ` b``"), "Code");
	EXPECT_EQ(KindOf(tokens, text, "`*not em*`"), "Code");
	EXPECT_EQ(KindOf(tokens, text, ", not `unclosed\n"), "Plain");
}


TEST(SyntaxHighlighterMarkdownFencedBlocks)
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
	EXPECT_TRUE(CoversText(tokens, text));
	EXPECT_EQ(highlighter.LineCount(), 15);

	EXPECT_EQ(KindOf(tokens, text, "Text\n"), "Plain");
	EXPECT_EQ(KindOf(tokens, text, "~~~~ info"), "Marker");
	EXPECT_EQ(KindOf(tokens, text, "\ninside ~~~ not closed\n"), "Code");
	EXPECT_EQ(KindOf(tokens, text, "~~~\n# not a heading\n```\n"), "Code");
	EXPECT_EQ(KindOf(tokens, text, "~~~~~"), "Marker");
	EXPECT_EQ(KindOf(tokens, text, "\nafter "), "Plain");
	EXPECT_EQ(KindOf(tokens, text, "*em*"), "Emphasis");
	EXPECT_EQ(KindOf(tokens, text, "```cpp"), "Marker");
	EXPECT_EQ(KindOf(tokens, text, "\nint x; // `x`\n"), "Code");
	EXPECT_EQ(KindOf(tokens, text, "```", text.find("```\ntail")),
		"Marker");
	EXPECT_EQ(KindOf(tokens, text, "\ntail\n"), "Plain");

	// A backtick fence's info string may not contain a backtick.
	EXPECT_EQ(KindOf(tokens, text, "``` not "), "Plain");
	EXPECT_EQ(KindOf(tokens, text, "`a fence`"), "Code");

	// An unclosed fence runs to the end of the text.
	EXPECT_EQ(KindOf(tokens, text, "~~~", text.find("~~~\nopen")),
		"Marker");
	EXPECT_EQ(KindOf(tokens, text, "\nopen to the end"), "Code");
}


TEST(SyntaxHighlighterMarkdownLinks)
{
	std::string text =
		"See [the docs](https://example.com/a_(b)) and [x](y).\n"
		"Mail <mailto:dev@example.com> or <https://haiku-os.org>, not <b>.\n"
		"Bare https://example.com/path, and (http://x.org/a_b_c).\n"
		"[not a link] (spaced) and nohttps://x and <https://a b>\n"
		"![image](icon.png)\n";
	std::vector<Token> tokens = HighlightMarkdown(text);
	EXPECT_TRUE(CoversText(tokens, text));

	EXPECT_EQ(KindOf(tokens, text, "See "), "Plain");
	EXPECT_EQ(KindOf(tokens, text, "[the docs](https://example.com/a_(b))"),
		"Link");
	EXPECT_EQ(KindOf(tokens, text, " and "), "Plain");
	EXPECT_EQ(KindOf(tokens, text, "[x](y)"), "Link");
	EXPECT_EQ(KindOf(tokens, text, ".\n"), "Plain");

	EXPECT_EQ(KindOf(tokens, text, "<mailto:dev@example.com>"), "Link");
	EXPECT_EQ(KindOf(tokens, text, "<https://haiku-os.org>"), "Link");
	EXPECT_EQ(KindOf(tokens, text, ", not <b>."), "Plain");

	EXPECT_EQ(KindOf(tokens, text, "https://example.com/path"), "Link");
	EXPECT_EQ(KindOf(tokens, text, ", and ("), "Plain");
	EXPECT_EQ(KindOf(tokens, text, "http://x.org/a_b_c"), "Link");
	EXPECT_EQ(KindOf(tokens, text, ").", text.find("a_b_c")), "Plain");

	EXPECT_EQ(KindOf(tokens, text, "[not a link] (spaced)"), "Plain");
	EXPECT_EQ(KindOf(tokens, text, "nohttps://x"), "Plain");
	size_t open = text.find("<https://a b>");
	EXPECT_EQ(KindOf(tokens, text, "<", open), "Plain");
	EXPECT_EQ(KindOf(tokens, text, "https://a", open), "Link");

	EXPECT_EQ(KindOf(tokens, text, "!"), "Plain");
	EXPECT_EQ(KindOf(tokens, text, "[image](icon.png)"), "Link");
}


TEST(SyntaxHighlighterMarkdownUpdate)
{
	std::string text = "# Title\n```\ncode\n```\n*after*\n";
	SyntaxHighlighter highlighter(SourceLanguage::Markdown);
	highlighter.Highlight(text);
	EXPECT_EQ(highlighter.LineCount(), 6);

	// An edit inside the fence only rescans its own line.
	std::string edited = text;
	edited.insert(14, "`*");
	int32_t offset = -1;
	int32_t length = -1;
	std::vector<Token> tokens = highlighter.Update(edited, 2, 0, offset,
		length);
	EXPECT_EQ(offset, 12);
	EXPECT_EQ(length, (int32_t)std::string("co`*de\n").size());
	EXPECT_TRUE(CoversRange(tokens, offset, length));
	EXPECT_EQ(KindOf(tokens, edited, "co`*de"), "Code");
	EXPECT_TRUE(MatchesFullHighlight(tokens, edited, offset, length,
		SourceLanguage::Markdown));

	// Removing the closing fence leaves the block open to the end.
	highlighter.Highlight(text);
	std::string unclosed = "# Title\n```\ncode\n*after*\n";
	tokens = highlighter.Update(unclosed, 3, -1, offset, length);
	EXPECT_EQ(highlighter.LineCount(), 5);
	EXPECT_EQ(offset, 17);
	EXPECT_EQ(offset + length, (int32_t)unclosed.size());
	EXPECT_TRUE(CoversRange(tokens, offset, length));
	EXPECT_EQ(KindOf(tokens, unclosed, "*after*"), "Code");
	EXPECT_TRUE(MatchesFullHighlight(tokens, unclosed, offset, length,
		SourceLanguage::Markdown));

	// Putting it back closes the block again.
	tokens = highlighter.Update(text, 3, 1, offset, length);
	EXPECT_EQ(highlighter.LineCount(), 6);
	EXPECT_EQ(offset, 17);
	EXPECT_EQ(offset + length, (int32_t)text.size());
	EXPECT_EQ(KindOf(tokens, text, "*after*"), "Emphasis");
	EXPECT_TRUE(MatchesFullHighlight(tokens, text, offset, length,
		SourceLanguage::Markdown));

	// Inserting a fence line before the code closes the block early, so
	// the old closing fence opens a new one.
	highlighter.Highlight(text);
	std::string inserted = text;
	inserted.insert(12, "```\n");
	tokens = highlighter.Update(inserted, 2, 1, offset, length);
	EXPECT_EQ(highlighter.LineCount(), 7);
	EXPECT_EQ(offset, 12);
	EXPECT_EQ(offset + length, (int32_t)inserted.size());
	EXPECT_TRUE(CoversRange(tokens, offset, length));
	EXPECT_EQ(KindOf(tokens, inserted, "code\n"), "Plain");
	EXPECT_EQ(KindOf(tokens, inserted, "*after*"), "Code");
	EXPECT_TRUE(MatchesFullHighlight(tokens, inserted, offset, length,
		SourceLanguage::Markdown));
}
