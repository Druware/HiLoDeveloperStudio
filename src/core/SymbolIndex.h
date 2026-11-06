/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef SYMBOL_INDEX_H
#define SYMBOL_INDEX_H


#include <cstdint>
#include <string>
#include <vector>

#include "BuildPlanner.h"


namespace HiLo {


// The project-wide index of the Symbols navigator: ctags output parsing,
// with SymbolScanner as the fallback when ctags is not installed.


struct IndexedSymbol {
	std::string		name;
	std::string		kind;
		// The ctags long kind name: "function", "class", "struct",
		// "member", "enum", "enumerator", "macro", "namespace",
		// "typedef", "union", "variable", ...
	std::string		scope;
		// The enclosing scope such as "Outer::Inner", or empty.
	std::string		path;
		// Project-relative, as given to ctags.
	int32_t			line;
		// 1-based.
	std::string		access;
		// A class member's "public", "protected" or "private"; empty for
		// what is no member or when ctags did not say.
};


// The C and C++ files among the paths (.c .cc .cpp .cxx .h .hh .hpp .hxx),
// in order.
std::vector<std::string> SymbolSourceFiles(
					const std::vector<std::string>& relativePaths);

// {projectDirectory, {"ctags", "-n", "--fields=+nKa", "--sort=no", "-f", "-",
// paths...}}
Command			CtagsCommand(const std::string& projectDirectory,
					const std::vector<std::string>& relativePaths);

// {headersDirectory, {"ctags", "-R", "-n", "--fields=+nKSa",
// "--kinds-C++=+p", "--sort=no", "--languages=C++", "--langmap=C++:+.h",
// "-f", outputPath, "."}}: every header below the directory as C++, with
// the prototypes, which headers mostly hold, written to outputPath; the
// paths in it are relative to the directory.
Command			HeaderCtagsCommand(const std::string& headersDirectory,
					const std::string& outputPath);

// One line of ctags output; false for pseudo-tags, blank or malformed lines
// and for a line without a usable line number. The anonymous parts
// ("__anon...") are removed from the scope.
bool			ParseCtagsLine(const std::string& line,
					IndexedSymbol& symbol);

// Every parsable line, dropping the kinds "header" and "local" and the
// anonymous enums, structs, unions and lambdas ("__anon...").
std::vector<IndexedSymbol> ParseCtagsOutput(const std::string& output);

// The fallback when ctags is absent: SymbolScanner over each file read from
// "directory/relativePath" (unreadable files are skipped), the kinds mapped
// to the ctags names, the scope empty. A path of no known language is
// scanned as C++.
std::vector<IndexedSymbol> ScanFilesForSymbols(const std::string& directory,
					const std::vector<std::string>& relativePaths);

// The symbols whose qualified name "scope::name" contains the query,
// ignoring ASCII case; an empty query keeps everything.
std::vector<IndexedSymbol> FilterSymbols(
					const std::vector<IndexedSymbol>& symbols,
					const std::string& query);

// Sorts by name ignoring ASCII case, then by path, then by line.
void			SortSymbols(std::vector<IndexedSymbol>& symbols);


// A node of the Symbols navigator's outline.
struct SymbolNode {
	std::string		name;
		// The last component of the qualified name.
	bool			hasSymbol = false;
		// False for a scope that is not among the symbols, such as the
		// class of member functions whose class definition is not scanned.
	IndexedSymbol	symbol;
		// When hasSymbol is set; for a scope defined in several places, as
		// a namespace is, the first in path and line order.
	std::string		path;
	int32_t			line = 0;
		// Where the node goes to: its symbol's, or for a scope without one
		// its first child's.
	std::vector<SymbolNode> children;
		// In name order.
};


// The symbols of the whole project nested by scope, whatever file they are
// in: a symbol goes under the node of its scope ("Outer::Inner", split at
// "::"), which is looked up component by component among the containers
// (class, struct, union, namespace and enum nodes, and scopes without a
// symbol); a scope that is not there is added without a symbol, and a
// container symbol of that name later gives it its symbol, so that a
// namespace or class spread over several files is one node. Nodes are
// sorted by name ignoring ASCII case, then by path and line.
std::vector<SymbolNode> BuildSymbolOutline(
					const std::vector<IndexedSymbol>& symbols);


} // namespace HiLo


#endif // SYMBOL_INDEX_H
