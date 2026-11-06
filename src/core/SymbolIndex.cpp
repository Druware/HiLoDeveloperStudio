/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "SymbolIndex.h"

#include <algorithm>
#include <fstream>
#include <sstream>

#include "SymbolScanner.h"
#include "SyntaxHighlighter.h"


namespace HiLo {


static const char* const kSourceExtensions[] = {
	".c", ".cc", ".cpp", ".cxx", ".h", ".hh", ".hpp", ".hxx"
};

// The ctags fields that name the enclosing scope as "<kind>:<name>".
static const char* const kScopeKeys[] = {
	"class", "struct", "union", "namespace", "enum", "function", "interface"
};


static char
LowerAscii(char c)
{
	return c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c;
}


static std::string
LowerAscii(const std::string& text)
{
	std::string lower(text);
	for (char& c : lower)
		c = LowerAscii(c);
	return lower;
}


static int
CompareIgnoringCase(const std::string& a, const std::string& b)
{
	size_t length = std::min(a.size(), b.size());
	for (size_t i = 0; i < length; i++) {
		char x = LowerAscii(a[i]);
		char y = LowerAscii(b[i]);
		if (x != y)
			return (unsigned char)x < (unsigned char)y ? -1 : 1;
	}
	if (a.size() == b.size())
		return 0;
	return a.size() < b.size() ? -1 : 1;
}


static bool
EndsWith(const std::string& text, const std::string& suffix)
{
	return text.size() >= suffix.size()
		&& text.compare(text.size() - suffix.size(), suffix.size(), suffix)
			== 0;
}


static std::vector<std::string>
SplitFields(const std::string& line)
{
	std::vector<std::string> fields;
	size_t start = 0;
	while (true) {
		size_t tab = line.find('\t', start);
		if (tab == std::string::npos) {
			fields.push_back(line.substr(start));
			return fields;
		}
		fields.push_back(line.substr(start, tab - start));
		start = tab + 1;
	}
}


// A positive decimal number that fits an int32_t.
static bool
ParseLineNumber(const std::string& text, int32_t& line)
{
	if (text.empty() || text.size() > 9)
		return false;

	int32_t value = 0;
	for (char c : text) {
		if (c < '0' || c > '9')
			return false;
		value = value * 10 + (c - '0');
	}
	if (value < 1)
		return false;

	line = value;
	return true;
}


// Exuberant Ctags prints single-letter kinds when it cannot print long ones.
static std::string
LongKindName(const std::string& kind)
{
	if (kind.size() != 1)
		return kind;

	switch (kind[0]) {
		case 'c':
			return "class";
		case 'd':
			return "macro";
		case 'e':
			return "enumerator";
		case 'f':
			return "function";
		case 'g':
			return "enum";
		case 'h':
			return "header";
		case 'l':
			return "local";
		case 'm':
			return "member";
		case 'n':
			return "namespace";
		case 'p':
			return "prototype";
		case 's':
			return "struct";
		case 't':
			return "typedef";
		case 'u':
			return "union";
		case 'v':
			return "variable";
		case 'x':
			return "externvar";
	}
	return kind;
}


static bool
IsScopeKey(const std::string& key)
{
	for (const char* scopeKey : kScopeKeys) {
		if (key == scopeKey)
			return true;
	}
	return false;
}


// Universal Ctags names anonymous enums, structs and unions and lambdas
// "__anon" followed by a hash.
static bool
IsAnonymousName(const std::string& name)
{
	return name.compare(0, 6, "__anon") == 0;
}


// The scope without its anonymous parts: "Outer::__anon1a2b::Inner" becomes
// "Outer::Inner".
static std::string
NamedScope(const std::string& scope)
{
	std::string named;
	size_t start = 0;
	while (start <= scope.size()) {
		size_t end = scope.find("::", start);
		if (end == std::string::npos)
			end = scope.size();
		std::string part = scope.substr(start, end - start);
		if (!part.empty() && !IsAnonymousName(part)) {
			if (!named.empty())
				named += "::";
			named += part;
		}
		start = end + 2;
	}
	return named;
}


static const char*
CtagsKindName(SymbolKind kind)
{
	switch (kind) {
		case SymbolKind::Function:
			return "function";
		case SymbolKind::Class:
			return "class";
		case SymbolKind::Struct:
			return "struct";
		case SymbolKind::Enum:
			return "enum";
		case SymbolKind::Namespace:
			return "namespace";
		case SymbolKind::Macro:
			return "macro";
		case SymbolKind::Heading:
			return "heading";
	}
	return "function";
}


std::vector<std::string>
SymbolSourceFiles(const std::vector<std::string>& relativePaths)
{
	std::vector<std::string> files;
	for (const std::string& path : relativePaths) {
		size_t slash = path.rfind('/');
		std::string name = slash == std::string::npos
			? path : path.substr(slash + 1);
		size_t dot = name.rfind('.');
		if (dot == std::string::npos)
			continue;

		std::string extension = name.substr(dot);
		for (const char* sourceExtension : kSourceExtensions) {
			if (extension == sourceExtension) {
				files.push_back(path);
				break;
			}
		}
	}
	return files;
}


Command
CtagsCommand(const std::string& projectDirectory,
	const std::vector<std::string>& relativePaths)
{
	Command command;
	command.workingDirectory = projectDirectory;
	command.arguments = { "ctags", "-n", "--fields=+nKa", "--sort=no", "-f",
		"-" };
	command.arguments.insert(command.arguments.end(), relativePaths.begin(),
		relativePaths.end());
	return command;
}


Command
HeaderCtagsCommand(const std::string& headersDirectory,
	const std::string& outputPath)
{
	Command command;
	command.workingDirectory = headersDirectory;
	command.arguments = { "ctags", "-R", "-n", "--fields=+nKSa",
		"--kinds-C++=+p", "--sort=no", "--languages=C++",
		"--langmap=C++:+.h", "-f", outputPath, "." };
	return command;
}


bool
ParseCtagsLine(const std::string& line, IndexedSymbol& symbol)
{
	std::string text = line;
	while (!text.empty() && (text.back() == '\r' || text.back() == '\n'))
		text.pop_back();
	if (text.empty() || text.compare(0, 6, "!_TAG_") == 0)
		return false;

	std::vector<std::string> fields = SplitFields(text);
	if (fields.size() < 3 || fields[0].empty() || fields[1].empty())
		return false;

	// A search pattern may contain tabs: the ex command runs up to the
	// field that ends with ;". Without one (--format=1) it is the rest.
	std::string exCommand = fields[2];
	size_t next = 3;
	while (!EndsWith(exCommand, ";\"") && next < fields.size())
		exCommand += "\t" + fields[next++];
	if (EndsWith(exCommand, ";\""))
		exCommand.erase(exCommand.size() - 2);

	std::string kind;
	std::string scope;
	std::string access;
	int32_t lineNumber = 0;
	bool hasLine = false;
	for (size_t i = next; i < fields.size(); i++) {
		const std::string& field = fields[i];
		if (field.empty())
			continue;

		size_t colon = field.find(':');
		if (colon == std::string::npos) {
			kind = field;
			continue;
		}

		std::string key = field.substr(0, colon);
		std::string value = field.substr(colon + 1);
		if (key == "kind")
			kind = value;
		else if (key == "line")
			hasLine = ParseLineNumber(value, lineNumber);
		else if (key == "access")
			access = value;
		else if (IsScopeKey(key))
			scope = value;
		else if (key == "scope") {
			size_t scopeColon = value.find(':');
			scope = scopeColon == std::string::npos
				? value : value.substr(scopeColon + 1);
		}
	}

	if (!hasLine && !ParseLineNumber(exCommand, lineNumber))
		return false;

	symbol.name = fields[0];
	symbol.kind = LongKindName(kind);
	symbol.scope = NamedScope(scope);
	symbol.path = fields[1];
	symbol.line = lineNumber;
	symbol.access = access;
	return true;
}


std::vector<IndexedSymbol>
ParseCtagsOutput(const std::string& output)
{
	std::vector<IndexedSymbol> symbols;
	std::istringstream stream(output);
	std::string line;
	while (std::getline(stream, line)) {
		IndexedSymbol symbol;
		if (!ParseCtagsLine(line, symbol))
			continue;
		if (symbol.kind == "header" || symbol.kind == "local"
			|| IsAnonymousName(symbol.name)) {
			continue;
		}
		symbols.push_back(symbol);
	}
	return symbols;
}


std::vector<IndexedSymbol>
ScanFilesForSymbols(const std::string& directory,
	const std::vector<std::string>& relativePaths)
{
	std::vector<IndexedSymbol> symbols;
	for (const std::string& path : relativePaths) {
		std::string fullPath = directory.empty()
			? path : directory + "/" + path;
		std::ifstream file(fullPath, std::ios::binary);
		if (!file.is_open())
			continue;

		std::ostringstream text;
		text << file.rdbuf();
		if (file.bad())
			continue;

		SourceLanguage language = SourceLanguageForPath(path);
		if (language == SourceLanguage::None)
			language = SourceLanguage::CPlusPlus;

		for (const Symbol& found : ScanSymbols(text.str(), language)) {
			IndexedSymbol symbol;
			symbol.name = found.name;
			symbol.kind = CtagsKindName(found.kind);
			symbol.path = path;
			symbol.line = found.line + 1;
			symbols.push_back(symbol);
		}
	}
	return symbols;
}


std::vector<IndexedSymbol>
FilterSymbols(const std::vector<IndexedSymbol>& symbols,
	const std::string& query)
{
	if (query.empty())
		return symbols;

	std::string lowerQuery = LowerAscii(query);
	std::vector<IndexedSymbol> matches;
	for (const IndexedSymbol& symbol : symbols) {
		std::string qualified = symbol.scope.empty()
			? symbol.name : symbol.scope + "::" + symbol.name;
		if (LowerAscii(qualified).find(lowerQuery) != std::string::npos)
			matches.push_back(symbol);
	}
	return matches;
}


void
SortSymbols(std::vector<IndexedSymbol>& symbols)
{
	std::stable_sort(symbols.begin(), symbols.end(),
		[](const IndexedSymbol& a, const IndexedSymbol& b) {
			int order = CompareIgnoringCase(a.name, b.name);
			if (order != 0)
				return order < 0;
			if (a.path != b.path)
				return a.path < b.path;
			return a.line < b.line;
		});
}


static bool
IsContainerKind(const std::string& kind)
{
	return kind == "class" || kind == "struct" || kind == "union"
		|| kind == "namespace" || kind == "enum";
}


static bool
IsContainer(const SymbolNode& node)
{
	return !node.hasSymbol || IsContainerKind(node.symbol.kind);
}


// The scope's components: "Outer::Inner" -> {"Outer", "Inner"}, without
// empty ones.
static std::vector<std::string>
ScopeComponents(const std::string& scope)
{
	std::vector<std::string> components;
	size_t start = 0;
	while (start <= scope.size()) {
		size_t end = scope.find("::", start);
		if (end == std::string::npos)
			end = scope.size();
		if (end > start)
			components.push_back(scope.substr(start, end - start));
		start = end + 2;
	}
	return components;
}


// Children first, so that a scope without a symbol goes where its first
// child goes.
static void
SortNodes(std::vector<SymbolNode>& nodes)
{
	for (SymbolNode& node : nodes) {
		SortNodes(node.children);
		if (!node.hasSymbol && !node.children.empty()) {
			node.path = node.children.front().path;
			node.line = node.children.front().line;
		}
	}
	std::stable_sort(nodes.begin(), nodes.end(),
		[](const SymbolNode& a, const SymbolNode& b) {
			int order = CompareIgnoringCase(a.name, b.name);
			if (order != 0)
				return order < 0;
			if (a.path != b.path)
				return a.path < b.path;
			return a.line < b.line;
		});
}


std::vector<SymbolNode>
BuildSymbolOutline(const std::vector<IndexedSymbol>& symbols)
{
	// In file order, so that a container mostly comes before its members
	// and the first definition of a scope is the one kept.
	std::vector<IndexedSymbol> ordered = symbols;
	std::stable_sort(ordered.begin(), ordered.end(),
		[](const IndexedSymbol& a, const IndexedSymbol& b) {
			if (a.path != b.path)
				return a.path < b.path;
			return a.line < b.line;
		});

	std::vector<SymbolNode> outline;
	for (const IndexedSymbol& symbol : ordered) {
		// Only the level being added to is changed, so the pointer to it
		// stays valid.
		std::vector<SymbolNode>* level = &outline;
		for (const std::string& component : ScopeComponents(symbol.scope)) {
			SymbolNode* scope = nullptr;
			for (SymbolNode& node : *level) {
				if (node.name == component && IsContainer(node)) {
					scope = &node;
					break;
				}
			}
			if (scope == nullptr) {
				SymbolNode node;
				node.name = component;
				level->push_back(node);
				scope = &level->back();
			}
			level = &scope->children;
		}

		// A container joins the scope node of its name, so that a
		// namespace or class met again in another file stays one node.
		SymbolNode* existing = nullptr;
		if (IsContainerKind(symbol.kind)) {
			for (SymbolNode& node : *level) {
				if (node.name == symbol.name && IsContainer(node)) {
					existing = &node;
					break;
				}
			}
		}
		if (existing == nullptr) {
			level->push_back(SymbolNode());
			existing = &level->back();
			existing->name = symbol.name;
		}
		if (!existing->hasSymbol) {
			existing->hasSymbol = true;
			existing->symbol = symbol;
			existing->path = symbol.path;
			existing->line = symbol.line;
		}
	}

	SortNodes(outline);
	return outline;
}


} // namespace HiLo
