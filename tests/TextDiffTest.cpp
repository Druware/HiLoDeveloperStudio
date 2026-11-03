/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "TextDiffTest.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "TextDiff.h"
#include "TestUtilities.h"


using namespace HaikuCode;


// The lines first to last, each its number and '\n'.
static std::string
Lines(int32_t first, int32_t last)
{
	std::string text;
	for (int32_t line = first; line <= last; line++)
		text += std::to_string(line) + "\n";
	return text;
}


// Runs command through the shell and returns what it printed on stdout.
static std::string
CommandOutput(const std::string& command)
{
	std::string output;
	FILE* pipe = popen(command.c_str(), "r");
	if (pipe == nullptr)
		return output;
	char buffer[4096];
	size_t length;
	while ((length = fread(buffer, 1, sizeof(buffer), pipe)) > 0)
		output.append(buffer, length);
	pclose(pipe);
	return output;
}


// The hunks of a unified diff: everything after its two header lines,
// which diff(1) writes with the file names and times.
static std::string
Hunks(const std::string& diff)
{
	size_t first = diff.find('\n');
	if (first == std::string::npos)
		return std::string();
	size_t second = diff.find('\n', first + 1);
	if (second == std::string::npos)
		return std::string();
	return diff.substr(second + 1);
}


TextDiffTest::TextDiffTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
TextDiffTest::TestApplyEdits()
{
	std::string result;
	std::string error;
	CPPUNIT_ASSERT(ApplyTextEdits("one\ntwo\nthree\n",
		{ { "two", "2" }, { "three\n", "" } }, result, error));
	CPPUNIT_ASSERT_EQUAL(std::string("one\n2\n"), result);
	CPPUNIT_ASSERT_EQUAL(std::string(), error);

	// The new text may hold the old one.
	CPPUNIT_ASSERT(ApplyTextEdits("int x;\n", { { "x", "x, xx" } }, result,
		error));
	CPPUNIT_ASSERT_EQUAL(std::string("int x, xx;\n"), result);

	// No edits leave the text as it is.
	CPPUNIT_ASSERT(ApplyTextEdits("same\n", {}, result, error));
	CPPUNIT_ASSERT_EQUAL(std::string("same\n"), result);
}


void
TextDiffTest::TestApplyInOrder()
{
	// The second edit matches text that the first one wrote.
	std::string result;
	std::string error;
	CPPUNIT_ASSERT(ApplyTextEdits("alpha beta\n",
		{ { "alpha", "gamma" }, { "gamma beta", "delta" } }, result, error));
	CPPUNIT_ASSERT_EQUAL(std::string("delta\n"), result);

	// An earlier edit can make a later one's text unique, or ambiguous.
	CPPUNIT_ASSERT(ApplyTextEdits("x x\n", { { "x x", "x y" }, { "x", "z" } },
		result, error));
	CPPUNIT_ASSERT_EQUAL(std::string("z y\n"), result);
	CPPUNIT_ASSERT(!ApplyTextEdits("a b\n", { { "b", "a" }, { "a", "c" } },
		result, error));
	CPPUNIT_ASSERT_EQUAL(std::string("edit 2: the old text was found 2 times"),
		error);
}


void
TextDiffTest::TestApplyMissing()
{
	std::string result = "untouched";
	std::string error;
	CPPUNIT_ASSERT(!ApplyTextEdits("abc\n", { { "b", "B" }, { "x", "y" } },
		result, error));
	CPPUNIT_ASSERT_EQUAL(std::string("edit 2: the old text was not found"),
		error);
	CPPUNIT_ASSERT_EQUAL(std::string("untouched"), result);

	// The text must match exactly, case and spaces included.
	CPPUNIT_ASSERT(!ApplyTextEdits("Hello  world\n", { { "hello world", "" } },
		result, error));
	CPPUNIT_ASSERT_EQUAL(std::string("edit 1: the old text was not found"),
		error);
}


void
TextDiffTest::TestApplyAmbiguous()
{
	std::string result = "untouched";
	std::string error;
	CPPUNIT_ASSERT(!ApplyTextEdits("a b a b a\n", { { "a", "x" } }, result,
		error));
	CPPUNIT_ASSERT_EQUAL(std::string("edit 1: the old text was found 3 times"),
		error);
	CPPUNIT_ASSERT_EQUAL(std::string("untouched"), result);

	// Occurrences that overlap count apart.
	CPPUNIT_ASSERT(!ApplyTextEdits("aaa\n", { { "aa", "b" } }, result, error));
	CPPUNIT_ASSERT_EQUAL(std::string("edit 1: the old text was found 2 times"),
		error);

	// More of the text makes it unique.
	CPPUNIT_ASSERT(ApplyTextEdits("a b a b a\n", { { "a\n", "x\n" } }, result,
		error));
	CPPUNIT_ASSERT_EQUAL(std::string("a b a b x\n"), result);
}


