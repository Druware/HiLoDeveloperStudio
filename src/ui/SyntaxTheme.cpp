/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "SyntaxTheme.h"

#include <InterfaceDefs.h>


/*static*/ rgb_color
SyntaxTheme::ColorFor(HaikuCode::TokenKind kind)
{
	switch (kind) {
		case HaikuCode::TokenKind::Keyword:
			return make_color(155, 35, 147);
		case HaikuCode::TokenKind::Type:
			return make_color(28, 110, 120);
		case HaikuCode::TokenKind::Preprocessor:
			return make_color(120, 73, 42);
		case HaikuCode::TokenKind::Comment:
			return make_color(93, 108, 121);
		case HaikuCode::TokenKind::String:
			return make_color(196, 26, 22);
		case HaikuCode::TokenKind::Number:
			return make_color(28, 0, 207);
		case HaikuCode::TokenKind::Plain:
			break;
	}
	return ui_color(B_DOCUMENT_TEXT_COLOR);
}
