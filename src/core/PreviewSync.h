/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef PREVIEW_SYNC_H
#define PREVIEW_SYNC_H


#include <cstdint>
#include <string>
#include <vector>


namespace HiLo {


// A heading found in both texts: its line in the editor (0-based) and the
// offset of its first character in the preview's plain text.
struct PreviewAnchor {
	int32_t			editorLine;
	int32_t			previewOffset;
};


// Maps an editor line to an offset in the preview text of previewLength
// bytes, for a document of lineCount lines. At an anchor's line the result
// is the anchor's offset; between two anchors, and from (0, 0) to the first
// and from the last to (lineCount, previewLength), it is interpolated
// linearly by line; without anchors it is proportional. Anchors must be in
// document order: one on the line of the anchor before it, or before that
// anchor's line or offset, is ignored. The result is clamped to
// [0, previewLength].
int32_t		PreviewOffsetForLine(int32_t line, int32_t lineCount,
				const std::vector<PreviewAnchor>& anchors,
				int32_t previewLength);

// Finds each heading's text (its content without the '#' markers or the
// setext underline, trimmed) in previewText, in document order: each
// search starts after the previous anchor's text, so that duplicate
// headings resolve in order. An occurrence at the start of a preview line
// is preferred to one inside a line. A heading that is not found, or is
// empty, gets no anchor.
std::vector<PreviewAnchor> FindPreviewAnchors(
				const std::vector<std::string>& headingTexts,
				const std::vector<int32_t>& headingLines,
				const std::string& previewText);


} // namespace HiLo


#endif // PREVIEW_SYNC_H
