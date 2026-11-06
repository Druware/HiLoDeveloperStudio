/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "SymbolScanner.h"

#include <algorithm>
#include <set>


namespace HiLo {


// How many lines a parameter list may span.
static const int32_t kMaxParameterLines = 10;


// A word of the code with comments, strings and directives blanked out.
struct Word {
	std::string	text;
	size_t		offset;
	int32_t		line;
	bool		firstOnLine;
	bool		atColumnZero;
};


static bool
IsNameStart(char c)
{
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}


static bool
IsNameCharacter(char c)
{
	return IsNameStart(c) || (c >= '0' && c <= '9');
}


static bool
IsName(const std::string& word)
{
	return !word.empty() && (IsNameStart(word[0])
		|| (word[0] == '~' && word.size() > 1));
}


// Words that start a statement rather than a definition.
static bool
IsStatementWord(const std::string& word)
{
	static const std::set<std::string> sWords = {
		"return", "if", "for", "while", "switch", "else", "do", "case",
		"goto", "throw", "delete", "new", "sizeof", "using", "typedef"
	};
	return sWords.count(word) != 0;
}


// Keywords that are followed by '(' but never name a function.
static bool
IsOperatorKeyword(const std::string& word)
{
	static const std::set<std::string> sWords = {
		"if", "for", "while", "switch", "return", "sizeof", "catch",
		"decltype", "alignof", "alignas", "static_assert", "_Static_assert",
		"typeid", "noexcept", "defined", "operator", "throw", "delete", "new"
	};
	return sWords.count(word) != 0;
}


// Words that may appear in a return type or a declaration before a name.
static bool
IsTypeLike(const std::string& word)
{
	if (IsName(word))
		return !IsStatementWord(word) && !IsOperatorKeyword(word);
	return word == "*" || word == "&" || word == "<" || word == ">"
		|| word == "," || word == "::" || word == "[" || word == "]";
}


// Replaces comments, strings and preprocessor directives by spaces, keeping
// newlines so that offsets and line numbers stay the same.
static std::string
BlankedCode(const std::string& text, const std::vector<Token>& tokens)
{
	std::string code = text;
	for (const Token& token : tokens) {
		if (token.kind != TokenKind::Comment && token.kind != TokenKind::String
			&& token.kind != TokenKind::Preprocessor)
			continue;
		for (int32_t i = 0; i < token.length; i++) {
			char& c = code[token.offset + i];
			if (c != '\n')
				c = ' ';
		}
	}
	return code;
}


static int32_t
LineOf(const std::string& text, size_t offset)
{
	return (int32_t)std::count(text.begin(), text.begin() + offset, '\n');
}


// Adds "#define NAME" directives, which start a Preprocessor token.
static void
ScanMacros(const std::string& text, const std::vector<Token>& tokens,
	std::vector<Symbol>& symbols)
{
	for (const Token& token : tokens) {
		size_t hash = token.offset;
		if (token.kind != TokenKind::Preprocessor || text[hash] != '#')
			continue;

		size_t end = hash + token.length;
		size_t keyword = text.find_first_not_of(" \t", hash + 1);
		if (keyword >= end || text.compare(keyword, 6, "define") != 0)
			continue;

		size_t name = keyword + 6;
		if (name >= end || (text[name] != ' ' && text[name] != '\t'))
			continue;
		name = text.find_first_not_of(" \t", name);
		if (name >= end || !IsNameStart(text[name]))
			continue;

		size_t nameEnd = name;
		while (nameEnd < end && IsNameCharacter(text[nameEnd]))
			nameEnd++;
		symbols.push_back(Symbol{ text.substr(name, nameEnd - name),
			LineOf(text, name), (int32_t)name, SymbolKind::Macro });
	}
}


// Splits the code into names (including qualified names such as
// "Foo::~Foo"), numbers and single punctuation characters.
static std::vector<Word>
SplitWords(const std::string& code)
{
	std::vector<Word> words;
	int32_t line = 0;
	size_t lineStart = 0;
	bool firstOnLine = true;
	size_t i = 0;
	while (i < code.size()) {
		char c = code[i];
		if (c == '\n') {
			line++;
			lineStart = i + 1;
			firstOnLine = true;
			i++;
			continue;
		}
		if (c == ' ' || c == '\t' || c == '\r') {
			i++;
			continue;
		}

		size_t end = i + 1;
		if (IsNameStart(c) || (c == '~' && end < code.size()
				&& IsNameStart(code[end]))) {
			while (true) {
				while (end < code.size() && IsNameCharacter(code[end]))
					end++;
				size_t next = end + 2;
				if (code.compare(end, 2, "::") != 0 || next >= code.size())
					break;
				if (code[next] == '~')
					next++;
				if (next >= code.size() || !IsNameStart(code[next]))
					break;
				end = next + 1;
			}
		} else if (c >= '0' && c <= '9') {
			while (end < code.size() && (IsNameCharacter(code[end])
					|| code[end] == '.' || code[end] == '\''))
				end++;
		} else if (code.compare(i, 2, "::") == 0)
			end = i + 2;

		words.push_back(Word{ code.substr(i, end - i), i, line, firstOnLine,
			firstOnLine && i == lineStart });
		firstOnLine = false;
		i = end;
	}
	return words;
}


// Adds a class, struct, union, enum or namespace definition starting with
// the word at index, which is the first word on its line.
static void
TryTypeDefinition(const std::vector<Word>& words, size_t index,
	std::vector<Symbol>& symbols)
{
	const std::string& keyword = words[index].text;
	SymbolKind kind;
	if (keyword == "class")
		kind = SymbolKind::Class;
	else if (keyword == "struct" || keyword == "union")
		kind = SymbolKind::Struct;
	else if (keyword == "enum")
		kind = SymbolKind::Enum;
	else if (keyword == "namespace")
		kind = SymbolKind::Namespace;
	else
		return;

	size_t name = index + 1;
	if (kind == SymbolKind::Enum && name < words.size()
		&& (words[name].text == "class" || words[name].text == "struct"))
		name++;
	if (name >= words.size() || !IsName(words[name].text)
		|| words[name].text[0] == '~')
		return;

	// Only a base clause may come between the name and the '{'.
	for (size_t i = name + 1; i < words.size(); i++) {
		const std::string& word = words[i].text;
		if (word == "{") {
			symbols.push_back(Symbol{ words[name].text, words[name].line,
				(int32_t)words[name].offset, kind });
			return;
		}
		if (word == ";" || word == "(" || word == ")" || word == "*"
			|| word == "&" || word == "=")
			return;
	}
}


// Returns whether the previous line is blank or a declaration line such as
// "static BMenuItem*" or "template<typename T>".
static bool
PrecededByBlankOrTypeLine(const std::vector<Word>& words, size_t index)
{
	int32_t line = words[index].line;
	if (index == 0 || words[index - 1].line < line - 1)
		return true;

	size_t first = index;
	while (first > 0 && words[first - 1].line == line - 1)
		first--;
	bool hasName = false;
	for (size_t i = first; i < index; i++) {
		if (!IsTypeLike(words[i].text))
			return false;
		hasName = hasName || IsName(words[i].text);
	}
	return hasName;
}


// Skips the balanced parentheses starting at index; returns the index just
// past the closing parenthesis, or words.size() when there is none.
static size_t
SkipParentheses(const std::vector<Word>& words, size_t index)
{
	int depth = 0;
	for (size_t i = index; i < words.size(); i++) {
		if (words[i].text == "(")
			depth++;
		else if (words[i].text == ")" && --depth == 0)
			return i + 1;
	}
	return words.size();
}


// Returns whether the parameter list starting at index is followed by a
// function body, possibly after qualifiers and a constructor initializer
// list.
static bool
FollowedByBody(const std::vector<Word>& words, size_t index)
{
	int32_t lastLine = words[index].line + kMaxParameterLines;
	int depth = 0;
	size_t i = index;
	for (; i < words.size(); i++) {
		const std::string& word = words[i].text;
		if (words[i].line > lastLine || word == "{" || word == ";")
			return false;
		if (word == "(")
			depth++;
		else if (word == ")" && --depth == 0)
			break;
	}
	if (i == words.size())
		return false;

	static const std::set<std::string> sQualifiers = {
		"const", "override", "noexcept", "final", "volatile", "&"
	};
	for (i++; i < words.size(); i++) {
		const std::string& word = words[i].text;
		if (word == "{")
			return true;
		if (word == "=")
			return i + 1 < words.size() && words[i + 1].text == "default";
		if (word == ":")
			break;
		if (sQualifiers.count(word) == 0)
			return false;
		if (word == "noexcept" && i + 1 < words.size()
			&& words[i + 1].text == "(")
			i = SkipParentheses(words, i + 1) - 1;
	}

	// Initializer list: the body is the '{' that follows a ')' or '}'.
	for (i++; i < words.size(); i++) {
		const std::string& word = words[i].text;
		if (word == "(") {
			i = SkipParentheses(words, i) - 1;
			continue;
		}
		if (word == ";")
			return false;
		if (word != "{")
			continue;
		const std::string& previous = words[i - 1].text;
		if (previous == ")" || previous == "}")
			return true;

		int braces = 0;
		for (; i < words.size(); i++) {
			if (words[i].text == "{")
				braces++;
			else if (words[i].text == "}" && --braces == 0)
				break;
		}
	}
	return false;
}


// Adds a function definition whose name is the word at index, which is
// followed by '('.
static void
TryFunction(const std::vector<Word>& words, size_t index,
	std::vector<Symbol>& symbols)
{
	const Word& name = words[index];
	if (IsOperatorKeyword(name.text))
		return;

	size_t first = index;
	while (first > 0 && words[first - 1].line == name.line)
		first--;
	if (IsStatementWord(words[first].text))
		return;

	bool qualified = name.text.find("::") != std::string::npos;
	if (first == index) {
		if (!name.atColumnZero)
			return;
		if (!qualified && !PrecededByBlankOrTypeLine(words, index))
			return;
	} else {
		for (size_t i = first; i < index; i++) {
			if (!IsTypeLike(words[i].text))
				return;
		}
		if (qualified && !words[first].atColumnZero)
			return;
	}

	if (FollowedByBody(words, index + 1)) {
		symbols.push_back(Symbol{ name.text, name.line, (int32_t)name.offset,
			SymbolKind::Function });
	}
}


static bool
IsBlank(char c)
{
	return c == ' ' || c == '\t' || c == '\r';
}


// Adds the Markdown headings. The highlighter makes every heading line
// outside a fenced code block one Heading token, starting at the line start
// and ending before the newline: an ATX heading, or a setext heading's text
// line (the paragraph's last line) followed by its underline's token. An
// ATX heading's name is the text between the opening '#'s and an optional
// closing run of '#'s preceded by a blank; a setext heading's is its text
// line without the leading and trailing blanks.
static void
ScanHeadings(const std::string& text, std::vector<Symbol>& symbols)
{
	std::vector<Token> tokens
		= SyntaxHighlighter(SourceLanguage::Markdown).Highlight(text);
	for (size_t index = 0; index < tokens.size(); index++) {
		const Token& token = tokens[index];
		if (token.kind != TokenKind::Heading)
			continue;

		size_t start = token.offset;
		size_t end = start + token.length;
		size_t i = start;
		while (i < end && i - start < 3 && text[i] == ' ')
			i++;
		size_t hashes = i;
		while (i < end && text[i] == '#')
			i++;
		int32_t level = (int32_t)(i - hashes);
		if (level == 0 || level > 6 || (i < end && !IsBlank(text[i]))) {
			// A setext heading: the next Heading token is the underline.
			size_t underline = index + 2;
			if (underline >= tokens.size()
				|| tokens[underline].kind != TokenKind::Heading
				|| tokens[underline].offset != (int32_t)end + 1)
				continue;
			index = underline;
			size_t marker = tokens[underline].offset;
			while (text[marker] == ' ')
				marker++;
			level = text[marker] == '=' ? 1 : 2;

			i = start;
			while (i < end && IsBlank(text[i]))
				i++;
			size_t nameEnd = end;
			while (nameEnd > i && IsBlank(text[nameEnd - 1]))
				nameEnd--;
			symbols.push_back(Symbol{ text.substr(i, nameEnd - i),
				LineOf(text, start), (int32_t)start, SymbolKind::Heading,
				level });
			continue;
		}
		while (i < end && IsBlank(text[i]))
			i++;

		size_t nameEnd = end;
		while (nameEnd > i && IsBlank(text[nameEnd - 1]))
			nameEnd--;
		size_t closing = nameEnd;
		while (closing > i && text[closing - 1] == '#')
			closing--;
		if (closing == i || IsBlank(text[closing - 1])) {
			nameEnd = closing;
			while (nameEnd > i && IsBlank(text[nameEnd - 1]))
				nameEnd--;
		}
		if (nameEnd == i)
			continue;

		symbols.push_back(Symbol{ text.substr(i, nameEnd - i),
			LineOf(text, start), (int32_t)start, SymbolKind::Heading,
			level });
	}
}


std::vector<Symbol>
ScanSymbols(const std::string& text, SourceLanguage language)
{
	std::vector<Symbol> symbols;
	if (language == SourceLanguage::None || language == SourceLanguage::Json)
		return symbols;
	if (language == SourceLanguage::Markdown) {
		ScanHeadings(text, symbols);
		return symbols;
	}

	std::vector<Token> tokens = SyntaxHighlighter(language).Highlight(text);
	ScanMacros(text, tokens, symbols);

	std::vector<Word> words = SplitWords(BlankedCode(text, tokens));
	for (size_t i = 0; i < words.size(); i++) {
		if (words[i].firstOnLine)
			TryTypeDefinition(words, i, symbols);
		if (i + 1 < words.size() && words[i + 1].text == "("
			&& IsName(words[i].text))
			TryFunction(words, i, symbols);
	}

	std::sort(symbols.begin(), symbols.end(),
		[](const Symbol& a, const Symbol& b) {
			return a.offset < b.offset;
		});
	return symbols;
}


} // namespace HiLo
