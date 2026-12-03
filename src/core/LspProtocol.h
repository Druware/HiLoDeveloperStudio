/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef LSP_PROTOCOL_H
#define LSP_PROTOCOL_H


#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "Json.h"


namespace HiLo {


// What an LSP position's character counts in a line: UTF-8 bytes, UTF-16
// code units (the protocol's default) or code points. The client offers
// UTF-8 first, which spares a conversion where the server agrees (clangd
// does).
enum class LspPositionEncoding {
	Utf8,
	Utf16,
	Utf32
};


// "utf-8", "utf-16" or "utf-32".
const char*		LspPositionEncodingName(LspPositionEncoding encoding);


// Both 0-based.
struct LspPosition {
	int32_t			line = 0;
	int32_t			character = 0;
};


struct LspRange {
	LspPosition		start;
	LspPosition		end;
};


enum class LspTextSync {
	None,
	Full,
	Incremental
};


// What the server said it can do in its answer to "initialize", as far as
// HiLo uses it.
struct LspServerCapabilities {
	std::string		serverName;
	std::string		serverVersion;
	LspPositionEncoding positionEncoding = LspPositionEncoding::Utf16;
	LspTextSync		textSync = LspTextSync::None;
	// didOpen and didClose, didSave.
	bool			openClose = false;
	bool			save = false;
	bool			semanticTokensFull = false;
	bool			semanticTokensDelta = false;
	bool			semanticTokensRange = false;
	// The legend of the semantic tokens: a token's type is an index into
	// tokenTypes, its modifiers a bit set over tokenModifiers.
	std::vector<std::string> tokenTypes;
	std::vector<std::string> tokenModifiers;
	bool			hover = false;
	bool			definition = false;
	bool			documentSymbol = false;
	bool			completion = false;
};


enum class LspSeverity {
	None = 0,
	Error = 1,
	Warning = 2,
	Information = 3,
	Hint = 4
};


struct LspDiagnostic {
	LspRange		range;
	LspSeverity		severity = LspSeverity::None;
	// A numeric code is given in decimal.
	std::string		code;
	std::string		source;
	std::string		message;
};


// A "textDocument/publishDiagnostics" notification: the diagnostics replace
// all earlier ones of the document; none clears them.
struct LspPublishedDiagnostics {
	std::string		uri;
	// The file of a "file:" URI, else empty.
	std::string		path;
	bool			hasVersion = false;
	int64_t			version = 0;
	std::vector<LspDiagnostic> diagnostics;
};


// A place in a file: the path of a "file:" URI and a range in it.
struct LspLocation {
	std::string		path;
	LspRange		range;
};


// A proposal of "textDocument/completion".
struct LspCompletionItem {
	std::string		label;
	// The type or signature, if the server gives one.
	std::string		detail;
	// What to insert.
	std::string		text;
	// The range the text replaces, when the server gave one; else the
	// word before the position asked about.
	bool			hasRange = false;
	LspRange		range;
};


// The "file:" URI of an absolute path, "file:///a/b%20c.cpp" for
// "/a/b c.cpp": every byte other than a letter, a digit, '-', '.', '_',
// '~' and '/' is percent-encoded.
std::string		LspFileUri(const std::string& path);
// The path of a "file:" URI with an empty or "localhost" authority, its
// percent-encoding decoded; false for any other URI, a malformed escape
// and an encoded NUL byte.
bool			LspPathFromUri(const std::string& uri, std::string& path);


// The token types and modifiers the client understands: the predefined ones
// of LSP 3.17.
const std::vector<std::string>& LspStandardTokenTypes();
const std::vector<std::string>& LspStandardTokenModifiers();


// The params of "initialize" for a workspace of one folder, rootDirectory
// (absolute): the process ID, clientInfo HiLo with clientVersion, the root
// URI and path, the folder, and the client's capabilities: the position
// encodings UTF-8 and UTF-16 ("general.positionEncodings", and clangd's
// "offsetEncoding"), full document synchronization with didSave, published
// diagnostics with versions, full and delta semantic tokens in the relative
// format with the standard legend, workspace folders and
// workspace/configuration, hover in Markdown or plain text, definitions as
// locations or links, and completion without snippets.
JsonValue		LspInitializeParams(int64_t processId,
					const std::string& rootDirectory,
					const std::string& clientVersion);

// The capabilities in the result of "initialize". Missing or malformed
// members leave their defaults. The position encoding is
// "capabilities.positionEncoding" or else clangd's "offsetEncoding", and
// stays UTF-16 for any other value. A numeric textDocumentSync implies
// openClose; an object gives openClose, change and save (true or an
// object) one by one.
LspServerCapabilities ParseLspInitializeResult(const JsonValue& result);

// The params of "textDocument/publishDiagnostics". Diagnostics without a
// valid range or a message are left out. False with the reason when there
// is no URI or no diagnostics array.
bool			ParseLspPublishDiagnostics(const JsonValue& params,
					LspPublishedDiagnostics& published,
					std::string& error);

// The result of "textDocument/semanticTokens/full": its data, five numbers
// per token, and its resultId, which may be empty. A null result gives no
// tokens. False with the reason when the data is missing, is not a
// multiple of five long or holds anything but integers from 0 to
// 2^32 - 1.
bool			ParseLspSemanticTokens(const JsonValue& result,
					std::vector<uint32_t>& data, std::string& resultId,
					std::string& error);

// The params of hover, definition and completion: the document's URI and
// the position.
JsonValue		LspTextDocumentPositionParams(const std::string& path,
					const LspPosition& position);

// The result of "textDocument/hover" as Markdown: a MarkupContent (plain
// text in a code block), a MarkedString (a language's in a code block) or
// an array of MarkedStrings, separated by blank lines. Empty for null and
// anything else.
std::string		ParseLspHover(const JsonValue& result);

// The result of "textDocument/definition": a Location, Locations or
// LocationLinks (their targetSelectionRange). Entries that are not "file:"
// URIs or have no valid range are left out; none for null.
std::vector<LspLocation> ParseLspLocations(const JsonValue& result);

// The result of "textDocument/completion", an array of items or a
// CompletionList, in the server's sortText order (else by label). The text
// is the textEdit's (its range, or an InsertReplaceEdit's insert range),
// else insertText, else the label; items without a label are left out.
// shortcut: snippet syntax is inserted as it is; HiLo asks for none and
// clangd sends none, a server that ignores that would need it expanded.
std::vector<LspCompletionItem> ParseLspCompletion(const JsonValue& result);

// Converts between a byte offset into UTF-8 text with lines ended by '\n'
// and an LSP position in the encoding. Offsets beyond the text are clamped
// to its end; a character beyond its line to the line's end, a line beyond
// the last to the text's end.
LspPosition		LspPositionFromOffset(const std::string& text, size_t offset,
					LspPositionEncoding encoding);
size_t			LspOffsetFromPosition(const std::string& text,
					const LspPosition& position, LspPositionEncoding encoding);

// Converts between a byte offset into one line of UTF-8 text (without its
// line end) and an LSP character offset in the encoding. A malformed byte
// counts as one character. Offsets beyond the line are clamped to its end;
// a character offset inside a code point gives the code point's start.
int32_t			LspCharacterFromByte(const std::string& line,
					size_t byteOffset, LspPositionEncoding encoding);
size_t			LspByteFromCharacter(const std::string& line,
					int32_t character, LspPositionEncoding encoding);


} // namespace HiLo


#endif // LSP_PROTOCOL_H
