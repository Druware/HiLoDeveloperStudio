/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ProjectSearchTest.h"

#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "ProjectSearch.h"
#include "TestUtilities.h"


using namespace HiLo;
using namespace HiLoTest;


static bool
WriteTextFile(const std::string& path, const std::string& text)
{
	std::ofstream file(path, std::ios::binary);
	file << text;
	return file.good();
}


ProjectSearchTest::ProjectSearchTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
ProjectSearchTest::TestSeveralMatchesOnOneLine()
{
	std::vector<SearchMatch> matches = SearchText(
		"first line\n  foo = foo + foo;\nlast\n", "foo", true, "a.cpp");
	CPPUNIT_ASSERT_EQUAL(size_t(3), matches.size());

	const int32_t columns[] = { 2, 8, 14 };
	for (size_t i = 0; i < matches.size(); i++) {
		CPPUNIT_ASSERT_EQUAL(std::string("a.cpp"),
			std::string(matches[i].path));
		CPPUNIT_ASSERT_EQUAL(2, matches[i].line);
		CPPUNIT_ASSERT_EQUAL(matches[i].column, columns[i]);
		CPPUNIT_ASSERT_EQUAL(3, matches[i].length);
		CPPUNIT_ASSERT_EQUAL(std::string("  foo = foo + foo;"),
			std::string(matches[i].lineText));
	}
}


void
ProjectSearchTest::TestMatchCase()
{
	const std::string text = "Foo\nfoo\nFOO bar fOo\n";

	std::vector<SearchMatch> matches = SearchText(text, "foo", true, "a");
	CPPUNIT_ASSERT_EQUAL(size_t(1), matches.size());
	CPPUNIT_ASSERT_EQUAL(2, matches[0].line);

	matches = SearchText(text, "foo", false, "a");
	CPPUNIT_ASSERT_EQUAL(size_t(4), matches.size());
	CPPUNIT_ASSERT_EQUAL(1, matches[0].line);
	CPPUNIT_ASSERT_EQUAL(2, matches[1].line);
	CPPUNIT_ASSERT_EQUAL(3, matches[2].line);
	CPPUNIT_ASSERT_EQUAL(0, matches[2].column);
	CPPUNIT_ASSERT_EQUAL(3, matches[3].line);
	CPPUNIT_ASSERT_EQUAL(8, matches[3].column);

	// Only ASCII letters are folded.
	CPPUNIT_ASSERT_EQUAL(size_t(0),
		SearchText("\xC3\x84", "\xC3\xA4", false, "a").size());
}


void
ProjectSearchTest::TestLastLineWithoutNewline()
{
	std::vector<SearchMatch> matches = SearchText("one\ntwo\nend here",
		"here", true, "a");
	CPPUNIT_ASSERT_EQUAL(size_t(1), matches.size());
	CPPUNIT_ASSERT_EQUAL(3, matches[0].line);
	CPPUNIT_ASSERT_EQUAL(4, matches[0].column);
	CPPUNIT_ASSERT_EQUAL(std::string("end here"),
		std::string(matches[0].lineText));
}


void
ProjectSearchTest::TestCrlfLineText()
{
	std::vector<SearchMatch> matches = SearchText("a\r\nb word\r\nc\r\n",
		"word", true, "a");
	CPPUNIT_ASSERT_EQUAL(size_t(1), matches.size());
	CPPUNIT_ASSERT_EQUAL(2, matches[0].line);
	CPPUNIT_ASSERT_EQUAL(2, matches[0].column);
	CPPUNIT_ASSERT_EQUAL(std::string("b word"),
		std::string(matches[0].lineText));
}


void
ProjectSearchTest::TestNoOverlap()
{
	std::vector<SearchMatch> matches = SearchText("aaaa", "aa", true, "a");
	CPPUNIT_ASSERT_EQUAL(size_t(2), matches.size());
	CPPUNIT_ASSERT_EQUAL(0, matches[0].column);
	CPPUNIT_ASSERT_EQUAL(2, matches[1].column);

	CPPUNIT_ASSERT_EQUAL(size_t(1), SearchText("aaa", "aa", true, "a").size());
}


