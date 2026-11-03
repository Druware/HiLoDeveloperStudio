// Part of Markedly (Druware Software Designs), copied from libs/markedlykit
// at commit 80fb040; see third_party/markedly/PROVENANCE.md for the licence.
// Ported to HaikuCode's test harness from
// libs/markedlykit/tests/AdapterTests.cpp.
/*
 * AdapterTests.cpp -- focused tests for the md4c adapter obligations (§4.3).
 *
 * The fixtures exercise every H-item in context; these pin each one in
 * isolation (H2, H3 and H4 especially) so a regression names its cause. Each
 * expected tree is written out in the canonical form.
 */


#include <exception>
#include <string>

#include <markedlykit/CanonicalText.h>
#include <markedlykit/MarkdownParser.h>

#include "../third_party/markedly/kit/third_party/md4c/md4c.h"
#include "MarkedlyTestSupport.h"
#include "TestHarness.h"


using namespace markedlykit;


static std::string
Tree(const std::string& markdown)
{
	try {
		return canonicalText(parse(markdown));
	} catch (const std::exception& exception) {
		return std::string("<threw: ") + exception.what() + ">";
	}
}



TEST(MarkedlyAdapterH1FlagSet)
{
	// H1: the flag set
	EXPECT_TRUE_MSG(md4cFlags() == (unsigned)(MD_FLAG_TABLES
		| MD_FLAG_STRIKETHROUGH | MD_FLAG_TASKLISTS
		| MD_FLAG_PERMISSIVEAUTOLINKS),
		"H1: tables, strikethrough, tasks and the three permissive autolinks");
	EXPECT_TRUE_MSG(
		(md4cFlags() & (MD_FLAG_FOOTNOTES | MD_FLAG_ADMONITIONS)) == 0,
		"H1: not MD_DIALECT_GITHUB (no footnotes, no admonitions)");
	// Without the footnote extension "[^1]: Footnote." is what CommonMark
	// makes of it: a link reference definition with the label "^1".
	EXPECT_STREQ_MSG(Tree("Note[^1].\n\n[^1]: Footnote.\n"), std::string(
		"document\n"
		"  paragraph\n"
		"    text \"Note\"\n"
		"    link href=\"Footnote.\" safe=false\n"
		"      text \"^1\"\n"
		"    text \".\"\n"),
		"H1: no footnotes -- [^1]: is an ordinary link reference definition");
	EXPECT_STREQ_MSG(Tree("Note[^2].\n"), std::string(
		"document\n"
		"  paragraph\n"
		"    text \"Note[^2].\"\n"),
		"H1: an undefined footnote reference is ordinary text");
	EXPECT_STREQ_MSG(Tree("> [!NOTE]\n> Text\n"), std::string(
		"document\n"
		"  blockquote\n"
		"    paragraph\n"
		"      text \"[!NOTE]\"\n"
		"      softbreak\n"
		"      text \"Text\"\n"),
		"H1: admonition syntax is an ordinary quote");
	EXPECT_STREQ_MSG(Tree("==mark== ^sup^ ++ins++ $x$ [[wiki]]\n"), std::string(
		"document\n"
		"  paragraph\n"
		"    text \"==mark== ^sup^ ++ins++ $x$ [[wiki]]\"\n"),
		"H1: highlight, superscript, insert, math, wiki links stay text");
	EXPECT_STREQ_MSG(Tree("\"quotes\" -- dashes...\n"), std::string(
		"document\n"
		"  paragraph\n"
		"    text \"\\\"quotes\\\" -- dashes...\"\n"),
		"H1: no smart punctuation");
}


