// Part of Markedly (Druware Software Designs), copied from libs/markedlykit
// at commit 80fb040; see third_party/markedly/PROVENANCE.md for the licence.
// Ported to HaikuCode's test harness from
// libs/markedlykit/tests/PreviewTextTests.cpp.
/*
 * PreviewTextTests.cpp -- the text arithmetic behind the Haiku preview (§7).
 */


#include <cstddef>
#include <string>

#include <markedlykit/MarkdownParser.h>
#include <markedlykit/PreviewText.h>

#include "MarkedlyTestSupport.h"
#include "TestHarness.h"


using namespace markedlykit;


TEST(MarkedlyPreviewCodePointCount)
{
	EXPECT_TRUE_MSG(codePointCount("") == 0 && codePointCount("abc") == 3,
		"ASCII code points");
	EXPECT_TRUE_MSG(codePointCount("caf\xC3\xA9") == 4,
		"two-byte sequence is one");
	EXPECT_TRUE_MSG(codePointCount("\xE6\x9D\xB1\xE4\xBA\xAC") == 2,
		"CJK counts per code point (wide glyphs will not align: accepted)");
	EXPECT_TRUE_MSG(codePointCount("\xF0\x9F\x98\x80") == 1, "an emoji is one");
}


TEST(MarkedlyPreviewImagePlaceholder)
{
	EXPECT_STREQ_MSG(imagePlaceholder("a cat"), std::string("[Image: a cat]"),
		"image placeholder with alt");
	EXPECT_STREQ_MSG(imagePlaceholder(""), std::string("[Image]"),
		"image placeholder without alt");
}


TEST(MarkedlyPreviewDisplayText)
{
	RenderNode paragraph = parse("a *b* `c` <br> [](u) [d](v) ![e](w)\nf\n")
		.children[0];
	EXPECT_STREQ_MSG(displayText(paragraph),
		std::string("a b c <br> u d [Image: e] f"),
		"displayText: text, code, HTML verbatim, empty link shows href, "
		"image placeholder, break as a space");
}


TEST(MarkedlyPreviewMarkers)
{
	PreviewGlyphs glyphs;
	EXPECT_STREQ_MSG(bulletForDepth(glyphs, 0), std::string("\xE2\x80\xA2"),
		"depth 0 bullet");
	EXPECT_STREQ_MSG(bulletForDepth(glyphs, 1), std::string("\xE2\x97\xA6"),
		"depth 1 bullet");
	EXPECT_STREQ_MSG(bulletForDepth(glyphs, 2), std::string("\xE2\x96\xAA"),
		"depth 2 bullet");
	EXPECT_STREQ_MSG(bulletForDepth(glyphs, 3), std::string("\xE2\x80\xA2"),
		"bullets repeat");
	PreviewGlyphs fallback = PreviewGlyphs::Fallback();
	EXPECT_TRUE_MSG(fallback.unchecked == "[ ]" && fallback.checked == "[x]"
		&& fallback.bullet1 == "-" && fallback.bullet2 == "-"
		&& fallback.columnSeparator == "|" && fallback.horizontal == "-"
		&& fallback.cross == "+", "the §7 fallback glyphs");
	EXPECT_STREQ_MSG(orderedMarker(9, 0, 3, " "), std::string(" 9."),
		"ordered markers are right-aligned to the widest number");
	EXPECT_STREQ_MSG(orderedMarker(9, 2, 3, " "), std::string("11."),
		"the widest marker has no padding");
	EXPECT_STREQ_MSG(orderedMarker(1, 0, 1, " "), std::string("1."),
		"a single item");
}


TEST(MarkedlyPreviewTables)
{
	PreviewGlyphs glyphs;
	PreviewGlyphs fallback = PreviewGlyphs::Fallback();

	EXPECT_TRUE_MSG(parseColumns("left,center,right,none").size() == 4
		&& parseColumns("left,center,right,none")[1] == ColumnAlign::kCenter
		&& parseColumns("left,center,right,none")[3] == ColumnAlign::kNone,
		"columns parse");

	RenderNode table = parse("| L | Cen | R |\n|:--|:-:|--:|\n"
		"| caf\xC3\xA9 | x | `12345` |\n").children[0];
	TableLayout layout = layoutTable(table);
	EXPECT_TRUE_MSG(layout.widths.size() == 3 && layout.widths[0] == 4
		&& layout.widths[1] == 3 && layout.widths[2] == 5,
		"column widths are the widest cell in code points");

	size_t left = 0;
	size_t right = 0;
	cellPadding(7, 3, ColumnAlign::kLeft, left, right);
	EXPECT_TRUE_MSG(left == 0 && right == 4, "left: pad on the right");
	cellPadding(7, 3, ColumnAlign::kNone, left, right);
	EXPECT_TRUE_MSG(left == 0 && right == 4, "none: as left");
	cellPadding(7, 3, ColumnAlign::kRight, left, right);
	EXPECT_TRUE_MSG(left == 4 && right == 0, "right: pad on the left");
	cellPadding(7, 2, ColumnAlign::kCenter, left, right);
	EXPECT_TRUE_MSG(left == 2 && right == 3,
		"center: both, odd space on the right");
	cellPadding(2, 5, ColumnAlign::kCenter, left, right);
	EXPECT_TRUE_MSG(left == 0 && right == 0, "never negative");

	EXPECT_STREQ_MSG(columnSeparator(glyphs), std::string(" \xE2\x94\x82 "),
		"column separator is ' │ '");
	EXPECT_STREQ_MSG(tableRule(layout, fallback),
		std::string("----" "-+-" "---" "-+-" "-----"),
		"the header rule lines up with the separators");
	EXPECT_TRUE_MSG(codePointCount(tableRule(layout, glyphs))
		== 4 + 3 + 3 + 3 + 5, "the rule is as wide as a row");
}
