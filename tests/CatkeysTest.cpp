/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "CatkeysTest.h"

#include <ctype.h>
#include <dirent.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "TestUtilities.h"


using namespace HaikuCodeTest;


// A catalog key as the locale kit stores it: the original and the comment
// with their escapes resolved, the context as written.
struct CatalogKey {
	std::string			original;
	std::string			context;
	std::string			comment;

	bool operator<(const CatalogKey& other) const
	{
		if (original != other.original)
			return original < other.original;
		if (context != other.context)
			return context < other.context;
		return comment < other.comment;
	}
};


// Each key with where it was found, as "src/ui/MainWindow.cpp:123" or
// "locales/en.catkeys:7".
typedef std::map<CatalogKey, std::string> KeyLocations;
typedef std::vector<std::string> Errors;


struct Catalog {
	std::string			version;
	std::string			language;
	std::string			signature;
	std::string			fingerprint;
	KeyLocations		keys;
	std::map<CatalogKey, std::string> translations;
};


enum ArgumentRole {
	kOriginalArgument,
	kContextArgument,
	kCommentArgument
};


struct TranslationMacro {
	const char*			name;
	int					argumentCount;
	ArgumentRole		roles[3];
	const char*			context;
		// NULL for the B_TRANSLATION_CONTEXT in effect
};


// The macros collectcatkeys collects, after Catalog.h and
// tools/CollectingCatalog.h (not B_TRANSLATE_ID and its marker, whose keys
// are numbers).
static const TranslationMacro kMacros[] = {
	{ "B_TRANSLATE", 1, { kOriginalArgument }, NULL },
	{ "B_TRANSLATE_COMMENT", 2, { kOriginalArgument, kCommentArgument },
		NULL },
	{ "B_TRANSLATE_CONTEXT", 2, { kOriginalArgument, kContextArgument },
		NULL },
	{ "B_TRANSLATE_ALL", 3,
		{ kOriginalArgument, kContextArgument, kCommentArgument }, NULL },
	{ "B_TRANSLATE_SYSTEM_NAME", 1, { kOriginalArgument }, "System name" },
	{ "B_TRANSLATE_MARK", 1, { kOriginalArgument }, NULL },
	{ "B_TRANSLATE_MARK_COMMENT", 2,
		{ kOriginalArgument, kCommentArgument }, NULL },
	{ "B_TRANSLATE_MARK_CONTEXT", 2,
		{ kOriginalArgument, kContextArgument }, NULL },
	{ "B_TRANSLATE_MARK_ALL", 3,
		{ kOriginalArgument, kContextArgument, kCommentArgument }, NULL },
	{ "B_TRANSLATE_MARK_SYSTEM_NAME", 1, { kOriginalArgument },
		"System name" },
	{ "B_TRANSLATE_MARK_VOID", 1, { kOriginalArgument }, NULL },
	{ "B_TRANSLATE_MARK_COMMENT_VOID", 2,
		{ kOriginalArgument, kCommentArgument }, NULL },
	{ "B_TRANSLATE_MARK_CONTEXT_VOID", 2,
		{ kOriginalArgument, kContextArgument }, NULL },
	{ "B_TRANSLATE_MARK_ALL_VOID", 3,
		{ kOriginalArgument, kContextArgument, kCommentArgument }, NULL },
	{ "B_TRANSLATE_MARK_SYSTEM_NAME_VOID", 1, { kOriginalArgument },
		"System name" }
};

static const char* const kEllipsisMacro = "B_UTF8_ELLIPSIS";
static const char* const kEllipsisEscaped = "\\xE2\\x80\\xA6";
static const char* const kEnglishCatalog = "locales/en.catkeys";


static bool
HasSuffix(const std::string& text, const std::string& suffix)
{
	return text.size() >= suffix.size()
		&& text.compare(text.size() - suffix.size(), suffix.size(), suffix)
			== 0;
}


static bool
IsIdentifierChar(char c)
{
	return isalnum((unsigned char)c) || c == '_';
}


// Resolves escapes the way the locale kit does for every key it is given,
// from collectcatkeys' preprocessed input as from a .catkeys file
// (parseQuotedChars() in HashMapCatalog.cpp): \a \b \f \n \r \t \v \" and
// \x with exactly two hex digits; any other escaped character stands for
// itself, so \\ is a backslash.
static std::string
Unescape(const std::string& text)
{
	std::string result;
	for (size_t i = 0; i < text.size(); i++) {
		if (text[i] != '\\') {
			result += text[i];
			continue;
		}
		if (++i >= text.size())
			break;
		switch (text[i]) {
			case 'a':
				result += '\a';
				break;
			case 'b':
				result += '\b';
				break;
			case 'f':
				result += '\f';
				break;
			case 'n':
				result += '\n';
				break;
			case 'r':
				result += '\r';
				break;
			case 't':
				result += '\t';
				break;
			case 'v':
				result += '\v';
				break;
			case 'x':
				if (i + 2 >= text.size())
					return result;
				result += (char)strtoul(text.substr(i + 1, 2).c_str(), NULL,
					16);
				i += 2;
				break;
			default:
				result += text[i];
				break;
		}
	}
	return result;
}


