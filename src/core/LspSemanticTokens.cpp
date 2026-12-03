/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "LspSemanticTokens.h"

#include <algorithm>


namespace HiLo {


TokenKind
TokenKindForSemanticType(const std::string& type)
{
	static const struct {
		const char*	type;
		TokenKind	kind;
	} kKinds[] = {
		{ "function", TokenKind::Function },
		{ "method", TokenKind::Function },
		{ "class", TokenKind::Type },
		{ "struct", TokenKind::Type },
		{ "enum", TokenKind::Type },
		{ "interface", TokenKind::Type },
		{ "type", TokenKind::Type },
		{ "typeParameter", TokenKind::Type },
		{ "concept", TokenKind::Type },
		{ "namespace", TokenKind::Type },
		{ "property", TokenKind::Member },
		{ "enumMember", TokenKind::Member },
		{ "event", TokenKind::Member },
		{ "parameter", TokenKind::Parameter },
		{ "macro", TokenKind::Preprocessor },
		{ "comment", TokenKind::Comment },
		{ "keyword", TokenKind::Keyword },
		{ "modifier", TokenKind::Keyword },
		{ "string", TokenKind::String },
		{ "regexp", TokenKind::String },
		{ "number", TokenKind::Number }
	};
	for (const auto& entry : kKinds) {
		if (type == entry.type)
			return entry.kind;
	}
	return TokenKind::Plain;
}


std::vector<Token>
DecodeSemanticTokens(const std::vector<uint32_t>& data,
	const std::vector<std::string>& tokenTypes, const std::string& text,
	LspPositionEncoding encoding)
{
	std::vector<TokenKind> kinds;
	for (const std::string& type : tokenTypes)
		kinds.push_back(TokenKindForSemanticType(type));

	std::vector<Token> tokens;
	int64_t line = 0;
	int64_t character = 0;
	// The line the cursor is on: where it starts in text, and its text.
	int64_t cachedLine = -1;
	size_t lineStart = 0;
	std::string lineText;
	size_t searchFrom = 0;
	int64_t searchLine = 0;
	size_t lastEnd = 0;
	for (size_t index = 0; index + 4 < data.size(); index += 5) {
		if (data[index] > 0) {
			line += data[index];
			character = data[index + 1];
		} else
			character += data[index + 1];

		const uint32_t type = data[index + 3];
		if (type >= kinds.size() || kinds[type] == TokenKind::Plain
			|| data[index + 2] == 0) {
			continue;
		}

		if (line != cachedLine) {
			// Lines only grow, so the search goes on from the last one.
			while (searchLine < line) {
				size_t newline = text.find('\n', searchFrom);
				if (newline == std::string::npos)
					return tokens;
				searchFrom = newline + 1;
				searchLine++;
			}
			lineStart = searchFrom;
			size_t lineEnd = text.find('\n', lineStart);
			if (lineEnd == std::string::npos)
				lineEnd = text.size();
			lineText = text.substr(lineStart, lineEnd - lineStart);
			cachedLine = line;
		}

		const int64_t kMaxCharacter = INT32_MAX;
		const int32_t start = static_cast<int32_t>(
			std::min(character, kMaxCharacter));
		const int32_t end = static_cast<int32_t>(std::min(
			character + data[index + 2], kMaxCharacter));
		const size_t byteStart = LspByteFromCharacter(lineText, start,
			encoding);
		const size_t byteEnd = LspByteFromCharacter(lineText, end, encoding);
		const size_t offset = lineStart + byteStart;
		if (byteEnd <= byteStart || offset < lastEnd)
			continue;

		Token token;
		token.offset = static_cast<int32_t>(offset);
		token.length = static_cast<int32_t>(byteEnd - byteStart);
		token.kind = kinds[type];
		tokens.push_back(token);
		lastEnd = offset + token.length;
	}
	return tokens;
}


// Starts a run of kind at offset, unless the last run has that kind
// already; a run that would start where the last one starts replaces it.
static void
AddRun(std::vector<Token>& runs, int32_t offset, TokenKind kind)
{
	if (!runs.empty() && runs.back().offset == offset) {
		runs.pop_back();
		if (!runs.empty() && runs.back().kind == kind)
			return;
	} else if (!runs.empty() && runs.back().kind == kind)
		return;

	Token run;
	run.offset = offset;
	run.length = 0;
	run.kind = kind;
	runs.push_back(run);
}


std::vector<Token>
OverlayTokens(const std::vector<Token>& base,
	const std::vector<Token>& overlay, int32_t textLength)
{
	std::vector<Token> runs;
	if (textLength <= 0)
		return runs;

	// The base kind at the sweep's position: Plain before the first token.
	TokenKind current = TokenKind::Plain;
	AddRun(runs, 0, current);
	size_t next = 0;
	for (const Token& token : overlay) {
		const int32_t start = std::max(token.offset, (int32_t)0);
		const int32_t end = std::min(token.offset + token.length, textLength);
		if (start >= end)
			continue;

		while (next < base.size() && base[next].offset < start) {
			current = base[next].kind;
			AddRun(runs, std::max(base[next].offset, (int32_t)0), current);
			next++;
		}
		AddRun(runs, start, token.kind);
		while (next < base.size() && base[next].offset < end)
			current = base[next++].kind;
		if (end < textLength
			&& (next >= base.size() || base[next].offset != end)) {
			AddRun(runs, end, current);
		}
	}
	for (; next < base.size(); next++) {
		if (base[next].offset < textLength)
			AddRun(runs, std::max(base[next].offset, (int32_t)0),
				base[next].kind);
	}

	for (size_t index = 0; index < runs.size(); index++) {
		const int32_t end = index + 1 < runs.size()
			? runs[index + 1].offset : textLength;
		runs[index].length = end - runs[index].offset;
	}
	return runs;
}


} // namespace HiLo
