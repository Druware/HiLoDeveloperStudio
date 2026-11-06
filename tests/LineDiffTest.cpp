/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "LineDiffTest.h"

#include <chrono>
#include <string>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "LineDiff.h"
#include "TestUtilities.h"


using namespace HiLo;
using namespace HiLoTest;


typedef std::vector<std::string> Lines;


// "<prefix> 1" to "<prefix> <count>".
static Lines
Numbered(int count, const std::string& prefix = "line")
{
	Lines lines;
	for (int i = 1; i <= count; i++)
		lines.push_back(prefix + " " + std::to_string(i));
	return lines;
}


// The kinds of the hunk's lines as diff prefixes them, e.g. "   -+   ".
static std::string
Kinds(const DiffHunk& hunk)
{
	std::string kinds;
	for (const DiffLine& line : hunk.lines) {
		switch (line.kind) {
			case DiffLineKind::Context:
				kinds += ' ';
				break;
			case DiffLineKind::Removed:
				kinds += '-';
				break;
			case DiffLineKind::Added:
				kinds += '+';
				break;
		}
	}
	return kinds;
}


// The headers of all hunks, separated by spaces.
static std::string
Headers(const LineDiff& diff)
{
	std::string text;
	for (const DiffHunk& hunk : diff.hunks)
		text += (text.empty() ? "" : " ") + HunkHeader(hunk);
	return text;
}


// The gutter marks as "<line><A|M>", separated by spaces.
static std::string
Changes(const LineDiff& diff)
{
	std::string text;
	for (const LineChange& change : ChangedLines(diff)) {
		text += (text.empty() ? "" : " ") + std::to_string(change.line)
			+ (change.kind == LineChangeKind::Added ? "A" : "M");
	}
	return text;
}


// Applies the hunks to the old lines as patch would, checking on the way
// that every context and removed line matches the old text and that the
// line numbers and counts of the hunks are consistent. Returns false with
// a message when they are not.
static bool
Apply(const Lines& oldLines, const LineDiff& diff, Lines& result,
	std::string& error)
{
	result.clear();
	size_t old = 0;
	for (const DiffHunk& hunk : diff.hunks) {
		size_t start = hunk.oldCount > 0 ? hunk.oldStart - 1 : hunk.oldStart;
		if (start < old || start > oldLines.size()) {
			error = "hunk out of order: " + HunkHeader(hunk);
			return false;
		}
		while (old < start)
			result.push_back(oldLines[old++]);
		if (hunk.newStart != static_cast<int>(result.size())
				+ (hunk.newCount > 0 ? 1 : 0)) {
			error = "new start does not follow: " + HunkHeader(hunk);
			return false;
		}

		int oldCount = 0;
		int newCount = 0;
		for (const DiffLine& line : hunk.lines) {
			if (line.kind != DiffLineKind::Added) {
				if (old >= oldLines.size() || oldLines[old] != line.text
					|| line.oldLine != static_cast<int>(old) + 1) {
					error = "old line does not match: " + line.text;
					return false;
				}
				old++;
				oldCount++;
			} else if (line.oldLine != 0) {
				error = "added line with an old line: " + line.text;
				return false;
			}
			if (line.kind != DiffLineKind::Removed) {
				if (line.newLine != static_cast<int>(result.size()) + 1) {
					error = "new line number wrong: " + line.text;
					return false;
				}
				result.push_back(line.text);
				newCount++;
			} else if (line.newLine != 0) {
				error = "removed line with a new line: " + line.text;
				return false;
			}
		}
		if (oldCount != hunk.oldCount || newCount != hunk.newCount) {
			error = "counts do not match: " + HunkHeader(hunk);
			return false;
		}
	}
	while (old < oldLines.size())
		result.push_back(oldLines[old++]);
	return true;
}


static void
AssertApplies(const Lines& oldLines, const Lines& newLines,
	const LineDiff& diff)
{
	Lines result;
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(error, Apply(oldLines, diff, result, error));
	CPPUNIT_ASSERT(result == newLines);
}


