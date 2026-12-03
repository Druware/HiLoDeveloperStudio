/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "LspProtocolTest.h"

#include <string>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "Json.h"
#include "LspProtocol.h"


using namespace HiLo;


static JsonValue
Parse(const std::string& text)
{
	JsonValue value;
	std::string error;
	bool parsed = ParseJson(text, value, error);
	CPPUNIT_ASSERT_MESSAGE(error + ": " + text, parsed);
	return value;
}


// U+00E9 (two bytes in UTF-8, one UTF-16 unit) and U+1F600 (four bytes,
// two units).
static const std::string kEAcute = "\xc3\xa9";
static const std::string kGrinning = "\xf0\x9f\x98\x80";


LspProtocolTest::LspProtocolTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
LspProtocolTest::TestFileUris()
{
	CPPUNIT_ASSERT_EQUAL(std::string("file:///boot/home/src/main.cpp"),
		LspFileUri("/boot/home/src/main.cpp"));
	CPPUNIT_ASSERT_EQUAL(
		std::string("file:///a/b%20c/%23x%25y%3Fz~_-.%2B%C3%A9.h"),
		LspFileUri("/a/b c/#x%y?z~_-.+" + kEAcute + ".h"));

	for (const std::string& path : { std::string("/boot/home/main.cpp"),
			std::string("/a/b c/#x%y?z~_-.+" + kEAcute + ".h"),
			std::string("/") }) {
		std::string decoded;
		CPPUNIT_ASSERT_MESSAGE(path, LspPathFromUri(LspFileUri(path),
			decoded));
		CPPUNIT_ASSERT_EQUAL(path, decoded);
	}

	// What servers send: lower-case escapes, an unescaped character,
	// "localhost".
	std::string path;
	CPPUNIT_ASSERT(LspPathFromUri("file:///a/b%2bc%c3%a9:d", path));
	CPPUNIT_ASSERT_EQUAL("/a/b+c" + kEAcute + ":d", path);
	CPPUNIT_ASSERT(LspPathFromUri("file://localhost/x/y.cpp", path));
	CPPUNIT_ASSERT_EQUAL(std::string("/x/y.cpp"), path);
	CPPUNIT_ASSERT(LspPathFromUri("FILE:///x", path));
	CPPUNIT_ASSERT_EQUAL(std::string("/x"), path);
}


void
LspProtocolTest::TestRejectsOtherUris()
{
	const char* kInvalid[] = {
		"",
		"file:",
		"file://",
		"file://host/x",
		"http://example.com/x",
		"untitled:Untitled-1",
		"file:///a%2",
		"file:///a%zz",
		"file:///a%00b"
	};
	for (const char* uri : kInvalid) {
		std::string path = "unchanged";
		CPPUNIT_ASSERT_MESSAGE(uri, !LspPathFromUri(uri, path));
		CPPUNIT_ASSERT_EQUAL(std::string("unchanged"), path);
	}
}