// Finds the B_TRANSLATE* calls of a C++ source the way collectcatkeys finds
// them in its preprocessed form: the context is the B_TRANSLATION_CONTEXT
// last defined above the call, adjacent string literals and
// B_UTF8_ELLIPSIS are joined, and a call whose string is not a literal is
// skipped. Comments, other string literals, character literals and the
// other preprocessor lines are passed over.
class SourceScanner {
public:
								SourceScanner(const std::string& text,
									const std::string& file);

			void				Scan(KeyLocations& keys, Errors& errors);

private:
			void				_SkipSpace();
			bool				_SkipComment();
			void				_SkipQuoted(char quote);
			bool				_ReadLiterals(std::string& raw);
			void				_Directive();
			void				_Call(const TranslationMacro& macro,
									KeyLocations& keys, Errors& errors);
			std::string			_Location(int line) const;

private:
			const std::string&	fText;
			std::string			fFile;
			size_t				fPosition;
			int					fLine;
			bool				fAtLineStart;
			bool				fHasContext;
			std::string			fContext;
};


SourceScanner::SourceScanner(const std::string& text, const std::string& file)
	:
	fText(text),
	fFile(file),
	fPosition(0),
	fLine(1),
	fAtLineStart(true),
	fHasContext(false)
{
}


void
SourceScanner::Scan(KeyLocations& keys, Errors& errors)
{
	while (fPosition < fText.size()) {
		const char c = fText[fPosition];
		if (c == '\n') {
			fLine++;
			fPosition++;
			fAtLineStart = true;
			continue;
		}
		if (c == ' ' || c == '\t' || c == '\r') {
			fPosition++;
			continue;
		}
		if (_SkipComment())
			continue;
		if (c == '#' && fAtLineStart) {
			_Directive();
			continue;
		}
		fAtLineStart = false;
		if (c == '"' || c == '\'') {
			_SkipQuoted(c);
			continue;
		}
		if (!IsIdentifierChar(c)) {
			fPosition++;
			continue;
		}

		const size_t start = fPosition;
		while (fPosition < fText.size() && IsIdentifierChar(fText[fPosition]))
			fPosition++;
		const std::string identifier = fText.substr(start, fPosition - start);
		for (const TranslationMacro& macro : kMacros) {
			if (identifier == macro.name) {
				_Call(macro, keys, errors);
				break;
			}
		}
	}
}


// Whitespace and comments, counting lines.
void
SourceScanner::_SkipSpace()
{
	while (fPosition < fText.size()) {
		const char c = fText[fPosition];
		if (c == '\n') {
			fLine++;
			fPosition++;
		} else if (isspace((unsigned char)c))
			fPosition++;
		else if (!_SkipComment())
			return;
	}
}


bool
SourceScanner::_SkipComment()
{
	if (fText.compare(fPosition, 2, "//") == 0) {
		const size_t end = fText.find('\n', fPosition);
		fPosition = end == std::string::npos ? fText.size() : end;
		return true;
	}
	if (fText.compare(fPosition, 2, "/*") == 0) {
		size_t end = fText.find("*/", fPosition + 2);
		end = end == std::string::npos ? fText.size() : end + 2;
		fLine += std::count(fText.begin() + fPosition, fText.begin() + end,
			'\n');
		fPosition = end;
		return true;
	}
	return false;
}


// A string or character literal, from its opening quote.
void
SourceScanner::_SkipQuoted(char quote)
{
	fPosition++;
	while (fPosition < fText.size() && fText[fPosition] != quote
		&& fText[fPosition] != '\n') {
		if (fText[fPosition] == '\\')
			fPosition++;
		fPosition++;
	}
	fPosition++;
}


// Adjacent string literals and B_UTF8_ELLIPSIS, with their escapes as
// written; false when there is neither.
bool
SourceScanner::_ReadLiterals(std::string& raw)
{
	bool found = false;
	while (true) {
		_SkipSpace();
		if (fPosition < fText.size() && fText[fPosition] == '"') {
			fPosition++;
			while (fPosition < fText.size() && fText[fPosition] != '"') {
				if (fText[fPosition] == '\\' && fPosition + 1 < fText.size())
					raw += fText[fPosition++];
				raw += fText[fPosition++];
			}
			fPosition++;
			found = true;
		} else if (fText.compare(fPosition, strlen(kEllipsisMacro),
				kEllipsisMacro) == 0
			&& !IsIdentifierChar(
				fPosition + strlen(kEllipsisMacro) < fText.size()
					? fText[fPosition + strlen(kEllipsisMacro)] : ' ')) {
			fPosition += strlen(kEllipsisMacro);
			raw += kEllipsisEscaped;
			found = true;
		} else
			return found;
	}
}