TEST(MarkedlyAdapterH2TightItemsGetAParagraph)
{
	// H2: tight items get a paragraph
	EXPECT_STREQ_MSG(Tree("- one\n- two\n"), std::string(
		"document\n"
		"  list ordered=false tight=true\n"
		"    item\n"
		"      paragraph\n"
		"        text \"one\"\n"
		"    item\n"
		"      paragraph\n"
		"        text \"two\"\n"),
		"H2: text of a tight item is wrapped in a paragraph");
	EXPECT_STREQ_MSG(Tree("- *em* first\n"), std::string(
		"document\n"
		"  list ordered=false tight=true\n"
		"    item\n"
		"      paragraph\n"
		"        emphasis\n"
		"          text \"em\"\n"
		"        text \" first\"\n"),
		"H2: an item starting with a span still gets one paragraph");
	EXPECT_STREQ_MSG(Tree("- a\n  b\n- c\n"), std::string(
		"document\n"
		"  list ordered=false tight=true\n"
		"    item\n"
		"      paragraph\n"
		"        text \"a\"\n"
		"        softbreak\n"
		"        text \"b\"\n"
		"    item\n"
		"      paragraph\n"
		"        text \"c\"\n"),
		"H2: a soft break stays inside the one paragraph");
	EXPECT_STREQ_MSG(Tree("- a\n  - b\n  c\n"), std::string(
		"document\n"
		"  list ordered=false tight=true\n"
		"    item\n"
		"      paragraph\n"
		"        text \"a\"\n"
		"      list ordered=false tight=true\n"
		"        item\n"
		"          paragraph\n"
		"            text \"b\"\n"
		"            softbreak\n"
		"            text \"c\"\n"),
		"H2: a nested list closes the implicit paragraph (lazy line joins b)");
	EXPECT_STREQ_MSG(Tree("- a\n  ```\n  x\n  ```\n- b\n"), std::string(
		"document\n"
		"  list ordered=false tight=true\n"
		"    item\n"
		"      paragraph\n"
		"        text \"a\"\n"
		"      codeblock \"x\\n\"\n"
		"    item\n"
		"      paragraph\n"
		"        text \"b\"\n"),
		"H2: text, then a block, in one tight item");
	EXPECT_STREQ_MSG(Tree("1. a\n\n2. b\n"), std::string(
		"document\n"
		"  list ordered=true start=1 tight=false\n"
		"    item\n"
		"      paragraph\n"
		"        text \"a\"\n"
		"    item\n"
		"      paragraph\n"
		"        text \"b\"\n"),
		"H2: loose lists keep md4c's own paragraphs (no doubling)");
	EXPECT_STREQ_MSG(Tree("7) x\n"), std::string(
		"document\n"
		"  list ordered=true start=7 tight=true\n"
		"    item\n"
		"      paragraph\n"
		"        text \"x\"\n"),
		"H2: start comes from MD_BLOCK_OL_DETAIL.start");
	EXPECT_STREQ_MSG(Tree("-\n- b\n"), std::string(
		"document\n"
		"  list ordered=false tight=true\n"
		"    item\n"
		"    item\n"
		"      paragraph\n"
		"        text \"b\"\n"),
		"H2: an empty item has no paragraph");
	EXPECT_STREQ_MSG(Tree("> - q\n"), std::string(
		"document\n"
		"  blockquote\n"
		"    list ordered=false tight=true\n"
		"      item\n"
		"        paragraph\n"
		"          text \"q\"\n"),
		"H2: inside a block quote too");
}