void
LspProtocolTest::TestInitializeParams()
{
	JsonValue params = LspInitializeParams(1234, "/boot/home/My Project/",
		"1.0.8");
	CPPUNIT_ASSERT_EQUAL(1234.0, params.NumberAt("processId"));
	CPPUNIT_ASSERT_EQUAL(std::string("/boot/home/My Project/"),
		params.StringAt("rootPath"));
	CPPUNIT_ASSERT_EQUAL(std::string("file:///boot/home/My%20Project/"),
		params.StringAt("rootUri"));
	CPPUNIT_ASSERT_EQUAL(std::string("HiLo"),
		params.Find("clientInfo")->StringAt("name"));
	CPPUNIT_ASSERT_EQUAL(std::string("1.0.8"),
		params.Find("clientInfo")->StringAt("version"));

	const JsonValue* folders = params.Find("workspaceFolders");
	CPPUNIT_ASSERT(folders != nullptr && folders->Size() == 1);
	CPPUNIT_ASSERT_EQUAL(std::string("My Project"),
		folders->At(0).StringAt("name"));

	const JsonValue* capabilities = params.Find("capabilities");
	CPPUNIT_ASSERT(capabilities != nullptr);
	CPPUNIT_ASSERT_EQUAL(
		std::string("{\"positionEncodings\":[\"utf-8\",\"utf-16\"]}"),
		capabilities->Find("general")->Serialize());
	CPPUNIT_ASSERT_EQUAL(std::string("[\"utf-8\",\"utf-16\"]"),
		capabilities->Find("offsetEncoding")->Serialize());
	const JsonValue* textDocument = capabilities->Find("textDocument");
	CPPUNIT_ASSERT(textDocument != nullptr);
	CPPUNIT_ASSERT(textDocument->Find("synchronization")->BoolAt("didSave"));
	CPPUNIT_ASSERT(textDocument->Find("publishDiagnostics")
		->BoolAt("versionSupport"));
	const JsonValue* tokens = textDocument->Find("semanticTokens");
	CPPUNIT_ASSERT(tokens != nullptr);
	CPPUNIT_ASSERT_EQUAL(LspStandardTokenTypes().size(),
		tokens->Find("tokenTypes")->Size());
	CPPUNIT_ASSERT_EQUAL(std::string("[\"relative\"]"),
		tokens->Find("formats")->Serialize());
	CPPUNIT_ASSERT(tokens->Find("requests")->Find("full")->BoolAt("delta"));
	CPPUNIT_ASSERT_EQUAL(std::string("[\"markdown\",\"plaintext\"]"),
		textDocument->Find("hover")->Find("contentFormat")->Serialize());
	CPPUNIT_ASSERT(textDocument->Find("definition")->BoolAt("linkSupport"));
	CPPUNIT_ASSERT(!textDocument->Find("completion")->Find("completionItem")
		->BoolAt("snippetSupport", true));

	// It is what goes over the wire: it must read back.
	std::string text = params.Serialize();
	CPPUNIT_ASSERT_EQUAL(text, Parse(text).Serialize());
}


// An answer as clangd gives it, with its offsetEncoding extension.
void
LspProtocolTest::TestParsesClangdCapabilities()
{
	LspServerCapabilities capabilities = ParseLspInitializeResult(Parse(
		"{\"capabilities\":{"
		"\"textDocumentSync\":{\"openClose\":true,\"change\":2,"
			"\"save\":true},"
		"\"semanticTokensProvider\":{\"full\":{\"delta\":true},"
			"\"range\":false,\"legend\":{\"tokenTypes\":[\"variable\","
			"\"function\",7],\"tokenModifiers\":[\"declaration\"]}},"
		"\"hoverProvider\":true,\"definitionProvider\":{},"
		"\"documentSymbolProvider\":false,"
		"\"completionProvider\":{\"triggerCharacters\":[\".\"]}},"
		"\"offsetEncoding\":\"utf-8\","
		"\"serverInfo\":{\"name\":\"clangd\",\"version\":\"17.0.6\"}}"));
	CPPUNIT_ASSERT_EQUAL(std::string("clangd"), capabilities.serverName);
	CPPUNIT_ASSERT_EQUAL(std::string("17.0.6"), capabilities.serverVersion);
	CPPUNIT_ASSERT(capabilities.positionEncoding == LspPositionEncoding::Utf8);
	CPPUNIT_ASSERT(capabilities.textSync == LspTextSync::Incremental);
	CPPUNIT_ASSERT(capabilities.openClose);
	CPPUNIT_ASSERT(capabilities.save);
	CPPUNIT_ASSERT(capabilities.semanticTokensFull);
	CPPUNIT_ASSERT(capabilities.semanticTokensDelta);
	CPPUNIT_ASSERT(!capabilities.semanticTokensRange);
	CPPUNIT_ASSERT(capabilities.tokenTypes
		== (std::vector<std::string>{ "variable", "function" }));
	CPPUNIT_ASSERT(capabilities.tokenModifiers
		== std::vector<std::string>{ "declaration" });
	CPPUNIT_ASSERT(capabilities.hover);
	CPPUNIT_ASSERT(capabilities.definition);
	CPPUNIT_ASSERT(!capabilities.documentSymbol);
	CPPUNIT_ASSERT(capabilities.completion);
}


