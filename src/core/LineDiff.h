/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef LINE_DIFF_H
#define LINE_DIFF_H


#include <string>
#include <vector>


namespace HiLo {


// A line diff for the editor's Changes view and its gutter marks: the
// text being edited against the text in HEAD, in hunks as diff -U prints
// them.


enum class DiffLineKind {
	Context,
	Removed,
	Added
};


struct DiffLine {
	DiffLineKind	kind;
	int				oldLine;
		// 1-based line in the old text; 0 for an added line.
	int				newLine;
		// 1-based line in the new text; 0 for a removed line.
	std::string		text;
		// Without the newline.
};


struct DiffHunk {
	int				oldStart;
	int				oldCount;
	int				newStart;
	int				newCount;
		// As in a unified diff header: the first line of the range, or,
		// for an empty range, the line before the insertion point (0 at
		// the start).
	std::vector<DiffLine> lines;
};


struct LineDiff {
	std::vector<DiffHunk> hunks;

	bool IsEmpty() const { return hunks.empty(); }
};


enum class LineChangeKind {
	Added,
	Modified
};


struct LineChange {
	int				line;
		// 1-based line of the new text.
	LineChangeKind	kind;
};


// Splits on '\n'. A final newline does not add an empty last line:
// "a\nb\n" and "a\nb" both give {"a", "b"}, "" gives {}, "\n" gives
// {""}. '\r' is kept, so CRLF text compares line by line with git's
// output, which keeps it too.
std::vector<std::string> SplitLines(const std::string& text);

// Myers diff of the lines with hunks of the changes and `context` lines of
// unchanged text around them (hunks whose context would touch or overlap
// are merged, as diff -U does). The common prefix and suffix are trimmed
// first; when the remaining edit distance exceeds kMaxEditDistance (a
// constant of 1000), the middle becomes one hunk that removes all its old
// lines and adds all its new lines, so a huge rewrite stays fast.
LineDiff		DiffLines(const std::vector<std::string>& oldLines,
					const std::vector<std::string>& newLines,
					int context = 3);

// "@@ -1,3 +1,4 @@"; a count of 1 is written without ",1", as diff does
// ("@@ -1 +1 @@").
std::string		HunkHeader(const DiffHunk& hunk);

// The hunks as diff -U prints them, without the file headers: the header
// line, then each line prefixed with ' ', '-' or '+', every line ending
// in '\n'. Empty for an empty diff.
std::string		FormatUnifiedDiff(const LineDiff& diff);

// The lines of the new text to mark in the editor's gutter, sorted by
// line: a run of added lines with no removed lines next to it is Added,
// the added lines of a run that also removed lines are Modified. Pure
// deletions mark nothing.
std::vector<LineChange> ChangedLines(const LineDiff& diff);


} // namespace HiLo


#endif // LINE_DIFF_H