// A preprocessor line, with its continuation lines; only
// "#define B_TRANSLATION_CONTEXT" and "#undef B_TRANSLATION_CONTEXT" matter.
void
SourceScanner::_Directive()
{
	std::string line;
	while (fPosition < fText.size()) {
		const char c = fText[fPosition];
		if (c == '\\' && fPosition + 1 < fText.size()
			&& fText[fPosition + 1] == '\n') {
			fPosition += 2;
			fLine++;
			continue;
		}
		if (c == '\n')
			break;
		line += c;
		fPosition++;
	}

	std::vector<std::string> words;
	size_t i = 1;
	while (i < line.size() && words.size() < 2) {
		while (i < line.size() && isspace((unsigned char)line[i]))
			i++;
		const size_t start = i;
		while (i < line.size() && IsIdentifierChar(line[i]))
			i++;
		if (i == start)
			break;
		words.push_back(line.substr(start, i - start));
	}
	if (words.size() < 2 || words[1] != "B_TRANSLATION_CONTEXT")
		return;
	if (words[0] == "undef") {
		fHasContext = false;
		return;
	}
	if (words[0] != "define")
		return;
	const size_t open = line.find('"', i);
	const size_t close = open == std::string::npos
		? std::string::npos : line.find('"', open + 1);
	if (close == std::string::npos)
		return;
	fContext = line.substr(open + 1, close - open - 1);
	fHasContext = true;
}


void
SourceScanner::_Call(const TranslationMacro& macro, KeyLocations& keys,
	Errors& errors)
{
	const int line = fLine;
	_SkipSpace();
	if (fPosition >= fText.size() || fText[fPosition] != '(')
		return;
	fPosition++;

	std::string arguments[3];
	for (int i = 0; i < macro.argumentCount; i++) {
		std::string raw;
		if (!_ReadLiterals(raw)) {
			// collectcatkeys cannot collect a string that is not a literal
			// either; the other arguments must be literals.
			if (i > 0) {
				errors.push_back(_Location(line) + ": " + macro.name
					+ ": an argument after the string is not a literal");
			}
			return;
		}
		arguments[macro.roles[i]] = raw;
		_SkipSpace();
		const char expected = i + 1 < macro.argumentCount ? ',' : ')';
		if (fPosition >= fText.size() || fText[fPosition] != expected) {
			errors.push_back(_Location(line) + ": " + macro.name
				+ ": expected '" + expected + "' after a string literal");
			return;
		}
		fPosition++;
	}

	CatalogKey key;
	key.original = Unescape(arguments[kOriginalArgument]);
	key.comment = Unescape(arguments[kCommentArgument]);
	if (macro.context != NULL)
		key.context = macro.context;
	else if (macro.argumentCount > 1 && macro.roles[1] == kContextArgument)
		key.context = arguments[kContextArgument];
	else if (fHasContext)
		key.context = fContext;
	else {
		errors.push_back(_Location(line) + ": " + macro.name
			+ " without a B_TRANSLATION_CONTEXT defined above it");
		return;
	}
	keys.insert(std::make_pair(key, _Location(line)));
}


std::string
SourceScanner::_Location(int line) const
{
	return fFile + ":" + std::to_string(line);
}


static void
ScanSource(const std::string& text, const std::string& file,
	KeyLocations& keys, Errors& errors)
{
	SourceScanner(text, file).Scan(keys, errors);
}


static std::vector<std::string>
SplitTabs(const std::string& line)
{
	std::vector<std::string> fields;
	size_t start = 0;
	while (true) {
		const size_t tab = line.find('\t', start);
		fields.push_back(line.substr(start,
			tab == std::string::npos ? std::string::npos : tab - start));
		if (tab == std::string::npos)
			return fields;
		start = tab + 1;
	}
}


