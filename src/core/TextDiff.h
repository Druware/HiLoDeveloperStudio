/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef TEXT_DIFF_H
#define TEXT_DIFF_H


#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>


namespace HiLo {


// A change of a text by replacement: oldText, which must occur once in the
// text, is replaced by newText.
struct TextEdit {
	std::string		oldText;
	std::string		newText;
};


// Applies the edits in order to text. Each oldText must occur exactly once
// in the text as it is at that point, occurrences that overlap counted
// apart; otherwise the result is false and error names the 1-based edit
// number and whether its text was "not found" or "found N times". An empty
// oldText is allowed only when the text is empty, and then newText becomes
// the whole text, so a new file is one edit with an empty oldText. On
// failure result is left as it was.
bool			ApplyTextEdits(const std::string& text,
					const std::vector<TextEdit>& edits, std::string& result,
					std::string& error);

// A unified diff of the two texts in lines, with three lines of context,
// the "--- oldLabel" / "+++ newLabel" header, "@@ -a,b +c,d @@" hunk
// headers (a range of one line is written as the bare number, an empty
// range as "0,0", as diff(1) writes them), and "\ No newline at end of
// file" after a last line without one. Equal texts give "". Hunks whose
// gap is at most 6 equal lines are merged, as diff -u does; a gap of 7
// splits them. The lines are compared with Myers' algorithm; when more
// than about 2000 lines would differ, the lines between the common start
// and end are all removed and all added instead.
std::string		UnifiedDiff(const std::string& oldText,
					const std::string& newText, const std::string& oldLabel,
					const std::string& newLabel);

// The number of added and removed lines in a unified diff. Only the lines
// within the ranges of its hunk headers count, so that the "---" and "+++"
// header lines are not taken for removed or added lines.
void			CountDiffLines(const std::string& diff, int32_t& added,
					int32_t& removed);

// The bytes at the start (prefix) and at the end (suffix) that the two
// texts share, so that replacing the bytes of oldText between them by those
// of newText between them turns the one text into the other. Both lie on
// UTF-8 character boundaries: the prefix never ends and the suffix never
// starts inside a multi-byte sequence. They never overlap: prefix + suffix
// is at most the length of either text.
void			ChangedRegion(const std::string& oldText,
					const std::string& newText, size_t& prefix,
					size_t& suffix);


} // namespace HiLo


#endif // TEXT_DIFF_H
