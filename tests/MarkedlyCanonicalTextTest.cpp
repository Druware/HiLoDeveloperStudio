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


#include <string>

#include <markedlykit/CanonicalText.h>

#include "MarkedlyTestSupport.h"
#include "TestHarness.h"


using namespace markedlykit;


static RenderNode
Text(const std::string& literal)
{
	RenderNode node(NodeKind::kText);
	node.literal = literal;
	return node;
}


TEST(MarkedlyCanonicalQuotesWithFourEscapes)
{
	// The four escapes, and nothing else.
	EXPECT_STREQ_MSG(quoteCanonical("a\\b"), std::string("\"a\\\\b\""),
		"backslash is written \\\\");
	EXPECT_STREQ_MSG(quoteCanonical("say \"hi\""),
		std::string("\"say \\\"hi\\\"\""), "double quote is written \\\"");
	EXPECT_STREQ_MSG(quoteCanonical("a\nb"), std::string("\"a\\nb\""),
		"LF is written \\n");
	EXPECT_STREQ_MSG(quoteCanonical("a\tb"), std::string("\"a\\tb\""),
		"TAB is written \\t");
	EXPECT_STREQ_MSG(quoteCanonical("a\rb"), std::string("\"a\rb\""),
		"CR is written raw");
	EXPECT_STREQ_MSG(quoteCanonical(std::string("a\x01" "b\x7F", 4)),
		std::string("\"a\x01" "b\x7F\"", 6),
		"other controls are written raw");
	EXPECT_STREQ_MSG(quoteCanonical("caf\xC3\xA9 \xF0\x9F\x98\x80"),
		std::string("\"caf\xC3\xA9 \xF0\x9F\x98\x80\""),
		"non-ASCII is raw UTF-8, no \\u escapes");
	EXPECT_STREQ_MSG(quoteCanonical(""), std::string("\"\""),
		"empty value is \"\"");
	EXPECT_STREQ_MSG(quoteCanonical("\\n"), std::string("\"\\\\n\""),
		"a literal backslash-n is not confused with LF");
}


TEST(MarkedlyCanonicalQuotesOnlyTextAttributes)
{
	EXPECT_TRUE_MSG(attributeIsQuoted("info") && attributeIsQuoted("href")
		&& attributeIsQuoted("src") && attributeIsQuoted("alt")
		&& attributeIsQuoted("title"), "info/href/src/alt/title are quoted");
	EXPECT_TRUE_MSG(!attributeIsQuoted("level") && !attributeIsQuoted("start")
		&& !attributeIsQuoted("ordered") && !attributeIsQuoted("tight")
		&& !attributeIsQuoted("safe") && !attributeIsQuoted("header")
		&& !attributeIsQuoted("task") && !attributeIsQuoted("columns"),
		"the other attributes are bare");
}


TEST(MarkedlyCanonicalSpecExample)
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
	EXPECT_STREQ_MSG(canonicalText(document), std::string(
		"document\n"
		"  heading level=1\n"
		"    text \"Hi \"\n"
		"    emphasis\n"
		"      text \"you\"\n"
		"  list ordered=false tight=true\n"
		"    item task=checked\n"
		"      paragraph\n"
		"        text \"done\"\n"),
		"the §5.3 example serialises exactly");
}


TEST(MarkedlyCanonicalNodeLines)
{
	// Attribute order, quoting and literal placement on one line each.
	RenderNode code(NodeKind::kCodeBlock);
	code.AddAttribute("info", "swift");
	code.literal = "let s = \"\\n\"\n\tx\n";
	EXPECT_STREQ_MSG(canonicalText(code), std::string(
		"codeblock info=\"swift\" \"let s = \\\"\\\\n\\\"\\n\\tx\\n\"\n"),
		"codeblock: info first, then the literal");

	RenderNode empty(NodeKind::kCodeBlock);
	EXPECT_STREQ_MSG(canonicalText(empty), std::string("codeblock \"\"\n"),
		"a kind with a literal writes it even when empty");

	RenderNode link(NodeKind::kLink);
	link.AddAttribute("href", "https://e.example/a\"b");
	link.AddAttribute("safe", "true");
	link.AddAttribute("title", "T\\");
	EXPECT_STREQ_MSG(canonicalText(link), std::string(
		"link href=\"https://e.example/a\\\"b\" safe=true title=\"T\\\\\"\n"),
		"link: href quoted, safe bare, title quoted");

	RenderNode image(NodeKind::kImage);
	image.AddAttribute("src", "i.png");
	image.AddAttribute("alt", "");
	EXPECT_STREQ_MSG(canonicalText(image),
		std::string("image src=\"i.png\" alt=\"\"\n"),
		"image: empty alt is written, absent title leaves no trace");

	RenderNode table(NodeKind::kTable);
	table.AddAttribute("columns", "left,center,right,none");
	RenderNode row(NodeKind::kRow);
	row.AddAttribute("header", "true");
	row.children.push_back(RenderNode(NodeKind::kCell));
	table.children.push_back(row);
	EXPECT_STREQ_MSG(canonicalText(table), std::string(
		"table columns=left,center,right,none\n"
		"  row header=true\n"
		"    cell\n"), "columns and header are bare; depth indents by two");

	RenderNode leaves(NodeKind::kParagraph);
	leaves.children.push_back(RenderNode(NodeKind::kSoftBreak));
	leaves.children.push_back(RenderNode(NodeKind::kLineBreak));
	RenderNode inlineHtml(NodeKind::kInlineHtml);
	inlineHtml.literal = "<br>";
	leaves.children.push_back(inlineHtml);
	EXPECT_STREQ_MSG(canonicalText(leaves), std::string(
		"paragraph\n  softbreak\n  linebreak\n  inlinehtml \"<br>\"\n"),
		"leaf kinds without literals are bare names");

	std::string single = canonicalText(RenderNode(NodeKind::kDocument));
	EXPECT_STREQ_MSG(single, std::string("document\n"),
		"a tree always ends in a newline");
}


TEST(MarkedlyCanonicalKindNames)
{
	EXPECT_TRUE_MSG(
		std::string(KindName(NodeKind::kThematicBreak)) == "thematicbreak"
		&& std::string(KindName(NodeKind::kInlineHtml)) == "inlinehtml"
		&& std::string(KindName(NodeKind::kStrikethrough)) == "strikethrough"
		&& std::string(KindName(NodeKind::kCodeBlock)) == "codeblock",
		"kind names are the §5.2 spellings");
}