LineDiffTest::LineDiffTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
LineDiffTest::TestSplitLines()
{
	CPPUNIT_ASSERT(SplitLines("a\nb\n") == Lines({"a", "b"}));
	CPPUNIT_ASSERT(SplitLines("a\nb") == Lines({"a", "b"}));
	CPPUNIT_ASSERT(SplitLines("") == Lines());
	CPPUNIT_ASSERT(SplitLines("\n") == Lines({""}));
	CPPUNIT_ASSERT(SplitLines("a\n\nb") == Lines({"a", "", "b"}));
	CPPUNIT_ASSERT(SplitLines("\n\n") == Lines({"", ""}));
	CPPUNIT_ASSERT(SplitLines("a\r\nb\r\n") == Lines({"a\r", "b\r"}));
}


void
LineDiffTest::TestIdentical()
{
	Lines lines = Numbered(10);
	LineDiff diff = DiffLines(lines, lines);
	CPPUNIT_ASSERT(diff.IsEmpty());
	CPPUNIT_ASSERT_EQUAL(std::string(""), FormatUnifiedDiff(diff));
	CPPUNIT_ASSERT(ChangedLines(diff).empty());
}


void
LineDiffTest::TestEmptyOld()
{
	Lines newLines = {"x", "y", "z"};
	LineDiff diff = DiffLines(Lines(), newLines);
	CPPUNIT_ASSERT_EQUAL(size_t(1), diff.hunks.size());
	CPPUNIT_ASSERT_EQUAL(std::string("@@ -0,0 +1,3 @@"), Headers(diff));
	CPPUNIT_ASSERT_EQUAL(std::string("+++"), Kinds(diff.hunks[0]));
	CPPUNIT_ASSERT_EQUAL(std::string("1A 2A 3A"), Changes(diff));
	AssertApplies(Lines(), newLines, diff);
}


void
LineDiffTest::TestEmptyNew()
{
	Lines oldLines = {"x", "y", "z"};
	LineDiff diff = DiffLines(oldLines, Lines());
	CPPUNIT_ASSERT_EQUAL(std::string("@@ -1,3 +0,0 @@"), Headers(diff));
	CPPUNIT_ASSERT_EQUAL(std::string("---"), Kinds(diff.hunks[0]));
	CPPUNIT_ASSERT_EQUAL(std::string(""), Changes(diff));
	AssertApplies(oldLines, Lines(), diff);
}


void
LineDiffTest::TestBothEmpty()
{
	LineDiff diff = DiffLines(Lines(), Lines());
	CPPUNIT_ASSERT(diff.IsEmpty());
	CPPUNIT_ASSERT_EQUAL(std::string(""), FormatUnifiedDiff(diff));
}


void
LineDiffTest::TestInsertion()
{
	Lines oldLines = Numbered(10);
	Lines newLines = oldLines;
	newLines.insert(newLines.begin() + 5, {"new a", "new b"});
	LineDiff diff = DiffLines(oldLines, newLines);

	CPPUNIT_ASSERT_EQUAL(std::string("@@ -3,6 +3,8 @@"), Headers(diff));
	const DiffHunk& hunk = diff.hunks[0];
	CPPUNIT_ASSERT_EQUAL(std::string("   ++   "), Kinds(hunk));
	CPPUNIT_ASSERT_EQUAL(5, hunk.lines[2].oldLine);
	CPPUNIT_ASSERT_EQUAL(5, hunk.lines[2].newLine);
	CPPUNIT_ASSERT_EQUAL(0, hunk.lines[3].oldLine);
	CPPUNIT_ASSERT_EQUAL(6, hunk.lines[3].newLine);
	CPPUNIT_ASSERT_EQUAL(std::string("new a"), hunk.lines[3].text);
	CPPUNIT_ASSERT_EQUAL(7, hunk.lines[4].newLine);
	CPPUNIT_ASSERT_EQUAL(6, hunk.lines[5].oldLine);
	CPPUNIT_ASSERT_EQUAL(8, hunk.lines[5].newLine);
	CPPUNIT_ASSERT_EQUAL(std::string("6A 7A"), Changes(diff));
	AssertApplies(oldLines, newLines, diff);
}