void
ProjectSearchTest::TestEmptyOrMultilineQuery()
{
	CPPUNIT_ASSERT_EQUAL(size_t(0), SearchText("text\n", "", true, "a").size());
	CPPUNIT_ASSERT_EQUAL(size_t(0),
		SearchText("text\n", "", false, "a").size());
	CPPUNIT_ASSERT_EQUAL(size_t(0),
		SearchText("a\nb\n", "a\nb", true, "a").size());
	CPPUNIT_ASSERT_EQUAL(size_t(0),
		SearchText("a\nb\n", "\n", false, "a").size());
	CPPUNIT_ASSERT_EQUAL(size_t(0), SearchText("", "a", true, "a").size());
}


void
ProjectSearchTest::TestFiles()
{
	const std::string directory = FreshDirectory("ProjectSearchFiles");
	CPPUNIT_ASSERT(!directory.empty());

	const std::string mkdirCommand = "mkdir -p '" + directory + "/src'";
	CPPUNIT_ASSERT_EQUAL(0, std::system(mkdirCommand.c_str()));
	CPPUNIT_ASSERT(WriteTextFile(directory + "/src/b.cpp",
		"needle\nno\nneedle needle\n"));
	CPPUNIT_ASSERT(WriteTextFile(directory + "/a.h", "a needle"));
	CPPUNIT_ASSERT(WriteTextFile(directory + "/none.txt", "nothing\n"));

	const std::vector<std::string> files
		= { "src/b.cpp", "missing.cpp", "none.txt", "a.h" };
	std::vector<SearchMatch> matches = SearchFiles(directory, files,
		"needle", true, TextProvider());
	CPPUNIT_ASSERT_EQUAL(size_t(4), matches.size());
	CPPUNIT_ASSERT_EQUAL(std::string("src/b.cpp"),
		std::string(matches[0].path));
	CPPUNIT_ASSERT_EQUAL(1, matches[0].line);
	CPPUNIT_ASSERT_EQUAL(std::string("src/b.cpp"),
		std::string(matches[1].path));
	CPPUNIT_ASSERT_EQUAL(3, matches[1].line);
	CPPUNIT_ASSERT_EQUAL(0, matches[1].column);
	CPPUNIT_ASSERT_EQUAL(std::string("src/b.cpp"),
		std::string(matches[2].path));
	CPPUNIT_ASSERT_EQUAL(7, matches[2].column);
	CPPUNIT_ASSERT_EQUAL(std::string("a.h"), std::string(matches[3].path));
	CPPUNIT_ASSERT_EQUAL(2, matches[3].column);
	CPPUNIT_ASSERT_EQUAL(std::string("a needle"),
		std::string(matches[3].lineText));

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
	CPPUNIT_ASSERT_EQUAL(asked.size(), files.size());
	CPPUNIT_ASSERT_EQUAL(std::string(asked[1]),
		std::string(directory + "/missing.cpp"));
	CPPUNIT_ASSERT_EQUAL(size_t(5), matches.size());
	CPPUNIT_ASSERT_EQUAL(std::string("a.h"), std::string(matches[3].path));
	CPPUNIT_ASSERT_EQUAL(2, matches[3].line);
	CPPUNIT_ASSERT_EQUAL(0, matches[3].column);
	CPPUNIT_ASSERT_EQUAL(2, matches[4].line);
	CPPUNIT_ASSERT_EQUAL(11, matches[4].column);
	CPPUNIT_ASSERT_EQUAL(std::string("needle and NEEDLE"),
		std::string(matches[4].lineText));
}


void
ProjectSearchTest::TestRegex()
{
	// Anchors work per line, a trailing '\r' is not part of the line, case
	// is ignored without matchCase, and empty matches are skipped.
	std::vector<SearchMatch> matches = SearchText(
		"int a = 12;\r\nINT b = 345;\nfoo(7)\n", "^int \\w = (\\d+);$",
		false, "a.cpp", true);
	CPPUNIT_ASSERT_EQUAL(size_t(2), matches.size());
	CPPUNIT_ASSERT_EQUAL(1, matches[0].line);
	CPPUNIT_ASSERT_EQUAL(0, matches[0].column);
	CPPUNIT_ASSERT_EQUAL(11, matches[0].length);
	CPPUNIT_ASSERT_EQUAL(std::string("int a = 12;"),
		std::string(matches[0].lineText));
	CPPUNIT_ASSERT_EQUAL(2, matches[1].line);
	CPPUNIT_ASSERT_EQUAL(12, matches[1].length);

	CPPUNIT_ASSERT(SearchText("INT b;\n", "int", true, "a.cpp", true)
		.empty());

	matches = SearchText("a1b22c333\n", "\\d*", true, "a.cpp", true);
	CPPUNIT_ASSERT_EQUAL(size_t(3), matches.size());
	CPPUNIT_ASSERT_EQUAL(1, matches[0].column);
	CPPUNIT_ASSERT_EQUAL(1, matches[0].length);
	CPPUNIT_ASSERT_EQUAL(3, matches[1].column);
	CPPUNIT_ASSERT_EQUAL(2, matches[1].length);
	CPPUNIT_ASSERT_EQUAL(6, matches[2].column);
	CPPUNIT_ASSERT_EQUAL(3, matches[2].length);

	// Without regex the same text is a plain query.
	CPPUNIT_ASSERT(SearchText("a1b22\n", "\\d*", true, "a.cpp").empty());
	CPPUNIT_ASSERT_EQUAL(size_t(1),
		SearchText("x = a.b;\n", "a.b", true, "a.cpp", false).size());
}


