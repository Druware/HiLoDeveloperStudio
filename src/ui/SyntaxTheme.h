/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef SYNTAX_THEME_H
#define SYNTAX_THEME_H


#include <GraphicsDefs.h>

#include "SyntaxHighlighter.h"


// The colours of the source editor: an Xcode-like light palette. Every kind
// uses be_fixed_font.
class SyntaxTheme {
public:
	static	rgb_color			ColorFor(HaikuCode::TokenKind kind);
};


#endif	// SYNTAX_THEME_H