// A .catkeys file: the header "<version>\t<language>\t<signature>\t
// <fingerprint>", then one "<original>\t<context>\t<comment>\t<translation>"
// line per key.
static void
ParseCatalog(const std::string& text, const std::string& file,
	Catalog& catalog, Errors& errors)
{
	size_t start = 0;
	int lineNumber = 0;
	while (start < text.size()) {
		size_t end = text.find('\n', start);
		if (end == std::string::npos)
			end = text.size();
		const std::string line = text.substr(start, end - start);
		start = end + 1;
		lineNumber++;

		const std::string location = file + ":" + std::to_string(lineNumber);
		const std::vector<std::string> fields = SplitTabs(line);
		if (fields.size() != 4) {
			errors.push_back(location + ": " + std::to_string(fields.size())
				+ " tab-separated fields instead of 4");
			continue;
		}
		if (lineNumber == 1) {
			catalog.version = fields[0];
			catalog.language = fields[1];
			catalog.signature = fields[2];
			catalog.fingerprint = fields[3];
			continue;
		}

		CatalogKey key;
		key.original = Unescape(fields[0]);
		key.context = fields[1];
		key.comment = Unescape(fields[2]);
		if (!catalog.keys.insert(std::make_pair(key, location)).second) {
			errors.push_back(location + ": \"" + fields[0]
				+ "\" is there twice");
			continue;
		}
		catalog.translations[key] = Unescape(fields[3]);
	}
	if (lineNumber == 0)
		errors.push_back(file + ": empty");
}


static uint32_t
HashText(const std::string& text, uint32_t hash)
{
	for (char c : text)
		hash = 5 * hash + (uint32_t)(int32_t)(int8_t)c;
	return 5 * hash + 1;
}


// The fingerprint in a catalog's header: the sum of its keys' hashes, as
// CatKey and HashMapCatalog::ComputeFingerprint() compute them.
static uint32_t
Fingerprint(const KeyLocations& keys)
{
	uint32_t sum = 0;
	for (const auto& entry : keys) {
		uint32_t hash = HashText(entry.first.original, 0);
		hash = HashText(entry.first.context, hash);
		hash = HashText(entry.first.comment, hash);
		sum += hash;
	}
	return sum;
}


// The %name% placeholders of a string.
static std::set<std::string>
Placeholders(const std::string& text)
{
	std::set<std::string> names;
	size_t i = 0;
	while (i < text.size()) {
		if (text[i] != '%') {
			i++;
			continue;
		}
		size_t end = i + 1;
		while (end < text.size() && IsIdentifierChar(text[end]))
			end++;
		if (end > i + 1 && end < text.size() && text[end] == '%') {
			names.insert(text.substr(i + 1, end - i - 1));
			i = end + 1;
		} else
			i++;
	}
	return names;
}


static std::string
Trim(const std::string& text)
{
	const size_t first = text.find_first_not_of(" \t\n");
	if (first == std::string::npos)
		return std::string();
	const size_t last = text.find_last_not_of(" \t\n");
	return text.substr(first, last - first + 1);
}


static bool ParseIcuMessage(const std::string& text, size_t& position,
	bool nested, std::set<std::string>& names);


// From after the '{' of an argument to after its '}': "name", "name, type"
// or "name, type, style", where the style of plural, select and
// selectordinal is a list of selectors, each with a message in braces.
static bool
ParseIcuArgument(const std::string& text, size_t& position,
	std::set<std::string>& names)
{
	const size_t nameEnd = text.find_first_of(",}", position);
	if (nameEnd == std::string::npos)
		return false;
	names.insert(Trim(text.substr(position, nameEnd - position)));
	position = nameEnd + 1;
	if (text[nameEnd] == '}')
		return true;

	const size_t typeEnd = text.find_first_of(",}", position);
	if (typeEnd == std::string::npos)
		return false;
	const std::string type = Trim(text.substr(position, typeEnd - position));
	position = typeEnd + 1;
	if (text[typeEnd] == '}')
		return true;

	if (type == "plural" || type == "select" || type == "selectordinal") {
		while (position < text.size()) {
			const char c = text[position++];
			if (c == '}')
				return true;
			if (c != '{')
				continue;
			if (!ParseIcuMessage(text, position, true, names)
				|| position >= text.size())
				return false;
			position++;
				// the '}' of the message
		}
		return false;
	}

	// A simple style, such as "number, integer".
	int depth = 1;
	while (position < text.size()) {
		const char c = text[position++];
		if (c == '{')
			depth++;
		else if (c == '}' && --depth == 0)
			return true;
	}
	return false;
}


// Up to the '}' that ends a nested message (not consumed), or to the end of
// a top-level one.
static bool
ParseIcuMessage(const std::string& text, size_t& position, bool nested,
	std::set<std::string>& names)
{
	while (position < text.size()) {
		const char c = text[position];
		if (c == '}')
			return nested;
		position++;
		if (c == '{' && !ParseIcuArgument(text, position, names))
			return false;
	}
	return !nested;
}


// The names of the ICU MessageFormat arguments of a pattern, such as "0" in
// "{0, plural, one{# file} other{# files}}", nested ones included; false
// when its braces do not balance.
static bool
IcuArgumentNames(const std::string& pattern, std::set<std::string>& names)
{
	size_t position = 0;
	return ParseIcuMessage(pattern, position, false, names);
}


