// Part of Markedly (Druware Software Designs), copied from libs/markedlykit
// at commit 80fb040; see third_party/markedly/PROVENANCE.md for the licence.
// Ported to HaikuCode's test harness from
// libs/markedlykit/tests/CanonicalTextTests.cpp.
/*
 * CanonicalTextTests.cpp -- §12 item 4: the serializer, independent of md4c.
 *
 * Trees are built by hand here, so a parser change cannot hide a serializer
 * regression (or the other way round).
 */


#include "MarkedlyCanonicalTextTest.h"

#include <string>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include <markedlykit/CanonicalText.h>

#include "MarkedlyTestSupport.h"


using namespace markedlykit;
using namespace MarkedlyTest;


static RenderNode
Text(const std::string& literal)
{
	RenderNode node(NodeKind::kText);
	node.literal = literal;
	return node;
}


MarkedlyCanonicalTextTest::MarkedlyCanonicalTextTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
MarkedlyCanonicalTextTest::TestQuotesWithFourEscapes()
{
	// The four escapes, and nothing else.
	CPPUNIT_ASSERT_EQUAL_MESSAGE("backslash is written \\\\",
		Printable(std::string("\"a\\\\b\"")),
		Printable(quoteCanonical("a\\b")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("double quote is written \\\"",
		Printable(std::string("\"say \\\"hi\\\"\"")),
		Printable(quoteCanonical("say \"hi\"")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("LF is written \\n",
		Printable(std::string("\"a\\nb\"")), Printable(quoteCanonical("a\nb")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("TAB is written \\t",
		Printable(std::string("\"a\\tb\"")), Printable(quoteCanonical("a\tb")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("CR is written raw",
		Printable(std::string("\"a\rb\"")), Printable(quoteCanonical("a\rb")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("other controls are written raw",
		Printable(std::string("\"a\x01" "b\x7F\"", 6)),
		Printable(quoteCanonical(std::string("a\x01" "b\x7F", 4))));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("non-ASCII is raw UTF-8, no \\u escapes",
		Printable(std::string("\"caf\xC3\xA9 \xF0\x9F\x98\x80\"")),
		Printable(quoteCanonical("caf\xC3\xA9 \xF0\x9F\x98\x80")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("empty value is \"\"",
		Printable(std::string("\"\"")), Printable(quoteCanonical("")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE(
		"a literal backslash-n is not confused with LF",
		Printable(std::string("\"\\\\n\"")), Printable(quoteCanonical("\\n")));
}


void
MarkedlyCanonicalTextTest::TestQuotesOnlyTextAttributes()
{
	CPPUNIT_ASSERT_MESSAGE("info/href/src/alt/title are quoted",
		attributeIsQuoted("info") && attributeIsQuoted("href")
			&& attributeIsQuoted("src") && attributeIsQuoted("alt")
			&& attributeIsQuoted("title"));
	CPPUNIT_ASSERT_MESSAGE("the other attributes are bare",
		!attributeIsQuoted("level") && !attributeIsQuoted("start")
			&& !attributeIsQuoted("ordered") && !attributeIsQuoted("tight")
			&& !attributeIsQuoted("safe") && !attributeIsQuoted("header")
			&& !attributeIsQuoted("task") && !attributeIsQuoted("columns"));
}


void
MarkedlyCanonicalTextTest::TestSpecExample()
{
	// The example of §5.3, built by hand.
	RenderNode document(NodeKind::kDocument);
	{
		RenderNode heading(NodeKind::kHeading);
		heading.AddAttribute("level", "1");
		heading.children.push_back(Text("Hi "));
		RenderNode emphasis(NodeKind::kEmphasis);
		emphasis.children.push_back(Text("you"));
		heading.children.push_back(emphasis);
		document.children.push_back(heading);

		RenderNode list(NodeKind::kList);
		list.AddAttribute("ordered", "false");
		list.AddAttribute("tight", "true");
		RenderNode item(NodeKind::kItem);
		item.AddAttribute("task", "checked");
		RenderNode paragraph(NodeKind::kParagraph);
		paragraph.children.push_back(Text("done"));
		item.children.push_back(paragraph);
		list.children.push_back(item);
		document.children.push_back(list);
	}
	CPPUNIT_ASSERT_EQUAL_MESSAGE("the §5.3 example serialises exactly",
		Printable(std::string(
			"document\n"
			"  heading level=1\n"
			"    text \"Hi \"\n"
			"    emphasis\n"
			"      text \"you\"\n"
			"  list ordered=false tight=true\n"
			"    item task=checked\n"
			"      paragraph\n"
			"        text \"done\"\n")),
		Printable(canonicalText(document)));
}


void
MarkedlyCanonicalTextTest::TestNodeLines()
{
	// Attribute order, quoting and literal placement on one line each.
	RenderNode code(NodeKind::kCodeBlock);
	code.AddAttribute("info", "swift");
	code.literal = "let s = \"\\n\"\n\tx\n";
	CPPUNIT_ASSERT_EQUAL_MESSAGE("codeblock: info first, then the literal",
		Printable(std::string(
			"codeblock info=\"swift\" \"let s = \\\"\\\\n\\\"\\n\\tx\\n\"\n")),
		Printable(canonicalText(code)));

	RenderNode empty(NodeKind::kCodeBlock);
	CPPUNIT_ASSERT_EQUAL_MESSAGE(
		"a kind with a literal writes it even when empty",
		Printable(std::string("codeblock \"\"\n")),
		Printable(canonicalText(empty)));

	RenderNode link(NodeKind::kLink);
	link.AddAttribute("href", "https://e.example/a\"b");
	link.AddAttribute("safe", "true");
	link.AddAttribute("title", "T\\");
	CPPUNIT_ASSERT_EQUAL_MESSAGE("link: href quoted, safe bare, title quoted",
		Printable(std::string(
			"link href=\"https://e.example/a\\\"b\" safe=true "
			"title=\"T\\\\\"\n")),
		Printable(canonicalText(link)));

	RenderNode image(NodeKind::kImage);
	image.AddAttribute("src", "i.png");
	image.AddAttribute("alt", "");
	CPPUNIT_ASSERT_EQUAL_MESSAGE(
		"image: empty alt is written, absent title leaves no trace",
		Printable(std::string("image src=\"i.png\" alt=\"\"\n")),
		Printable(canonicalText(image)));

	RenderNode table(NodeKind::kTable);
	table.AddAttribute("columns", "left,center,right,none");
	RenderNode row(NodeKind::kRow);
	row.AddAttribute("header", "true");
	row.children.push_back(RenderNode(NodeKind::kCell));
	table.children.push_back(row);
	CPPUNIT_ASSERT_EQUAL_MESSAGE(
		"columns and header are bare; depth indents by two",
		Printable(std::string(
			"table columns=left,center,right,none\n"
			"  row header=true\n"
			"    cell\n")),
		Printable(canonicalText(table)));

	RenderNode leaves(NodeKind::kParagraph);
	leaves.children.push_back(RenderNode(NodeKind::kSoftBreak));
	leaves.children.push_back(RenderNode(NodeKind::kLineBreak));
	RenderNode inlineHtml(NodeKind::kInlineHtml);
	inlineHtml.literal = "<br>";
	leaves.children.push_back(inlineHtml);
	CPPUNIT_ASSERT_EQUAL_MESSAGE("leaf kinds without literals are bare names",
		Printable(std::string(
			"paragraph\n  softbreak\n  linebreak\n  inlinehtml \"<br>\"\n")),
		Printable(canonicalText(leaves)));

	std::string single = canonicalText(RenderNode(NodeKind::kDocument));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("a tree always ends in a newline",
		Printable(std::string("document\n")), Printable(single));
}


void
MarkedlyCanonicalTextTest::TestKindNames()
{
	CPPUNIT_ASSERT_MESSAGE("kind names are the §5.2 spellings",
		std::string(KindName(NodeKind::kThematicBreak)) == "thematicbreak"
		&& std::string(KindName(NodeKind::kInlineHtml)) == "inlinehtml"
		&& std::string(KindName(NodeKind::kStrikethrough)) == "strikethrough"
		&& std::string(KindName(NodeKind::kCodeBlock)) == "codeblock");
}


CppUnit::Test*
MarkedlyCanonicalTextTest::suite()
{
	CppUnit::TestSuite* suite
		= new CppUnit::TestSuite("MarkedlyCanonicalTextTest");
	suite->addTest(new CppUnit::TestCaller<MarkedlyCanonicalTextTest>(
		"QuotesWithFourEscapes",
		&MarkedlyCanonicalTextTest::TestQuotesWithFourEscapes));
	suite->addTest(new CppUnit::TestCaller<MarkedlyCanonicalTextTest>(
		"QuotesOnlyTextAttributes",
		&MarkedlyCanonicalTextTest::TestQuotesOnlyTextAttributes));
	suite->addTest(new CppUnit::TestCaller<MarkedlyCanonicalTextTest>(
		"SpecExample", &MarkedlyCanonicalTextTest::TestSpecExample));
	suite->addTest(new CppUnit::TestCaller<MarkedlyCanonicalTextTest>(
		"NodeLines", &MarkedlyCanonicalTextTest::TestNodeLines));
	suite->addTest(new CppUnit::TestCaller<MarkedlyCanonicalTextTest>(
		"KindNames", &MarkedlyCanonicalTextTest::TestKindNames));
	return suite;
}
