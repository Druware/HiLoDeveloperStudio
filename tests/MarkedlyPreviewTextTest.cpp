// Part of Markedly (Druware Software Designs), copied from libs/markedlykit
// at commit 80fb040; see third_party/markedly/PROVENANCE.md for the licence.
// Ported to HaikuCode's test harness from
// libs/markedlykit/tests/PreviewTextTests.cpp.
/*
 * PreviewTextTests.cpp -- the text arithmetic behind the Haiku preview (§7).
 */


#include "MarkedlyPreviewTextTest.h"

#include <cstddef>
#include <string>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include <markedlykit/MarkdownParser.h>
#include <markedlykit/PreviewText.h>

#include "MarkedlyTestSupport.h"


using namespace markedlykit;
using namespace MarkedlyTest;


MarkedlyPreviewTextTest::MarkedlyPreviewTextTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
MarkedlyPreviewTextTest::TestCodePointCount()
{
	CPPUNIT_ASSERT_MESSAGE("ASCII code points",
		codePointCount("") == 0 && codePointCount("abc") == 3);
	CPPUNIT_ASSERT_MESSAGE("two-byte sequence is one",
		codePointCount("caf\xC3\xA9") == 4);
	CPPUNIT_ASSERT_MESSAGE(
		"CJK counts per code point (wide glyphs will not align: accepted)",
		codePointCount("\xE6\x9D\xB1\xE4\xBA\xAC") == 2);
	CPPUNIT_ASSERT_MESSAGE("an emoji is one",
		codePointCount("\xF0\x9F\x98\x80") == 1);
}


void
MarkedlyPreviewTextTest::TestImagePlaceholder()
{
	CPPUNIT_ASSERT_EQUAL_MESSAGE("image placeholder with alt",
		Printable(std::string("[Image: a cat]")),
		Printable(imagePlaceholder("a cat")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("image placeholder without alt",
		Printable(std::string("[Image]")), Printable(imagePlaceholder("")));
}


void
MarkedlyPreviewTextTest::TestDisplayText()
{
	RenderNode paragraph = parse("a *b* `c` <br> [](u) [d](v) ![e](w)\nf\n")
		.children[0];
	CPPUNIT_ASSERT_EQUAL_MESSAGE(
		"displayText: text, code, HTML verbatim, empty link shows href, "
		"image placeholder, break as a space",
		Printable(std::string("a b c <br> u d [Image: e] f")),
		Printable(displayText(paragraph)));
}


void
MarkedlyPreviewTextTest::TestMarkers()
{
	PreviewGlyphs glyphs;
	CPPUNIT_ASSERT_EQUAL_MESSAGE("depth 0 bullet",
		Printable(std::string("\xE2\x80\xA2")),
		Printable(bulletForDepth(glyphs, 0)));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("depth 1 bullet",
		Printable(std::string("\xE2\x97\xA6")),
		Printable(bulletForDepth(glyphs, 1)));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("depth 2 bullet",
		Printable(std::string("\xE2\x96\xAA")),
		Printable(bulletForDepth(glyphs, 2)));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("bullets repeat",
		Printable(std::string("\xE2\x80\xA2")),
		Printable(bulletForDepth(glyphs, 3)));
	PreviewGlyphs fallback = PreviewGlyphs::Fallback();
	CPPUNIT_ASSERT_MESSAGE("the §7 fallback glyphs",
		fallback.unchecked == "[ ]" && fallback.checked == "[x]"
			&& fallback.bullet1 == "-" && fallback.bullet2 == "-"
			&& fallback.columnSeparator == "|" && fallback.horizontal == "-"
			&& fallback.cross == "+");
	CPPUNIT_ASSERT_EQUAL_MESSAGE(
		"ordered markers are right-aligned to the widest number",
		Printable(std::string(" 9.")), Printable(orderedMarker(9, 0, 3, " ")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("the widest marker has no padding",
		Printable(std::string("11.")), Printable(orderedMarker(9, 2, 3, " ")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("a single item", Printable(std::string("1.")),
		Printable(orderedMarker(1, 0, 1, " ")));
}


void
MarkedlyPreviewTextTest::TestTables()
{
	PreviewGlyphs glyphs;
	PreviewGlyphs fallback = PreviewGlyphs::Fallback();

	CPPUNIT_ASSERT_MESSAGE("columns parse",
		parseColumns("left,center,right,none").size() == 4
			&& parseColumns("left,center,right,none")[1] == ColumnAlign::kCenter
			&& parseColumns("left,center,right,none")[3] == ColumnAlign::kNone);

	RenderNode table = parse("| L | Cen | R |\n|:--|:-:|--:|\n"
		"| caf\xC3\xA9 | x | `12345` |\n").children[0];
	TableLayout layout = layoutTable(table);
	CPPUNIT_ASSERT_MESSAGE("column widths are the widest cell in code points",
		layout.widths.size() == 3 && layout.widths[0] == 4
			&& layout.widths[1] == 3 && layout.widths[2] == 5);

	size_t left = 0;
	size_t right = 0;
	cellPadding(7, 3, ColumnAlign::kLeft, left, right);
	CPPUNIT_ASSERT_MESSAGE("left: pad on the right", left == 0 && right == 4);
	cellPadding(7, 3, ColumnAlign::kNone, left, right);
	CPPUNIT_ASSERT_MESSAGE("none: as left", left == 0 && right == 4);
	cellPadding(7, 3, ColumnAlign::kRight, left, right);
	CPPUNIT_ASSERT_MESSAGE("right: pad on the left", left == 4 && right == 0);
	cellPadding(7, 2, ColumnAlign::kCenter, left, right);
	CPPUNIT_ASSERT_MESSAGE("center: both, odd space on the right",
		left == 2 && right == 3);
	cellPadding(2, 5, ColumnAlign::kCenter, left, right);
	CPPUNIT_ASSERT_MESSAGE("never negative", left == 0 && right == 0);

	CPPUNIT_ASSERT_EQUAL_MESSAGE("column separator is ' │ '",
		Printable(std::string(" \xE2\x94\x82 ")),
		Printable(columnSeparator(glyphs)));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("the header rule lines up with the separators",
		Printable(std::string("----" "-+-" "---" "-+-" "-----")),
		Printable(tableRule(layout, fallback)));
	CPPUNIT_ASSERT_MESSAGE("the rule is as wide as a row",
		codePointCount(tableRule(layout, glyphs))
			== 4 + 3 + 3 + 3 + 5);
}


CppUnit::Test*
MarkedlyPreviewTextTest::suite()
{
	CppUnit::TestSuite* suite
		= new CppUnit::TestSuite("MarkedlyPreviewTextTest");
	suite->addTest(new CppUnit::TestCaller<MarkedlyPreviewTextTest>(
		"CodePointCount", &MarkedlyPreviewTextTest::TestCodePointCount));
	suite->addTest(new CppUnit::TestCaller<MarkedlyPreviewTextTest>(
		"ImagePlaceholder", &MarkedlyPreviewTextTest::TestImagePlaceholder));
	suite->addTest(new CppUnit::TestCaller<MarkedlyPreviewTextTest>(
		"DisplayText", &MarkedlyPreviewTextTest::TestDisplayText));
	suite->addTest(new CppUnit::TestCaller<MarkedlyPreviewTextTest>("Markers",
		&MarkedlyPreviewTextTest::TestMarkers));
	suite->addTest(new CppUnit::TestCaller<MarkedlyPreviewTextTest>("Tables",
		&MarkedlyPreviewTextTest::TestTables));
	return suite;
}