void
ProjectSearchTest::TestRegexInvalid()
{
	std::string error;
	CPPUNIT_ASSERT(IsValidRegex("fo+(bar)?", error));
	CPPUNIT_ASSERT(!IsValidRegex("fo(o", error));
	CPPUNIT_ASSERT(!error.empty());
	CPPUNIT_ASSERT(SearchText("fo(o\n", "fo(o", true, "a.cpp", true)
		.empty());
}


void
ProjectSearchTest::TestReplacementEdits()
{
	std::vector<SearchReplacement> edits = ReplacementEdits(
		"f(a, b);\nf(c, d);\n", "f\\((\\w), (\\w)\\)", "g($2, $1) /* $& */",
		true, true);
	CPPUNIT_ASSERT_EQUAL(size_t(2), edits.size());
	CPPUNIT_ASSERT_EQUAL(size_t(0), edits[0].start);
	CPPUNIT_ASSERT_EQUAL(size_t(7), edits[0].length);
	CPPUNIT_ASSERT_EQUAL(std::string("g(b, a) /* f(a, b) */"),
		edits[0].replacement);
	CPPUNIT_ASSERT_EQUAL(size_t(9), edits[1].start);
	CPPUNIT_ASSERT_EQUAL(std::string("g(d, c) /* f(c, d) */"),
		edits[1].replacement);

	// A plain replacement is taken as it is, $1 included.
	edits = ReplacementEdits("Foo foo\n", "foo", "$1", false, false);
	CPPUNIT_ASSERT_EQUAL(size_t(2), edits.size());
	CPPUNIT_ASSERT_EQUAL(size_t(4), edits[1].start);
	CPPUNIT_ASSERT_EQUAL(std::string("$1"), edits[1].replacement);
}


CppUnit::Test*
ProjectSearchTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("ProjectSearchTest");
	suite->addTest(new CppUnit::TestCaller<ProjectSearchTest>(
		"SeveralMatchesOnOneLine",
		&ProjectSearchTest::TestSeveralMatchesOnOneLine));
	suite->addTest(new CppUnit::TestCaller<ProjectSearchTest>("MatchCase",
		&ProjectSearchTest::TestMatchCase));
	suite->addTest(new CppUnit::TestCaller<ProjectSearchTest>(
		"LastLineWithoutNewline",
		&ProjectSearchTest::TestLastLineWithoutNewline));
	suite->addTest(new CppUnit::TestCaller<ProjectSearchTest>("CrlfLineText",
		&ProjectSearchTest::TestCrlfLineText));
	suite->addTest(new CppUnit::TestCaller<ProjectSearchTest>("NoOverlap",
		&ProjectSearchTest::TestNoOverlap));
	suite->addTest(new CppUnit::TestCaller<ProjectSearchTest>(
		"EmptyOrMultilineQuery",
		&ProjectSearchTest::TestEmptyOrMultilineQuery));
	suite->addTest(new CppUnit::TestCaller<ProjectSearchTest>("Files",
		&ProjectSearchTest::TestFiles));
	suite->addTest(new CppUnit::TestCaller<ProjectSearchTest>("Regex",
		&ProjectSearchTest::TestRegex));
	suite->addTest(new CppUnit::TestCaller<ProjectSearchTest>("RegexInvalid",
		&ProjectSearchTest::TestRegexInvalid));
	suite->addTest(new CppUnit::TestCaller<ProjectSearchTest>(
		"ReplacementEdits", &ProjectSearchTest::TestReplacementEdits));
	return suite;
}