void
LspProtocolTest::TestParsesOtherCapabilities()
{
	// LSP 3.17's positionEncoding wins over offsetEncoding; a numeric sync
	// implies openClose but not save; "full": true without delta.
	LspServerCapabilities capabilities = ParseLspInitializeResult(Parse(
		"{\"capabilities\":{\"positionEncoding\":\"utf-32\","
		"\"textDocumentSync\":1,"
		"\"semanticTokensProvider\":{\"full\":true,\"range\":{}}},"
		"\"offsetEncoding\":\"utf-8\"}"));
	CPPUNIT_ASSERT(
		capabilities.positionEncoding == LspPositionEncoding::Utf32);
	CPPUNIT_ASSERT(capabilities.textSync == LspTextSync::Full);
	CPPUNIT_ASSERT(capabilities.openClose);
	CPPUNIT_ASSERT(!capabilities.save);
	CPPUNIT_ASSERT(capabilities.semanticTokensFull);
	CPPUNIT_ASSERT(!capabilities.semanticTokensDelta);
	CPPUNIT_ASSERT(capabilities.semanticTokensRange);
	CPPUNIT_ASSERT(capabilities.tokenTypes.empty());
	CPPUNIT_ASSERT(!capabilities.hover);

	// Nothing usable: the defaults, UTF-16 among them.
	for (const char* text : { "null", "{}", "{\"capabilities\":[]}",
			"{\"capabilities\":{\"textDocumentSync\":0,"
			"\"positionEncoding\":\"utf-7\",\"hoverProvider\":false}}" }) {
		capabilities = ParseLspInitializeResult(Parse(text));
		CPPUNIT_ASSERT_MESSAGE(text,
			capabilities.positionEncoding == LspPositionEncoding::Utf16);
		CPPUNIT_ASSERT_MESSAGE(text,
			capabilities.textSync == LspTextSync::None);
		CPPUNIT_ASSERT_MESSAGE(text, !capabilities.openClose);
		CPPUNIT_ASSERT_MESSAGE(text, !capabilities.semanticTokensFull);
		CPPUNIT_ASSERT_MESSAGE(text, !capabilities.hover);
	}
}


void
LspProtocolTest::TestParsesDiagnostics()
{
	LspPublishedDiagnostics published;
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(error, ParseLspPublishDiagnostics(Parse(
		"{\"uri\":\"file:///p/a%20b.cpp\",\"version\":7,\"diagnostics\":["
		"{\"range\":{\"start\":{\"line\":3,\"character\":4},"
			"\"end\":{\"line\":3,\"character\":9}},\"severity\":1,"
			"\"code\":\"undeclared_var_use\",\"source\":\"clang\","
			"\"message\":\"Use of undeclared identifier 'x'\"},"
		"{\"range\":{\"start\":{\"line\":0,\"character\":0},"
			"\"end\":{\"line\":0,\"character\":1}},\"code\":42,"
			"\"severity\":9,\"message\":\"\"},"
		"{\"range\":{\"start\":{\"line\":-1,\"character\":0},"
			"\"end\":{\"line\":0,\"character\":1}},\"message\":\"bad\"},"
		"{\"range\":{\"start\":{\"line\":1,\"character\":0}},"
			"\"message\":\"no end\"},"
		"{\"range\":{\"start\":{\"line\":1,\"character\":0},"
			"\"end\":{\"line\":1,\"character\":0}}},"
		"7]}"), published, error));
	CPPUNIT_ASSERT_EQUAL(std::string("file:///p/a%20b.cpp"), published.uri);
	CPPUNIT_ASSERT_EQUAL(std::string("/p/a b.cpp"), published.path);
	CPPUNIT_ASSERT(published.hasVersion);
	CPPUNIT_ASSERT_EQUAL((int64_t)7, published.version);
	CPPUNIT_ASSERT_EQUAL((size_t)2, published.diagnostics.size());

	const LspDiagnostic& first = published.diagnostics[0];
	CPPUNIT_ASSERT_EQUAL((int32_t)3, first.range.start.line);
	CPPUNIT_ASSERT_EQUAL((int32_t)4, first.range.start.character);
	CPPUNIT_ASSERT_EQUAL((int32_t)3, first.range.end.line);
	CPPUNIT_ASSERT_EQUAL((int32_t)9, first.range.end.character);
	CPPUNIT_ASSERT(first.severity == LspSeverity::Error);
	CPPUNIT_ASSERT_EQUAL(std::string("undeclared_var_use"), first.code);
	CPPUNIT_ASSERT_EQUAL(std::string("clang"), first.source);
	CPPUNIT_ASSERT_EQUAL(std::string("Use of undeclared identifier 'x'"),
		first.message);

	const LspDiagnostic& second = published.diagnostics[1];
	CPPUNIT_ASSERT(second.severity == LspSeverity::None);
	CPPUNIT_ASSERT_EQUAL(std::string("42"), second.code);
	CPPUNIT_ASSERT_EQUAL(std::string(""), second.message);

	// No version, an empty list, a URI that is no file.
	CPPUNIT_ASSERT(ParseLspPublishDiagnostics(Parse(
		"{\"uri\":\"untitled:1\",\"diagnostics\":[]}"), published, error));
	CPPUNIT_ASSERT(!published.hasVersion);
	CPPUNIT_ASSERT(published.diagnostics.empty());
	CPPUNIT_ASSERT_EQUAL(std::string(""), published.path);

	for (const char* text : { "[]", "{\"diagnostics\":[]}",
			"{\"uri\":\"file:///a\"}",
			"{\"uri\":\"file:///a\",\"diagnostics\":{}}" }) {
		error.clear();
		CPPUNIT_ASSERT_MESSAGE(text,
			!ParseLspPublishDiagnostics(Parse(text), published, error));
		CPPUNIT_ASSERT_MESSAGE(text, !error.empty());
	}
}


