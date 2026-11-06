/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "QuickReference.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <set>


namespace HiLo {


static const char* const kHaikuBookBase = "https://www.haiku-os.org/docs/api/";
static const char* const kBeBookBase
	= "https://www.haiku-os.org/legacy-docs/bebook/";

// The enum values listed for one parameter at most.
static const size_t kMaxOptions = 24;

// A function's declaration is looked for in this many lines at most.
static const size_t kMaxDeclarationLines = 16;

static const size_t kMaxDocumentLineBytes = 160;


static bool
IsIdentifierChar(char c)
{
	return isalnum((unsigned char)c) || c == '_';
}


static bool
StartsWith(const std::string& text, const char* prefix)
{
	return text.compare(0, std::char_traits<char>::length(prefix), prefix)
		== 0;
}


static bool
EndsWith(const std::string& text, const std::string& suffix)
{
	return text.size() >= suffix.size()
		&& text.compare(text.size() - suffix.size(), suffix.size(), suffix)
			== 0;
}


static std::string
Trim(const std::string& text)
{
	size_t start = 0;
	while (start < text.size() && isspace((unsigned char)text[start]))
		start++;
	size_t end = text.size();
	while (end > start && isspace((unsigned char)text[end - 1]))
		end--;
	return text.substr(start, end - start);
}


// Runs of white space become one space; none at either end.
static std::string
CollapseSpace(const std::string& text)
{
	std::string result;
	bool space = false;
	for (char c : text) {
		if (isspace((unsigned char)c)) {
			space = !result.empty();
			continue;
		}
		if (space)
			result += ' ';
		space = false;
		result += c;
	}
	return result;
}


static std::vector<std::string>
SplitLines(const std::string& text)
{
	std::vector<std::string> lines;
	size_t start = 0;
	while (start <= text.size()) {
		size_t end = text.find('\n', start);
		if (end == std::string::npos)
			end = text.size();
		std::string line = text.substr(start, end - start);
		if (!line.empty() && line.back() == '\r')
			line.pop_back();
		lines.push_back(line);
		start = end + 1;
	}
	return lines;
}


static std::string
Join(const std::vector<std::string>& lines, const char* separator)
{
	std::string result;
	for (size_t i = 0; i < lines.size(); i++) {
		if (i > 0)
			result += separator;
		result += lines[i];
	}
	return result;
}


// The indentation of the line, a tab counting as four columns.
static int
LeadingWidth(const std::string& line)
{
	int width = 0;
	for (char c : line) {
		if (c == '\t')
			width += 4;
		else if (c == ' ')
			width++;
		else
			break;
	}
	return width;
}


static const std::set<std::string>&
Keywords()
{
	static const std::set<std::string> keywords = {
		"alignas", "alignof", "and", "asm", "auto", "bool", "break",
		"case", "catch", "char", "class", "const", "const_cast",
		"constexpr", "continue", "decltype", "default", "define",
		"delete", "do", "double", "dynamic_cast", "elif", "else",
		"endif", "enum", "explicit", "export", "extern", "false",
		"final", "float", "for", "friend", "goto", "if", "ifdef",
		"ifndef", "include", "inline", "int", "long", "mutable",
		"namespace", "new", "noexcept", "not", "nullptr", "operator",
		"or", "override", "pragma", "private", "protected", "public",
		"register", "reinterpret_cast", "return", "short", "signed",
		"sizeof", "static", "static_assert", "static_cast", "struct",
		"switch", "template", "this", "throw", "true", "try", "typedef",
		"typeid", "typename", "undef", "union", "unsigned", "using",
		"virtual", "void", "volatile", "while"
	};
	return keywords;
}


// The text of a "//" comment line, already trimmed: without the slashes, a
// "/" or "!" of "///" and "//!", and the space after them.
static std::string
LineCommentText(const std::string& line)
{
	size_t start = 2;
	if (start < line.size() && (line[start] == '/' || line[start] == '!'))
		start++;
	if (start < line.size() && line[start] == ' ')
		start++;
	return line.substr(start);
}


// The lines of a "/* ... */" comment without its markers and the " * "
// that starts each line, the empty lines at either end dropped.
static std::vector<std::string>
BlockCommentText(const std::vector<std::string>& block)
{
	std::vector<std::string> lines;
	for (size_t i = 0; i < block.size(); i++) {
		std::string line = Trim(block[i]);
		if (i == 0) {
			size_t open = line.find("/*");
			line = open == std::string::npos ? line : line.substr(open + 2);
			if (!line.empty() && (line[0] == '*' || line[0] == '!'))
				line.erase(0, 1);
		}
		if (EndsWith(line, "*/"))
			line.erase(line.size() - 2);
		line = Trim(line);
		if (i > 0 && !line.empty() && line[0] == '*')
			line = Trim(line.substr(1));
		lines.push_back(line);
	}
	while (!lines.empty() && lines.front().empty())
		lines.erase(lines.begin());
	while (!lines.empty() && lines.back().empty())
		lines.pop_back();
	return lines;
}


// Whether the line holds only a return type, as in Haiku's style for
// definitions ("status_t", "/*static*/ BRect", "const char*").
static bool
IsReturnTypeLine(const std::string& line)
{
	std::string text = Trim(line);
	while (StartsWith(text, "/*")) {
		size_t close = text.find("*/");
		if (close == std::string::npos)
			return false;
		text = Trim(text.substr(close + 2));
	}
	if (text.empty() || StartsWith(text, "//") || text[0] == '*'
		|| text.find_first_of(";{}()#=") != std::string::npos) {
		return false;
	}
	const char last = text.back();
	return last != ',' && last != ':';
}


static bool
IsFunctionKind(const std::string& kind)
{
	return kind == "function" || kind == "prototype" || kind == "method";
}


// The part of a scope after its last "::".
static std::string
LastScopePart(const std::string& scope)
{
	size_t colons = scope.rfind("::");
	return colons == std::string::npos ? scope : scope.substr(colons + 2);
}


// Doxygen's file name for a name: '_' doubled, ':' as "_1", '.' as "_8".
static std::string
DoxygenName(const std::string& name)
{
	std::string result;
	for (char c : name) {
		if (c == '_')
			result += "__";
		else if (c == ':')
			result += "_1";
		else if (c == '.')
			result += "_8";
		else
			result += c;
	}
	return result;
}


// Haiku's class names: B and a capital letter.
static bool
IsHaikuClassName(const std::string& name)
{
	return name.size() > 1 && name[0] == 'B'
		&& isupper((unsigned char)name[1]);
}


bool
SymbolReference::operator==(const SymbolReference& other) const
{
	return name == other.name && qualifier == other.qualifier;
}


SymbolReference
ReferenceAt(const std::string& text, size_t offset)
{
	SymbolReference reference;
	if (offset > text.size())
		offset = text.size();

	size_t start = offset;
	while (start > 0 && IsIdentifierChar(text[start - 1]))
		start--;
	size_t end = offset;
	while (end < text.size() && IsIdentifierChar(text[end]))
		end++;
	if (start == end)
		return reference;

	const std::string name = text.substr(start, end - start);
	if (isdigit((unsigned char)name[0]) || Keywords().count(name) > 0)
		return reference;
	reference.name = name;

	size_t position = start;
	while (position >= 2 && text[position - 1] == ':'
		&& text[position - 2] == ':') {
		const size_t partEnd = position - 2;
		size_t partStart = partEnd;
		while (partStart > 0 && IsIdentifierChar(text[partStart - 1]))
			partStart--;
		if (partStart == partEnd)
			break;
		const std::string part = text.substr(partStart, partEnd - partStart);
		reference.qualifier = reference.qualifier.empty()
			? part : part + "::" + reference.qualifier;
		position = partStart;
	}
	return reference;
}


Declaration
ReadDeclaration(const std::string& text, int32_t line, bool function)
{
	Declaration declaration;
	const std::vector<std::string> lines = SplitLines(text);
	if (line < 1 || (size_t)line > lines.size())
		return declaration;

	const size_t first = line - 1;
	size_t start = first;
	if (function && first > 0 && IsReturnTypeLine(lines[first - 1]))
		start = first - 1;

	size_t last = first;
	bool opensBody = false;
	if (function) {
		std::string raw;
		int depth = 0;
		bool done = false;
		for (size_t i = start; i < lines.size()
				&& i < start + kMaxDeclarationLines && !done; i++) {
			const std::string& current = lines[i];
			for (size_t c = 0; c < current.size(); c++) {
				const char character = current[c];
				if (character == '/' && c + 1 < current.size()
					&& current[c + 1] == '/') {
					break;
				}
				if (character == '(')
					depth++;
				else if (character == ')')
					depth--;
				else if (depth <= 0 && (character == ';' || character == '{')) {
					opensBody = character == '{';
					done = true;
					break;
				}
				raw += character;
			}
			raw += ' ';
			last = i;
		}
		// A body that opens on the next line, as in Haiku's style.
		if (!done && last + 1 < lines.size()
			&& StartsWith(Trim(lines[last + 1]), "{")) {
			opensBody = true;
		}
		// A parameter list broken over lines leaves "( " and " )".
		std::string collapsed = CollapseSpace(raw);
		std::string tidy;
		for (size_t i = 0; i < collapsed.size(); i++) {
			if (collapsed[i] == ' ' && i > 0 && collapsed[i - 1] == '(')
				continue;
			if (collapsed[i] == ' ' && i + 1 < collapsed.size()
				&& collapsed[i + 1] == ')') {
				continue;
			}
			tidy += collapsed[i];
		}
		declaration.text = tidy;
		declaration.parameters = SplitParameters(declaration.text);
	} else {
		std::string current = lines[first];
		size_t comment = current.find("//");
		if (comment != std::string::npos)
			current.erase(comment);
		current = Trim(current);
		opensBody = EndsWith(current, "{");
		while (!current.empty() && (current.back() == ','
				|| current.back() == ';' || current.back() == '{')) {
			current.pop_back();
			current = Trim(current);
		}
		declaration.text = CollapseSpace(current);
	}

	// Above: a comment no more indented than the declaration, so that the
	// comment below the declaration before is not taken for this one's.
	const int indent = LeadingWidth(lines[start]);
	std::vector<std::string> above;
	if (start > 0 && LeadingWidth(lines[start - 1]) <= indent) {
		size_t i = start - 1;
		const std::string previous = Trim(lines[i]);
		if (StartsWith(previous, "//")) {
			while (true) {
				const std::string current = Trim(lines[i]);
				if (!StartsWith(current, "//")
					|| LeadingWidth(lines[i]) > indent) {
					break;
				}
				above.insert(above.begin(), LineCommentText(current));
				if (i == 0)
					break;
				i--;
			}
		} else if (EndsWith(previous, "*/")) {
			std::vector<std::string> block;
			while (true) {
				block.insert(block.begin(), lines[i]);
				if (lines[i].find("/*") != std::string::npos)
					break;
				if (i == 0) {
					block.clear();
					break;
				}
				i--;
			}
			above = BlockCommentText(block);
		}
	}

	// Below: comment lines indented further than the declaration, unless a
	// body follows, whose comments are the code's.
	std::vector<std::string> below;
	if (!opensBody) {
		const int declarationIndent = LeadingWidth(lines[first]);
		for (size_t i = last + 1; i < lines.size(); i++) {
			const std::string current = Trim(lines[i]);
			if (!StartsWith(current, "//")
				|| LeadingWidth(lines[i]) <= declarationIndent) {
				break;
			}
			below.push_back(LineCommentText(current));
		}
	}

	declaration.comment = Join(above, "\n");
	if (!above.empty() && !below.empty())
		declaration.comment += "\n\n";
	declaration.comment += Join(below, "\n");
	return declaration;
}


std::vector<std::string>
SplitParameters(const std::string& declaration)
{
	std::vector<std::string> parameters;
	const size_t open = declaration.find('(');
	if (open == std::string::npos)
		return parameters;

	int depth = 0;
	std::string current;
	char quote = 0;
	for (size_t i = open + 1; i < declaration.size(); i++) {
		const char c = declaration[i];
		if (quote != 0) {
			current += c;
			if (c == '\\' && i + 1 < declaration.size())
				current += declaration[++i];
			else if (c == quote)
				quote = 0;
			continue;
		}
		if (c == '"' || c == '\'') {
			quote = c;
		} else if (c == '(' || c == '[' || c == '{' || c == '<') {
			depth++;
		} else if (c == ')' || c == ']' || c == '}' || c == '>') {
			if (depth == 0 && c == ')')
				break;
			if (depth > 0)
				depth--;
		} else if (c == ',' && depth == 0) {
			parameters.push_back(CollapseSpace(current));
			current.clear();
			continue;
		}
		current += c;
	}
	parameters.push_back(CollapseSpace(current));

	std::vector<std::string> result;
	for (const std::string& parameter : parameters) {
		if (!parameter.empty())
			result.push_back(parameter);
	}
	if (result.size() == 1 && result[0] == "void")
		result.clear();
	return result;
}


std::vector<std::string>
EnumeratorsOf(const std::vector<IndexedSymbol>& symbols,
	const std::string& enumName)
{
	std::vector<std::string> enumerators;
	if (enumName.empty())
		return enumerators;
	for (const IndexedSymbol& symbol : symbols) {
		if (symbol.kind == "enumerator"
			&& (symbol.scope == enumName
				|| EndsWith(symbol.scope, "::" + enumName))) {
			enumerators.push_back(symbol.name);
		}
	}
	return enumerators;
}


std::string
HaikuBookUrl(const IndexedSymbol& symbol)
{
	if (symbol.kind == "class" || symbol.kind == "struct") {
		const std::string name = symbol.scope.empty()
			? symbol.name : symbol.scope + "::" + symbol.name;
		return kHaikuBookBase + symbol.kind + DoxygenName(name) + ".html";
	}
	if (IsHaikuClassName(symbol.scope))
		return kHaikuBookBase + std::string("class")
			+ DoxygenName(symbol.scope) + ".html";

	const size_t slash = symbol.path.rfind('/');
	const std::string leaf = slash == std::string::npos
		? symbol.path : symbol.path.substr(slash + 1);
	return kHaikuBookBase + DoxygenName(leaf) + ".html";
}


std::string
BeBookUrl(const IndexedSymbol& symbol)
{
	std::string name;
	if ((symbol.kind == "class" || symbol.kind == "struct")
		&& symbol.scope.empty()) {
		name = symbol.name;
	} else if (symbol.scope.find("::") == std::string::npos)
		name = symbol.scope;

	if (!IsHaikuClassName(name))
		return std::string();
	return kBeBookBase + name + ".html";
}


// Public members and what is no member first, then protected, then
// private ones.
static int
AccessRank(const IndexedSymbol* symbol)
{
	if (symbol->access == "private")
		return 2;
	if (symbol->access == "protected")
		return 1;
	return 0;
}


// Whether the symbol is in a scope that the qualifier names.
static bool
InQualifiedScope(const IndexedSymbol& symbol, const std::string& qualifier)
{
	return !qualifier.empty() && (symbol.scope == qualifier
		|| EndsWith(symbol.scope, "::" + qualifier)
		|| LastScopePart(qualifier) == symbol.scope);
}


static void
CollectMatches(const std::vector<IndexedSymbol>* symbols,
	const SymbolReference& reference,
	std::vector<const IndexedSymbol*>& all,
	std::vector<const IndexedSymbol*>& qualified)
{
	if (symbols == nullptr)
		return;
	for (const IndexedSymbol& symbol : *symbols) {
		if (symbol.name != reference.name)
			continue;
		all.push_back(&symbol);
		if (InQualifiedScope(symbol, reference.qualifier))
			qualified.push_back(&symbol);
	}
}


// The enumerators of both symbol lists by the last part of their enum's
// name, so that a parameter's type is looked up once. Only named enums:
// the enumerators of an anonymous enum in a class have the class as their
// scope.
static void
AddEnumerators(const std::vector<IndexedSymbol>* symbols,
	const std::set<std::string>& enumNames,
	std::map<std::string, std::vector<std::string>>& enums)
{
	if (symbols == nullptr)
		return;
	for (const IndexedSymbol& symbol : *symbols) {
		if (symbol.kind != "enumerator" || symbol.scope.empty())
			continue;
		const std::string name = LastScopePart(symbol.scope);
		if (enumNames.count(name) > 0)
			enums[name].push_back(symbol.name);
	}
}


static void
AddEnumNames(const std::vector<IndexedSymbol>* symbols,
	std::set<std::string>& enumNames)
{
	if (symbols == nullptr)
		return;
	for (const IndexedSymbol& symbol : *symbols) {
		if (symbol.kind == "enum")
			enumNames.insert(symbol.name);
	}
}


// The enumerators of the first identifier of the parameter that names an
// enum, at most kMaxOptions.
static std::vector<std::string>
ParameterOptions(const std::string& parameter,
	const std::map<std::string, std::vector<std::string>>& enums)
{
	size_t i = 0;
	while (i < parameter.size()) {
		if (!IsIdentifierChar(parameter[i])) {
			i++;
			continue;
		}
		size_t end = i;
		while (end < parameter.size() && IsIdentifierChar(parameter[end]))
			end++;
		auto found = enums.find(parameter.substr(i, end - i));
		if (found != enums.end()) {
			std::vector<std::string> options = found->second;
			if (options.size() > kMaxOptions)
				options.resize(kMaxOptions);
			return options;
		}
		i = end;
	}
	return std::vector<std::string>();
}


// Whether the name occurs in the line as a whole word.
static bool
HasWord(const std::string& line, const std::string& name)
{
	size_t position = line.find(name);
	while (position != std::string::npos) {
		const size_t end = position + name.size();
		if ((position == 0 || !IsIdentifierChar(line[position - 1]))
			&& (end >= line.size() || !IsIdentifierChar(line[end]))) {
			return true;
		}
		position = line.find(name, position + 1);
	}
	return false;
}


QuickReferenceResult
FindQuickReference(const QuickReferenceRequest& request)
{
	QuickReferenceResult result;
	const SymbolReference& reference = request.reference;
	if (reference.name.empty())
		return result;

	std::vector<const IndexedSymbol*> projectAll;
	std::vector<const IndexedSymbol*> projectQualified;
	std::vector<const IndexedSymbol*> systemAll;
	std::vector<const IndexedSymbol*> systemQualified;
	CollectMatches(request.projectSymbols, reference, projectAll,
		projectQualified);
	CollectMatches(request.systemSymbols, reference, systemAll,
		systemQualified);

	// A scope written before the name wins wherever it is found; without
	// one the project comes before the Haiku headers.
	std::vector<const IndexedSymbol*>* matches = &projectAll;
	bool system = false;
	if (!projectQualified.empty())
		matches = &projectQualified;
	else if (!systemQualified.empty()) {
		matches = &systemQualified;
		system = true;
	} else if (projectAll.empty()) {
		matches = &systemAll;
		system = true;
	}
	std::stable_sort(matches->begin(), matches->end(),
		[](const IndexedSymbol* a, const IndexedSymbol* b) {
			return AccessRank(a) < AccessRank(b);
		});

	std::map<std::string, std::vector<std::string>> enums;
	if (!matches->empty()) {
		std::set<std::string> enumNames;
		AddEnumNames(request.projectSymbols, enumNames);
		AddEnumNames(request.systemSymbols, enumNames);
		AddEnumerators(request.projectSymbols, enumNames, enums);
		AddEnumerators(request.systemSymbols, enumNames, enums);
	}

	std::map<std::string, std::string> texts;
	auto fileText = [&](const std::string& path) -> const std::string& {
		auto found = texts.find(path);
		if (found != texts.end())
			return found->second;
		std::string text;
		if (!request.readFile || !request.readFile(path, text))
			text.clear();
		return texts[path] = text;
	};

	for (const IndexedSymbol* symbol : *matches) {
		if (result.entries.size() >= kMaxReferenceEntries) {
			result.moreEntries++;
			continue;
		}

		ReferenceEntry entry;
		entry.symbol = *symbol;
		entry.system = system;
		const std::string& directory = system
			? request.systemDirectory : request.projectDirectory;
		const std::string path = directory.empty()
			? symbol->path : directory + "/" + symbol->path;
		entry.declaration = ReadDeclaration(fileText(path), symbol->line,
			IsFunctionKind(symbol->kind));
		if (entry.declaration.text.empty())
			entry.declaration.text = symbol->name;
		for (const std::string& parameter : entry.declaration.parameters) {
			ReferenceParameter info;
			info.text = parameter;
			info.options = ParameterOptions(parameter, enums);
			entry.parameters.push_back(info);
		}
		if (system) {
			entry.haikuBookUrl = HaikuBookUrl(*symbol);
			entry.beBookUrl = BeBookUrl(*symbol);
		}
		result.entries.push_back(entry);
	}

	for (const std::string& document : request.documents) {
		const std::string path = request.projectDirectory.empty()
			? document : request.projectDirectory + "/" + document;
		const std::vector<std::string> lines = SplitLines(fileText(path));
		for (size_t i = 0; i < lines.size(); i++) {
			if (!HasWord(lines[i], reference.name))
				continue;
			if (result.documentMatches.size() >= kMaxDocumentMatches) {
				result.moreDocumentMatches++;
				continue;
			}
			DocumentMatch match;
			match.path = document;
			match.line = (int32_t)i + 1;
			match.text = Trim(lines[i]);
			if (match.text.size() > kMaxDocumentLineBytes) {
				// Not inside a UTF-8 sequence.
				size_t cut = kMaxDocumentLineBytes;
				while (cut > 0 && ((unsigned char)match.text[cut] & 0xc0)
						== 0x80) {
					cut--;
				}
				match.text = match.text.substr(0, cut) + "\xE2\x80\xA6";
			}
			result.documentMatches.push_back(match);
		}
	}
	return result;
}


std::string
EscapeMarkdown(const std::string& text)
{
	std::string result;
	for (size_t i = 0; i < text.size(); i++) {
		const char c = text[i];
		const bool special = c == '\\' || c == '`' || c == '*' || c == '_'
			|| c == '[' || c == ']' || c == '<' || c == '>' || c == '#'
			|| c == '|' || (c == '!' && i + 1 < text.size()
				&& text[i + 1] == '[');
		if (special)
			result += '\\';
		result += c;
	}
	return result;
}


} // namespace HiLo
