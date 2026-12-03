/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "SyntaxTheme.h"

#include <InterfaceDefs.h>
#include <string.h>

#include <mutex>


static const uint8 kCurrentLineAlpha = 14;
static const uint8 kColumnMarkerAlpha = 40;

static std::mutex sPreferencesLock;
static HiLo::EditorPreferences sPreferences;
static const uint8 kExecutionLineAlpha = 60;

// Indexed by HiLo::TokenKind; the Plain entry is unused because plain
// text takes the document text colour.
static const rgb_color kLightPalette[] = {
	{ 0, 0, 0, 255 },
	{ 155, 35, 147, 255 },
	{ 28, 110, 120, 255 },
	{ 120, 73, 42, 255 },
	{ 93, 108, 121, 255 },
	{ 196, 26, 22, 255 },
	{ 28, 0, 207, 255 },
	{ 15, 104, 160, 255 },
	{ 109, 38, 160, 255 },
	{ 100, 56, 32, 255 },
	{ 14, 14, 255, 255 },
	{ 120, 120, 120, 255 },
	{ 0, 102, 90, 255 },
	{ 50, 109, 116, 255 },
	{ 50, 109, 116, 255 },
	{ 77, 92, 140, 255 }
};

static const rgb_color kDarkPalette[] = {
	{ 0, 0, 0, 255 },
	{ 252, 95, 163, 255 },
	{ 93, 215, 255, 255 },
	{ 253, 143, 63, 255 },
	{ 108, 121, 134, 255 },
	{ 252, 106, 93, 255 },
	{ 208, 191, 105, 255 },
	{ 65, 161, 192, 255 },
	{ 161, 103, 230, 255 },
	{ 231, 160, 110, 255 },
	{ 84, 130, 255, 255 },
	{ 140, 150, 160, 255 },
	{ 103, 213, 170, 255 },
	{ 103, 183, 164, 255 },
	{ 103, 183, 164, 255 },
	{ 166, 178, 221, 255 }
};

static const size_t kPaletteSize
	= sizeof(kLightPalette) / sizeof(kLightPalette[0]);
static_assert(kPaletteSize == size_t(HiLo::TokenKind::Parameter) + 1
	&& sizeof(kDarkPalette) == sizeof(kLightPalette),
	"the palettes must have one entry per token kind");


/*static*/ void
SyntaxTheme::SetEditorPreferences(const HiLo::EditorPreferences& preferences)
{
	std::lock_guard<std::mutex> lock(sPreferencesLock);
	sPreferences = HiLo::SanitizedEditorPreferences(preferences);
}


/*static*/ HiLo::EditorPreferences
SyntaxTheme::EditorPreferences()
{
	std::lock_guard<std::mutex> lock(sPreferencesLock);
	return sPreferences;
}


/*static*/ BFont
SyntaxTheme::EditorFont()
{
	return FontFor(EditorPreferences());
}


// Without a style, the family's "Regular" one, or else its first.
/*static*/ BFont
SyntaxTheme::FontFor(const HiLo::EditorPreferences& preferences)
{
	BFont font(be_fixed_font);
	if (!preferences.fontFamily.empty()) {
		font_family family;
		strlcpy(family, preferences.fontFamily.c_str(), sizeof(family));
		font_style style;
		if (!preferences.fontStyle.empty())
			strlcpy(style, preferences.fontStyle.c_str(), sizeof(style));
		else {
			style[0] = '\0';
			const int32 count = count_font_styles(family);
			for (int32 i = 0; i < count; i++) {
				font_style candidate;
				if (get_font_style(family, i, &candidate) != B_OK)
					continue;
				if (style[0] == '\0' || strcmp(candidate, "Regular") == 0)
					strlcpy(style, candidate, sizeof(style));
			}
		}
		BFont chosen(font);
		if (style[0] != '\0'
			&& chosen.SetFamilyAndStyle(family, style) == B_OK) {
			font = chosen;
		}
	}
	if (preferences.fontSize > 0)
		font.SetSize(preferences.fontSize);
	return font;
}


