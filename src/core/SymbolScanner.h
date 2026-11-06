/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef SYMBOL_SCANNER_H
#define SYMBOL_SCANNER_H


#include <cstdint>
#include <string>
#include <vector>

#include "SyntaxHighlighter.h"


namespace HiLo {


enum class SymbolKind {
	Function,
	Class,
	Struct,
	Enum,
	Namespace,
	Macro,
	Heading
};


struct Symbol {
	std::string		name;
	int32_t			line;
	int32_t			offset;
	SymbolKind		kind;
	int32_t			level = 0;
							// 1 to 6 for a Markdown heading, else 0.
};


// Finds the definitions shown in the editor's jump bar, sorted by line.
// This is a best-effort heuristic outline, not a parser: it prefers missing
// a definition to reporting something that is not one. For Markdown it
// returns the ATX and setext headings outside fenced code blocks, as the
// highlighter colours them; a setext heading is named after the last line
// of its paragraph.
std::vector<Symbol>	ScanSymbols(const std::string& text,
						SourceLanguage language);


} // namespace HiLo


#endif // SYMBOL_SCANNER_H