void
LspProtocolTest::TestParsesSemanticTokens()
{
	std::vector<uint32_t> data;
	std::string resultId;
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(error, ParseLspSemanticTokens(Parse(
		"{\"resultId\":\"7\",\"data\":[0,4,4,12,1,2,0,10,3,4294967295]}"),
		data, resultId, error));
	CPPUNIT_ASSERT(data == (std::vector<uint32_t>{ 0, 4, 4, 12, 1, 2, 0, 10,
		3, 4294967295u }));
	CPPUNIT_ASSERT_EQUAL(std::string("7"), resultId);

	CPPUNIT_ASSERT(ParseLspSemanticTokens(JsonValue(), data, resultId,
		error));
	CPPUNIT_ASSERT(data.empty());
	CPPUNIT_ASSERT(resultId.empty());
	CPPUNIT_ASSERT(ParseLspSemanticTokens(Parse("{\"data\":[]}"), data,
		resultId, error));
	CPPUNIT_ASSERT(data.empty());

	for (const char* text : { "[]", "{}", "{\"data\":[0,1,2,3]}",
			"{\"data\":[0,1,2,3,-1]}", "{\"data\":[0,1,2,3,1.5]}",
			"{\"data\":[0,1,2,3,4294967296]}",
			"{\"data\":[0,1,2,3,\"4\"]}" }) {
		error.clear();
		CPPUNIT_ASSERT_MESSAGE(text,
			!ParseLspSemanticTokens(Parse(text), data, resultId, error));
		CPPUNIT_ASSERT_MESSAGE(text, !error.empty());
		CPPUNIT_ASSERT_MESSAGE(text, data.empty());
	}
}


