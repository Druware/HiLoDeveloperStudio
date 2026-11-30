/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "SyntaxHighlighter.h"

#include <algorithm>
#include <set>


namespace HiLo {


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


static bool
IsAlphanumeric(char c)
{
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || IsDigit(c);
}


static bool
IsBlank(char c)
{
	return c == ' ' || c == '\t' || c == '\r';
}


static bool
IsBlankRange(const std::string& text, size_t from, size_t end)
{
	for (size_t i = from; i < end; i++) {
		if (!IsBlank(text[i]))
			return false;
	}
	return true;
}


static bool
StartsWith(const std::string& text, size_t from, size_t end,
	const std::string& prefix)
{
	return from + prefix.size() <= end
		&& text.compare(from, prefix.size(), prefix) == 0;
}


// Returns the length of the run of c starting at from.
static size_t
RunLength(const std::string& text, size_t from, size_t end, char c)
{
	size_t i = from;
	while (i < end && text[i] == c)
		i++;
	return i - from;
}


// Skips the up to three spaces that may indent a Markdown block marker.
static size_t
SkipMarkdownIndent(const std::string& text, size_t start, size_t end)
{
	size_t i = start;
	while (i < end && i - start < 3 && text[i] == ' ')
		i++;
	return i;
}


// Adds the line [start, end) as its indentation followed by a marker.
static void
AddMarkerLine(const std::string& text, size_t start, size_t end,
	std::vector<Token>& tokens)
{
	size_t marker = std::min(text.find_first_not_of(" \t", start), end);
	AddToken(tokens, start, marker - start, TokenKind::Plain);
	AddToken(tokens, marker, end - marker, TokenKind::Marker);
}


// Returns whether [start, end) is an ATX heading: one to six '#' after up
// to three spaces, followed by a blank or the end of the line.
static bool
IsAtxHeading(const std::string& text, size_t start, size_t end)
{
	size_t hash = SkipMarkdownIndent(text, start, end);
	size_t count = RunLength(text, hash, end, '#');
	return count >= 1 && count <= 6
		&& (hash + count == end || IsBlank(text[hash + count]));
}


// Returns whether [start, end) is three or more '-', '*' or '_' of one
// kind, possibly separated by blanks, after up to three spaces.
static bool
IsThematicBreak(const std::string& text, size_t start, size_t end)
{
	size_t i = SkipMarkdownIndent(text, start, end);
	if (i >= end || (text[i] != '-' && text[i] != '*' && text[i] != '_'))
		return false;

	char c = text[i];
	size_t count = 0;
	for (; i < end; i++) {
		if (text[i] == c)
			count++;
		else if (!IsBlank(text[i]))
			return false;
	}
	return count >= 3;
}


// Returns the fence, three or more backticks or tildes after up to three
// spaces, when [start, end) opens a fenced code block, or an empty string.
// A backtick fence's info string must not contain a backtick.
static std::string
OpeningFence(const std::string& text, size_t start, size_t end)
{
	size_t i = SkipMarkdownIndent(text, start, end);
	if (i >= end || (text[i] != '`' && text[i] != '~'))
		return std::string();

	size_t length = RunLength(text, i, end, text[i]);
	if (length < 3)
		return std::string();
	if (text[i] == '`' && std::find(text.begin() + i + length,
			text.begin() + end, '`') != text.begin() + end)
		return std::string();
	return text.substr(i, length);
}


// Returns whether [start, end) closes the fenced code block opened by
// fence: at least as many of the same character, then only blanks.
static bool
IsClosingFence(const std::string& text, size_t start, size_t end,
	const std::string& fence)
{
	size_t i = SkipMarkdownIndent(text, start, end);
	size_t length = RunLength(text, i, end, fence[0]);
	return length >= fence.size() && IsBlankRange(text, i + length, end);
}


// Returns the indentation of [start, end) in columns, a tab advancing to
// the next multiple of four.
static size_t
IndentColumns(const std::string& text, size_t start, size_t end)
{
	size_t columns = 0;
	for (size_t i = start; i < end; i++) {
		if (text[i] == ' ')
			columns++;
		else if (text[i] == '\t')
			columns += 4 - columns % 4;
		else
			break;
	}
	return columns;
}


// Returns the end of the line starting at from.
static size_t
LineEnd(const std::string& text, size_t from)
{
	return std::min(text.find('\n', from), text.size());
}


// Returns whether [start, end) is a setext heading underline: one or more
// '=' or one or more '-' after up to three spaces, then only blanks.
static bool
IsSetextUnderline(const std::string& text, size_t start, size_t end)
{
	size_t i = SkipMarkdownIndent(text, start, end);
	if (i >= end || (text[i] != '=' && text[i] != '-'))
		return false;
	return IsBlankRange(text, i + RunLength(text, i, end, text[i]), end);
}


static size_t
SkipBlanks(const std::string& text, size_t from, size_t end)
{
	while (from < end && IsBlank(text[from]))
		from++;
	return from;
}


// Returns whether [start, end) is a table delimiter row as md4c reads one:
// cells of one or more '-', each with an optional ':' on either side,
// separated by '|', with at least one '|' and optional leading and
// trailing ones.
static bool
IsTableDelimiter(const std::string& text, size_t start, size_t end)
{
	size_t i = SkipBlanks(text, start, end);
	bool pipe = false;
	if (i < end && text[i] == '|') {
		pipe = true;
		i = SkipBlanks(text, i + 1, end);
	}

	while (true) {
		if (i < end && text[i] == ':')
			i++;
		if (i >= end || text[i] != '-')
			return false;
		i += RunLength(text, i, end, '-');
		if (i < end && text[i] == ':')
			i++;
		i = SkipBlanks(text, i, end);

		bool delimited = false;
		if (i < end && text[i] == '|') {
			pipe = delimited = true;
			i = SkipBlanks(text, i + 1, end);
		}
		if (i >= end)
			return pipe;
		if (!delimited)
			return false;
	}
}


// Returns the offset just past the block quote markers, possibly nested,
// that start [start, end), or start when there are none.
static size_t
QuoteMarkersEnd(const std::string& text, size_t start, size_t end)
{
	size_t i = start;
	while (true) {
		size_t quote = SkipMarkdownIndent(text, i, end);
		if (quote >= end || text[quote] != '>')
			return i;
		i = quote + 1;
	}
}


// Finds a list bullet, '-', '*', '+' or one to nine digits and '.' or ')',
// at the first non-blank at or after from and followed by a blank or the
// end of the line. Sets bullet to its start and returns the offset just
// past it, or bullet when there is none.
static size_t
ListMarkerEnd(const std::string& text, size_t from, size_t end,
	size_t& bullet)
{
	bullet = std::min(text.find_first_not_of(" \t", from), end);
	size_t bulletEnd = bullet;
	if (bullet < end && (text[bullet] == '-' || text[bullet] == '*'
			|| text[bullet] == '+'))
		bulletEnd = bullet + 1;
	else {
		while (bulletEnd < end && bulletEnd - bullet < 9
			&& IsDigit(text[bulletEnd]))
			bulletEnd++;
		if (bulletEnd > bullet && bulletEnd < end
			&& (text[bulletEnd] == '.' || text[bulletEnd] == ')'))
			bulletEnd++;
		else
			bulletEnd = bullet;
	}
	if (bulletEnd < end && !IsBlank(text[bulletEnd]))
		return bullet;
	return bulletEnd;
}


// Returns whether the list bullet [bullet, bulletEnd) on the line ending at
// end may interrupt a paragraph: the item is not empty, and an ordered one
// starts at 1.
static bool
BulletInterruptsParagraph(const std::string& text, size_t bullet,
	size_t bulletEnd, size_t end)
{
	if (IsBlankRange(text, bulletEnd, end))
		return false;
	if (!IsDigit(text[bullet]))
		return true;

	size_t i = bullet;
	while (text[i] == '0')
		i++;
	return i + 2 == bulletEnd && text[i] == '1';
}


// Returns the offset just past the code span whose opening backtick run
// starts at from, or npos when no run of the same length closes it.
static size_t
CodeSpanEnd(const std::string& text, size_t from, size_t end)
{
	size_t length = RunLength(text, from, end, '`');
	size_t i = from + length;
	while (i < end) {
		if (text[i] != '`') {
			i++;
			continue;
		}
		size_t run = RunLength(text, i, end, '`');
		if (run == length)
			return i + run;
		i += run;
	}
	return std::string::npos;
}


// Returns the offset just past the emphasis whose opening run of '*' or '_'
// starts at from, or npos. The opening run must be followed and the closing
// run of the same length preceded by a non-blank; '_' does not open or
// close inside a word.
static size_t
EmphasisEnd(const std::string& text, size_t start, size_t from, size_t end)
{
	char c = text[from];
	size_t length = RunLength(text, from, end, c);
	size_t open = from + length;
	if (open >= end || IsBlank(text[open]))
		return std::string::npos;
	if (c == '_' && from > start && IsAlphanumeric(text[from - 1]))
		return std::string::npos;

	size_t i = open;
	while (i < end) {
		if (text[i] == '\\') {
			i += 2;
			continue;
		}
		if (text[i] != c) {
			i++;
			continue;
		}
		size_t run = RunLength(text, i, end, c);
		size_t after = i + run;
		if (run == length && !IsBlank(text[i - 1])
			&& (c != '_' || after >= end || !IsAlphanumeric(text[after])))
			return after;
		i = after;
	}
	return std::string::npos;
}


// Returns the offset just past the inline link "[text](destination)"
// starting at from, or npos. Brackets and parentheses may nest.
static size_t
InlineLinkEnd(const std::string& text, size_t from, size_t end)
{
	int depth = 0;
	size_t i = from;
	for (; i < end; i++) {
		if (text[i] == '\\')
			i++;
		else if (text[i] == '[')
			depth++;
		else if (text[i] == ']' && --depth == 0)
			break;
	}
	if (i + 1 >= end || text[i + 1] != '(')
		return std::string::npos;

	depth = 0;
	for (i++; i < end; i++) {
		if (text[i] == '\\')
			i++;
		else if (text[i] == '(')
			depth++;
		else if (text[i] == ')' && --depth == 0)
			return i + 1;
	}
	return std::string::npos;
}


// Returns the offset just past the autolink "<http://...>", "<https://...>"
// or "<mailto:...>" starting at from, or npos.
static size_t
AutolinkEnd(const std::string& text, size_t from, size_t end)
{
	size_t i = from + 1;
	if (!StartsWith(text, i, end, "http://")
		&& !StartsWith(text, i, end, "https://")
		&& !StartsWith(text, i, end, "mailto:"))
		return std::string::npos;

	for (; i < end; i++) {
		if (text[i] == '>')
			return i + 1;
		if (text[i] == '<' || IsBlank(text[i]))
			break;
	}
	return std::string::npos;
}


// Returns the end of the bare "http://" or "https://" URL starting at from,
// or npos. The URL ends at a blank, '<' or '>'; trailing punctuation is left
// out, and so is a trailing ')' when the URL has no '('.
static size_t
BareUrlEnd(const std::string& text, size_t from, size_t end)
{
	size_t i = from;
	if (StartsWith(text, i, end, "https://"))
		i += 8;
	else if (StartsWith(text, i, end, "http://"))
		i += 7;
	else
		return std::string::npos;

	size_t urlEnd = i;
	while (urlEnd < end && !IsBlank(text[urlEnd]) && text[urlEnd] != '<'
		&& text[urlEnd] != '>')
		urlEnd++;

	static const std::string kTrailing = ".,:;!?\"'*_";
	bool parenthesis = std::find(text.begin() + i, text.begin() + urlEnd,
		'(') != text.begin() + urlEnd;
	while (urlEnd > i
		&& (kTrailing.find(text[urlEnd - 1]) != std::string::npos
			|| (text[urlEnd - 1] == ')' && !parenthesis)))
		urlEnd--;
	return urlEnd > i ? urlEnd : std::string::npos;
}


static bool
IsJsonNumberCharacter(char c)
{
	return IsDigit(c) || c == '.' || c == 'e' || c == 'E' || c == '+'
		|| c == '-';
}


static bool
IsJsonPunctuation(char c)
{
	return c == '{' || c == '}' || c == '[' || c == ']' || c == ':'
		|| c == ',';
}


// The JSON counterpart of ScanLine(), which needs no line state: a string
// is a key when a ':' follows it on the same line.
static void
ScanJsonLine(const std::string& text, size_t start, size_t end,
	std::vector<Token>& tokens)
{
	size_t i = start;
	while (i < end) {
		char c = text[i];
		char next = i + 1 < end ? text[i + 1] : '\0';

		if (c == '"') {
			size_t stringEnd = LiteralEnd(text, i, end, '"', true);
			size_t after = std::min(text.find_first_not_of(" \t", stringEnd),
				end);
			AddToken(tokens, i, stringEnd - i,
				after < end && text[after] == ':'
					? TokenKind::Key : TokenKind::String);
			i = stringEnd;
			continue;
		}

		if (IsDigit(c) || (c == '-' && IsDigit(next))) {
			size_t numberEnd = i + 1;
			while (numberEnd < end && IsJsonNumberCharacter(text[numberEnd]))
				numberEnd++;
			AddToken(tokens, i, numberEnd - i, TokenKind::Number);
			i = numberEnd;
			continue;
		}

		if (IsIdentifierStart(c)) {
			size_t wordEnd = i + 1;
			while (wordEnd < end && IsIdentifierCharacter(text[wordEnd]))
				wordEnd++;
			std::string word = text.substr(i, wordEnd - i);
			AddToken(tokens, i, wordEnd - i,
				word == "true" || word == "false" || word == "null"
					? TokenKind::Keyword : TokenKind::Plain);
			i = wordEnd;
			continue;
		}

		AddToken(tokens, i, 1, IsJsonPunctuation(c)
			? TokenKind::Marker : TokenKind::Plain);
		i++;
	}

	if (end < text.size())
		AddToken(tokens, end, 1, TokenKind::Plain);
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

	for (char& c : extension) {
		if (c >= 'A' && c <= 'Z')
			c += 'a' - 'A';
	}
	if (extension == ".md" || extension == ".markdown")
		return SourceLanguage::Markdown;
	// A .issues document (I Have Issues) is JSON.
	if (extension == ".json" || extension == ".issues")
		return SourceLanguage::Json;
	return SourceLanguage::None;
}


bool
SyntaxHighlighter::LineState::operator==(const LineState& other) const
{
	return mode == other.mode && paragraph == other.paragraph
		&& delimiter == other.delimiter;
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

	// Whether a Markdown paragraph line is a setext heading depends on the
	// line after it, so the line before the edit is rescanned too when it
	// ends in a paragraph. Line states depend on the lines before only.
	if (first > 0 && fLanguage == SourceLanguage::Markdown) {
		Paragraph paragraph = fLineStates[first - 1].paragraph;
		if (paragraph == Paragraph::First
			|| paragraph == Paragraph::Continued)
			first--;
	}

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
	if (fLanguage == SourceLanguage::Markdown)
		return ScanMarkdownLine(text, start, end, state, tokens);
	if (fLanguage == SourceLanguage::Json) {
		ScanJsonLine(text, start, end, tokens);
		return LineState();
	}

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
		size_t close = RawStringEnd(text, start, end, state.delimiter);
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
					result.delimiter = delimiter;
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


// Returns the block that the line [start, end) ends in, given the block
// the line before it ended in, for a line that is not in a fenced code
// block and is no fence, ATX heading, thematic break or setext underline.
// The checks follow md4c's order: a blank line ends any block, indented
// code cannot interrupt a paragraph, a block quote or list item starts a
// container (except an empty or not-at-1 item after a paragraph), a table
// takes every other line, and a table delimiter row needs a one-line
// paragraph before it.
SyntaxHighlighter::Paragraph
SyntaxHighlighter::ParagraphAfterLine(const std::string& text, size_t start,
	size_t end, Paragraph previous)
{
	bool inParagraph = previous == Paragraph::First
		|| previous == Paragraph::Continued;
	if (IsBlankRange(text, start, end))
		return Paragraph::None;
	if (IndentColumns(text, start, end) >= 4) {
		if (inParagraph)
			return Paragraph::Continued;
		return previous == Paragraph::Nested
			? Paragraph::Nested : Paragraph::None;
	}

	size_t content = QuoteMarkersEnd(text, start, end);
	size_t bullet;
	size_t bulletEnd = ListMarkerEnd(text, content, end, bullet);
	if (bulletEnd > bullet && (content > start || !inParagraph
			|| BulletInterruptsParagraph(text, bullet, bulletEnd, end)))
		content = bulletEnd;
	if (content > start) {
		if (IsBlankRange(text, content, end)
			|| IsAtxHeading(text, content, end)
			|| IsThematicBreak(text, content, end)
			|| !OpeningFence(text, content, end).empty())
			return Paragraph::None;
		return Paragraph::Nested;
	}

	if (previous == Paragraph::Table
		|| (previous == Paragraph::First
			&& IsTableDelimiter(text, start, end)))
		return Paragraph::Table;
	if (previous == Paragraph::Nested)
		return Paragraph::Nested;
	return inParagraph ? Paragraph::Continued : Paragraph::First;
}


// The Markdown counterpart of ScanLine(): block markers first, then the
// inline spans of the rest of the line. A paragraph line outside any
// container is a setext heading when the next line is an underline.
SyntaxHighlighter::LineState
SyntaxHighlighter::ScanMarkdownLine(const std::string& text, size_t start,
	size_t end, const LineState& state, std::vector<Token>& tokens) const
{
	LineState result;
	bool inParagraph = state.paragraph == Paragraph::First
		|| state.paragraph == Paragraph::Continued;
	std::string fence = state.mode == LineMode::InFence
		? std::string() : OpeningFence(text, start, end);
	size_t i = end;

	if (state.mode == LineMode::InFence) {
		if (IsClosingFence(text, start, end, state.delimiter))
			AddMarkerLine(text, start, end, tokens);
		else {
			AddToken(tokens, start, end - start, TokenKind::Code);
			result = state;
		}
	} else if (inParagraph && IsSetextUnderline(text, start, end))
		AddToken(tokens, start, end - start, TokenKind::Heading);
	else if (!fence.empty()) {
		AddMarkerLine(text, start, end, tokens);
		result.mode = LineMode::InFence;
		result.delimiter = fence;
	} else if (IsAtxHeading(text, start, end))
		AddToken(tokens, start, end - start, TokenKind::Heading);
	else if (IsThematicBreak(text, start, end))
		AddMarkerLine(text, start, end, tokens);
	else {
		result.paragraph = ParagraphAfterLine(text, start, end,
			state.paragraph);
		bool paragraphLine = result.paragraph == Paragraph::First
			|| result.paragraph == Paragraph::Continued;
		if (paragraphLine && end < text.size()
			&& IsSetextUnderline(text, end + 1, LineEnd(text, end + 1)))
			AddToken(tokens, start, end - start, TokenKind::Heading);
		else if (paragraphLine)
			i = start;
		else {
			// Block quote markers, possibly nested, then a list bullet.
			i = start;
			while (true) {
				size_t quote = SkipMarkdownIndent(text, i, end);
				if (quote >= end || text[quote] != '>')
					break;
				AddToken(tokens, i, quote - i, TokenKind::Plain);
				AddToken(tokens, quote, 1, TokenKind::Marker);
				i = quote + 1;
			}

			size_t bullet;
			size_t bulletEnd = ListMarkerEnd(text, i, end, bullet);
			if (bulletEnd > bullet) {
				AddToken(tokens, i, bullet - i, TokenKind::Plain);
				AddToken(tokens, bullet, bulletEnd - bullet,
					TokenKind::Marker);
				i = bulletEnd;
			}
		}
	}

	while (i < end) {
		char c = text[i];
		if (c == '\\' && i + 1 < end) {
			AddToken(tokens, i, 2, TokenKind::Plain);
			i += 2;
			continue;
		}

		size_t spanEnd = std::string::npos;
		TokenKind kind = TokenKind::Link;
		if (c == '`') {
			spanEnd = CodeSpanEnd(text, i, end);
			kind = TokenKind::Code;
		} else if (c == '*' || c == '_') {
			spanEnd = EmphasisEnd(text, start, i, end);
			kind = TokenKind::Emphasis;
		} else if (c == '[')
			spanEnd = InlineLinkEnd(text, i, end);
		else if (c == '<')
			spanEnd = AutolinkEnd(text, i, end);
		else if (c == 'h' && (i == start || !IsAlphanumeric(text[i - 1])))
			spanEnd = BareUrlEnd(text, i, end);

		if (spanEnd != std::string::npos) {
			AddToken(tokens, i, spanEnd - i, kind);
			i = spanEnd;
			continue;
		}

		// An unmatched run of delimiters is plain text as a whole.
		size_t length = 1;
		if (c == '`' || c == '*' || c == '_')
			length = RunLength(text, i, end, c);
		AddToken(tokens, i, length, TokenKind::Plain);
		i += length;
	}

	if (end < text.size()) {
		AddToken(tokens, end, 1, result.mode == LineMode::InFence
			? TokenKind::Code : TokenKind::Plain);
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


} // namespace HiLo
