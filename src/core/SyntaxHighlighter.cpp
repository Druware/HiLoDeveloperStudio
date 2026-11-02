/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "SyntaxHighlighter.h"

#include <algorithm>
#include <set>


namespace HaikuCode {


static const std::set<std::string>&
CPlusPlusKeywords()
{
	static const std::set<std::string> sKeywords = {
		"alignas", "alignof", "and", "and_eq", "asm", "auto", "bitand",
		"bitor", "break", "case", "catch", "class", "compl", "concept",
		"const", "consteval", "constexpr", "constinit", "const_cast",
		"continue", "co_await", "co_return", "co_yield", "decltype",
		"default", "delete", "do", "dynamic_cast", "else", "enum",
		"explicit", "export", "extern", "false", "final", "for", "friend",
		"goto", "if", "inline", "mutable", "namespace", "new", "noexcept",
		"not", "not_eq", "nullptr", "operator", "or", "or_eq", "override",
		"private", "protected", "public", "register", "reinterpret_cast",
		"requires", "return", "sizeof", "static", "static_assert",
		"static_cast", "struct", "switch", "template", "this",
		"thread_local", "throw", "true", "try", "typedef", "typeid",
		"typename", "union", "using", "virtual", "volatile", "while", "xor",
		"xor_eq"
	};
	return sKeywords;
}


static const std::set<std::string>&
CKeywords()
{
	static const std::set<std::string> sKeywords = {
		"auto", "break", "case", "const", "continue", "default", "do",
		"else", "enum", "extern", "for", "goto", "if", "inline", "register",
		"restrict", "return", "sizeof", "static", "struct", "switch",
		"typedef", "union", "volatile", "while", "_Bool", "_Static_assert"
	};
	return sKeywords;
}


static const std::set<std::string>&
RdefKeywords()
{
	static const std::set<std::string> sKeywords = {
		"resource", "type", "enum", "import", "array", "message", "archive",
		"true", "false", "app_signature", "app_version", "app_flags",
		"app_name_catalog_entry", "vector_icon", "mini_icon", "large_icon"
	};
	return sKeywords;
}


static const std::set<std::string>&
Types()
{
	static const std::set<std::string> sTypes = {
		"void", "bool", "char", "char8_t", "char16_t", "char32_t",
		"wchar_t", "short", "int", "long", "float", "double", "signed",
		"unsigned", "size_t", "ssize_t", "off_t", "int8_t", "int16_t",
		"int32_t", "int64_t", "uint8_t", "uint16_t", "uint32_t", "uint64_t",
		"intptr_t", "uintptr_t", "int8", "uint8", "int16", "uint16",
		"int32", "uint32", "int64", "uint64", "status_t", "bigtime_t"
	};
	return sTypes;
}


static bool
IsDigit(char c)
{
	return c >= '0' && c <= '9';
}


static bool
IsIdentifierStart(char c)
{
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}


static bool
IsIdentifierCharacter(char c)
{
	return IsIdentifierStart(c) || IsDigit(c);
}


static bool
IsNumberCharacter(char c)
{
	return IsIdentifierCharacter(c) || c == '.' || c == '\'';
}


// Appends a token, merging it into the previous one when the kinds match.
static void
AddToken(std::vector<Token>& tokens, size_t offset, size_t length,
	TokenKind kind)
{
	if (length == 0)
		return;

	if (!tokens.empty() && tokens.back().kind == kind) {
		tokens.back().length += (int32_t)length;
		return;
	}
	tokens.push_back(Token{ (int32_t)offset, (int32_t)length, kind });
}


// Returns the offset just past the "*/" found in [from, end), or npos.
static size_t
CommentEnd(const std::string& text, size_t from, size_t end)
{
	for (size_t i = from; i + 1 < end; i++) {
		if (text[i] == '*' && text[i + 1] == '/')
			return i + 2;
	}
	return std::string::npos;
}


// Returns the offset just past the literal starting at start, or end when
// the literal is not terminated on this line.
static size_t
LiteralEnd(const std::string& text, size_t start, size_t end, char close,
	bool escapes)
{
	size_t i = start + 1;
	while (i < end) {
		if (escapes && text[i] == '\\') {
			i += 2;
			continue;
		}
		if (text[i] == close)
			return i + 1;
		i++;
	}
	return std::min(i, end);
}


static const size_t kMaxRawDelimiterLength = 16;


// Returns the offset just past ")delimiter\"" found in [from, end), or npos.
static size_t
RawStringEnd(const std::string& text, size_t from, size_t end,
	const std::string& delimiter)
{
	size_t closeLength = delimiter.size() + 2;
	for (size_t i = from; i + closeLength <= end; i++) {
		if (text[i] == ')'
			&& text.compare(i + 1, delimiter.size(), delimiter) == 0
			&& text[i + 1 + delimiter.size()] == '"')
			return i + closeLength;
	}
	return std::string::npos;
}


// Checks whether the identifier [start, quote) is a raw string prefix
// followed by '"', a delimiter of at most 16 characters and '('. On success
// returns the offset just past the '(' and sets delimiter.
static size_t
RawStringBody(const std::string& text, size_t start, size_t quote,
	size_t end, std::string& delimiter)
{
	std::string prefix = text.substr(start, quote - start);
	if (quote >= end || text[quote] != '"'
		|| (prefix != "R" && prefix != "u8R" && prefix != "uR"
			&& prefix != "UR" && prefix != "LR"))
		return std::string::npos;

	for (size_t i = quote + 1;
			i < end && i - quote - 1 <= kMaxRawDelimiterLength; i++) {
		char c = text[i];
		if (c == '(') {
			delimiter = text.substr(quote + 1, i - quote - 1);
			return i + 1;
		}
		if (c == ' ' || c == ')' || c == '\\' || c == '\t' || c == '"')
			break;
	}
	return std::string::npos;
}


SourceLanguage
SourceLanguageForPath(const std::string& path)
{
	size_t slash = path.rfind('/');
	std::string name = slash == std::string::npos
		? path : path.substr(slash + 1);
	size_t dot = name.rfind('.');
	if (dot == std::string::npos)
		return SourceLanguage::None;

	std::string extension = name.substr(dot);
	if (extension == ".c")
		return SourceLanguage::C;
	if (extension == ".cpp" || extension == ".cc" || extension == ".cxx"
		|| extension == ".h" || extension == ".hpp" || extension == ".hh")
		return SourceLanguage::CPlusPlus;
	if (extension == ".rdef")
		return SourceLanguage::Rdef;
	return SourceLanguage::None;
}


bool
SyntaxHighlighter::LineState::operator==(const LineState& other) const
{
	return mode == other.mode && rawDelimiter == other.rawDelimiter;
}


SyntaxHighlighter::SyntaxHighlighter(SourceLanguage language)
	:
	fLanguage(language)
{
}


void
SyntaxHighlighter::SetLanguage(SourceLanguage language)
{
	fLanguage = language;
	fLineStates.clear();
}


SourceLanguage
SyntaxHighlighter::Language() const
{
	return fLanguage;
}


std::vector<Token>
SyntaxHighlighter::Highlight(const std::string& text)
{
	std::vector<Token> tokens;
	fLineStates.clear();

	LineState state;
	size_t start = 0;
	while (true) {
		size_t end = text.find('\n', start);
		if (end == std::string::npos)
			end = text.size();

		state = ScanLine(text, start, end, state, tokens);
		fLineStates.push_back(state);
		if (end == text.size())
			break;
		start = end + 1;
	}
	return tokens;
}


std::vector<Token>
SyntaxHighlighter::Update(const std::string& text, int32_t firstLine,
	int32_t lineDelta, int32_t& outOffset, int32_t& outLength)
{
	if (fLineStates.empty()) {
		outOffset = 0;
		outLength = (int32_t)text.size();
		return Highlight(text);
	}

	// The last line touched by the edit ends where the old line firstLine
	// (insertion) or firstLine - lineDelta (removal) ended, so it inherits
	// that line's remembered state.
	size_t first = firstLine < 0 ? 0 : (size_t)firstLine;
	size_t at = std::min(first, fLineStates.size());
	if (lineDelta > 0) {
		fLineStates.insert(fLineStates.begin() + at, (size_t)lineDelta,
			LineState());
	} else if (lineDelta < 0) {
		size_t count = std::min((size_t)-(int64_t)lineDelta,
			fLineStates.size() - at);
		fLineStates.erase(fLineStates.begin() + at,
			fLineStates.begin() + at + count);
	}

	size_t lineCount = 1 + std::count(text.begin(), text.end(), '\n');
	fLineStates.resize(lineCount, LineState());
	first = std::min(first, lineCount - 1);
	size_t lastEditedLine = first + (lineDelta > 0 ? lineDelta : 0);

	size_t start = 0;
	for (size_t line = 0; line < first; line++)
		start = text.find('\n', start) + 1;
	outOffset = (int32_t)start;

	std::vector<Token> tokens;
	LineState state = first == 0 ? LineState() : fLineStates[first - 1];
	for (size_t line = first; line < lineCount; line++) {
		size_t end = text.find('\n', start);
		if (end == std::string::npos)
			end = text.size();

		state = ScanLine(text, start, end, state, tokens);
		bool unchanged = fLineStates[line] == state;
		fLineStates[line] = state;
		start = end == text.size() ? end : end + 1;
		if (unchanged && line >= lastEditedLine)
			break;
	}

	outLength = (int32_t)start - outOffset;
	return tokens;
}


int32_t
SyntaxHighlighter::LineCount() const
{
	return (int32_t)fLineStates.size();
}


// Scans the line [start, end) and its terminating newline, if any, and
// returns the state at the end of the line.
SyntaxHighlighter::LineState
SyntaxHighlighter::ScanLine(const std::string& text, size_t start,
	size_t end, const LineState& state, std::vector<Token>& tokens) const
{
	LineState result;
	bool inDirective = false;
	bool inInclude = false;
	size_t i = start;

	if (fLanguage == SourceLanguage::None) {
		AddToken(tokens, start, end - start, TokenKind::Plain);
		i = end;
	} else if (state.mode == LineMode::InBlockComment) {
		size_t close = CommentEnd(text, start, end);
		if (close == std::string::npos) {
			AddToken(tokens, start, end - start, TokenKind::Comment);
			result.mode = LineMode::InBlockComment;
			i = end;
		} else {
			AddToken(tokens, start, close - start, TokenKind::Comment);
			i = close;
		}
	} else if (state.mode == LineMode::InRawString) {
		size_t close = RawStringEnd(text, start, end, state.rawDelimiter);
		if (close == std::string::npos) {
			AddToken(tokens, start, end - start, TokenKind::String);
			result = state;
			i = end;
		} else {
			AddToken(tokens, start, close - start, TokenKind::String);
			i = close;
		}
	} else if (state.mode == LineMode::InPreprocessorContinuation) {
		inDirective = true;
	} else {
		size_t hash = text.find_first_not_of(" \t", start);
		if (hash < end && text[hash] == '#') {
			inDirective = true;
			AddToken(tokens, start, hash - start, TokenKind::Plain);
			i = hash;

			size_t nameStart = text.find_first_not_of(" \t", hash + 1);
			size_t nameEnd = std::min(nameStart, end);
			while (nameEnd < end && IsIdentifierCharacter(text[nameEnd]))
				nameEnd++;
			if (nameStart < nameEnd) {
				std::string name = text.substr(nameStart,
					nameEnd - nameStart);
				inInclude = name == "include" || name == "import";
			}
		}
	}

	while (i < end) {
		char c = text[i];
		char next = i + 1 < end ? text[i + 1] : '\0';

		if (c == '/' && next == '/') {
			AddToken(tokens, i, end - i, TokenKind::Comment);
			break;
		}

		if (c == '/' && next == '*') {
			size_t close = CommentEnd(text, i + 2, end);
			if (close == std::string::npos) {
				AddToken(tokens, i, end - i, TokenKind::Comment);
				result.mode = LineMode::InBlockComment;
				break;
			}
			AddToken(tokens, i, close - i, TokenKind::Comment);
			i = close;
			continue;
		}

		if (c == '"' || c == '\'' || (inInclude && c == '<')) {
			size_t literalEnd = LiteralEnd(text, i, end,
				c == '<' ? '>' : c, c != '<');
			AddToken(tokens, i, literalEnd - i,
				inDirective && !inInclude
					? TokenKind::Preprocessor : TokenKind::String);
			i = literalEnd;
			continue;
		}

		if (inDirective) {
			AddToken(tokens, i, 1, TokenKind::Preprocessor);
			i++;
			continue;
		}

		if (IsDigit(c) || (c == '.' && IsDigit(next))) {
			size_t numberEnd = i + 1;
			while (numberEnd < end && IsNumberCharacter(text[numberEnd]))
				numberEnd++;
			AddToken(tokens, i, numberEnd - i, TokenKind::Number);
			i = numberEnd;
			continue;
		}

		if (IsIdentifierStart(c)) {
			size_t wordEnd = i + 1;
			while (wordEnd < end && IsIdentifierCharacter(text[wordEnd]))
				wordEnd++;

			std::string delimiter;
			size_t body = RawStringBody(text, i, wordEnd, end, delimiter);
			if (body != std::string::npos) {
				size_t close = RawStringEnd(text, body, end, delimiter);
				if (close == std::string::npos) {
					close = end;
					result.mode = LineMode::InRawString;
					result.rawDelimiter = delimiter;
				}
				AddToken(tokens, i, close - i, TokenKind::String);
				i = close;
				continue;
			}

			std::string word = text.substr(i, wordEnd - i);
			TokenKind kind = TokenKind::Plain;
			if (IsKeyword(word))
				kind = TokenKind::Keyword;
			else if (Types().count(word) != 0)
				kind = TokenKind::Type;
			AddToken(tokens, i, wordEnd - i, kind);
			i = wordEnd;
			continue;
		}

		AddToken(tokens, i, 1, TokenKind::Plain);
		i++;
	}

	if (inDirective && result.mode == LineMode::Normal) {
		size_t last = end;
		while (last > start && text[last - 1] == '\r')
			last--;
		if (last > start && text[last - 1] == '\\')
			result.mode = LineMode::InPreprocessorContinuation;
	}

	if (end < text.size()) {
		TokenKind newlineKind = TokenKind::Plain;
		if (result.mode == LineMode::InBlockComment)
			newlineKind = TokenKind::Comment;
		else if (result.mode == LineMode::InPreprocessorContinuation)
			newlineKind = TokenKind::Preprocessor;
		else if (result.mode == LineMode::InRawString)
			newlineKind = TokenKind::String;
		AddToken(tokens, end, 1, newlineKind);
	}
	return result;
}


bool
SyntaxHighlighter::IsKeyword(const std::string& word) const
{
	if (fLanguage == SourceLanguage::C)
		return CKeywords().count(word) != 0;
	if (fLanguage == SourceLanguage::Rdef)
		return RdefKeywords().count(word) != 0;
	return CPlusPlusKeywords().count(word) != 0;
}


} // namespace HaikuCode