static bool
IsDirectory(const std::string& path)
{
	struct stat info;
	return stat(path.c_str(), &info) == 0 && S_ISDIR(info.st_mode);
}


// The project-relative paths of the files below a directory whose names
// end in the suffix, sorted.
static std::vector<std::string>
FilesBelow(const std::string& directory, const std::string& suffix)
{
	std::vector<std::string> files;
	DIR* dir = opendir(SourcePath(directory).c_str());
	CPPUNIT_ASSERT_MESSAGE(directory, dir != nullptr);
	while (dirent* entry = readdir(dir)) {
		const std::string name = entry->d_name;
		if (name == "." || name == "..")
			continue;
		const std::string path = directory + "/" + name;
		if (IsDirectory(SourcePath(path))) {
			const std::vector<std::string> below = FilesBelow(path, suffix);
			files.insert(files.end(), below.begin(), below.end());
		} else if (HasSuffix(name, suffix))
			files.push_back(path);
	}
	closedir(dir);
	std::sort(files.begin(), files.end());
	return files;
}


static Catalog
ReadCatalog(const std::string& relativePath)
{
	const std::string text = ReadTextFile(SourcePath(relativePath));
	CPPUNIT_ASSERT_MESSAGE(relativePath + " is missing or empty",
		!text.empty());
	Catalog catalog;
	Errors errors;
	ParseCatalog(text, relativePath, catalog, errors);
	std::string message;
	for (const std::string& error : errors)
		message += error + "\n";
	CPPUNIT_ASSERT_MESSAGE(message, errors.empty());
	return catalog;
}


static std::string
Describe(const CatalogKey& key)
{
	std::string text = "\"" + key.original + "\" (context " + key.context;
	if (!key.comment.empty())
		text += ", comment \"" + key.comment + "\"";
	return text + ")";
}


static std::string
Joined(const std::set<std::string>& names)
{
	std::string text;
	for (const std::string& name : names)
		text += (text.empty() ? "" : " ") + name;
	return "{" + text + "}";
}


static KeyLocations
ScanSnippet(const std::string& text)
{
	KeyLocations keys;
	Errors errors;
	ScanSource(text, "snippet.cpp", keys, errors);
	CPPUNIT_ASSERT_MESSAGE(errors.empty() ? "" : errors.front(),
		errors.empty());
	return keys;
}


static CatalogKey
Key(const std::string& original, const std::string& context,
	const std::string& comment = "")
{
	CatalogKey key;
	key.original = original;
	key.context = context;
	key.comment = comment;
	return key;
}


CatkeysTest::CatkeysTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
CatkeysTest::TestScansMultiLineLiteral()
{
	const KeyLocations keys = ScanSnippet(
		"#undef B_TRANSLATION_CONTEXT\n"
		"#define B_TRANSLATION_CONTEXT \"MainWindow\"\n"
		"\n"
		"\tBString line(B_TRANSLATE(\"Could not open \"\n"
		"\t\t\"%path%: \"   // the path\n"
		"\t\t/* and why */ \"%error%\"));\n");
	CPPUNIT_ASSERT_EQUAL((size_t)1, keys.size());
	CPPUNIT_ASSERT(keys.begin()->first.original
		== "Could not open %path%: %error%");
	CPPUNIT_ASSERT(keys.begin()->first.context == "MainWindow");
	CPPUNIT_ASSERT(keys.begin()->first.comment.empty());
	CPPUNIT_ASSERT(keys.begin()->second == "snippet.cpp:4");
}


void
CatkeysTest::TestScansEllipsisMacro()
{
	const KeyLocations keys = ScanSnippet(
		"#define B_TRANSLATION_CONTEXT \"App\"\n"
		"B_TRANSLATE(\"Open\" B_UTF8_ELLIPSIS);\n"
		"B_TRANSLATE(\"Running \" B_UTF8_ELLIPSIS \"!\");\n"
		"B_TRANSLATE(\"Fancy \\xE2\\x80\\x94 dash\");\n");
	CPPUNIT_ASSERT_EQUAL((size_t)3, keys.size());
	CPPUNIT_ASSERT(keys.count(Key("Open\xE2\x80\xA6", "App")) == 1);
	CPPUNIT_ASSERT(keys.count(Key("Running \xE2\x80\xA6!", "App")) == 1);
	CPPUNIT_ASSERT(keys.count(Key("Fancy \xE2\x80\x94 dash", "App")) == 1);
}


void
CatkeysTest::TestScansEscapedQuote()
{
	const KeyLocations keys = ScanSnippet(
		"#define B_TRANSLATION_CONTEXT \"App\"\n"
		"B_TRANSLATE(\"Install it with \\\"pkgman install git\\\".\");\n"
		"B_TRANSLATE(\"Tab\\there, line\\nthere, a \\\\ backslash\");\n");
	CPPUNIT_ASSERT_EQUAL((size_t)2, keys.size());
	CPPUNIT_ASSERT(keys.count(
		Key("Install it with \"pkgman install git\".", "App")) == 1);
	CPPUNIT_ASSERT(keys.count(
		Key("Tab\there, line\nthere, a \\ backslash", "App")) == 1);
}