/*static*/ rgb_color
SyntaxTheme::ColorFor(HiLo::TokenKind kind)
{
	size_t index = static_cast<size_t>(kind);
	if (kind == HiLo::TokenKind::Plain || index >= kPaletteSize)
		return ui_color(B_DOCUMENT_TEXT_COLOR);

	return _IsDarkDocument() ? kDarkPalette[index] : kLightPalette[index];
}


/*static*/ rgb_color
SyntaxTheme::CurrentLineColor()
{
	rgb_color color = ui_color(B_DOCUMENT_TEXT_COLOR);
	color.alpha = kCurrentLineAlpha;
	return color;
}


/*static*/ rgb_color
SyntaxTheme::ColumnMarkerColor()
{
	rgb_color color = ui_color(B_DOCUMENT_TEXT_COLOR);
	color.alpha = kColumnMarkerAlpha;
	return color;
}


/*static*/ rgb_color
SyntaxTheme::GutterBackground()
{
	return ui_color(B_PANEL_BACKGROUND_COLOR);
}


/*static*/ rgb_color
SyntaxTheme::GutterTextColor()
{
	return mix_color(ui_color(B_PANEL_TEXT_COLOR), GutterBackground(), 128);
}


/*static*/ rgb_color
SyntaxTheme::GutterCurrentLineTextColor()
{
	return ui_color(B_PANEL_TEXT_COLOR);
}


/*static*/ rgb_color
SyntaxTheme::AnnotationColor(HiLo::Severity severity)
{
	switch (severity) {
		case HiLo::Severity::Warning:
			return make_color(221, 170, 29);
		case HiLo::Severity::Note:
			return make_color(96, 130, 180);
		case HiLo::Severity::Error:
			break;
	}
	return make_color(222, 48, 48);
}


/*static*/ rgb_color
SyntaxTheme::BreakpointColor()
{
	return make_color(28, 110, 220);
}


/*static*/ rgb_color
SyntaxTheme::ExecutionMarkerColor()
{
	return make_color(46, 160, 67);
}


/*static*/ rgb_color
SyntaxTheme::ExecutionLineColor()
{
	return make_color(46, 160, 67, kExecutionLineAlpha);
}


// The Changes view's tints, after Xcode's: pale on a light document, deep
// on a dark one, so that the document text colour stays readable on them.
/*static*/ rgb_color
SyntaxTheme::DiffAddedBackground()
{
	return _IsDarkDocument() ? make_color(30, 70, 40)
		: make_color(223, 245, 225);
}


/*static*/ rgb_color
SyntaxTheme::DiffRemovedBackground()
{
	return _IsDarkDocument() ? make_color(90, 35, 40)
		: make_color(252, 228, 228);
}


/*static*/ rgb_color
SyntaxTheme::DiffHunkBackground()
{
	return _IsDarkDocument() ? make_color(40, 50, 75)
		: make_color(232, 238, 250);
}


/*static*/ rgb_color
SyntaxTheme::DiffHunkTextColor()
{
	return _IsDarkDocument() ? make_color(150, 170, 230)
		: make_color(60, 80, 140);
}


/*static*/ rgb_color
SyntaxTheme::DiffLineNumberColor()
{
	return mix_color(ui_color(B_DOCUMENT_TEXT_COLOR),
		ui_color(B_DOCUMENT_BACKGROUND_COLOR), 128);
}


// Mid-tone green and blue: they stand out on a light and on a dark panel
// background, which the gutter uses.
/*static*/ rgb_color
SyntaxTheme::ChangeBarColor(HiLo::LineChangeKind kind)
{
	if (kind == HiLo::LineChangeKind::Modified)
		return make_color(60, 130, 230);
	return make_color(50, 170, 80);
}


// Relative luminance of the document background, with the sRGB weights on
// the gamma-encoded components (an approximation that is enough to choose
// between two palettes).
/*static*/ bool
SyntaxTheme::_IsDarkDocument()
{
	rgb_color background = ui_color(B_DOCUMENT_BACKGROUND_COLOR);
	float luminance = (0.2126f * background.red + 0.7152f * background.green
		+ 0.0722f * background.blue) / 255.0f;
	return luminance < 0.5f;
}
