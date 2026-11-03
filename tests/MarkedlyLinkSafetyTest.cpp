// Part of Markedly (Druware Software Designs), copied from libs/markedlykit
// at commit 80fb040; see third_party/markedly/PROVENANCE.md for the licence.
// Ported to HaikuCode's test harness from
// libs/markedlykit/tests/LinkSafetyTests.cpp.
/*
 * LinkSafetyTests.cpp -- §12 item 2: the §6.1 table, row by row.
 */


#include <cstddef>
#include <string>

#include <markedlykit/LinkSafety.h>
#include <markedlykit/MarkdownParser.h>

#include "MarkedlyTestSupport.h"
#include "TestHarness.h"


using namespace markedlykit;


TEST(MarkedlyLinkSafetyTable)
{
	const char* safe[] = {
		"http://example.com/a",
		"https://example.com",
		"HTTPS://EXAMPLE.COM/c",
		"mailto:a@b.example",
	};
	for (size_t i = 0; i < sizeof(safe) / sizeof(safe[0]); i++)
		EXPECT_TRUE_MSG(isSafeHref(safe[i]), std::string("safe: ") + safe[i]);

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
		EXPECT_TRUE_MSG(!isSafeHref(unsafe[i]),
			std::string("unsafe: \"") + unsafe[i] + "\"");
	}
	EXPECT_TRUE_MSG(!isSafeHref("\thttps://x"), "unsafe: leading TAB");
	EXPECT_TRUE_MSG(!isSafeHref("java\nscript:x"), "unsafe: java\\nscript:x");
}


TEST(MarkedlyLinkSafetyRunsOnTheDecodedHref)
{
	// The rule runs on the decoded href: &colon; is decoded first.
	RenderNode tree = parse("[x](javascript&colon;alert(1))\n");
	const RenderNode* link = NULL;
	if (!tree.children.empty() && !tree.children[0].children.empty())
		link = &tree.children[0].children[0];
	EXPECT_TRUE_MSG(link != NULL && link->kind == NodeKind::kLink,
		"javascript&colon; source parses to a link");
	if (link != NULL && link->kind == NodeKind::kLink) {
		EXPECT_STREQ_MSG(link->AttributeOr("href", ""),
			std::string("javascript:alert(1)"), "&colon; is decoded in href");
		EXPECT_STREQ_MSG(link->AttributeOr("safe", ""), std::string("false"),
			"javascript&colon;alert(1) is safe=false");
	}
}


TEST(MarkedlyLinkSafetySchemeGrammar)
{
	EXPECT_TRUE_MSG(isSafeHref("Mailto:x") && isSafeHref("hTtP:"),
		"scheme comparison is ASCII case-insensitive");
	EXPECT_TRUE_MSG(!isSafeHref("http") && !isSafeHref(":http"),
		"no colon, or no scheme before it, is unsafe");
	EXPECT_TRUE_MSG(!isSafeHref("http+x://a") && !isSafeHref("1http://a"),
		"a scheme must be exactly http/https/mailto and start with a letter");
	EXPECT_TRUE_MSG(!isSafeHref("\xEF\xBC\xA8ttp://a"),
		"a non-ASCII look-alike letter is not a scheme");
	EXPECT_STREQ_MSG(hrefScheme("A+b-c.d:rest"), std::string("a+b-c.d"),
		"scheme grammar: letters, digits, + - .");
}
