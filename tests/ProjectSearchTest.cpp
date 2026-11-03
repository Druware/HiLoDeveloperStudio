/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

#include "ProjectSearch.h"
#include "TestHarness.h"
#include "TestUtilities.h"


using namespace HaikuCode;
using namespace HaikuCodeTest;


static bool
WriteTextFile(const std::string& path, const std::string& text)
{
	std::ofstream file(path, std::ios::binary);
	file << text;
	return file.good();
}


TEST(ProjectSearchSeveralMatchesOnOneLine)
{
	std::vector<SearchMatch> matches = SearchText(
		"first line\n  foo = foo + foo;\nlast\n", "foo", true, "a.cpp");
	EXPECT_EQ(matches.size(), 3u);
	if (matches.size() != 3)
		return;

	const int32_t columns[] = { 2, 8, 14 };
	for (size_t i = 0; i < matches.size(); i++) {
		EXPECT_STREQ(matches[i].path, "a.cpp");
		EXPECT_EQ(matches[i].line, 2);
		EXPECT_EQ(matches[i].column, columns[i]);
		EXPECT_EQ(matches[i].length, 3);
		EXPECT_STREQ(matches[i].lineText, "  foo = foo + foo;");
	}
}


TEST(ProjectSearchMatchCase)
{
	const std::string text = "Foo\nfoo\nFOO bar fOo\n";

	std::vector<SearchMatch> matches = SearchText(text, "foo", true, "a");
	EXPECT_EQ(matches.size(), 1u);
	if (matches.size() == 1)
		EXPECT_EQ(matches[0].line, 2);

	matches = SearchText(text, "foo", false, "a");
	EXPECT_EQ(matches.size(), 4u);
	if (matches.size() == 4) {
		EXPECT_EQ(matches[0].line, 1);
		EXPECT_EQ(matches[1].line, 2);
		EXPECT_EQ(matches[2].line, 3);
		EXPECT_EQ(matches[2].column, 0);
		EXPECT_EQ(matches[3].line, 3);
		EXPECT_EQ(matches[3].column, 8);
	}

	// Only ASCII letters are folded.
	EXPECT_EQ(SearchText("\xC3\x84", "\xC3\xA4", false, "a").size(), 0u);
}


TEST(ProjectSearchLastLineWithoutNewline)
{
	std::vector<SearchMatch> matches = SearchText("one\ntwo\nend here",
		"here", true, "a");
	EXPECT_EQ(matches.size(), 1u);
	if (matches.size() != 1)
		return;
	EXPECT_EQ(matches[0].line, 3);
	EXPECT_EQ(matches[0].column, 4);
	EXPECT_STREQ(matches[0].lineText, "end here");
}


TEST(ProjectSearchCrlfLineText)
{
	std::vector<SearchMatch> matches = SearchText("a\r\nb word\r\nc\r\n",
		"word", true, "a");
	EXPECT_EQ(matches.size(), 1u);
	if (matches.size() != 1)
		return;
	EXPECT_EQ(matches[0].line, 2);
	EXPECT_EQ(matches[0].column, 2);
	EXPECT_STREQ(matches[0].lineText, "b word");
}


TEST(ProjectSearchNoOverlap)
{
	std::vector<SearchMatch> matches = SearchText("aaaa", "aa", true, "a");
	EXPECT_EQ(matches.size(), 2u);
	if (matches.size() != 2)
		return;
	EXPECT_EQ(matches[0].column, 0);
	EXPECT_EQ(matches[1].column, 2);

	EXPECT_EQ(SearchText("aaa", "aa", true, "a").size(), 1u);
}


TEST(ProjectSearchEmptyOrMultilineQuery)
{
	EXPECT_EQ(SearchText("text\n", "", true, "a").size(), 0u);
	EXPECT_EQ(SearchText("text\n", "", false, "a").size(), 0u);
	EXPECT_EQ(SearchText("a\nb\n", "a\nb", true, "a").size(), 0u);
	EXPECT_EQ(SearchText("a\nb\n", "\n", false, "a").size(), 0u);
	EXPECT_EQ(SearchText("", "a", true, "a").size(), 0u);
}


TEST(ProjectSearchFiles)
{
	const std::string directory = FreshDirectory("ProjectSearchFiles");
	EXPECT_FALSE(directory.empty());
	if (directory.empty())
		return;

	const std::string mkdirCommand = "mkdir -p '" + directory + "/src'";
	EXPECT_EQ(std::system(mkdirCommand.c_str()), 0);
	EXPECT_TRUE(WriteTextFile(directory + "/src/b.cpp",
		"needle\nno\nneedle needle\n"));
	EXPECT_TRUE(WriteTextFile(directory + "/a.h", "a needle"));
	EXPECT_TRUE(WriteTextFile(directory + "/none.txt", "nothing\n"));

	const std::vector<std::string> files
		= { "src/b.cpp", "missing.cpp", "none.txt", "a.h" };
	std::vector<SearchMatch> matches = SearchFiles(directory, files,
		"needle", true, TextProvider());
	EXPECT_EQ(matches.size(), 4u);
	if (matches.size() == 4) {
		EXPECT_STREQ(matches[0].path, "src/b.cpp");
		EXPECT_EQ(matches[0].line, 1);
		EXPECT_STREQ(matches[1].path, "src/b.cpp");
		EXPECT_EQ(matches[1].line, 3);
		EXPECT_EQ(matches[1].column, 0);
		EXPECT_STREQ(matches[2].path, "src/b.cpp");
		EXPECT_EQ(matches[2].column, 7);
		EXPECT_STREQ(matches[3].path, "a.h");
		EXPECT_EQ(matches[3].column, 2);
		EXPECT_STREQ(matches[3].lineText, "a needle");
	}

	// The provider's text replaces the disk text of the file it knows.
	std::vector<std::string> asked;
	TextProvider provider = [&](const std::string& path, std::string& text) {
		asked.push_back(path);
		if (path != directory + "/a.h")
			return false;
		text = "unsaved\nneedle and NEEDLE\n";
		return true;
	};
	matches = SearchFiles(directory, files, "needle", false, provider);
	EXPECT_EQ(asked.size(), files.size());
	if (asked.size() == files.size())
		EXPECT_STREQ(asked[1], directory + "/missing.cpp");
	EXPECT_EQ(matches.size(), 5u);
	if (matches.size() == 5) {
		EXPECT_STREQ(matches[3].path, "a.h");
		EXPECT_EQ(matches[3].line, 2);
		EXPECT_EQ(matches[3].column, 0);
		EXPECT_EQ(matches[4].line, 2);
		EXPECT_EQ(matches[4].column, 11);
		EXPECT_STREQ(matches[4].lineText, "needle and NEEDLE");
	}
}
