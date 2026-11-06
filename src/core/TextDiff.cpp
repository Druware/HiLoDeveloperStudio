/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "TextDiff.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <unordered_map>
#include <utility>


namespace HiLo {


// The number of differences past which UnifiedDiff stops looking for the
// shortest way from the old lines to the new ones.
static const int32_t kMaxEditDistance = 2000;

// The equal lines shown before and after each change.
static const int32_t kContextLines = 3;


enum class DiffOperation {
	Equal,
	Delete,
	Insert
};


// One step from the old lines to the new ones: a line kept, removed from
// the old text or added from the new one. oldLine and newLine are the
// positions in both texts where the step happens (0-based), so that an
// added line still knows its place in the old text and a removed line its
// place in the new one.
struct DiffStep {
	DiffOperation	operation;
	int32_t			oldLine;
	int32_t			newLine;
};


// Splits text into lines that keep their '\n'. A last line without one is
// a line too, so that it differs from the same line with one; an empty text
// has no lines.
static std::vector<std::string>
SplitLines(const std::string& text)
{
	std::vector<std::string> lines;
	size_t start = 0;
	while (start < text.size()) {
		size_t end = text.find('\n', start);
		end = end == std::string::npos ? text.size() : end + 1;
		lines.push_back(text.substr(start, end - start));
		start = end;
	}
	return lines;
}


// Appends to numbers a number per line, the same for equal lines in both
// texts, so that lines are compared as integers.
static void
NumberLines(const std::vector<std::string>& lines,
	std::unordered_map<std::string, int32_t>& numberOfLine,
	std::vector<int32_t>& numbers)
{
	numbers.reserve(lines.size());
	for (const std::string& line : lines) {
		int32_t next = (int32_t)numberOfLine.size();
		numbers.push_back(numberOfLine.emplace(line, next).first->second);
	}
}


// Appends to steps the shortest way from the old lines [oldStart, oldEnd)
// to the new lines [newStart, newEnd), by Myers' greedy algorithm: for each
// number of differences d, it keeps the furthest point reached on each
// diagonal k = x - y of the edit graph, and the path is traced back through
// those rounds. Returns false, appending nothing, when that would take more
// than kMaxEditDistance differences.
static bool
AppendShortestSteps(const std::vector<int32_t>& oldLines,
	const std::vector<int32_t>& newLines, int32_t oldStart, int32_t oldEnd,
	int32_t newStart, int32_t newEnd, std::vector<DiffStep>& steps)
{
	const int32_t oldCount = oldEnd - oldStart;
	const int32_t newCount = newEnd - newStart;
	const int32_t maxDistance = std::min(oldCount + newCount,
		kMaxEditDistance);

	// rounds[d][k + d] is the furthest x reached on diagonal k with d
	// differences, for k = -d, -d + 2, ..., d.
	std::vector<std::vector<int32_t>> rounds;
	int32_t distance = -1;
	for (int32_t d = 0; d <= maxDistance && distance < 0; d++) {
		std::vector<int32_t> round(2 * d + 1, 0);
		for (int32_t k = -d; k <= d; k += 2) {
			int32_t x = 0;
			if (d > 0) {
				// Down from diagonal k + 1 adds a new line, right from
				// k - 1 removes an old one; whichever reached further.
				const std::vector<int32_t>& previous = rounds[d - 1];
				int32_t offset = d - 1;
				bool down = k == -d || (k != d
					&& previous[k - 1 + offset] < previous[k + 1 + offset]);
				x = down ? previous[k + 1 + offset]
					: previous[k - 1 + offset] + 1;
			}
			int32_t y = x - k;
			while (x < oldCount && y < newCount
				&& oldLines[oldStart + x] == newLines[newStart + y]) {
				x++;
				y++;
			}
			round[k + d] = x;
			if (x >= oldCount && y >= newCount) {
				distance = d;
				break;
			}
		}
		rounds.push_back(std::move(round));
	}
	if (distance < 0)
		return false;

	// Trace the path back from the end, making the same choices as above,
	// and collect its steps in reverse.
	std::vector<DiffStep> reversed;
	int32_t x = oldCount;
	int32_t y = newCount;
	for (int32_t d = distance; d > 0; d--) {
		const std::vector<int32_t>& previous = rounds[d - 1];
		int32_t offset = d - 1;
		int32_t k = x - y;
		bool down = k == -d || (k != d
			&& previous[k - 1 + offset] < previous[k + 1 + offset]);
		int32_t previousK = down ? k + 1 : k - 1;
		int32_t previousX = previous[previousK + offset];
		int32_t previousY = previousX - previousK;

		// The equal lines that followed the difference of this round.
		int32_t snakeStart = down ? previousX : previousX + 1;
		while (x > snakeStart) {
			x--;
			y--;
			reversed.push_back({ DiffOperation::Equal, oldStart + x,
				newStart + y });
		}
		reversed.push_back({ down ? DiffOperation::Insert
			: DiffOperation::Delete, oldStart + previousX,
			newStart + previousY });
		x = previousX;
		y = previousY;
	}
	while (x > 0) {
		x--;
		y--;
		reversed.push_back({ DiffOperation::Equal, oldStart + x,
			newStart + y });
	}

	steps.insert(steps.end(), reversed.rbegin(), reversed.rend());
	return true;
}


// The steps from the old lines to the new ones: the common start and end
// are equal lines, and the lines between them are compared by
// AppendShortestSteps(), or all removed and all added when they differ
// too much.
static std::vector<DiffStep>
DiffSteps(const std::vector<int32_t>& oldLines,
	const std::vector<int32_t>& newLines)
{
	const int32_t oldCount = (int32_t)oldLines.size();
	const int32_t newCount = (int32_t)newLines.size();
	int32_t prefix = 0;
	while (prefix < oldCount && prefix < newCount
		&& oldLines[prefix] == newLines[prefix])
		prefix++;
	int32_t suffix = 0;
	while (suffix < oldCount - prefix && suffix < newCount - prefix
		&& oldLines[oldCount - 1 - suffix] == newLines[newCount - 1 - suffix])
		suffix++;
	const int32_t oldEnd = oldCount - suffix;
	const int32_t newEnd = newCount - suffix;

	std::vector<DiffStep> steps;
	for (int32_t i = 0; i < prefix; i++)
		steps.push_back({ DiffOperation::Equal, i, i });
	if (!AppendShortestSteps(oldLines, newLines, prefix, oldEnd, prefix,
			newEnd, steps)) {
		for (int32_t i = prefix; i < oldEnd; i++)
			steps.push_back({ DiffOperation::Delete, i, prefix });
		for (int32_t i = prefix; i < newEnd; i++)
			steps.push_back({ DiffOperation::Insert, oldEnd, i });
	}
	for (int32_t i = 0; i < suffix; i++)
		steps.push_back({ DiffOperation::Equal, oldEnd + i, newEnd + i });
	return steps;
}


// A hunk header's range of count lines from the 0-based line start, as
// diff(1) writes it: "<first>,<count>", the bare line number for one line,
// and for none the number of the line before the range with ",0".
static std::string
HunkRange(int32_t start, int32_t count)
{
	if (count == 0)
		return std::to_string(start) + ",0";
	if (count == 1)
		return std::to_string(start + 1);
	return std::to_string(start + 1) + "," + std::to_string(count);
}


// Appends a line of a hunk after its marker, and after a last line without
// '\n' the note diff(1) writes for it.
static void
AppendDiffLine(std::string& diff, char marker, const std::string& line)
{
	diff += marker;
	diff += line;
	if (line.empty() || line.back() != '\n')
		diff += "\n\\ No newline at end of file\n";
}


// Appends the hunk of steps [first, last) to diff. Within each run of
// changes the removed lines come before the added ones, as diff -u writes
// them.
static void
AppendHunk(std::string& diff, const std::vector<DiffStep>& steps,
	int32_t first, int32_t last, const std::vector<std::string>& oldLines,
	const std::vector<std::string>& newLines)
{
	int32_t oldCount = 0;
	int32_t newCount = 0;
	for (int32_t i = first; i < last; i++) {
		if (steps[i].operation != DiffOperation::Insert)
			oldCount++;
		if (steps[i].operation != DiffOperation::Delete)
			newCount++;
	}
	diff += "@@ -" + HunkRange(steps[first].oldLine, oldCount) + " +"
		+ HunkRange(steps[first].newLine, newCount) + " @@\n";

	int32_t i = first;
	while (i < last) {
		if (steps[i].operation == DiffOperation::Equal) {
			AppendDiffLine(diff, ' ', oldLines[steps[i].oldLine]);
			i++;
			continue;
		}
		int32_t changesEnd = i;
		while (changesEnd < last
			&& steps[changesEnd].operation != DiffOperation::Equal)
			changesEnd++;
		for (int32_t j = i; j < changesEnd; j++) {
			if (steps[j].operation == DiffOperation::Delete)
				AppendDiffLine(diff, '-', oldLines[steps[j].oldLine]);
		}
		for (int32_t j = i; j < changesEnd; j++) {
			if (steps[j].operation == DiffOperation::Insert)
				AppendDiffLine(diff, '+', newLines[steps[j].newLine]);
		}
		i = changesEnd;
	}
}


// Reads a hunk header range "<start>[,<count>]" at position of line and
// sets count, 1 when it is left out. False when there is no number.
static bool
ParseHunkRange(const std::string& line, size_t& position, int32_t& count)
{
	if (position >= line.size() || !isdigit((unsigned char)line[position]))
		return false;
	while (position < line.size() && isdigit((unsigned char)line[position]))
		position++;
	count = 1;
	if (position < line.size() && line[position] == ',') {
		position++;
		if (position >= line.size()
			|| !isdigit((unsigned char)line[position]))
			return false;
		char* end = nullptr;
		long value = strtol(line.c_str() + position, &end, 10);
		position = end - line.c_str();
		count = (int32_t)std::min(value, (long)INT32_MAX);
	}
	return true;
}


// Reads the line counts of a hunk header "@@ -a,b +c,d @@"; false when
// line is not one.
static bool
ParseHunkHeader(const std::string& line, int32_t& oldCount,
	int32_t& newCount)
{
	if (line.compare(0, 4, "@@ -") != 0)
		return false;
	size_t position = 4;
	if (!ParseHunkRange(line, position, oldCount))
		return false;
	if (line.compare(position, 2, " +") != 0)
		return false;
	position += 2;
	return ParseHunkRange(line, position, newCount);
}


bool
ApplyTextEdits(const std::string& text, const std::vector<TextEdit>& edits,
	std::string& result, std::string& error)
{
	std::string edited = text;
	for (size_t i = 0; i < edits.size(); i++) {
		const TextEdit& edit = edits[i];
		std::string prefix = "edit " + std::to_string(i + 1) + ": ";
		if (edit.oldText.empty()) {
			if (!edited.empty()) {
				error = prefix + "the old text is empty, but the text is not";
				return false;
			}
			edited = edit.newText;
			continue;
		}

		size_t at = edited.find(edit.oldText);
		if (at == std::string::npos) {
			error = prefix + "the old text was not found";
			return false;
		}
		int32_t count = 0;
		for (size_t found = at; found != std::string::npos;
				found = edited.find(edit.oldText, found + 1))
			count++;
		if (count > 1) {
			error = prefix + "the old text was found "
				+ std::to_string(count) + " times";
			return false;
		}
		edited.replace(at, edit.oldText.size(), edit.newText);
	}
	result = edited;
	return true;
}


std::string
UnifiedDiff(const std::string& oldText, const std::string& newText,
	const std::string& oldLabel, const std::string& newLabel)
{
	std::vector<std::string> oldLines = SplitLines(oldText);
	std::vector<std::string> newLines = SplitLines(newText);
	std::unordered_map<std::string, int32_t> numberOfLine;
	std::vector<int32_t> oldNumbers;
	std::vector<int32_t> newNumbers;
	NumberLines(oldLines, numberOfLine, oldNumbers);
	NumberLines(newLines, numberOfLine, newNumbers);
	std::vector<DiffStep> steps = DiffSteps(oldNumbers, newNumbers);

	std::string hunks;
	const int32_t count = (int32_t)steps.size();
	int32_t index = 0;
	while (true) {
		while (index < count && steps[index].operation == DiffOperation::Equal)
			index++;
		if (index == count)
			break;

		// A hunk takes in the changes that follow at most twice the context
		// apart, so that the context of two hunks never overlaps.
		int32_t changesEnd = index;
		while (true) {
			while (changesEnd < count
				&& steps[changesEnd].operation != DiffOperation::Equal)
				changesEnd++;
			int32_t next = changesEnd;
			while (next < count
				&& steps[next].operation == DiffOperation::Equal)
				next++;
			if (next == count || next - changesEnd > 2 * kContextLines)
				break;
			changesEnd = next;
		}
		AppendHunk(hunks, steps, std::max(0, index - kContextLines),
			std::min(count, changesEnd + kContextLines), oldLines, newLines);
		index = changesEnd;
	}

	if (hunks.empty())
		return hunks;
	return "--- " + oldLabel + "\n+++ " + newLabel + "\n" + hunks;
}


void
CountDiffLines(const std::string& diff, int32_t& added, int32_t& removed)
{
	added = 0;
	removed = 0;
	int32_t oldLeft = 0;
	int32_t newLeft = 0;
	size_t start = 0;
	while (start < diff.size()) {
		size_t end = diff.find('\n', start);
		if (end == std::string::npos)
			end = diff.size();
		std::string line = diff.substr(start, end - start);
		start = end + 1;

		if (oldLeft <= 0 && newLeft <= 0) {
			if (!ParseHunkHeader(line, oldLeft, newLeft)) {
				oldLeft = 0;
				newLeft = 0;
			}
			continue;
		}

		// Within a hunk; an empty line is taken for a context line whose
		// space was lost, and "\ No newline at end of file" counts for
		// nothing.
		if (line.empty() || line[0] == ' ') {
			oldLeft--;
			newLeft--;
		} else if (line[0] == '-') {
			removed++;
			oldLeft--;
		} else if (line[0] == '+') {
			added++;
			newLeft--;
		}
	}
}


// The byte at index is a UTF-8 continuation byte, 10xxxxxx; false at the
// end of the text.
static bool
IsUtf8Continuation(const std::string& text, size_t index)
{
	return index < text.size()
		&& (static_cast<unsigned char>(text[index]) & 0xC0) == 0x80;
}


void
ChangedRegion(const std::string& oldText, const std::string& newText,
	size_t& prefix, size_t& suffix)
{
	const size_t shorter = std::min(oldText.size(), newText.size());
	prefix = 0;
	while (prefix < shorter && oldText[prefix] == newText[prefix])
		prefix++;
	// The bytes before the prefix's end are the same in both texts, the
	// byte at it need not be.
	while (prefix > 0 && (IsUtf8Continuation(oldText, prefix)
			|| IsUtf8Continuation(newText, prefix))) {
		prefix--;
	}

	suffix = 0;
	while (suffix < shorter - prefix
		&& oldText[oldText.size() - 1 - suffix]
			== newText[newText.size() - 1 - suffix]) {
		suffix++;
	}
	// The suffix's bytes are the same in both texts.
	while (suffix > 0 && IsUtf8Continuation(oldText, oldText.size() - suffix))
		suffix--;
}


} // namespace HiLo
