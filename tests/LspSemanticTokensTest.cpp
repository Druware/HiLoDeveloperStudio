/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "LspSemanticTokensTest.h"

#include <string>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "LspSemanticTokens.h"


using namespace HiLo;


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
		case TokenKind::Function:
			return "Function";
		case TokenKind::Member:
			return "Member";
		case TokenKind::Parameter:
			return "Parameter";
		default:
			break;
	}
	return "Other";
}


// "offset:length:Kind" for each token, separated by spaces.
static std::string
TokensText(const std::vector<Token>& tokens)
{
	std::string text;
	for (const Token& token : tokens) {
		if (!text.empty())
			text += " ";
		text += std::to_string(token.offset) + ":"
			+ std::to_string(token.length) + ":" + KindName(token.kind);
	}
	return text;
}


static Token
MakeToken(int32_t offset, int32_t length, TokenKind kind)
{
	Token token;
	token.offset = offset;
	token.length = length;
	token.kind = kind;
	return token;
}


// clangd 17's legend, in its order.
static const std::vector<std::string> kClangdLegend = {
	"variable", "variable", "parameter", "function", "method", "function",
	"property", "variable", "class", "interface", "enum", "enumMember",
	"type", "type", "unknown", "namespace", "typeParameter", "concept",
	"type", "macro", "modifier", "operator", "bracket", "label", "comment"
};


LspSemanticTokensTest::LspSemanticTokensTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
LspSemanticTokensTest::TestKindsForTypes()
{
	const struct {
		const char*	type;
		TokenKind	kind;
	} kCases[] = {
		{ "function", TokenKind::Function },
		{ "method", TokenKind::Function },
		{ "class", TokenKind::Type },
		{ "namespace", TokenKind::Type },
		{ "concept", TokenKind::Type },
		{ "enumMember", TokenKind::Member },
		{ "property", TokenKind::Member },
		{ "parameter", TokenKind::Parameter },
		{ "macro", TokenKind::Preprocessor },
		{ "comment", TokenKind::Comment },
		{ "modifier", TokenKind::Keyword },
		{ "number", TokenKind::Number },
		{ "variable", TokenKind::Plain },
		{ "operator", TokenKind::Plain },
		{ "bracket", TokenKind::Plain },
		{ "unknown", TokenKind::Plain },
		{ "", TokenKind::Plain },
		{ "Function", TokenKind::Plain }
	};
	for (const auto& testCase : kCases) {
		CPPUNIT_ASSERT_EQUAL_MESSAGE(testCase.type,
			std::string(KindName(testCase.kind)),
			std::string(KindName(TokenKindForSemanticType(testCase.type))));
	}
}


void
LspSemanticTokensTest::TestDecodes()
{
	// main (function) at 0:4, f (function) at 2:8, x (variable, left out)
	// at 2:10, N (macro) at 3:0; line 2 starts at byte 13.
	const std::string text = "int main()\n{\n\treturn f(x);\nN\n}\n";
	const std::vector<uint32_t> data = {
		0, 4, 4, 3, 0,
		2, 8, 1, 5, 0,
		0, 2, 1, 0, 0,
		1, 0, 1, 19, 0
	};
	CPPUNIT_ASSERT_EQUAL(std::string("4:4:Function 21:1:Function "
		"27:1:Preprocessor"), TokensText(DecodeSemanticTokens(data,
			kClangdLegend, text, LspPositionEncoding::Utf8)));
	CPPUNIT_ASSERT(DecodeSemanticTokens({}, kClangdLegend, text,
		LspPositionEncoding::Utf8).empty());
}


// The same token in each encoding: "f" after U+00E9 and U+1F600.
void
LspSemanticTokensTest::TestDecodesEncodings()
{
	const std::string text = "x\n\xc3\xa9\xf0\x9f\x98\x80 f\n";
	const struct {
		LspPositionEncoding	encoding;
		uint32_t			character;
	} kCases[] = {
		{ LspPositionEncoding::Utf8, 7 },
		{ LspPositionEncoding::Utf16, 4 },
		{ LspPositionEncoding::Utf32, 3 }
	};
	for (const auto& testCase : kCases) {
		const std::vector<uint32_t> data = { 1, testCase.character, 1, 3, 0 };
		CPPUNIT_ASSERT_EQUAL(std::string("9:1:Function"),
			TokensText(DecodeSemanticTokens(data, kClangdLegend, text,
				testCase.encoding)));
	}
}