TEST(MarkedlyAdapterH3Entities)
{
	// H3: entities
	EXPECT_STREQ_MSG(decodeEntity("&copy;"), std::string("\xC2\xA9"),
		"H3: named entity through entity_lookup");
	EXPECT_STREQ_MSG(decodeEntity("&amp;"), std::string("&"), "H3: &amp;");
	EXPECT_STREQ_MSG(decodeEntity("&ngE;"),
		std::string("\xE2\x89\xA7\xCC\xB8"), "H3: a two-code-point entity");
	EXPECT_STREQ_MSG(decodeEntity("&#35;"), std::string("#"),
		"H3: decimal numeric entity");
	EXPECT_STREQ_MSG(decodeEntity("&#x263A;"), std::string("\xE2\x98\xBA"),
		"H3: hexadecimal numeric entity");
	EXPECT_STREQ_MSG(decodeEntity("&#X1F600;"), std::string("\xF0\x9F\x98\x80"),
		"H3: uppercase X, astral code point");
	EXPECT_STREQ_MSG(decodeEntity("&#0;"), std::string("\xEF\xBF\xBD"),
		"H3: &#0; becomes U+FFFD");
	EXPECT_STREQ_MSG(decodeEntity("&#xD800;"), std::string("\xEF\xBF\xBD"),
		"H3: a surrogate becomes U+FFFD");
	EXPECT_STREQ_MSG(decodeEntity("&#x110000;"), std::string("\xEF\xBF\xBD"),
		"H3: above U+10FFFF becomes U+FFFD");
	EXPECT_STREQ_MSG(decodeEntity("&#9999999;"), std::string("\xEF\xBF\xBD"),
		"H3: a seven-digit decimal above U+10FFFF becomes U+FFFD");
	EXPECT_STREQ_MSG(decodeEntity("&bogus;"), std::string("&bogus;"),
		"H3: an unknown name stays as written");
	EXPECT_STREQ_MSG(Tree("&lt;tag&gt; &quot;q&quot; &nbsp;.\n"), std::string(
		"document\n"
		"  paragraph\n"
		"    text \"<tag> \\\"q\\\" \xC2\xA0.\"\n"),
		"H3: entities in text are decoded and merged into one text node");
	EXPECT_STREQ_MSG(
		Tree("[a](https://x.example/?a=1&amp;b=2 \"T&eacute;&#33;\")\n"),
		std::string(
		"document\n"
		"  paragraph\n"
		"    link href=\"https://x.example/?a=1&b=2\" safe=true"
			" title=\"T\xC3\xA9!\"\n"
		"      text \"a\"\n"),
		"H3: entities in MD_ATTRIBUTE pieces (href and title)");
	EXPECT_STREQ_MSG(Tree("![x](i&#46;png \"&copy;\")\n"), std::string(
		"document\n"
		"  paragraph\n"
		"    image src=\"i.png\" alt=\"x\" title=\"\xC2\xA9\"\n"),
		"H3: entities in image src and title");
	EXPECT_STREQ_MSG(Tree("```p&#121;thon\nx\n```\n"), std::string(
		"document\n"
		"  codeblock info=\"python\" \"x\\n\"\n"),
		"H3/H5: entities in the info string");
	EXPECT_STREQ_MSG(Tree("```a\\_b c\nx\n```\n"), std::string(
		"document\n"
		"  codeblock info=\"a_b\" \"x\\n\"\n"),
		"H5: escapes processed in info, first word only");
	EXPECT_STREQ_MSG(Tree("[x](/a\\_b)\n"), std::string(
		"document\n"
		"  paragraph\n"
		"    link href=\"/a_b\" safe=false\n"
		"      text \"x\"\n"),
		"N1: backslash escapes removed in href");
	EXPECT_STREQ_MSG(Tree(std::string("a\0b\n", 4)), std::string(
		"document\n"
		"  paragraph\n"
		"    text \"a\xEF\xBF\xBD" "b\"\n"),
		"H3: MD_TEXT_NULLCHAR becomes U+FFFD");
	EXPECT_STREQ_MSG(Tree("`&amp;`\n"), std::string(
		"document\n"
		"  paragraph\n"
		"    code \"&amp;\"\n"),
		"H3: no entity decoding inside a code span");
}


