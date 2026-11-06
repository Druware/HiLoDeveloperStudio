/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "LineDiff.h"

#include <algorithm>


namespace HiLo {


// Beyond this many removed and added lines between the common prefix and
// suffix, the Myers search stops and the middle is shown as one rewrite.
// It bounds the search to about kMaxEditDistance squared steps and the
// kept V arrays to as many ints, whatever the length of the file.
static const int kMaxEditDistance = 1000;


typedef std::vector<std::string> Lines;


// The edit script: one entry per line of either text, Context for a line
// of both.
typedef std::vector<DiffLineKind> EditScript;


// Myers' forward search for the shortest edit script from a[aStart, aEnd)
// to b[bStart, bEnd), appended to script. V[k] is the furthest x reached
// on diagonal k = x - y; the V of every step d is kept, its 2d + 1
// diagonals only, for the walk back from the end. False when the edit
// distance exceeds kMaxEditDistance, leaving script unchanged.
static bool
AppendMyersScript(const Lines& a, int aStart, int aEnd, const Lines& b,
	int bStart, int bEnd, EditScript& script)
{
	const int n = aEnd - aStart;
	const int m = bEnd - bStart;
	const int maxD = std::min(n + m, kMaxEditDistance);
	const int offset = maxD + 1;

	std::vector<int> v(2 * maxD + 3, 0);
	std::vector<std::vector<int>> trace;
	int distance = -1;
	for (int d = 0; d <= maxD && distance < 0; d++) {
		for (int k = -d; k <= d; k += 2) {
			int x;
			if (k == -d || (k != d && v[offset + k - 1] < v[offset + k + 1]))
				x = v[offset + k + 1];
			else
				x = v[offset + k - 1] + 1;
			int y = x - k;
			while (x < n && y < m && a[aStart + x] == b[bStart + y]) {
				x++;
				y++;
			}
			v[offset + k] = x;
			if (x >= n && y >= m)
				distance = d;
		}
		trace.emplace_back(v.begin() + offset - d, v.begin() + offset + d + 1);
	}
	if (distance < 0)
		return false;

	// Walked back from (n, m), so the script comes out reversed.
	EditScript reversed;
	int x = n;
	int y = m;
	for (int d = distance; d > 0; d--) {
		const std::vector<int>& previous = trace[d - 1];
			// Diagonal k of step d - 1 is at previous[k + d - 1].
		int k = x - y;
		int previousK;
		if (k == -d || (k != d && previous[k - 1 + d - 1]
				< previous[k + 1 + d - 1])) {
			previousK = k + 1;
		} else
			previousK = k - 1;
		int previousX = previous[previousK + d - 1];
		int previousY = previousX - previousK;

		while (x > previousX && y > previousY) {
			reversed.push_back(DiffLineKind::Context);
			x--;
			y--;
		}
		reversed.push_back(x == previousX ? DiffLineKind::Added
			: DiffLineKind::Removed);
		x = previousX;
		y = previousY;
	}
	while (x > 0 && y > 0) {
		reversed.push_back(DiffLineKind::Context);
		x--;
		y--;
	}
	script.insert(script.end(), reversed.rbegin(), reversed.rend());
	return true;
}


// Rewrites every run of changes as its removed lines followed by its added
// lines, the order diff prints a change in; the walk back may interleave
// them.
static void
GroupChanges(EditScript& script)
{
	size_t start = 0;
	while (start < script.size()) {
		if (script[start] == DiffLineKind::Context) {
			start++;
			continue;
		}
		size_t end = start;
		size_t removed = 0;
		while (end < script.size() && script[end] != DiffLineKind::Context) {
			if (script[end] == DiffLineKind::Removed)
				removed++;
			end++;
		}
		std::fill(script.begin() + start, script.begin() + start + removed,
			DiffLineKind::Removed);
		std::fill(script.begin() + start + removed, script.begin() + end,
			DiffLineKind::Added);
		start = end;
	}
}


static void
AppendRange(std::string& text, int start, int count)
{
	text += std::to_string(start);
	if (count != 1)
		text += "," + std::to_string(count);
}


std::vector<std::string>
SplitLines(const std::string& text)
{
	std::vector<std::string> lines;
	size_t start = 0;
	while (start < text.size()) {
		size_t newline = text.find('\n', start);
		if (newline == std::string::npos) {
			lines.push_back(text.substr(start));
			break;
		}
		lines.push_back(text.substr(start, newline - start));
		start = newline + 1;
	}
	return lines;
}


LineDiff
DiffLines(const std::vector<std::string>& oldLines,
	const std::vector<std::string>& newLines, int context)
{
	const int oldSize = static_cast<int>(oldLines.size());
	const int newSize = static_cast<int>(newLines.size());
	int prefix = 0;
	while (prefix < oldSize && prefix < newSize
		&& oldLines[prefix] == newLines[prefix]) {
		prefix++;
	}
	int suffix = 0;
	while (suffix < oldSize - prefix && suffix < newSize - prefix
		&& oldLines[oldSize - 1 - suffix] == newLines[newSize - 1 - suffix]) {
		suffix++;
	}

	EditScript script(prefix, DiffLineKind::Context);
	if (!AppendMyersScript(oldLines, prefix, oldSize - suffix, newLines,
			prefix, newSize - suffix, script)) {
		script.insert(script.end(), oldSize - prefix - suffix,
			DiffLineKind::Removed);
		script.insert(script.end(), newSize - prefix - suffix,
			DiffLineKind::Added);
	}
	script.insert(script.end(), suffix, DiffLineKind::Context);
	GroupChanges(script);

	// The old and new lines before each entry of the script.
	const size_t count = script.size();
	std::vector<int> oldBefore(count + 1, 0);
	std::vector<int> newBefore(count + 1, 0);
	for (size_t i = 0; i < count; i++) {
		oldBefore[i + 1] = oldBefore[i]
			+ (script[i] != DiffLineKind::Added ? 1 : 0);
		newBefore[i + 1] = newBefore[i]
			+ (script[i] != DiffLineKind::Removed ? 1 : 0);
	}

	if (context < 0)
		context = 0;
	const size_t contextSize = static_cast<size_t>(context);

	LineDiff diff;
	size_t next = 0;
	while (next < count) {
		while (next < count && script[next] == DiffLineKind::Context)
			next++;
		if (next == count)
			break;

		// The hunk takes in every later change whose context would touch
		// or overlap its own: up to 2 * context unchanged lines apart.
		size_t first = next >= contextSize ? next - contextSize : 0;
		size_t changeEnd = next;
		while (true) {
			while (changeEnd < count
				&& script[changeEnd] != DiffLineKind::Context) {
				changeEnd++;
			}
			size_t following = changeEnd;
			while (following < count
				&& script[following] == DiffLineKind::Context) {
				following++;
			}
			if (following == count
				|| following - changeEnd > 2 * contextSize) {
				break;
			}
			changeEnd = following;
		}
		size_t end = std::min(count, changeEnd + contextSize);

		DiffHunk hunk;
		hunk.oldCount = oldBefore[end] - oldBefore[first];
		hunk.newCount = newBefore[end] - newBefore[first];
		hunk.oldStart = oldBefore[first] + (hunk.oldCount > 0 ? 1 : 0);
		hunk.newStart = newBefore[first] + (hunk.newCount > 0 ? 1 : 0);
		for (size_t i = first; i < end; i++) {
			DiffLine line;
			line.kind = script[i];
			line.oldLine = script[i] != DiffLineKind::Added
				? oldBefore[i] + 1 : 0;
			line.newLine = script[i] != DiffLineKind::Removed
				? newBefore[i] + 1 : 0;
			line.text = script[i] != DiffLineKind::Added
				? oldLines[oldBefore[i]] : newLines[newBefore[i]];
			hunk.lines.push_back(line);
		}
		diff.hunks.push_back(hunk);
		next = changeEnd;
	}
	return diff;
}


std::string
HunkHeader(const DiffHunk& hunk)
{
	std::string header = "@@ -";
	AppendRange(header, hunk.oldStart, hunk.oldCount);
	header += " +";
	AppendRange(header, hunk.newStart, hunk.newCount);
	header += " @@";
	return header;
}


std::string
FormatUnifiedDiff(const LineDiff& diff)
{
	std::string text;
	for (const DiffHunk& hunk : diff.hunks) {
		text += HunkHeader(hunk) + "\n";
		for (const DiffLine& line : hunk.lines) {
			switch (line.kind) {
				case DiffLineKind::Context:
					text += ' ';
					break;
				case DiffLineKind::Removed:
					text += '-';
					break;
				case DiffLineKind::Added:
					text += '+';
					break;
			}
			text += line.text + "\n";
		}
	}
	return text;
}


std::vector<LineChange>
ChangedLines(const LineDiff& diff)
{
	std::vector<LineChange> changes;
	for (const DiffHunk& hunk : diff.hunks) {
		size_t start = 0;
		while (start < hunk.lines.size()) {
			if (hunk.lines[start].kind == DiffLineKind::Context) {
				start++;
				continue;
			}
			size_t end = start;
			bool removed = false;
			while (end < hunk.lines.size()
				&& hunk.lines[end].kind != DiffLineKind::Context) {
				if (hunk.lines[end].kind == DiffLineKind::Removed)
					removed = true;
				end++;
			}
			LineChangeKind kind = removed ? LineChangeKind::Modified
				: LineChangeKind::Added;
			for (size_t i = start; i < end; i++) {
				if (hunk.lines[i].kind == DiffLineKind::Added)
					changes.push_back(LineChange{hunk.lines[i].newLine, kind});
			}
			start = end;
		}
	}
	return changes;
}


} // namespace HiLo