void
LspSemanticTokensTest::TestDecodesEdgeCases()
{
	const std::string text = "abc def\nghi";
	const std::vector<std::string> legend = { "function", "variable" };
	// Cut at the end of the line; of an unknown type; empty; overlapping
	// the one before; then beyond the last line, which ends the data; the
	// incomplete last group is ignored.
	const std::vector<uint32_t> data = {
		0, 4, 99, 0, 0,
		0, 1, 1, 7, 0,
		0, 1, 0, 0, 0,
		0, 0, 2, 0, 0,
		1, 0, 3, 0, 0,
		5, 0, 1, 0, 0,
		0, 0, 1
	};
	CPPUNIT_ASSERT_EQUAL(std::string("4:3:Function 8:3:Function"),
		TokensText(DecodeSemanticTokens(data, legend, text,
			LspPositionEncoding::Utf16)));

	// Without a legend nothing is known.
	CPPUNIT_ASSERT(DecodeSemanticTokens(data, {}, text,
		LspPositionEncoding::Utf16).empty());
}


void
LspSemanticTokensTest::TestOverlays()
{
	const std::vector<Token> base = {
		MakeToken(0, 3, TokenKind::Keyword),
		MakeToken(3, 7, TokenKind::Plain),
		MakeToken(10, 10, TokenKind::Comment)
	};
	const std::vector<Token> overlay = {
		MakeToken(4, 4, TokenKind::Function),
		MakeToken(12, 2, TokenKind::Function)
	};
	CPPUNIT_ASSERT_EQUAL(std::string("0:3:Keyword 3:1:Plain 4:4:Function "
		"8:2:Plain 10:2:Comment 12:2:Function 14:6:Comment"),
		TokensText(OverlayTokens(base, overlay, 20)));

	// Over a base run's start and end, across several runs, at the very
	// start and to the very end.
	CPPUNIT_ASSERT_EQUAL(std::string("0:2:Type 2:1:Keyword 3:9:Member "
		"12:8:Comment"), TokensText(OverlayTokens(base, {
			MakeToken(0, 2, TokenKind::Type),
			MakeToken(3, 9, TokenKind::Member) }, 20)));
	CPPUNIT_ASSERT_EQUAL(std::string("0:3:Keyword 3:7:Plain 10:5:Comment "
		"15:5:Parameter"), TokensText(OverlayTokens(base, {
			MakeToken(15, 5, TokenKind::Parameter) }, 20)));

	// Neighbours of the same kind become one run.
	CPPUNIT_ASSERT_EQUAL(std::string("0:12:Keyword 12:8:Comment"),
		TokensText(OverlayTokens(base, {
			MakeToken(3, 9, TokenKind::Keyword) }, 20)));
}


void
LspSemanticTokensTest::TestOverlayEdgeCases()
{
	const std::vector<Token> base = {
		MakeToken(0, 5, TokenKind::String),
		MakeToken(5, 5, TokenKind::String)
	};
	// No overlay: the base, with equal neighbours joined.
	CPPUNIT_ASSERT_EQUAL(std::string("0:10:String"),
		TokensText(OverlayTokens(base, {}, 10)));
	// No base: plain text under the overlay; beyond the text is cut, an
	// empty token left out.
	CPPUNIT_ASSERT_EQUAL(std::string("0:2:Plain 2:3:Function 5:3:Plain "
		"8:2:Type"), TokensText(OverlayTokens({}, {
			MakeToken(2, 3, TokenKind::Function),
			MakeToken(6, 0, TokenKind::Member),
			MakeToken(8, 7, TokenKind::Type),
			MakeToken(30, 2, TokenKind::Type) }, 10)));
	// A base that does not start at 0 is plain before its first token.
	CPPUNIT_ASSERT_EQUAL(std::string("0:4:Plain 4:6:Comment"),
		TokensText(OverlayTokens({ MakeToken(4, 6, TokenKind::Comment) },
			{}, 10)));
	CPPUNIT_ASSERT(OverlayTokens(base, {}, 0).empty());
}


CppUnit::Test*
LspSemanticTokensTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("LspSemanticTokensTest");
	suite->addTest(new CppUnit::TestCaller<LspSemanticTokensTest>(
		"KindsForTypes", &LspSemanticTokensTest::TestKindsForTypes));
	suite->addTest(new CppUnit::TestCaller<LspSemanticTokensTest>(
		"Decodes", &LspSemanticTokensTest::TestDecodes));
	suite->addTest(new CppUnit::TestCaller<LspSemanticTokensTest>(
		"DecodesEncodings", &LspSemanticTokensTest::TestDecodesEncodings));
	suite->addTest(new CppUnit::TestCaller<LspSemanticTokensTest>(
		"DecodesEdgeCases", &LspSemanticTokensTest::TestDecodesEdgeCases));
	suite->addTest(new CppUnit::TestCaller<LspSemanticTokensTest>(
		"Overlays", &LspSemanticTokensTest::TestOverlays));
	suite->addTest(new CppUnit::TestCaller<LspSemanticTokensTest>(
		"OverlayEdgeCases", &LspSemanticTokensTest::TestOverlayEdgeCases));
	return suite;
}