void
TextDiffTest::TestApplyToEmpty()
{
	// A new file is one edit with an empty old text.
	std::string result;
	std::string error;
	CPPUNIT_ASSERT(ApplyTextEdits("", { { "", "new file\n" } }, result,
		error));
	CPPUNIT_ASSERT_EQUAL(std::string("new file\n"), result);

	// Later edits apply to the text it wrote.
	CPPUNIT_ASSERT(ApplyTextEdits("", { { "", "a\n" }, { "a", "b" } }, result,
		error));
	CPPUNIT_ASSERT_EQUAL(std::string("b\n"), result);

	CPPUNIT_ASSERT(ApplyTextEdits("", { { "", "" } }, result, error));
	CPPUNIT_ASSERT_EQUAL(std::string(), result);

	// Any other old text is not found in an empty text.
	CPPUNIT_ASSERT(!ApplyTextEdits("", { { "x", "y" } }, result, error));
	CPPUNIT_ASSERT_EQUAL(std::string("edit 1: the old text was not found"),
		error);
}


void
TextDiffTest::TestApplyEmptyOldTextOnNonEmpty()
{
	std::string result = "untouched";
	std::string error;
	CPPUNIT_ASSERT(!ApplyTextEdits("x\n", { { "", "y\n" } }, result, error));
	CPPUNIT_ASSERT_EQUAL(
		std::string("edit 1: the old text is empty, but the text is not"),
		error);
	CPPUNIT_ASSERT_EQUAL(std::string("untouched"), result);

	// It is allowed again once an earlier edit has emptied the text.
	CPPUNIT_ASSERT(ApplyTextEdits("x\n", { { "x\n", "" }, { "", "y\n" } },
		result, error));
	CPPUNIT_ASSERT_EQUAL(std::string("y\n"), result);
}


void
TextDiffTest::TestDiffEqual()
{
	CPPUNIT_ASSERT_EQUAL(std::string(), UnifiedDiff("", "", "old", "new"));
	CPPUNIT_ASSERT_EQUAL(std::string(),
		UnifiedDiff("a\nb\n", "a\nb\n", "old", "new"));
	CPPUNIT_ASSERT_EQUAL(std::string(),
		UnifiedDiff("a\nb", "a\nb", "old", "new"));
}


void
TextDiffTest::TestDiffInsert()
{
	CPPUNIT_ASSERT_EQUAL(std::string(
		"--- old\n"
		"+++ new\n"
		"@@ -2,6 +2,7 @@\n"
		" 2\n"
		" 3\n"
		" 4\n"
		"+new\n"
		" 5\n"
		" 6\n"
		" 7\n"),
		UnifiedDiff(Lines(1, 8), Lines(1, 4) + "new\n" + Lines(5, 8), "old",
			"new"));

	// At the start and at the end, with less context.
	CPPUNIT_ASSERT_EQUAL(std::string(
		"--- old\n"
		"+++ new\n"
		"@@ -1,2 +1,3 @@\n"
		"+x\n"
		" a\n"
		" b\n"),
		UnifiedDiff("a\nb\n", "x\na\nb\n", "old", "new"));
	CPPUNIT_ASSERT_EQUAL(std::string(
		"--- old\n"
		"+++ new\n"
		"@@ -1,2 +1,3 @@\n"
		" a\n"
		" b\n"
		"+c\n"),
		UnifiedDiff("a\nb\n", "a\nb\nc\n", "old", "new"));
}