TEST(MarkedlyAdapterH4AutolinkTrailingPunctuation)
{
	// H4: trailing punctuation on extended autolinks
	EXPECT_TRUE_MSG(autolinkTrailingTrim("https://example.com/end.") == 1,
		"H4: a final full stop is trimmed");
	EXPECT_TRUE_MSG(autolinkTrailingTrim("https://example.com/a?!.,:*_~") == 8,
		"H4: every trailing ? ! . , : * _ ~ is trimmed");
	EXPECT_TRUE_MSG(autolinkTrailingTrim("https://e.example/a.b") == 0,
		"H4: interior punctuation stays");
	EXPECT_TRUE_MSG(autolinkTrailingTrim("https://e.example/(a))") == 1,
		"H4: one unmatched closing parenthesis is trimmed");
	EXPECT_TRUE_MSG(autolinkTrailingTrim("https://e.example/(a)") == 0,
		"H4: a balanced closing parenthesis stays");
	EXPECT_TRUE_MSG(autolinkTrailingTrim("https://e.example/a&hl;") == 4,
		"H4: an entity-like &name; at the end is trimmed");
	EXPECT_TRUE_MSG(autolinkTrailingTrim("https://e.example/a;") == 0,
		"H4: a plain final ; stays");
	EXPECT_TRUE_MSG(autolinkTrailingTrim("https://e.example/a&;") == 0,
		"H4: '&;' is not entity-like");
	EXPECT_TRUE_MSG(autolinkTrailingTrim("https://e.example/a.).") == 3,
		"H4: the rule is applied repeatedly");
	EXPECT_STREQ_MSG(Tree("See https://example.com/end.\n"), std::string(
		"document\n"
		"  paragraph\n"
		"    text \"See \"\n"
		"    link href=\"https://example.com/end\" safe=true\n"
		"      text \"https://example.com/end\"\n"
		"    text \".\"\n"),
		"H4: md4c's trailing '.' moves out of href and text");
	EXPECT_STREQ_MSG(Tree("Go to www.example.com/a. Then stop.\n"), std::string(
		"document\n"
		"  paragraph\n"
		"    text \"Go to \"\n"
		"    link href=\"http://www.example.com/a\" safe=true\n"
		"      text \"www.example.com/a\"\n"
		"    text \". Then stop.\"\n"),
		"H4: www. links too, and the moved text merges with what follows");
	EXPECT_STREQ_MSG(Tree("(see https://example.com/a_b_)\n"), std::string(
		"document\n"
		"  paragraph\n"
		"    text \"(see \"\n"
		"    link href=\"https://example.com/a_b\" safe=true\n"
		"      text \"https://example.com/a_b\"\n"
		"    text \"_)\"\n"),
		"H4: a trailing underscore is trimmed");
	EXPECT_STREQ_MSG(Tree("<https://example.com/end.>\n"), std::string(
		"document\n"
		"  paragraph\n"
		"    link href=\"https://example.com/end.\" safe=true\n"
		"      text \"https://example.com/end.\"\n"),
		"H4: angle autolinks are not trimmed");
	EXPECT_STREQ_MSG(Tree("Mail dru@example.com.\n"), std::string(
		"document\n"
		"  paragraph\n"
		"    text \"Mail \"\n"
		"    link href=\"mailto:dru@example.com\" safe=true\n"
		"      text \"dru@example.com\"\n"
		"    text \".\"\n"),
		"H4/H8: a bare email gains mailto: and loses the full stop");
	EXPECT_STREQ_MSG(Tree("[https://example.com/x.](https://example.com/y)\n"),
		std::string(
		"document\n"
		"  paragraph\n"
		"    link href=\"https://example.com/y\" safe=true\n"
		"      text \"https://example.com/x.\"\n"),
		"H4: an ordinary link whose text looks like a URL is untouched");
}


TEST(MarkedlyAdapterH5CodeBlocks)
{
	// H5: code blocks
	EXPECT_STREQ_MSG(Tree("```\n```\n"), std::string(
		"document\n"
		"  codeblock \"\"\n"), "H5/N7: an empty block is \"\"");
	EXPECT_STREQ_MSG(Tree("```\na\n\n\nb\n```\n"), std::string(
		"document\n"
		"  codeblock \"a\\n\\n\\nb\\n\"\n"),
		"N7: interior blank lines are kept");
	EXPECT_STREQ_MSG(Tree("```\nunterminated"), std::string(
		"document\n"
		"  codeblock \"unterminated\\n\"\n"),
		"N7: the last line is terminated even at the end of the input");
	EXPECT_STREQ_MSG(Tree("> ```\n> \tfoo\n>\tbar\n> ```\n"), std::string(
		"document\n"
		"  blockquote\n"
		"    codeblock \"\\tfoo\\n  bar\\n\"\n"),
		"N7: a leading tab is kept; a tab partly used by '>' leaves spaces");
	EXPECT_STREQ_MSG(Tree("\t\tdeeper\n"), std::string(
		"document\n"
		"  codeblock \"\\tdeeper\\n\"\n"),
		"N7: indented code loses one tab of block indent and keeps the rest");
	EXPECT_STREQ_MSG(Tree("    a\tb\n"), std::string(
		"document\n"
		"  codeblock \"a\\tb\\n\"\n"),
		"N7: an interior tab is kept");
	EXPECT_STREQ_MSG(Tree("<div>\n\tx\n</div>\n"), std::string(
		"document\n"
		"  html \"<div>\\n\\tx\\n</div>\\n\"\n"),
		"N8: a leading tab in an HTML block is kept");
}


TEST(MarkedlyAdapterH6ImageAlt)
{
	// H6: image alt
	EXPECT_STREQ_MSG(Tree("![a ![b](c) *d* `e` <i>f</i>\ng](u)\n"), std::string(
		"document\n"
		"  paragraph\n"
		"    image src=\"u\" alt=\"a b d e f g\"\n"),
		"H6/N10: nested image, emphasis, code, HTML and a break in alt");
	EXPECT_STREQ_MSG(Tree("![&copy; x](u)\n"), std::string(
		"document\n"
		"  paragraph\n"
		"    image src=\"u\" alt=\"\xC2\xA9 x\"\n"),
		"H6: entities in alt are decoded");
}


