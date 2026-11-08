/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "EditorPreferences.h"

#include <algorithm>


namespace HiLo {


bool
EditorPreferences::operator==(const EditorPreferences& other) const
{
	return fontFamily == other.fontFamily && fontStyle == other.fontStyle
		&& fontSize == other.fontSize
		&& showColumnMarker == other.showColumnMarker
		&& columnMarker == other.columnMarker
		&& highlightCurrentLine == other.highlightCurrentLine;
}


bool
EditorPreferences::operator!=(const EditorPreferences& other) const
{
	return !(*this == other);
}


EditorPreferences
SanitizedEditorPreferences(const EditorPreferences& preferences)
{
	EditorPreferences result = preferences;
	result.columnMarker = std::min(std::max(result.columnMarker,
		kMinColumnMarker), kMaxColumnMarker);
	// Written so that not-a-number becomes 0 too.
	if (!(result.fontSize > 0.0f))
		result.fontSize = 0.0f;
	else {
		result.fontSize = std::min(std::max(result.fontSize,
			kMinEditorFontSize), kMaxEditorFontSize);
	}
	if (result.fontFamily.empty())
		result.fontStyle.clear();
	return result;
}


} // namespace HiLo