void
TextDiffTest::TestDiffDelete()
{
	CPPUNIT_ASSERT_EQUAL(std::string(
		"--- old\n"
		"+++ new\n"
		"@@ -1,8 +1,6 @@\n"
		" 1\n"
		" 2\n"
		" 3\n"
		"-4\n"
		"-5\n"
		" 6\n"
		" 7\n"
		" 8\n"),
		UnifiedDiff(Lines(1, 8), Lines(1, 3) + Lines(6, 8), "old", "new"));

	// Everything, and a range of one line.
	CPPUNIT_ASSERT_EQUAL(std::string(
		"--- old\n"
		"+++ new\n"
		"@@ -1,2 +0,0 @@\n"
		"-a\n"
		"-b\n"),
		UnifiedDiff("a\nb\n", "", "old", "new"));
	CPPUNIT_ASSERT_EQUAL(std::string(
		"--- old\n"
		"+++ new\n"
		"@@ -1 +0,0 @@\n"
		"-a\n"),
		UnifiedDiff("a\n", "", "old", "new"));
}


void
TextDiffTest::TestDiffReplaceMiddle()
{
	CPPUNIT_ASSERT_EQUAL(std::string(
		"--- old\n"
		"+++ new\n"
		"@@ -2,7 +2,8 @@\n"
		" 2\n"
		" 3\n"
		" 4\n"
		"-5\n"
		"+five\n"
		"+FIVE\n"
		" 6\n"
		" 7\n"
		" 8\n"),
		UnifiedDiff(Lines(1, 9), Lines(1, 4) + "five\nFIVE\n" + Lines(6, 9),
			"old", "new"));

	// Within a change the removed lines come before the added ones.
	CPPUNIT_ASSERT_EQUAL(std::string(
		"--- old\n"
		"+++ new\n"
		"@@ -1,5 +1,5 @@\n"
		" a\n"
		"-b\n"
		"-c\n"
		"+X\n"
		"+Y\n"
		" d\n"
		" e\n"),
		UnifiedDiff("a\nb\nc\nd\ne\n", "a\nX\nY\nd\ne\n", "old", "new"));

	// Changes at both ends of the middle keep the lines they share.
	CPPUNIT_ASSERT_EQUAL(std::string(
		"--- old\n"
		"+++ new\n"
		"@@ -1,3 +1,3 @@\n"
		"-a\n"
		" b\n"
		" c\n"
		"+d\n"),
		UnifiedDiff("a\nb\nc\n", "b\nc\nd\n", "old", "new"));

	// A middle that differs in too many lines is replaced as a whole, its
	// one shared line included; the common start and end stay context.
	std::string oldText = "top\n";
	std::string newText = "top\n";
	for (int32_t i = 0; i < 1500; i++) {
		oldText += "old " + std::to_string(i) + "\n";
		newText += "new " + std::to_string(i) + "\n";
	}
	oldText += "shared\n";
	newText += "shared\n";
	for (int32_t i = 0; i < 1500; i++) {
		oldText += "old again " + std::to_string(i) + "\n";
		newText += "new again " + std::to_string(i) + "\n";
	}
	oldText += "bottom\n";
	newText += "bottom\n";
	std::string diff = UnifiedDiff(oldText, newText, "old", "new");
	CPPUNIT_ASSERT(HaikuCodeTest::Contains(diff,
		"+++ new\n@@ -1,3003 +1,3003 @@\n top\n-old 0\n"));
	CPPUNIT_ASSERT(HaikuCodeTest::Contains(diff,
		"-old again 1499\n+new 0\n"));
	CPPUNIT_ASSERT(HaikuCodeTest::Contains(diff,
		"+new again 1499\n bottom\n"));
	int32_t added = 0;
	int32_t removed = 0;
	CountDiffLines(diff, added, removed);
	CPPUNIT_ASSERT_EQUAL(3001, added);
	CPPUNIT_ASSERT_EQUAL(3001, removed);
}


void
TextDiffTest::TestDiffMultipleHunks()
{
	CPPUNIT_ASSERT_EQUAL(std::string(
		"--- old\n"
		"+++ new\n"
		"@@ -1,5 +1,6 @@\n"
		" 1\n"
		"-2\n"
		"+two\n"
		"+TWO\n"
		" 3\n"
		" 4\n"
		" 5\n"
		"@@ -15,6 +16,6 @@\n"
		" 15\n"
		" 16\n"
		" 17\n"
		"-18\n"
		"+eighteen\n"
		" 19\n"
		" 20\n"),
		UnifiedDiff(Lines(1, 20),
			"1\ntwo\nTWO\n" + Lines(3, 17) + "eighteen\n" + Lines(19, 20),
			"old", "new"));
}


