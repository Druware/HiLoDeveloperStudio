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


#include "MarkedlyAdapterTest.h"

#include <exception>
#include <string>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include <markedlykit/CanonicalText.h>
#include <markedlykit/MarkdownParser.h>

#include "../third_party/markedly/kit/third_party/md4c/md4c.h"
#include "MarkedlyTestSupport.h"


using namespace markedlykit;
using namespace MarkedlyTest;


static std::string
Tree(const std::string& markdown)
{
	try {
		return canonicalText(parse(markdown));
	} catch (const std::exception& exception) {
		return std::string("<threw: ") + exception.what() + ">";
	}
}



MarkedlyAdapterTest::MarkedlyAdapterTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
MarkedlyAdapterTest::TestH1FlagSet()
{
	// H1: the flag set
	CPPUNIT_ASSERT_MESSAGE(
		"H1: tables, strikethrough, tasks and the three permissive autolinks",
		md4cFlags() == (unsigned)(MD_FLAG_TABLES
			| MD_FLAG_STRIKETHROUGH | MD_FLAG_TASKLISTS
			| MD_FLAG_PERMISSIVEAUTOLINKS));
	CPPUNIT_ASSERT_MESSAGE(
		"H1: not MD_DIALECT_GITHUB (no footnotes, no admonitions)",
		(md4cFlags() & (MD_FLAG_FOOTNOTES | MD_FLAG_ADMONITIONS)) == 0);
	// Without the footnote extension "[^1]: Footnote." is what CommonMark
	// makes of it: a link reference definition with the label "^1".
	CPPUNIT_ASSERT_EQUAL_MESSAGE(
		"H1: no footnotes -- [^1]: is an ordinary link reference definition",
		Printable(std::string(
			"document\n"
			"  paragraph\n"
			"    text \"Note\"\n"
			"    link href=\"Footnote.\" safe=false\n"
			"      text \"^1\"\n"
			"    text \".\"\n")),
		Printable(Tree("Note[^1].\n\n[^1]: Footnote.\n")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE(
		"H1: an undefined footnote reference is ordinary text",
		Printable(std::string(
			"document\n"
			"  paragraph\n"
			"    text \"Note[^2].\"\n")),
		Printable(Tree("Note[^2].\n")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("H1: admonition syntax is an ordinary quote",
		Printable(std::string(
			"document\n"
			"  blockquote\n"
			"    paragraph\n"
			"      text \"[!NOTE]\"\n"
			"      softbreak\n"
			"      text \"Text\"\n")),
		Printable(Tree("> [!NOTE]\n> Text\n")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE(
		"H1: highlight, superscript, insert, math, wiki links stay text",
		Printable(std::string(
			"document\n"
			"  paragraph\n"
			"    text \"==mark== ^sup^ ++ins++ $x$ [[wiki]]\"\n")),
		Printable(Tree("==mark== ^sup^ ++ins++ $x$ [[wiki]]\n")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("H1: no smart punctuation",
		Printable(std::string(
			"document\n"
			"  paragraph\n"
			"    text \"\\\"quotes\\\" -- dashes...\"\n")),
		Printable(Tree("\"quotes\" -- dashes...\n")));
}


void
MarkedlyAdapterTest::TestH2TightItemsGetAParagraph()
{
	// H2: tight items get a paragraph
	CPPUNIT_ASSERT_EQUAL_MESSAGE(
		"H2: text of a tight item is wrapped in a paragraph",
		Printable(std::string(
			"document\n"
			"  list ordered=false tight=true\n"
			"    item\n"
			"      paragraph\n"
			"        text \"one\"\n"
			"    item\n"
			"      paragraph\n"
			"        text \"two\"\n")),
		Printable(Tree("- one\n- two\n")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE(
		"H2: an item starting with a span still gets one paragraph",
		Printable(std::string(
			"document\n"
			"  list ordered=false tight=true\n"
			"    item\n"
			"      paragraph\n"
			"        emphasis\n"
			"          text \"em\"\n"
			"        text \" first\"\n")),
		Printable(Tree("- *em* first\n")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE(
		"H2: a soft break stays inside the one paragraph",
		Printable(std::string(
			"document\n"
			"  list ordered=false tight=true\n"
			"    item\n"
			"      paragraph\n"
			"        text \"a\"\n"
			"        softbreak\n"
			"        text \"b\"\n"
			"    item\n"
			"      paragraph\n"
			"        text \"c\"\n")),
		Printable(Tree("- a\n  b\n- c\n")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE(
		"H2: a nested list closes the implicit paragraph (lazy line joins b)",
		Printable(std::string(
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
			"            text \"c\"\n")),
		Printable(Tree("- a\n  - b\n  c\n")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("H2: text, then a block, in one tight item",
		Printable(std::string(
			"document\n"
			"  list ordered=false tight=true\n"
			"    item\n"
			"      paragraph\n"
			"        text \"a\"\n"
			"      codeblock \"x\\n\"\n"
			"    item\n"
			"      paragraph\n"
			"        text \"b\"\n")),
		Printable(Tree("- a\n  ```\n  x\n  ```\n- b\n")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE(
		"H2: loose lists keep md4c's own paragraphs (no doubling)",
		Printable(std::string(
			"document\n"
			"  list ordered=true start=1 tight=false\n"
			"    item\n"
			"      paragraph\n"
			"        text \"a\"\n"
			"    item\n"
			"      paragraph\n"
			"        text \"b\"\n")),
		Printable(Tree("1. a\n\n2. b\n")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE(
		"H2: start comes from MD_BLOCK_OL_DETAIL.start", Printable(std::string(
			"document\n"
			"  list ordered=true start=7 tight=true\n"
			"    item\n"
			"      paragraph\n"
			"        text \"x\"\n")),
		Printable(Tree("7) x\n")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("H2: an empty item has no paragraph",
		Printable(std::string(
			"document\n"
			"  list ordered=false tight=true\n"
			"    item\n"
			"    item\n"
			"      paragraph\n"
			"        text \"b\"\n")),
		Printable(Tree("-\n- b\n")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("H2: inside a block quote too",
		Printable(std::string(
			"document\n"
			"  blockquote\n"
			"    list ordered=false tight=true\n"
			"      item\n"
			"        paragraph\n"
			"          text \"q\"\n")),
		Printable(Tree("> - q\n")));
}


void
MarkedlyAdapterTest::TestH3Entities()
{
	// H3: entities
	CPPUNIT_ASSERT_EQUAL_MESSAGE("H3: named entity through entity_lookup",
		Printable(std::string("\xC2\xA9")), Printable(decodeEntity("&copy;")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("H3: &amp;", Printable(std::string("&")),
		Printable(decodeEntity("&amp;")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("H3: a two-code-point entity",
		Printable(std::string("\xE2\x89\xA7\xCC\xB8")),
		Printable(decodeEntity("&ngE;")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("H3: decimal numeric entity",
		Printable(std::string("#")), Printable(decodeEntity("&#35;")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("H3: hexadecimal numeric entity",
		Printable(std::string("\xE2\x98\xBA")),
		Printable(decodeEntity("&#x263A;")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("H3: uppercase X, astral code point",
		Printable(std::string("\xF0\x9F\x98\x80")),
		Printable(decodeEntity("&#X1F600;")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("H3: &#0; becomes U+FFFD",
		Printable(std::string("\xEF\xBF\xBD")),
		Printable(decodeEntity("&#0;")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("H3: a surrogate becomes U+FFFD",
		Printable(std::string("\xEF\xBF\xBD")),
		Printable(decodeEntity("&#xD800;")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("H3: above U+10FFFF becomes U+FFFD",
		Printable(std::string("\xEF\xBF\xBD")),
		Printable(decodeEntity("&#x110000;")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE(
		"H3: a seven-digit decimal above U+10FFFF becomes U+FFFD",
		Printable(std::string("\xEF\xBF\xBD")),
		Printable(decodeEntity("&#9999999;")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("H3: an unknown name stays as written",
		Printable(std::string("&bogus;")), Printable(decodeEntity("&bogus;")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE(
		"H3: entities in text are decoded and merged into one text node",
		Printable(std::string(
			"document\n"
			"  paragraph\n"
			"    text \"<tag> \\\"q\\\" \xC2\xA0.\"\n")),
		Printable(Tree("&lt;tag&gt; &quot;q&quot; &nbsp;.\n")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("H3: entities in MD_ATTRIBUTE pieces (href "
		"and title)",
		Printable(std::string(
		"document\n"
		"  paragraph\n"
		"    link href=\"https://x.example/?a=1&b=2\" safe=true"
			" title=\"T\xC3\xA9!\"\n"
		"      text \"a\"\n")),
		Printable(Tree("[a](https://x.example/?a=1&amp;b=2 "
		"\"T&eacute;&#33;\")\n")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("H3: entities in image src and title",
		Printable(std::string(
			"document\n"
			"  paragraph\n"
			"    image src=\"i.png\" alt=\"x\" title=\"\xC2\xA9\"\n")),
		Printable(Tree("![x](i&#46;png \"&copy;\")\n")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("H3/H5: entities in the info string",
		Printable(std::string(
			"document\n"
			"  codeblock info=\"python\" \"x\\n\"\n")),
		Printable(Tree("```p&#121;thon\nx\n```\n")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE(
		"H5: escapes processed in info, first word only", Printable(std::string(
			"document\n"
			"  codeblock info=\"a_b\" \"x\\n\"\n")),
		Printable(Tree("```a\\_b c\nx\n```\n")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("N1: backslash escapes removed in href",
		Printable(std::string(
			"document\n"
			"  paragraph\n"
			"    link href=\"/a_b\" safe=false\n"
			"      text \"x\"\n")),
		Printable(Tree("[x](/a\\_b)\n")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("H3: MD_TEXT_NULLCHAR becomes U+FFFD",
		Printable(std::string(
			"document\n"
			"  paragraph\n"
			"    text \"a\xEF\xBF\xBD" "b\"\n")),
		Printable(Tree(std::string("a\0b\n", 4))));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("H3: no entity decoding inside a code span",
		Printable(std::string(
			"document\n"
			"  paragraph\n"
			"    code \"&amp;\"\n")),
		Printable(Tree("`&amp;`\n")));
}


void
MarkedlyAdapterTest::TestH4AutolinkTrailingPunctuation()
{
	// H4: trailing punctuation on extended autolinks
	CPPUNIT_ASSERT_MESSAGE("H4: a final full stop is trimmed",
		autolinkTrailingTrim("https://example.com/end.") == 1);
	CPPUNIT_ASSERT_MESSAGE("H4: every trailing ? ! . , : * _ ~ is trimmed",
		autolinkTrailingTrim("https://example.com/a?!.,:*_~") == 8);
	CPPUNIT_ASSERT_MESSAGE("H4: interior punctuation stays",
		autolinkTrailingTrim("https://e.example/a.b") == 0);
	CPPUNIT_ASSERT_MESSAGE("H4: one unmatched closing parenthesis is trimmed",
		autolinkTrailingTrim("https://e.example/(a))") == 1);
	CPPUNIT_ASSERT_MESSAGE("H4: a balanced closing parenthesis stays",
		autolinkTrailingTrim("https://e.example/(a)") == 0);
	CPPUNIT_ASSERT_MESSAGE("H4: an entity-like &name; at the end is trimmed",
		autolinkTrailingTrim("https://e.example/a&hl;") == 4);
	CPPUNIT_ASSERT_MESSAGE("H4: a plain final ; stays",
		autolinkTrailingTrim("https://e.example/a;") == 0);
	CPPUNIT_ASSERT_MESSAGE("H4: '&;' is not entity-like",
		autolinkTrailingTrim("https://e.example/a&;") == 0);
	CPPUNIT_ASSERT_MESSAGE("H4: the rule is applied repeatedly",
		autolinkTrailingTrim("https://e.example/a.).") == 3);
	CPPUNIT_ASSERT_EQUAL_MESSAGE(
		"H4: md4c's trailing '.' moves out of href and text",
		Printable(std::string(
			"document\n"
			"  paragraph\n"
			"    text \"See \"\n"
			"    link href=\"https://example.com/end\" safe=true\n"
			"      text \"https://example.com/end\"\n"
			"    text \".\"\n")),
		Printable(Tree("See https://example.com/end.\n")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE(
		"H4: www. links too, and the moved text merges with what follows",
		Printable(std::string(
			"document\n"
			"  paragraph\n"
			"    text \"Go to \"\n"
			"    link href=\"http://www.example.com/a\" safe=true\n"
			"      text \"www.example.com/a\"\n"
			"    text \". Then stop.\"\n")),
		Printable(Tree("Go to www.example.com/a. Then stop.\n")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("H4: a trailing underscore is trimmed",
		Printable(std::string(
			"document\n"
			"  paragraph\n"
			"    text \"(see \"\n"
			"    link href=\"https://example.com/a_b\" safe=true\n"
			"      text \"https://example.com/a_b\"\n"
			"    text \"_)\"\n")),
		Printable(Tree("(see https://example.com/a_b_)\n")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("H4: angle autolinks are not trimmed",
		Printable(std::string(
			"document\n"
			"  paragraph\n"
			"    link href=\"https://example.com/end.\" safe=true\n"
			"      text \"https://example.com/end.\"\n")),
		Printable(Tree("<https://example.com/end.>\n")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE(
		"H4/H8: a bare email gains mailto: and loses the full stop",
		Printable(std::string(
			"document\n"
			"  paragraph\n"
			"    text \"Mail \"\n"
			"    link href=\"mailto:dru@example.com\" safe=true\n"
			"      text \"dru@example.com\"\n"
			"    text \".\"\n")),
		Printable(Tree("Mail dru@example.com.\n")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE(
		"H4: an ordinary link whose text looks like a URL is untouched",
		Printable(std::string(
		"document\n"
		"  paragraph\n"
		"    link href=\"https://example.com/y\" safe=true\n"
		"      text \"https://example.com/x.\"\n")),
		Printable(Tree("[https://example.com/x.](https://example.com/y)\n")));
}


void
MarkedlyAdapterTest::TestH5CodeBlocks()
{
	// H5: code blocks
	CPPUNIT_ASSERT_EQUAL_MESSAGE("H5/N7: an empty block is \"\"",
		Printable(std::string(
			"document\n"
			"  codeblock \"\"\n")),
		Printable(Tree("```\n```\n")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("N7: interior blank lines are kept",
		Printable(std::string(
			"document\n"
			"  codeblock \"a\\n\\n\\nb\\n\"\n")),
		Printable(Tree("```\na\n\n\nb\n```\n")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE(
		"N7: the last line is terminated even at the end of the input",
		Printable(std::string(
			"document\n"
			"  codeblock \"unterminated\\n\"\n")),
		Printable(Tree("```\nunterminated")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE(
		"N7: a leading tab is kept; a tab partly used by '>' leaves spaces",
		Printable(std::string(
			"document\n"
			"  blockquote\n"
			"    codeblock \"\\tfoo\\n  bar\\n\"\n")),
		Printable(Tree("> ```\n> \tfoo\n>\tbar\n> ```\n")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE(
		"N7: indented code loses one tab of block indent and keeps the rest",
		Printable(std::string(
			"document\n"
			"  codeblock \"\\tdeeper\\n\"\n")),
		Printable(Tree("\t\tdeeper\n")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("N7: an interior tab is kept",
		Printable(std::string(
			"document\n"
			"  codeblock \"a\\tb\\n\"\n")),
		Printable(Tree("    a\tb\n")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("N8: a leading tab in an HTML block is kept",
		Printable(std::string(
			"document\n"
			"  html \"<div>\\n\\tx\\n</div>\\n\"\n")),
		Printable(Tree("<div>\n\tx\n</div>\n")));
}


void
MarkedlyAdapterTest::TestH6ImageAlt()
{
	// H6: image alt
	CPPUNIT_ASSERT_EQUAL_MESSAGE(
		"H6/N10: nested image, emphasis, code, HTML and a break in alt",
		Printable(std::string(
			"document\n"
			"  paragraph\n"
			"    image src=\"u\" alt=\"a b d e f g\"\n")),
		Printable(Tree("![a ![b](c) *d* `e` <i>f</i>\ng](u)\n")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("H6: entities in alt are decoded",
		Printable(std::string(
			"document\n"
			"  paragraph\n"
			"    image src=\"u\" alt=\"\xC2\xA9 x\"\n")),
		Printable(Tree("![&copy; x](u)\n")));
}


void
MarkedlyAdapterTest::TestH7Tasks()
{
	// H7: tasks
	CPPUNIT_ASSERT_EQUAL_MESSAGE(
		"H7: ' ', x and X; anything else is plain text", Printable(std::string(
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
			"        text \"[y] d\"\n")),
		Printable(Tree("- [ ] a\n- [x] b\n- [X] c\n- [y] d\n")));
}


void
MarkedlyAdapterTest::TestH9BreaksHtmlTables()
{
	// H9: breaks, HTML, tables
	CPPUNIT_ASSERT_EQUAL_MESSAGE("H9: soft and hard breaks",
		Printable(std::string(
			"document\n"
			"  paragraph\n"
			"    text \"a\"\n"
			"    softbreak\n"
			"    text \"b\"\n"
			"    linebreak\n"
			"    text \"c\"\n"
			"    linebreak\n"
			"    text \"d\"\n")),
		Printable(Tree("a\nb  \nc\\\nd\n")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE(
		"N8: a tag spanning lines is one node; adjacent tags are two",
		Printable(std::string(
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
		"    inlinehtml \"</b>\"\n")),
		Printable(Tree("a <span\nclass=\"x\">b</span> <b><i>c</i></b>\n")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE(
		"N8: no trailing blank lines in an html literal", Printable(std::string(
			"document\n"
			"  html \"<!--\\nopen comment\\n\"\n")),
		Printable(Tree("<!--\nopen comment\n\n")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE(
		"H9/N5: rows padded and truncated to the header's columns",
		Printable(std::string(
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
		"        text \"2\"\n")),
		Printable(Tree("| a | b |\n|---|--:|\n| 1 |\n| 1 | 2 | 3 |\n")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("H9: a table with no body rows",
		Printable(std::string(
			"document\n"
			"  table columns=center\n"
			"    row header=true\n"
			"      cell\n"
			"        text \"a\"\n")),
		Printable(Tree("| a |\n|:-:|\n")));
}


void
MarkedlyAdapterTest::TestH10AndRobustness()
{
	// H10 and robustness
	CPPUNIT_ASSERT_EQUAL_MESSAGE(
		"H10: escapes and entities split md4c's text; one node results",
		Printable(std::string(
			"document\n"
			"  paragraph\n"
			"    text \"a*b*c & d\"\n")),
		Printable(Tree("a\\*b\\*c &amp; d\n")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("an empty document is just the root",
		Printable(std::string("document\n")), Printable(Tree("")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("a blank document is just the root",
		Printable(std::string("document\n")), Printable(Tree("\n\n   \n")));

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
		CPPUNIT_ASSERT_MESSAGE("deep nesting and bracket floods parse without "
			"throwing",
			!threw);
	}
}


CppUnit::Test*
MarkedlyAdapterTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("MarkedlyAdapterTest");
	suite->addTest(new CppUnit::TestCaller<MarkedlyAdapterTest>("H1FlagSet",
		&MarkedlyAdapterTest::TestH1FlagSet));
	suite->addTest(new CppUnit::TestCaller<MarkedlyAdapterTest>(
		"H2TightItemsGetAParagraph",
		&MarkedlyAdapterTest::TestH2TightItemsGetAParagraph));
	suite->addTest(new CppUnit::TestCaller<MarkedlyAdapterTest>("H3Entities",
		&MarkedlyAdapterTest::TestH3Entities));
	suite->addTest(new CppUnit::TestCaller<MarkedlyAdapterTest>(
		"H4AutolinkTrailingPunctuation",
		&MarkedlyAdapterTest::TestH4AutolinkTrailingPunctuation));
	suite->addTest(new CppUnit::TestCaller<MarkedlyAdapterTest>("H5CodeBlocks",
		&MarkedlyAdapterTest::TestH5CodeBlocks));
	suite->addTest(new CppUnit::TestCaller<MarkedlyAdapterTest>("H6ImageAlt",
		&MarkedlyAdapterTest::TestH6ImageAlt));
	suite->addTest(new CppUnit::TestCaller<MarkedlyAdapterTest>("H7Tasks",
		&MarkedlyAdapterTest::TestH7Tasks));
	suite->addTest(new CppUnit::TestCaller<MarkedlyAdapterTest>(
		"H9BreaksHtmlTables", &MarkedlyAdapterTest::TestH9BreaksHtmlTables));
	suite->addTest(new CppUnit::TestCaller<MarkedlyAdapterTest>(
		"H10AndRobustness", &MarkedlyAdapterTest::TestH10AndRobustness));
	return suite;
}
