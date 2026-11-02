/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef SYMBOL_INDEX_H
#define SYMBOL_INDEX_H


#include <cstdint>
#include <string>
#include <vector>

#include "BuildPlanner.h"


namespace HaikuCode {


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
};


// The C and C++ files among the paths (.c .cc .cpp .cxx .h .hh .hpp .hxx),
// in order.
std::vector<std::string> SymbolSourceFiles(
					const std::vector<std::string>& relativePaths);

// {projectDirectory, {"ctags", "-n", "--fields=+nK", "--sort=no", "-f", "-",
// paths...}}
Command			CtagsCommand(const std::string& projectDirectory,
					const std::vector<std::string>& relativePaths);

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


} // namespace HaikuCode


#endif // SYMBOL_INDEX_H