void
LineDiffTest::TestDeletion()
{
	Lines oldLines = Numbered(10);
	Lines newLines = oldLines;
	newLines.erase(newLines.begin() + 4, newLines.begin() + 6);
	LineDiff diff = DiffLines(oldLines, newLines);

	CPPUNIT_ASSERT_EQUAL(std::string("@@ -2,8 +2,6 @@"), Headers(diff));
	const DiffHunk& hunk = diff.hunks[0];
	CPPUNIT_ASSERT_EQUAL(std::string("   --   "), Kinds(hunk));
	CPPUNIT_ASSERT_EQUAL(5, hunk.lines[3].oldLine);
	CPPUNIT_ASSERT_EQUAL(0, hunk.lines[3].newLine);
	CPPUNIT_ASSERT_EQUAL(6, hunk.lines[4].oldLine);
	CPPUNIT_ASSERT_EQUAL(7, hunk.lines[5].oldLine);
	CPPUNIT_ASSERT_EQUAL(5, hunk.lines[5].newLine);
	CPPUNIT_ASSERT_EQUAL(std::string(""), Changes(diff));
	AssertApplies(oldLines, newLines, diff);
}


void
LineDiffTest::TestReplacement()
{
	Lines oldLines = Numbered(10);
	Lines newLines = oldLines;
	newLines[4] = "five a";
	newLines.insert(newLines.begin() + 5, "five b");
	LineDiff diff = DiffLines(oldLines, newLines);

	CPPUNIT_ASSERT_EQUAL(std::string("@@ -2,7 +2,8 @@"), Headers(diff));
	CPPUNIT_ASSERT_EQUAL(std::string("   -++   "), Kinds(diff.hunks[0]));
	CPPUNIT_ASSERT_EQUAL(std::string("5M 6M"), Changes(diff));
	AssertApplies(oldLines, newLines, diff);
}


void
LineDiffTest::TestFarApartChanges()
{
	Lines oldLines = Numbered(40);
	Lines newLines = oldLines;
	newLines[4] = "changed 5";
	newLines[34] = "changed 35";
	LineDiff diff = DiffLines(oldLines, newLines);

	CPPUNIT_ASSERT_EQUAL(std::string("@@ -2,7 +2,7 @@ @@ -32,7 +32,7 @@"),
		Headers(diff));
	CPPUNIT_ASSERT_EQUAL(std::string("5M 35M"), Changes(diff));
	AssertApplies(oldLines, newLines, diff);
}


// With 3 lines of context, changes up to 6 unchanged lines apart share a
// hunk, as with diff -U3.
void
LineDiffTest::TestMergeDistance()
{
	Lines oldLines = Numbered(30);

	Lines newLines = oldLines;
	newLines[9] = "changed 10";
	newLines[16] = "changed 17";
	LineDiff diff = DiffLines(oldLines, newLines);
	CPPUNIT_ASSERT_EQUAL(std::string("@@ -7,14 +7,14 @@"), Headers(diff));
	AssertApplies(oldLines, newLines, diff);

	newLines = oldLines;
	newLines[9] = "changed 10";
	newLines[17] = "changed 18";
	diff = DiffLines(oldLines, newLines);
	CPPUNIT_ASSERT_EQUAL(std::string("@@ -7,7 +7,7 @@ @@ -15,7 +15,7 @@"),
		Headers(diff));
	AssertApplies(oldLines, newLines, diff);
}