void
LspProtocolTest::TestConvertsPositions()
{
	const LspPositionEncoding kUtf8 = LspPositionEncoding::Utf8;
	const LspPositionEncoding kUtf16 = LspPositionEncoding::Utf16;
	const LspPositionEncoding kUtf32 = LspPositionEncoding::Utf32;

	// "a", U+00E9, U+1F600, "b": bytes 0, 1, 3, 7; UTF-16 units 0, 1, 2,
	// 4; code points 0, 1, 2, 3.
	std::string line = "a" + kEAcute + kGrinning + "b";
	const size_t kBytes[] = { 0, 1, 3, 7, 8 };
	const int32_t kUtf16Units[] = { 0, 1, 2, 4, 5 };
	const int32_t kCodePoints[] = { 0, 1, 2, 3, 4 };
	for (size_t index = 0; index < 5; index++) {
		CPPUNIT_ASSERT_EQUAL((int32_t)kBytes[index],
			LspCharacterFromByte(line, kBytes[index], kUtf8));
		CPPUNIT_ASSERT_EQUAL(kUtf16Units[index],
			LspCharacterFromByte(line, kBytes[index], kUtf16));
		CPPUNIT_ASSERT_EQUAL(kCodePoints[index],
			LspCharacterFromByte(line, kBytes[index], kUtf32));
		CPPUNIT_ASSERT_EQUAL(kBytes[index],
			LspByteFromCharacter(line, (int32_t)kBytes[index], kUtf8));
		CPPUNIT_ASSERT_EQUAL(kBytes[index],
			LspByteFromCharacter(line, kUtf16Units[index], kUtf16));
		CPPUNIT_ASSERT_EQUAL(kBytes[index],
			LspByteFromCharacter(line, kCodePoints[index], kUtf32));
	}

	// Beyond the end: clamped. Inside a code point: its start.
	CPPUNIT_ASSERT_EQUAL((int32_t)5, LspCharacterFromByte(line, 99, kUtf16));
	CPPUNIT_ASSERT_EQUAL((size_t)8, LspByteFromCharacter(line, 99, kUtf16));
	CPPUNIT_ASSERT_EQUAL((size_t)3, LspByteFromCharacter(line, 3, kUtf16));
	CPPUNIT_ASSERT_EQUAL((size_t)1, LspByteFromCharacter(line, 2, kUtf8));
	CPPUNIT_ASSERT_EQUAL((size_t)0, LspByteFromCharacter(line, -1, kUtf16));

	// A malformed byte, a cut sequence and an encoded surrogate count as
	// one character per byte.
	std::string malformed = "\xff" "a\xc3" "\xed\xa0\x80" "b";
	CPPUNIT_ASSERT_EQUAL((int32_t)7,
		LspCharacterFromByte(malformed, malformed.size(), kUtf16));
	CPPUNIT_ASSERT_EQUAL((size_t)6, LspByteFromCharacter(malformed, 6, kUtf16));
	CPPUNIT_ASSERT_EQUAL(std::string("utf-8"),
		std::string(LspPositionEncodingName(kUtf8)));
	CPPUNIT_ASSERT_EQUAL(std::string("utf-16"),
		std::string(LspPositionEncodingName(kUtf16)));
	CPPUNIT_ASSERT_EQUAL(std::string("utf-32"),
		std::string(LspPositionEncodingName(kUtf32)));
}


// Offsets into a whole text, lines ended by '\n', and the params that
// carry them.
void
LspProtocolTest::TestConvertsOffsets()
{
	const LspPositionEncoding kUtf16 = LspPositionEncoding::Utf16;
	// Line 1 starts at byte 3; its "b" is byte 9, UTF-16 character 3.
	const std::string text = "ab\n" + kEAcute + kGrinning + "b\nc";
	LspPosition position = LspPositionFromOffset(text, 9, kUtf16);
	CPPUNIT_ASSERT_EQUAL((int32_t)1, position.line);
	CPPUNIT_ASSERT_EQUAL((int32_t)3, position.character);
	CPPUNIT_ASSERT_EQUAL((size_t)9,
		LspOffsetFromPosition(text, position, kUtf16));
	for (size_t offset = 0; offset <= text.size(); offset++) {
		if (offset == 4 || (offset >= 6 && offset <= 8))
			continue;
		CPPUNIT_ASSERT_EQUAL(offset, LspOffsetFromPosition(text,
			LspPositionFromOffset(text, offset, kUtf16), kUtf16));
	}

	// Clamped: beyond the text, beyond a line, beyond the last line.
	position = LspPositionFromOffset(text, 99, kUtf16);
	CPPUNIT_ASSERT_EQUAL((int32_t)2, position.line);
	CPPUNIT_ASSERT_EQUAL((int32_t)1, position.character);
	CPPUNIT_ASSERT_EQUAL((size_t)2, LspOffsetFromPosition(text,
		LspPosition{ 0, 50 }, kUtf16));
	CPPUNIT_ASSERT_EQUAL(text.size(), LspOffsetFromPosition(text,
		LspPosition{ 9, 0 }, kUtf16));
	CPPUNIT_ASSERT_EQUAL((size_t)0, LspOffsetFromPosition("",
		LspPosition{ 0, 3 }, kUtf16));

	CPPUNIT_ASSERT_EQUAL(std::string("{\"textDocument\":{\"uri\":"
		"\"file:///a%20b/c.cpp\"},\"position\":{\"line\":4,"
		"\"character\":7}}"),
		LspTextDocumentPositionParams("/a b/c.cpp", LspPosition{ 4, 7 })
			.Serialize());
}


