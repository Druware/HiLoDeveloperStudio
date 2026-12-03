/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef LSP_SEMANTIC_TOKENS_H
#define LSP_SEMANTIC_TOKENS_H


#include <cstdint>
#include <string>
#include <vector>

#include "LspProtocol.h"
#include "SyntaxHighlighter.h"


namespace HiLo {


// The editor's kind for a token type of a server's legend: Function for
// function and method; Type for class, struct, enum, interface, type,
// typeParameter, concept and namespace; Member for property, enumMember
// and event; Parameter; Preprocessor for macro; Comment for comment (clangd
// gives code that the preprocessor leaves out as comment); Keyword for
// keyword and modifier; String for string and regexp; Number. Plain for
// every other type, such as variable, operator, bracket, label and unknown,
// which the built-in scanner keeps colouring.
TokenKind		TokenKindForSemanticType(const std::string& type);

// The tokens of a "textDocument/semanticTokens/full" result (data, five
// numbers per token, positions relative to the token before) for text,
// whose lines end at '\n' and whose characters count in encoding, with
// tokenTypes the server's legend. Only tokens of a kind other than Plain
// are returned, with byte offsets into text, in order. A token is cut at
// the end of its line; one beyond the text, of an unknown type, empty, or
// overlapping the token before is left out.
std::vector<Token>	DecodeSemanticTokens(const std::vector<uint32_t>& data,
					const std::vector<std::string>& tokenTypes,
					const std::string& text, LspPositionEncoding encoding);

// The scanner's tokens of a whole text (base, as
// SyntaxHighlighter::Highlight() gives them: each runs to the next one's
// offset) with the semantic tokens laid over them: the result runs the
// same way, starts at 0, covers textLength bytes and never has two
// neighbours of the same kind. The overlay must be in order and must not
// overlap, as DecodeSemanticTokens() gives it; what lies beyond textLength
// is cut.
std::vector<Token>	OverlayTokens(const std::vector<Token>& base,
					const std::vector<Token>& overlay, int32_t textLength);


} // namespace HiLo


#endif // LSP_SEMANTIC_TOKENS_H