void
LineDiffTest::TestClipping()
{
	Lines oldLines = Numbered(10);

	Lines newLines = oldLines;
	newLines[1] = "changed 2";
	LineDiff diff = DiffLines(oldLines, newLines);
	CPPUNIT_ASSERT_EQUAL(std::string("@@ -1,5 +1,5 @@"), Headers(diff));
	CPPUNIT_ASSERT_EQUAL(std::string(" -+   "), Kinds(diff.hunks[0]));
	AssertApplies(oldLines, newLines, diff);

	newLines = oldLines;
	newLines[8] = "changed 9";
	diff = DiffLines(oldLines, newLines);
	CPPUNIT_ASSERT_EQUAL(std::string("@@ -6,5 +6,5 @@"), Headers(diff));
	CPPUNIT_ASSERT_EQUAL(std::string("   -+ "), Kinds(diff.hunks[0]));
	AssertApplies(oldLines, newLines, diff);
}


void
LineDiffTest::TestOneLineFile()
{
	LineDiff diff = DiffLines({"a"}, {"b"});
	CPPUNIT_ASSERT_EQUAL(std::string("@@ -1 +1 @@"), Headers(diff));
	CPPUNIT_ASSERT_EQUAL(std::string("1M"), Changes(diff));
	AssertApplies({"a"}, {"b"}, diff);
}


void
LineDiffTest::TestFormatUnifiedDiff()
{
	Lines oldLines = {"a", "b", "c"};
	Lines newLines = {"a", "x", "c", "d"};
	LineDiff diff = DiffLines(oldLines, newLines);
	CPPUNIT_ASSERT_EQUAL(std::string(
		"@@ -1,3 +1,4 @@\n"
		" a\n"
		"-b\n"
		"+x\n"
		" c\n"
		"+d\n"), FormatUnifiedDiff(diff));
	CPPUNIT_ASSERT_EQUAL(std::string("2M 4A"), Changes(diff));
	AssertApplies(oldLines, newLines, diff);
}


// Without context an empty range names the line before it.
void
LineDiffTest::TestZeroContext()
{
	Lines oldLines = Numbered(10);

	Lines newLines = oldLines;
	newLines.insert(newLines.begin() + 5, {"new a", "new b"});
	LineDiff diff = DiffLines(oldLines, newLines, 0);
	CPPUNIT_ASSERT_EQUAL(std::string("@@ -5,0 +6,2 @@"), Headers(diff));
	AssertApplies(oldLines, newLines, diff);

	newLines = oldLines;
	newLines.erase(newLines.begin() + 2);
	newLines[6] = "changed 8";
	diff = DiffLines(oldLines, newLines, 0);
	CPPUNIT_ASSERT_EQUAL(std::string("@@ -3 +2,0 @@ @@ -8 +7 @@"),
		Headers(diff));
	AssertApplies(oldLines, newLines, diff);
}


// A rewrite beyond the edit distance cap is one hunk of removals and
// additions, and quick.
void
LineDiffTest::TestEditDistanceCap()
{
	Lines oldLines = Numbered(3000, "old");
	Lines newLines = Numbered(3000, "new");

	std::chrono::steady_clock::time_point start
		= std::chrono::steady_clock::now();
	LineDiff diff = DiffLines(oldLines, newLines);
	std::chrono::steady_clock::duration elapsed
		= std::chrono::steady_clock::now() - start;
	CPPUNIT_ASSERT(elapsed < std::chrono::seconds(2));

	CPPUNIT_ASSERT_EQUAL(std::string("@@ -1,3000 +1,3000 @@"),
		Headers(diff));
	const DiffHunk& hunk = diff.hunks[0];
	CPPUNIT_ASSERT_EQUAL(size_t(6000), hunk.lines.size());
	CPPUNIT_ASSERT_EQUAL(std::string(3000, '-') + std::string(3000, '+'),
		Kinds(hunk));
	AssertApplies(oldLines, newLines, diff);

	// The common prefix and suffix stay context around the rewrite.
	Lines same = Numbered(5, "same");
	oldLines.insert(oldLines.begin(), same.begin(), same.end());
	oldLines.insert(oldLines.end(), same.begin(), same.end());
	newLines.insert(newLines.begin(), same.begin(), same.end());
	newLines.insert(newLines.end(), same.begin(), same.end());
	diff = DiffLines(oldLines, newLines);
	CPPUNIT_ASSERT_EQUAL(std::string("@@ -3,3006 +3,3006 @@"),
		Headers(diff));
	CPPUNIT_ASSERT_EQUAL(std::string("   ") + std::string(3000, '-')
		+ std::string(3000, '+') + "   ", Kinds(diff.hunks[0]));
	AssertApplies(oldLines, newLines, diff);
}