void
CatkeysTest::TestScansCommentAndContext()
{
	const KeyLocations keys = ScanSnippet(
		"#define B_TRANSLATION_CONTEXT \"MainWindow\"\n"
		"B_TRANSLATE_COMMENT(\"Run\",\n"
		"\t\"Product menu item: \\\"run\\\" the program\");\n"
		"B_TRANSLATE_CONTEXT(\"Cancel\", \"Shared\");\n"
		"B_TRANSLATE_ALL(\"Open\", \"Menus\", \"File menu item\");\n");
	CPPUNIT_ASSERT_EQUAL((size_t)3, keys.size());
	CPPUNIT_ASSERT(keys.count(Key("Run", "MainWindow",
		"Product menu item: \"run\" the program")) == 1);
	CPPUNIT_ASSERT(keys.count(Key("Cancel", "Shared")) == 1);
	CPPUNIT_ASSERT(keys.count(Key("Open", "Menus", "File menu item")) == 1);
}


void
CatkeysTest::TestScansSystemName()
{
	const KeyLocations keys = ScanSnippet(
		"#define B_TRANSLATION_CONTEXT \"MainWindow\"\n"
		"SetTitle(B_TRANSLATE_SYSTEM_NAME(\"HaikuCode\"));\n");
	CPPUNIT_ASSERT_EQUAL((size_t)1, keys.size());
	CPPUNIT_ASSERT(keys.count(Key("HaikuCode", "System name")) == 1);
}


// Comments, string literals, B_TRANSLATE_NOCOLLECT, calls on variables and
// other macros are not collected (B_TRANSLATE_MARK is), and a new
// B_TRANSLATION_CONTEXT applies from its line on.
void
CatkeysTest::TestSkipsWhatIsNotCollected()
{
	const KeyLocations keys = ScanSnippet(
		"// B_TRANSLATE(\"In a comment\")\n"
		"/* B_TRANSLATE(\"In a block\n"
		"   comment\") */\n"
		"#define B_TRANSLATION_CONTEXT \"First\"\n"
		"const char* s = \"B_TRANSLATE(\\\"In a string\\\")\";\n"
		"char c = '\"'; int what = 'abcd';\n"
		"B_TRANSLATE_NOCOLLECT(label); B_TRANSLATE(label);\n"
		"MY_B_TRANSLATE(\"Other macro\"); B_TRANSLATE_MARK(\"Marked\");\n"
		"B_TRANSLATE(\"One\");\n"
		"#undef B_TRANSLATION_CONTEXT\n"
		"#define B_TRANSLATION_CONTEXT \\\n"
		"\t\"Second\"\n"
		"B_TRANSLATE  (\"Two\");\n");
	CPPUNIT_ASSERT_EQUAL((size_t)3, keys.size());
	CPPUNIT_ASSERT(keys.count(Key("Marked", "First")) == 1);
	CPPUNIT_ASSERT(keys.count(Key("One", "First")) == 1);
	CPPUNIT_ASSERT(keys.count(Key("Two", "Second")) == 1);
	CPPUNIT_ASSERT(keys.find(Key("Two", "Second"))->second
		== "snippet.cpp:13");

	KeyLocations noContext;
	Errors errors;
	ScanSource("B_TRANSLATE(\"Lost\");\n", "lost.cpp", noContext, errors);
	CPPUNIT_ASSERT(noContext.empty());
	CPPUNIT_ASSERT_EQUAL((size_t)1, errors.size());
	CPPUNIT_ASSERT(Contains(errors.front(), "lost.cpp:1"));
}


