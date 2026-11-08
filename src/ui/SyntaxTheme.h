/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef SYNTAX_THEME_H
#define SYNTAX_THEME_H


#include <Font.h>
#include <GraphicsDefs.h>

#include "Diagnostic.h"
#include "EditorPreferences.h"
#include "LineDiff.h"
#include "SyntaxHighlighter.h"


// The colours of the source editor: Xcode-like palettes, a dark one when the
// document background is dark. Every kind uses EditorFont(). The editor
// preferences are kept here for the whole application; any thread may read
// and set them.
class SyntaxTheme {
public:
	static	void				SetEditorPreferences(
									const HiLo::EditorPreferences&
										preferences);
									// Open editors take them up with
									// SourceTextView::ApplyEditorFont().
	static	HiLo::EditorPreferences EditorPreferences();
	static	BFont				EditorFont();
									// FontFor(EditorPreferences()).
	static	BFont				FontFor(
									const HiLo::EditorPreferences&
										preferences);
									// be_fixed_font in the family, style
									// and size of the preferences, where
									// the system has them.

	static	rgb_color			ColorFor(HiLo::TokenKind kind);

	static	rgb_color			CurrentLineColor();
									// Translucent, for B_OP_ALPHA.
	static	rgb_color			ColumnMarkerColor();
									// Translucent, for B_OP_ALPHA.
	static	rgb_color			GutterBackground();
	static	rgb_color			GutterTextColor();
	static	rgb_color			GutterCurrentLineTextColor();
	static	rgb_color			AnnotationColor(
									HiLo::Severity severity);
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
									HiLo::LineChangeKind kind);

private:
	static	bool				_IsDarkDocument();
};


#endif	// SYNTAX_THEME_H