// The answers to hover, definition and completion, in the forms the
// protocol allows.
void
LspProtocolTest::TestParsesAnswers()
{
	// Hover: clangd's MarkupContent, plain text, MarkedStrings.
	CPPUNIT_ASSERT_EQUAL(std::string("### function `f`\n\n---\n`int f()`"),
		ParseLspHover(Parse("{\"contents\":{\"kind\":\"markdown\","
			"\"value\":\"### function `f`\\n\\n---\\n`int f()`\"}}")));
	CPPUNIT_ASSERT_EQUAL(std::string("```\nint f()\n```"),
		ParseLspHover(Parse("{\"contents\":{\"kind\":\"plaintext\","
			"\"value\":\"int f()\"}}")));
	CPPUNIT_ASSERT_EQUAL(std::string("```python\ndef f()\n```\n\n*doc*"),
		ParseLspHover(Parse("{\"contents\":[{\"language\":\"python\","
			"\"value\":\"def f()\"},\"\",\"*doc*\"]}")));
	CPPUNIT_ASSERT_EQUAL(std::string(), ParseLspHover(JsonValue()));
	CPPUNIT_ASSERT_EQUAL(std::string(), ParseLspHover(Parse("[1]")));

	// Definition: a Location, Locations and LocationLinks; a URI of
	// another scheme and a missing range are left out.
	std::vector<LspLocation> locations = ParseLspLocations(Parse(
		"{\"uri\":\"file:///p/a.h\",\"range\":{\"start\":{\"line\":3,"
		"\"character\":4},\"end\":{\"line\":3,\"character\":9}}}"));
	CPPUNIT_ASSERT_EQUAL((size_t)1, locations.size());
	CPPUNIT_ASSERT_EQUAL(std::string("/p/a.h"), locations[0].path);
	CPPUNIT_ASSERT_EQUAL((int32_t)3, locations[0].range.start.line);
	CPPUNIT_ASSERT_EQUAL((int32_t)9, locations[0].range.end.character);
	locations = ParseLspLocations(Parse("[{\"targetUri\":\"file:///p/b.cpp\","
		"\"targetRange\":{\"start\":{\"line\":0,\"character\":0},"
		"\"end\":{\"line\":9,\"character\":1}},"
		"\"targetSelectionRange\":{\"start\":{\"line\":1,\"character\":5},"
		"\"end\":{\"line\":1,\"character\":8}}},"
		"{\"uri\":\"http://x/y\",\"range\":{\"start\":{\"line\":0,"
		"\"character\":0},\"end\":{\"line\":0,\"character\":0}}},"
		"{\"uri\":\"file:///p/c.cpp\"}, 7]"));
	CPPUNIT_ASSERT_EQUAL((size_t)1, locations.size());
	CPPUNIT_ASSERT_EQUAL(std::string("/p/b.cpp"), locations[0].path);
	CPPUNIT_ASSERT_EQUAL((int32_t)1, locations[0].range.start.line);
	CPPUNIT_ASSERT_EQUAL((int32_t)5, locations[0].range.start.character);
	CPPUNIT_ASSERT(ParseLspLocations(JsonValue()).empty());

	// Completion: a CompletionList sorted by sortText, a TextEdit, an
	// InsertReplaceEdit, insertText, the label; no label, no item.
	std::vector<LspCompletionItem> items = ParseLspCompletion(Parse(
		"{\"isIncomplete\":false,\"items\":["
		"{\"label\":\" SharedValue()\",\"detail\":\"int\","
		"\"sortText\":\"b\",\"textEdit\":{\"newText\":\"SharedValue\","
		"\"range\":{\"start\":{\"line\":6,\"character\":8},"
		"\"end\":{\"line\":6,\"character\":10}}}},"
		"{\"label\":\"insertReplace\",\"sortText\":\"a\","
		"\"textEdit\":{\"newText\":\"ir\","
		"\"insert\":{\"start\":{\"line\":1,\"character\":0},"
		"\"end\":{\"line\":1,\"character\":2}},"
		"\"replace\":{\"start\":{\"line\":1,\"character\":0},"
		"\"end\":{\"line\":1,\"character\":5}}}},"
		"{\"label\":\"plain\",\"sortText\":\"c\",\"insertText\":\"p\"},"
		"{\"label\":\"bare\",\"sortText\":\"d\"},"
		"{\"detail\":\"no label\"}]}"));
	CPPUNIT_ASSERT_EQUAL((size_t)4, items.size());
	CPPUNIT_ASSERT_EQUAL(std::string("insertReplace"), items[0].label);
	CPPUNIT_ASSERT_EQUAL(std::string("ir"), items[0].text);
	CPPUNIT_ASSERT(items[0].hasRange);
	CPPUNIT_ASSERT_EQUAL((int32_t)2, items[0].range.end.character);
	CPPUNIT_ASSERT_EQUAL(std::string(" SharedValue()"), items[1].label);
	CPPUNIT_ASSERT_EQUAL(std::string("int"), items[1].detail);
	CPPUNIT_ASSERT_EQUAL(std::string("SharedValue"), items[1].text);
	CPPUNIT_ASSERT_EQUAL((int32_t)6, items[1].range.start.line);
	CPPUNIT_ASSERT_EQUAL(std::string("p"), items[2].text);
	CPPUNIT_ASSERT(!items[2].hasRange);
	CPPUNIT_ASSERT_EQUAL(std::string("bare"), items[3].text);

	items = ParseLspCompletion(Parse("[{\"label\":\"b\"},{\"label\":\"a\"}]"));
	CPPUNIT_ASSERT_EQUAL((size_t)2, items.size());
	CPPUNIT_ASSERT_EQUAL(std::string("a"), items[0].label);
	CPPUNIT_ASSERT(ParseLspCompletion(JsonValue()).empty());
}