TEST(MarkedlyAdapterH7Tasks)
{
	// H7: tasks
	EXPECT_STREQ_MSG(Tree("- [ ] a\n- [x] b\n- [X] c\n- [y] d\n"), std::string(
		"document\n"
		"  list ordered=false tight=true\n"
		"    item task=unchecked\n"
		"      paragraph\n"
		"        text \"a\"\n"
		"    item task=checked\n"
		"      paragraph\n"
		"        text \"b\"\n"
		"    item task=checked\n"
		"      paragraph\n"
		"        text \"c\"\n"
		"    item\n"
		"      paragraph\n"
		"        text \"[y] d\"\n"),
		"H7: ' ', x and X; anything else is plain text");
}


TEST(MarkedlyAdapterH9BreaksHtmlTables)
{
	// H9: breaks, HTML, tables
	EXPECT_STREQ_MSG(Tree("a\nb  \nc\\\nd\n"), std::string(
		"document\n"
		"  paragraph\n"
		"    text \"a\"\n"
		"    softbreak\n"
		"    text \"b\"\n"
		"    linebreak\n"
		"    text \"c\"\n"
		"    linebreak\n"
		"    text \"d\"\n"), "H9: soft and hard breaks");
	EXPECT_STREQ_MSG(Tree("a <span\nclass=\"x\">b</span> <b><i>c</i></b>\n"),
		std::string(
		"document\n"
		"  paragraph\n"
		"    text \"a \"\n"
		"    inlinehtml \"<span\\nclass=\\\"x\\\">\"\n"
		"    text \"b\"\n"
		"    inlinehtml \"</span>\"\n"
		"    text \" \"\n"
		"    inlinehtml \"<b>\"\n"
		"    inlinehtml \"<i>\"\n"
		"    text \"c\"\n"
		"    inlinehtml \"</i>\"\n"
		"    inlinehtml \"</b>\"\n"),
		"N8: a tag spanning lines is one node; adjacent tags are two");
	EXPECT_STREQ_MSG(Tree("<!--\nopen comment\n\n"), std::string(
		"document\n"
		"  html \"<!--\\nopen comment\\n\"\n"),
		"N8: no trailing blank lines in an html literal");
	EXPECT_STREQ_MSG(Tree("| a | b |\n|---|--:|\n| 1 |\n| 1 | 2 | 3 |\n"),
		std::string(
		"document\n"
		"  table columns=none,right\n"
		"    row header=true\n"
		"      cell\n"
		"        text \"a\"\n"
		"      cell\n"
		"        text \"b\"\n"
		"    row\n"
		"      cell\n"
		"        text \"1\"\n"
		"      cell\n"
		"    row\n"
		"      cell\n"
		"        text \"1\"\n"
		"      cell\n"
		"        text \"2\"\n"),
		"H9/N5: rows padded and truncated to the header's columns");
	EXPECT_STREQ_MSG(Tree("| a |\n|:-:|\n"), std::string(
		"document\n"
		"  table columns=center\n"
		"    row header=true\n"
		"      cell\n"
		"        text \"a\"\n"),
		"H9: a table with no body rows");
}


TEST(MarkedlyAdapterH10AndRobustness)
{
	// H10 and robustness
	EXPECT_STREQ_MSG(Tree("a\\*b\\*c &amp; d\n"), std::string(
		"document\n"
		"  paragraph\n"
		"    text \"a*b*c & d\"\n"),
		"H10: escapes and entities split md4c's text; one node results");
	EXPECT_STREQ_MSG(Tree(""), std::string("document\n"),
		"an empty document is just the root");
	EXPECT_STREQ_MSG(Tree("\n\n   \n"), std::string("document\n"),
		"a blank document is just the root");

	// Pathological input must not crash or throw.
	{
		std::string deep(5000, '>');
		deep += " x\n";
		std::string brackets(20000, '[');
		std::string stars;
		for (int i = 0; i < 5000; i++)
			stars += "*a ";
		bool threw = false;
		try {
			parse(deep);
			parse(brackets);
			parse(stars);
			parse(std::string("\xFF\xFE\x00", 3));
		} catch (...) {
			threw = true;
		}
		EXPECT_TRUE_MSG(!threw, "deep nesting and bracket floods parse without "
			"throwing");
	}
}
