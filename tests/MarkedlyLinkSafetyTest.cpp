// Part of Markedly (Druware Software Designs), copied from libs/markedlykit
// at commit 80fb040; see third_party/markedly/PROVENANCE.md for the licence.
// Ported to HaikuCode's test harness from
// libs/markedlykit/tests/LinkSafetyTests.cpp.
/*
 * LinkSafetyTests.cpp -- §12 item 2: the §6.1 table, row by row.
 */


#include "MarkedlyLinkSafetyTest.h"

#include <cstddef>
#include <string>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include <markedlykit/LinkSafety.h>
#include <markedlykit/MarkdownParser.h>

#include "MarkedlyTestSupport.h"


using namespace markedlykit;
using namespace MarkedlyTest;


MarkedlyLinkSafetyTest::MarkedlyLinkSafetyTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
MarkedlyLinkSafetyTest::TestTable()
{
	const char* safe[] = {
		"http://example.com/a",
		"https://example.com",
		"HTTPS://EXAMPLE.COM/c",
		"mailto:a@b.example",
	};
	for (size_t i = 0; i < sizeof(safe) / sizeof(safe[0]); i++)
		CPPUNIT_ASSERT_MESSAGE(std::string("safe: ") + safe[i],
			isSafeHref(safe[i]));

	const char* unsafe[] = {
		"javascript:alert(1)",
		"JavaScript:x",
		"file:///etc/passwd",
		"ftp://example.com/",
		"data:text/plain,x",
		"tel:+15551234",
		"ms-msdt:x",
		"vbscript:x",
		"x-man-page://ls",
		"docs/readme.md",
		"../up.md",
		"#section",
		"//example.com/p",
		"",
		" https://example.com",
	};
	for (size_t i = 0; i < sizeof(unsafe) / sizeof(unsafe[0]); i++) {
		CPPUNIT_ASSERT_MESSAGE(std::string("unsafe: \"") + unsafe[i] + "\"",
			!isSafeHref(unsafe[i]));
	}
	CPPUNIT_ASSERT_MESSAGE("unsafe: leading TAB", !isSafeHref("\thttps://x"));
	CPPUNIT_ASSERT_MESSAGE("unsafe: java\\nscript:x",
		!isSafeHref("java\nscript:x"));
}


void
MarkedlyLinkSafetyTest::TestRunsOnTheDecodedHref()
{
	// The rule runs on the decoded href: &colon; is decoded first.
	RenderNode tree = parse("[x](javascript&colon;alert(1))\n");
	const RenderNode* link = NULL;
	if (!tree.children.empty() && !tree.children[0].children.empty())
		link = &tree.children[0].children[0];
	CPPUNIT_ASSERT_MESSAGE("javascript&colon; source parses to a link",
		link != NULL && link->kind == NodeKind::kLink);
	CPPUNIT_ASSERT_EQUAL_MESSAGE("&colon; is decoded in href",
		Printable(std::string("javascript:alert(1)")),
		Printable(link->AttributeOr("href", "")));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("javascript&colon;alert(1) is safe=false",
		Printable(std::string("false")),
		Printable(link->AttributeOr("safe", "")));
}


void
MarkedlyLinkSafetyTest::TestSchemeGrammar()
{
	CPPUNIT_ASSERT_MESSAGE("scheme comparison is ASCII case-insensitive",
		isSafeHref("Mailto:x") && isSafeHref("hTtP:"));
	CPPUNIT_ASSERT_MESSAGE("no colon, or no scheme before it, is unsafe",
		!isSafeHref("http") && !isSafeHref(":http"));
	CPPUNIT_ASSERT_MESSAGE(
		"a scheme must be exactly http/https/mailto and start with a letter",
		!isSafeHref("http+x://a") && !isSafeHref("1http://a"));
	CPPUNIT_ASSERT_MESSAGE("a non-ASCII look-alike letter is not a scheme",
		!isSafeHref("\xEF\xBC\xA8ttp://a"));
	CPPUNIT_ASSERT_EQUAL_MESSAGE("scheme grammar: letters, digits, + - .",
		Printable(std::string("a+b-c.d")),
		Printable(hrefScheme("A+b-c.d:rest")));
}


CppUnit::Test*
MarkedlyLinkSafetyTest::suite()
{
	CppUnit::TestSuite* suite
		= new CppUnit::TestSuite("MarkedlyLinkSafetyTest");
	suite->addTest(new CppUnit::TestCaller<MarkedlyLinkSafetyTest>("Table",
		&MarkedlyLinkSafetyTest::TestTable));
	suite->addTest(new CppUnit::TestCaller<MarkedlyLinkSafetyTest>(
		"RunsOnTheDecodedHref",
		&MarkedlyLinkSafetyTest::TestRunsOnTheDecodedHref));
	suite->addTest(new CppUnit::TestCaller<MarkedlyLinkSafetyTest>(
		"SchemeGrammar", &MarkedlyLinkSafetyTest::TestSchemeGrammar));
	return suite;
}
