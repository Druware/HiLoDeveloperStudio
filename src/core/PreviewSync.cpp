/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "PreviewSync.h"

#include <algorithm>


namespace HiLo {


// Returns the first occurrence of part at or after from that starts a line
// of text, or npos.
static size_t
FindAtLineStart(const std::string& text, const std::string& part,
	size_t from)
{
	for (size_t at = text.find(part, from); at != std::string::npos;
			at = text.find(part, at + 1)) {
		if (at == 0 || text[at - 1] == '\n')
			return at;
	}
	return std::string::npos;
}


int32_t
PreviewOffsetForLine(int32_t line, int32_t lineCount,
	const std::vector<PreviewAnchor>& anchors, int32_t previewLength)
{
	if (previewLength <= 0 || lineCount <= 0)
		return 0;
	line = std::clamp(line, (int32_t)0, lineCount);

	// The piecewise linear map runs from (0, 0) through the anchors to
	// (lineCount, previewLength); find the piece that holds line. An anchor
	// on line 0 replaces the start point.
	PreviewAnchor from = { 0, 0 };
	PreviewAnchor to = { lineCount, previewLength };
	bool fromAnchor = false;
	for (const PreviewAnchor& anchor : anchors) {
		if (anchor.editorLine < from.editorLine
			|| anchor.previewOffset < from.previewOffset
			|| (fromAnchor && anchor.editorLine == from.editorLine))
			continue;
		if (anchor.editorLine > line) {
			to = anchor;
			break;
		}
		from = anchor;
		fromAnchor = true;
	}

	int64_t offset = from.previewOffset;
	if (to.editorLine > from.editorLine) {
		offset += (int64_t)(to.previewOffset - from.previewOffset)
			* (line - from.editorLine) / (to.editorLine - from.editorLine);
	}
	return (int32_t)std::clamp(offset, (int64_t)0, (int64_t)previewLength);
}


std::vector<PreviewAnchor>
FindPreviewAnchors(const std::vector<std::string>& headingTexts,
	const std::vector<int32_t>& headingLines, const std::string& previewText)
{
	std::vector<PreviewAnchor> anchors;
	size_t count = std::min(headingTexts.size(), headingLines.size());
	size_t from = 0;
	for (size_t i = 0; i < count; i++) {
		const std::string& heading = headingTexts[i];
		if (heading.empty())
			continue;

		size_t at = FindAtLineStart(previewText, heading, from);
		if (at == std::string::npos)
			at = previewText.find(heading, from);
		if (at == std::string::npos)
			continue;
		anchors.push_back(PreviewAnchor{ headingLines[i], (int32_t)at });
		from = at + heading.size();
	}
	return anchors;
}


} // namespace HiLo