CppUnit::Test*
LspProtocolTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("LspProtocolTest");
	suite->addTest(new CppUnit::TestCaller<LspProtocolTest>(
		"FileUris", &LspProtocolTest::TestFileUris));
	suite->addTest(new CppUnit::TestCaller<LspProtocolTest>(
		"RejectsOtherUris", &LspProtocolTest::TestRejectsOtherUris));
	suite->addTest(new CppUnit::TestCaller<LspProtocolTest>(
		"InitializeParams", &LspProtocolTest::TestInitializeParams));
	suite->addTest(new CppUnit::TestCaller<LspProtocolTest>(
		"ParsesClangdCapabilities",
		&LspProtocolTest::TestParsesClangdCapabilities));
	suite->addTest(new CppUnit::TestCaller<LspProtocolTest>(
		"ParsesOtherCapabilities",
		&LspProtocolTest::TestParsesOtherCapabilities));
	suite->addTest(new CppUnit::TestCaller<LspProtocolTest>(
		"ParsesDiagnostics", &LspProtocolTest::TestParsesDiagnostics));
	suite->addTest(new CppUnit::TestCaller<LspProtocolTest>(
		"ParsesSemanticTokens", &LspProtocolTest::TestParsesSemanticTokens));
	suite->addTest(new CppUnit::TestCaller<LspProtocolTest>(
		"ConvertsPositions", &LspProtocolTest::TestConvertsPositions));
	suite->addTest(new CppUnit::TestCaller<LspProtocolTest>(
		"ConvertsOffsets", &LspProtocolTest::TestConvertsOffsets));
	suite->addTest(new CppUnit::TestCaller<LspProtocolTest>(
		"ParsesAnswers", &LspProtocolTest::TestParsesAnswers));
	return suite;
}