void
TextDiffTest::TestDiffHunksMerged()
{
	// Six equal lines between two changes: one hunk.
	CPPUNIT_ASSERT_EQUAL(std::string(
		"--- old\n"
		"+++ new\n"
		"@@ -2,14 +2,14 @@\n"
		" 2\n"
		" 3\n"
		" 4\n"
		"-5\n"
		"+five\n"
		" 6\n"
		" 7\n"
		" 8\n"
		" 9\n"
		" 10\n"
		" 11\n"
		"-12\n"
		"+twelve\n"
		" 13\n"
		" 14\n"
		" 15\n"),
		UnifiedDiff(Lines(1, 20),
			Lines(1, 4) + "five\n" + Lines(6, 11) + "twelve\n" + Lines(13, 20),
			"old", "new"));

	// Seven: two hunks, and the line between their context in neither.
	CPPUNIT_ASSERT_EQUAL(std::string(
		"--- old\n"
		"+++ new\n"
		"@@ -2,7 +2,7 @@\n"
		" 2\n"
		" 3\n"
		" 4\n"
		"-5\n"
		"+five\n"
		" 6\n"
		" 7\n"
		" 8\n"
		"@@ -10,7 +10,7 @@\n"
		" 10\n"
		" 11\n"
		" 12\n"
		"-13\n"
		"+thirteen\n"
		" 14\n"
		" 15\n"
		" 16\n"),
		UnifiedDiff(Lines(1, 20),
			Lines(1, 4) + "five\n" + Lines(6, 12) + "thirteen\n"
				+ Lines(14, 20),
			"old", "new"));
}


void
TextDiffTest::TestDiffNoTrailingNewline()
{
	CPPUNIT_ASSERT_EQUAL(std::string(
		"--- old\n"
		"+++ new\n"
		"@@ -1,2 +1,2 @@\n"
		" a\n"
		"-b\n"
		"\\ No newline at end of file\n"
		"+c\n"
		"\\ No newline at end of file\n"),
		UnifiedDiff("a\nb", "a\nc", "old", "new"));

	// Adding the line end changes the last line.
	CPPUNIT_ASSERT_EQUAL(std::string(
		"--- old\n"
		"+++ new\n"
		"@@ -1,2 +1,2 @@\n"
		" a\n"
		"-b\n"
		"\\ No newline at end of file\n"
		"+b\n"),
		UnifiedDiff("a\nb", "a\nb\n", "old", "new"));

	// A last line without one in both texts is context with the note.
	CPPUNIT_ASSERT_EQUAL(std::string(
		"--- old\n"
		"+++ new\n"
		"@@ -1,3 +1,3 @@\n"
		"-x\n"
		"+y\n"
		" a\n"
		" b\n"
		"\\ No newline at end of file\n"),
		UnifiedDiff("x\na\nb", "y\na\nb", "old", "new"));
}


void
TextDiffTest::TestDiffEmptyOld()
{
	CPPUNIT_ASSERT_EQUAL(std::string(
		"--- /dev/null\n"
		"+++ b/new.txt\n"
		"@@ -0,0 +1,3 @@\n"
		"+a\n"
		"+b\n"
		"+c\n"),
		UnifiedDiff("", "a\nb\nc\n", "/dev/null", "b/new.txt"));
	CPPUNIT_ASSERT_EQUAL(std::string(
		"--- /dev/null\n"
		"+++ b/new.txt\n"
		"@@ -0,0 +1 @@\n"
		"+a\n"
		"\\ No newline at end of file\n"),
		UnifiedDiff("", "a", "/dev/null", "b/new.txt"));
}