void
CatkeysTest::TestReadsCatalog()
{
	Catalog catalog;
	Errors errors;
	ParseCatalog("1\tGerman\tx-vnd.Test\t42\n"
		"Say \\\"hi\\\"\\n\tApp\tA \\\\ comment\tSag \\\"hallo\\\"\\n\n"
		"Open\xE2\x80\xA6\tApp\t\t\xC3\x96\x66\x66nen\xE2\x80\xA6\n",
		"de.catkeys", catalog, errors);
	CPPUNIT_ASSERT(errors.empty());
	CPPUNIT_ASSERT(catalog.version == "1");
	CPPUNIT_ASSERT(catalog.language == "German");
	CPPUNIT_ASSERT(catalog.signature == "x-vnd.Test");
	CPPUNIT_ASSERT(catalog.fingerprint == "42");
	CPPUNIT_ASSERT_EQUAL((size_t)2, catalog.keys.size());
	const CatalogKey hi = Key("Say \"hi\"\n", "App", "A \\ comment");
	CPPUNIT_ASSERT(catalog.keys[hi] == "de.catkeys:2");
	CPPUNIT_ASSERT(catalog.translations[hi] == "Sag \"hallo\"\n");
	CPPUNIT_ASSERT(catalog.translations[Key("Open\xE2\x80\xA6", "App")]
		== "\xC3\x96" "ffnen\xE2\x80\xA6");

	Catalog broken;
	ParseCatalog("1\tGerman\tx-vnd.Test\t42\nOnly\tthree\tfields\n"
		"Twice\tApp\t\tZweimal\nTwice\tApp\t\tZweimal\n", "broken.catkeys",
		broken, errors);
	CPPUNIT_ASSERT_EQUAL((size_t)2, errors.size());
	CPPUNIT_ASSERT(Contains(errors[0], "broken.catkeys:2"));
	CPPUNIT_ASSERT(Contains(errors[1], "broken.catkeys:4"));
}


// The value collectcatkeys wrote for these keys; the ellipsis checks that
// the bytes hash as signed chars.
void
CatkeysTest::TestFingerprint()
{
	KeyLocations keys;
	keys[Key("Open", "MainWindow")] = "";
	keys[Key("Run", "MainWindow", "Product menu item")] = "";
	keys[Key("More\xE2\x80\xA6", "App")] = "";
	CPPUNIT_ASSERT_EQUAL((uint32_t)3320567571u, Fingerprint(keys));
}


void
CatkeysTest::TestPlaceholders()
{
	CPPUNIT_ASSERT(Placeholders("%name%: %error% (%name%)")
		== std::set<std::string>({ "name", "error" }));
	CPPUNIT_ASSERT(Placeholders("100% sure, % not %one two%").empty());
	CPPUNIT_ASSERT(Placeholders("%a%%b%")
		== std::set<std::string>({ "a", "b" }));
}


void
CatkeysTest::TestIcuArgumentNames()
{
	std::set<std::string> names;
	CPPUNIT_ASSERT(IcuArgumentNames(
		"Running {0, plural, one{# test} other{# tests}}\xE2\x80\xA6", names));
	CPPUNIT_ASSERT(names == std::set<std::string>({ "0" }));

	names.clear();
	CPPUNIT_ASSERT(IcuArgumentNames("{ count , plural, =0{none} "
		"one{# of {total, number}} other{# of {total}}} {when, date}",
		names));
	CPPUNIT_ASSERT(names
		== std::set<std::string>({ "count", "total", "when" }));

	names.clear();
	CPPUNIT_ASSERT(IcuArgumentNames("No braces at all", names));
	CPPUNIT_ASSERT(names.empty());

	CPPUNIT_ASSERT(!IcuArgumentNames("{0, plural, one{# file}", names));
	CPPUNIT_ASSERT(!IcuArgumentNames("stray }", names));
}


// What "make catkeys" would collect from src is exactly what
// locales/en.catkeys holds, and that is in English with a fingerprint that
// matches its keys.
void
CatkeysTest::TestEnglishMatchesSources()
{
	KeyLocations sourceKeys;
	Errors errors;
	for (const std::string& file : FilesBelow("src", ".cpp"))
		ScanSource(ReadTextFile(SourcePath(file)), file, sourceKeys, errors);
	CPPUNIT_ASSERT_MESSAGE("no B_TRANSLATE calls found in src",
		!sourceKeys.empty());

	const Catalog english = ReadCatalog(kEnglishCatalog);
	for (const auto& entry : sourceKeys) {
		if (english.keys.count(entry.first) == 0) {
			errors.push_back(entry.second + ": " + Describe(entry.first)
				+ " is not in " + kEnglishCatalog
				+ "; run \"make catkeys\" on Haiku");
		}
	}
	for (const auto& entry : english.keys) {
		if (sourceKeys.count(entry.first) == 0) {
			errors.push_back(entry.second + ": " + Describe(entry.first)
				+ " is in no source file");
		}
		if (english.translations.at(entry.first) != entry.first.original) {
			errors.push_back(entry.second + ": " + Describe(entry.first)
				+ " is not translated as itself");
		}
	}
	if (english.version != "1" || english.language != "English"
		|| english.signature != "x-vnd.Druware-HaikuCode") {
		errors.push_back(std::string(kEnglishCatalog)
			+ ":1: not a version 1 English catalog of "
				"x-vnd.Druware-HaikuCode");
	}
	if (english.fingerprint != std::to_string(Fingerprint(english.keys))) {
		errors.push_back(std::string(kEnglishCatalog) + ":1: fingerprint "
			+ english.fingerprint + " instead of "
			+ std::to_string(Fingerprint(english.keys)));
	}

	std::string message;
	for (const std::string& error : errors)
		message += error + "\n";
	CPPUNIT_ASSERT_MESSAGE(message, errors.empty());
}


