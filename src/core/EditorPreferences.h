/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef EDITOR_PREFERENCES_H
#define EDITOR_PREFERENCES_H


#include <cstdint>
#include <string>


namespace HiLo {


const int32_t kDefaultColumnMarker = 80;
const int32_t kMinColumnMarker = 1;
const int32_t kMaxColumnMarker = 400;
const float kMinEditorFontSize = 6.0f;
const float kMaxEditorFontSize = 72.0f;


// The source editor's settings, the Editor section of View > Settings....
struct EditorPreferences {
	std::string		fontFamily;
		// Empty for the system's fixed font.
	std::string		fontStyle;
		// Empty for the family's regular style; unused without a family.
	float			fontSize = 0.0f;
		// 0 for the size of the system's fixed font.
	bool			showColumnMarker = true;
	int32_t			columnMarker = kDefaultColumnMarker;
		// The marker is drawn after this many columns.
	bool			highlightCurrentLine = true;

	bool			operator==(const EditorPreferences& other) const;
	bool			operator!=(const EditorPreferences& other) const;
};


// The preferences with every value in its range: the column clamped to
// kMinColumnMarker to kMaxColumnMarker, a positive size to
// kMinEditorFontSize to kMaxEditorFontSize and any other size 0, and the
// style dropped when there is no family.
EditorPreferences SanitizedEditorPreferences(
					const EditorPreferences& preferences);


} // namespace HiLo


#endif // EDITOR_PREFERENCES_H