void
TextDiffTest::TestDiffAgainstSystemDiff()
{
	if (std::system("command -v diff > /dev/null 2>&1") != 0) {
		// Not indented, so that the runner's reader does not take it for a
		// failure detail of the test before.
		std::cout << "note: diff is not on the PATH, skipping the comparison "
			"with diff -u" << std::endl;
		return;
	}

	// Texts whose lines all differ, so that only one shortest diff exists
	// and every diff(1) has to find the same.
	std::string largeOld;
	std::string largeNew;
	for (int32_t line = 1; line <= 300; line++) {
		std::string text = "line " + std::to_string(line) + "\n";
		largeOld += text;
		if (line % 50 == 0)
			continue;
		largeNew += line % 37 == 0
			? "changed " + std::to_string(line) + "\n" : text;
		if (line % 61 == 0)
			largeNew += "added " + std::to_string(line) + "\n";
	}
	const std::vector<std::vector<std::string>> cases = {
		{ Lines(1, 30), Lines(1, 2) + "three\n" + Lines(4, 9) + Lines(12, 20)
			+ "inserted 1\ninserted 2\n" + Lines(21, 29) + "thirty" },
		{ "", Lines(1, 3) },
		{ Lines(1, 3), "" },
		{ "a\nb", "a\nb\n" },
		{ "x\na\nb", "y\na\nb" },
		{ Lines(1, 20), Lines(1, 4) + "five\n" + Lines(6, 11) + "twelve\n"
			+ Lines(13, 20) },
		{ Lines(1, 20), Lines(1, 4) + "five\n" + Lines(6, 12) + "thirteen\n"
			+ Lines(14, 20) },
		{ largeOld, largeNew }
	};

	std::string directory = HaikuCodeTest::FreshDirectory("TextDiff");
	CPPUNIT_ASSERT(!directory.empty());
	for (size_t i = 0; i < cases.size(); i++) {
		std::string number = std::to_string(i + 1);
		std::string oldPath = directory + "/old-" + number + ".txt";
		std::string newPath = directory + "/new-" + number + ".txt";
		std::ofstream(oldPath, std::ios::binary) << cases[i][0];
		std::ofstream(newPath, std::ios::binary) << cases[i][1];

		std::string expected = CommandOutput("diff -u '" + oldPath + "' '"
			+ newPath + "'");
		CPPUNIT_ASSERT_MESSAGE("case " + number, !expected.empty());
		CPPUNIT_ASSERT_EQUAL_MESSAGE("case " + number, Hunks(expected),
			Hunks(UnifiedDiff(cases[i][0], cases[i][1], oldPath, newPath)));
	}
}


void
TextDiffTest::TestCountLines()
{
	int32_t added = -1;
	int32_t removed = -1;
	CountDiffLines("", added, removed);
	CPPUNIT_ASSERT_EQUAL(0, added);
	CPPUNIT_ASSERT_EQUAL(0, removed);

	CountDiffLines(UnifiedDiff(Lines(1, 20),
		"1\ntwo\nTWO\n" + Lines(3, 17) + "eighteen\n" + Lines(19, 20), "old",
		"new"), added, removed);
	CPPUNIT_ASSERT_EQUAL(3, added);
	CPPUNIT_ASSERT_EQUAL(2, removed);

	// Lines within a hunk that look like the header count; the notes about
	// a missing line end do not.
	const std::string diff = UnifiedDiff("-- x\nkeep\nlast", "++ y\nkeep\n",
		"old", "new");
	CPPUNIT_ASSERT_EQUAL(std::string(
		"--- old\n"
		"+++ new\n"
		"@@ -1,3 +1,2 @@\n"
		"--- x\n"
		"+++ y\n"
		" keep\n"
		"-last\n"
		"\\ No newline at end of file\n"),
		diff);
	CountDiffLines(diff, added, removed);
	CPPUNIT_ASSERT_EQUAL(1, added);
	CPPUNIT_ASSERT_EQUAL(2, removed);

	// Ranges of one line, and the diffs of two files one after the other.
	CountDiffLines(
		"--- a\n"
		"+++ a\n"
		"@@ -1 +1 @@\n"
		"-a\n"
		"+b\n"
		"--- b\n"
		"+++ b\n"
		"@@ -0,0 +1,2 @@\n"
		"+c\n"
		"+d\n",
		added, removed);
	CPPUNIT_ASSERT_EQUAL(3, added);
	CPPUNIT_ASSERT_EQUAL(1, removed);
}


// Checks the region of the two texts against the expected prefix and
// suffix, and that replacing it turns oldText into newText.
static void
CheckRegion(const std::string& oldText, const std::string& newText,
	size_t expectedPrefix, size_t expectedSuffix)
{
	size_t prefix = 99;
	size_t suffix = 99;
	ChangedRegion(oldText, newText, prefix, suffix);
	const std::string message = "\"" + oldText + "\" to \"" + newText + "\"";
	CPPUNIT_ASSERT_EQUAL_MESSAGE(message, expectedPrefix, prefix);
	CPPUNIT_ASSERT_EQUAL_MESSAGE(message, expectedSuffix, suffix);
	CPPUNIT_ASSERT_EQUAL_MESSAGE(message, newText,
		oldText.substr(0, prefix)
			+ newText.substr(prefix, newText.size() - prefix - suffix)
			+ oldText.substr(oldText.size() - suffix));
}