// Each fixture's .diff is the output of
// "diff -U3 <name>.old <name>.new | tail -n +3".
void
LineDiffTest::TestFixtures()
{
	const char* names[] = {"insert", "delete", "replace", "two-hunks",
		"source-edit"};
	for (const char* name : names) {
		std::string base = SourcePath(std::string("tests/fixtures/diff/")
			+ name);
		std::string oldText = ReadTextFile(base + ".old");
		std::string newText = ReadTextFile(base + ".new");
		std::string expected = ReadTextFile(base + ".diff");
		CPPUNIT_ASSERT_MESSAGE(name, !oldText.empty() && !newText.empty()
			&& !expected.empty());

		Lines oldLines = SplitLines(oldText);
		Lines newLines = SplitLines(newText);
		LineDiff diff = DiffLines(oldLines, newLines);
		CPPUNIT_ASSERT_EQUAL_MESSAGE(name, expected, FormatUnifiedDiff(diff));

		Lines result;
		std::string error;
		CPPUNIT_ASSERT_MESSAGE(std::string(name) + ": " + error,
			Apply(oldLines, diff, result, error));
		CPPUNIT_ASSERT_MESSAGE(name, result == newLines);
	}
}


CppUnit::Test*
LineDiffTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("LineDiffTest");
	suite->addTest(new CppUnit::TestCaller<LineDiffTest>("SplitLines",
		&LineDiffTest::TestSplitLines));
	suite->addTest(new CppUnit::TestCaller<LineDiffTest>("Identical",
		&LineDiffTest::TestIdentical));
	suite->addTest(new CppUnit::TestCaller<LineDiffTest>("EmptyOld",
		&LineDiffTest::TestEmptyOld));
	suite->addTest(new CppUnit::TestCaller<LineDiffTest>("EmptyNew",
		&LineDiffTest::TestEmptyNew));
	suite->addTest(new CppUnit::TestCaller<LineDiffTest>("BothEmpty",
		&LineDiffTest::TestBothEmpty));
	suite->addTest(new CppUnit::TestCaller<LineDiffTest>("Insertion",
		&LineDiffTest::TestInsertion));
	suite->addTest(new CppUnit::TestCaller<LineDiffTest>("Deletion",
		&LineDiffTest::TestDeletion));
	suite->addTest(new CppUnit::TestCaller<LineDiffTest>("Replacement",
		&LineDiffTest::TestReplacement));
	suite->addTest(new CppUnit::TestCaller<LineDiffTest>("FarApartChanges",
		&LineDiffTest::TestFarApartChanges));
	suite->addTest(new CppUnit::TestCaller<LineDiffTest>("MergeDistance",
		&LineDiffTest::TestMergeDistance));
	suite->addTest(new CppUnit::TestCaller<LineDiffTest>("Clipping",
		&LineDiffTest::TestClipping));
	suite->addTest(new CppUnit::TestCaller<LineDiffTest>("OneLineFile",
		&LineDiffTest::TestOneLineFile));
	suite->addTest(new CppUnit::TestCaller<LineDiffTest>("FormatUnifiedDiff",
		&LineDiffTest::TestFormatUnifiedDiff));
	suite->addTest(new CppUnit::TestCaller<LineDiffTest>("ZeroContext",
		&LineDiffTest::TestZeroContext));
	suite->addTest(new CppUnit::TestCaller<LineDiffTest>("EditDistanceCap",
		&LineDiffTest::TestEditDistanceCap));
	suite->addTest(new CppUnit::TestCaller<LineDiffTest>("Fixtures",
		&LineDiffTest::TestFixtures));
	return suite;
}
