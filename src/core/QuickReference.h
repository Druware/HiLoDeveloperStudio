/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef QUICK_REFERENCE_H
#define QUICK_REFERENCE_H


#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "SymbolIndex.h"


namespace HiLo {


// The Inspector's Quick Reference: what can be gathered about the name at
// the editor's caret, from the project's symbols, the Haiku headers and the
// project's documents. The window turns the result into Markdown.


struct SymbolReference {
	std::string		name;
	std::string		qualifier;
		// The scope written before the name: "BWindow" in
		// "BWindow::SetTitle", "A::B" in "A::B::f"; else empty.

	bool			operator==(const SymbolReference& other) const;
};

// The identifier around the byte offset of the text (the caret just after
// one counts), with the "::" qualifier written before it. The name is
// empty when there is none, for a number and for a C++ keyword.
SymbolReference	ReferenceAt(const std::string& text, size_t offset);


struct Declaration {
	std::string		text;
		// As written, white space collapsed: a function from its return
		// type to the ';' or '{' that ends it; anything else its line,
		// without a trailing comment, ',' or ';'.
	std::vector<std::string> parameters;
		// A function's, as SplitParameters() gives them.
	std::string		comment;
		// The comment right above it, then the comment lines right below it
		// that are indented further (the style of Haiku's and HiLo's
		// headers), without the comment markers, lines joined with '\n'.
};

// The declaration at the 1-based line of the text; empty for a line that
// is not there. A function's may span lines, and its return type may stand
// alone on the line before (Haiku's style for definitions).
Declaration		ReadDeclaration(const std::string& text, int32_t line,
					bool function);

// The top-level parameters in the first parentheses of the declaration,
// trimmed, defaults included; none for "()" and "(void)". Commas inside
// parentheses, brackets, braces and template arguments do not split.
std::vector<std::string> SplitParameters(const std::string& declaration);

// The enumerators of the enum named enumName (its scope, or the last part
// of it) among the symbols, in order.
std::vector<std::string> EnumeratorsOf(
					const std::vector<IndexedSymbol>& symbols,
					const std::string& enumName);

// The Haiku Book's page of a symbol of the Haiku headers: its class's or
// struct's when it is one or is in one, else its header's. Haiku documents
// most, but not all, of its headers.
std::string		HaikuBookUrl(const IndexedSymbol& symbol);

// The Be Book's (the BeOS documentation's) page of a class whose name
// starts with B, which the symbol is or is in; empty otherwise.
std::string		BeBookUrl(const IndexedSymbol& symbol);


struct ReferenceParameter {
	std::string		text;
	std::vector<std::string> options;
		// The enumerators of an enum its type names.
};


struct ReferenceEntry {
	IndexedSymbol	symbol;
	bool			system = false;
		// From the Haiku headers; symbol.path is relative to their
		// directory, else to the project's.
	Declaration		declaration;
	std::vector<ReferenceParameter> parameters;
	std::string		haikuBookUrl;
	std::string		beBookUrl;
		// Only for the Haiku headers.
};


struct DocumentMatch {
	std::string		path;
		// Project-relative.
	int32_t			line = 0;
	std::string		text;
		// The line, trimmed and cut to about 160 bytes.
};


struct QuickReferenceRequest {
	SymbolReference	reference;
	const std::vector<IndexedSymbol>* projectSymbols = nullptr;
	std::string		projectDirectory;
	const std::vector<IndexedSymbol>* systemSymbols = nullptr;
	std::string		systemDirectory;
		// The Haiku headers' directory; their symbols' paths are relative
		// to it.
	std::vector<std::string> documents;
		// The project's documents to search, project-relative.
	std::function<bool(const std::string& path, std::string& text)>
					readFile;
		// Reads a file by its absolute path.
};


struct QuickReferenceResult {
	std::vector<ReferenceEntry> entries;
	size_t			moreEntries = 0;
		// Matches left out beyond kMaxReferenceEntries.
	std::vector<DocumentMatch> documentMatches;
	size_t			moreDocumentMatches = 0;
};


const size_t	kMaxReferenceEntries = 6;
const size_t	kMaxDocumentMatches = 8;


// The project's symbols of that name, else the Haiku headers'; with a
// qualifier, those in a scope it names first, and only those when there
// are any. Public members and what is no member come before protected and
// then private members, so that the limit drops those. Each with its
// declaration, read from its file, and its
// parameters with the options of enum types (from both symbol lists).
// Then the lines of the project's documents that hold the name as a whole
// word. Nothing for an empty name.
QuickReferenceResult FindQuickReference(const QuickReferenceRequest& request);

// The text with the characters that Markdown would take for formatting
// (\ ` * _ [ ] < > # | and ! before [) escaped with a backslash.
std::string		EscapeMarkdown(const std::string& text);


} // namespace HiLo


#endif // QUICK_REFERENCE_H