void
TextDiffTest::TestChangedRegion()
{
	// A replacement, an insertion and a deletion within a line.
	CheckRegion("int a = 1;\nint b;\n", "int a = 2;\nint b;\n", 8, 9);
	CheckRegion("hello world", "hello there world", 6, 5);
	CheckRegion("hello there world", "hello world", 6, 5);

	// Repeated text: the prefix takes what it can, the suffix the rest,
	// and they do not overlap.
	CheckRegion("aaa", "aaaa", 3, 0);
	CheckRegion("abcabc", "abc", 3, 0);
	CheckRegion("abc", "abc", 3, 0);
	CheckRegion("", "abc", 0, 0);
	CheckRegion("abc", "", 0, 0);

	// "\xC3\xA9" is e with an acute accent, "\xC3\xA8" one with a grave
	// accent: the prefix ends before their common first byte.
	CheckRegion("a\xC3\xA9z", "a\xC3\xA8z", 1, 1);
	// "\xC5\xA9" is u with a tilde, which ends like the acute e: the suffix
	// starts after their common last byte.
	CheckRegion("x\xC3\xA9", "x\xC5\xA9", 1, 0);
	// Two four-byte sequences that share their first two bytes and their
	// last.
	CheckRegion("\xF0\x9F\x98\x80!", "\xF0\x9F\x99\x80!", 0, 1);
	// A byte inserted after a two-byte sequence, and one before it.
	CheckRegion("\xC3\xA9", "\xC3\xA9\xC3\xA9", 2, 0);
	CheckRegion("\xC3\xA9", "x\xC3\xA9", 0, 2);
}


CppUnit::Test*
TextDiffTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("TextDiffTest");
	suite->addTest(new CppUnit::TestCaller<TextDiffTest>("ApplyEdits",
		&TextDiffTest::TestApplyEdits));
	suite->addTest(new CppUnit::TestCaller<TextDiffTest>("ApplyInOrder",
		&TextDiffTest::TestApplyInOrder));
	suite->addTest(new CppUnit::TestCaller<TextDiffTest>("ApplyMissing",
		&TextDiffTest::TestApplyMissing));
	suite->addTest(new CppUnit::TestCaller<TextDiffTest>("ApplyAmbiguous",
		&TextDiffTest::TestApplyAmbiguous));
	suite->addTest(new CppUnit::TestCaller<TextDiffTest>("ApplyToEmpty",
		&TextDiffTest::TestApplyToEmpty));
	suite->addTest(new CppUnit::TestCaller<TextDiffTest>(
		"ApplyEmptyOldTextOnNonEmpty",
		&TextDiffTest::TestApplyEmptyOldTextOnNonEmpty));
	suite->addTest(new CppUnit::TestCaller<TextDiffTest>("DiffEqual",
		&TextDiffTest::TestDiffEqual));
	suite->addTest(new CppUnit::TestCaller<TextDiffTest>("DiffInsert",
		&TextDiffTest::TestDiffInsert));
	suite->addTest(new CppUnit::TestCaller<TextDiffTest>("DiffDelete",
		&TextDiffTest::TestDiffDelete));
	suite->addTest(new CppUnit::TestCaller<TextDiffTest>(
		"DiffReplaceMiddle", &TextDiffTest::TestDiffReplaceMiddle));
	suite->addTest(new CppUnit::TestCaller<TextDiffTest>(
		"DiffMultipleHunks", &TextDiffTest::TestDiffMultipleHunks));
	suite->addTest(new CppUnit::TestCaller<TextDiffTest>(
		"DiffHunksMerged", &TextDiffTest::TestDiffHunksMerged));
	suite->addTest(new CppUnit::TestCaller<TextDiffTest>(
		"DiffNoTrailingNewline", &TextDiffTest::TestDiffNoTrailingNewline));
	suite->addTest(new CppUnit::TestCaller<TextDiffTest>("DiffEmptyOld",
		&TextDiffTest::TestDiffEmptyOld));
	suite->addTest(new CppUnit::TestCaller<TextDiffTest>(
		"DiffAgainstSystemDiff", &TextDiffTest::TestDiffAgainstSystemDiff));
	suite->addTest(new CppUnit::TestCaller<TextDiffTest>("CountLines",
		&TextDiffTest::TestCountLines));
	suite->addTest(new CppUnit::TestCaller<TextDiffTest>("ChangedRegion",
		&TextDiffTest::TestChangedRegion));
	return suite;
}
