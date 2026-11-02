/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef SYMBOL_SCANNER_H
#define SYMBOL_SCANNER_H


#include <cstdint>
#include <string>
#include <vector>

#include "SyntaxHighlighter.h"


namespace HaikuCode {


enum class SymbolKind {
	Function,
	Class,
	Struct,
	Enum,
	Namespace,
	Macro
};


struct Symbol {
	std::string		name;
	int32_t			line;
	int32_t			offset;
	SymbolKind		kind;
};


// Finds the definitions shown in the editor's jump bar, sorted by line.
// This is a best-effort heuristic outline, not a parser: it prefers missing
// a definition to reporting something that is not one.
std::vector<Symbol>	ScanSymbols(const std::string& text,
						SourceLanguage language);


} // namespace HaikuCode


#endif // SYMBOL_SCANNER_H