// Every other catalog translates exactly the keys of locales/en.catkeys,
// each one, with the same %name% placeholders and ICU arguments.
void
CatkeysTest::TestTranslationsMatchEnglish()
{
	const Catalog english = ReadCatalog(kEnglishCatalog);
	Errors errors;
	for (const std::string& file : FilesBelow("locales", ".catkeys")) {
		if (file == kEnglishCatalog)
			continue;
		const Catalog catalog = ReadCatalog(file);
		if (catalog.version != english.version
			|| catalog.signature != english.signature
			|| catalog.fingerprint != english.fingerprint) {
			errors.push_back(file + ":1: the version, signature or "
				"fingerprint differs from " + kEnglishCatalog);
		}
		if (catalog.language.empty() || catalog.language == "English")
			errors.push_back(file + ":1: no language other than English");

		for (const auto& entry : english.keys) {
			if (catalog.keys.count(entry.first) == 0) {
				errors.push_back(entry.second + ": " + Describe(entry.first)
					+ " is not in " + file);
			}
		}
		for (const auto& entry : catalog.keys) {
			const CatalogKey& key = entry.first;
			if (english.keys.count(key) == 0) {
				errors.push_back(entry.second + ": " + Describe(key)
					+ " is not in " + kEnglishCatalog);
				continue;
			}
			const std::string& translation = catalog.translations.at(key);
			if (translation.empty()) {
				errors.push_back(entry.second + ": " + Describe(key)
					+ " has no translation");
				continue;
			}
			if (Placeholders(translation) != Placeholders(key.original)) {
				errors.push_back(entry.second + ": " + Describe(key)
					+ " has the placeholders "
					+ Joined(Placeholders(translation)) + " instead of "
					+ Joined(Placeholders(key.original)));
			}
			std::set<std::string> originalNames;
			std::set<std::string> translatedNames;
			const bool originalParses
				= IcuArgumentNames(key.original, originalNames);
			if (originalParses
				&& !IcuArgumentNames(translation, translatedNames)) {
				errors.push_back(entry.second + ": " + Describe(key)
					+ ": the braces of the translation do not balance");
			} else if (originalParses && translatedNames != originalNames) {
				errors.push_back(entry.second + ": " + Describe(key)
					+ " has the ICU arguments " + Joined(translatedNames)
					+ " instead of " + Joined(originalNames));
			}
		}
	}

	std::string message;
	for (const std::string& error : errors)
		message += error + "\n";
	CPPUNIT_ASSERT_MESSAGE(message, errors.empty());
}


CppUnit::Test*
CatkeysTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("CatkeysTest");
	suite->addTest(new CppUnit::TestCaller<CatkeysTest>(
		"ScansMultiLineLiteral", &CatkeysTest::TestScansMultiLineLiteral));
	suite->addTest(new CppUnit::TestCaller<CatkeysTest>(
		"ScansEllipsisMacro", &CatkeysTest::TestScansEllipsisMacro));
	suite->addTest(new CppUnit::TestCaller<CatkeysTest>(
		"ScansEscapedQuote", &CatkeysTest::TestScansEscapedQuote));
	suite->addTest(new CppUnit::TestCaller<CatkeysTest>(
		"ScansCommentAndContext", &CatkeysTest::TestScansCommentAndContext));
	suite->addTest(new CppUnit::TestCaller<CatkeysTest>(
		"ScansSystemName", &CatkeysTest::TestScansSystemName));
	suite->addTest(new CppUnit::TestCaller<CatkeysTest>(
		"SkipsWhatIsNotCollected",
		&CatkeysTest::TestSkipsWhatIsNotCollected));
	suite->addTest(new CppUnit::TestCaller<CatkeysTest>("ReadsCatalog",
		&CatkeysTest::TestReadsCatalog));
	suite->addTest(new CppUnit::TestCaller<CatkeysTest>("Fingerprint",
		&CatkeysTest::TestFingerprint));
	suite->addTest(new CppUnit::TestCaller<CatkeysTest>("Placeholders",
		&CatkeysTest::TestPlaceholders));
	suite->addTest(new CppUnit::TestCaller<CatkeysTest>("IcuArgumentNames",
		&CatkeysTest::TestIcuArgumentNames));
	suite->addTest(new CppUnit::TestCaller<CatkeysTest>(
		"EnglishMatchesSources", &CatkeysTest::TestEnglishMatchesSources));
	suite->addTest(new CppUnit::TestCaller<CatkeysTest>(
		"TranslationsMatchEnglish",
		&CatkeysTest::TestTranslationsMatchEnglish));
	return suite;
}
