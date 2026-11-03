/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef SYNTAX_THEME_H
#define SYNTAX_THEME_H


#include <GraphicsDefs.h>

#include "Diagnostic.h"
#include "LineDiff.h"
#include "SyntaxHighlighter.h"


// The colours of the source editor: Xcode-like palettes, a dark one when the
// document background is dark. Every kind uses be_fixed_font.
class SyntaxTheme {
public:
	static	rgb_color			ColorFor(HaikuCode::TokenKind kind);

	static	rgb_color			CurrentLineColor();
									// Translucent, for B_OP_ALPHA.
	static	rgb_color			GutterBackground();
	static	rgb_color			GutterTextColor();
	static	rgb_color			GutterCurrentLineTextColor();
	static	rgb_color			AnnotationColor(
									HaikuCode::Severity severity);
	static	rgb_color			BreakpointColor();
	static	rgb_color			ExecutionMarkerColor();
	static	rgb_color			ExecutionLineColor();
									// Translucent, for B_OP_ALPHA.
	static	rgb_color			DiffAddedBackground();
	static	rgb_color			DiffRemovedBackground();
	static	rgb_color			DiffHunkBackground();
	static	rgb_color			DiffHunkTextColor();
	static	rgb_color			DiffLineNumberColor();
	static	rgb_color			ChangeBarColor(
									HaikuCode::LineChangeKind kind);

private:
	static	bool				_IsDarkDocument();
};


#endif	// SYNTAX_THEME_H
