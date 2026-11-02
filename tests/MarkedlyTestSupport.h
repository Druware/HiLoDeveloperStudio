// Part of Markedly (Druware Software Designs), copied from libs/markedlykit
// at commit 80fb040; see third_party/markedly/PROVENANCE.md for the licence.
// Ported to HaikuCode's test harness from libs/markedlykit/tests/TestSupport.h
// and TestMain.cpp.
/*
 * MarkedlyTestSupport.h -- the parts of Markedly's test support that the
 * ported markedlykit tests need, on top of HaikuCode's TestHarness.h.
 *
 * Markedly's CHECK(run, condition, what) and CHECK_EQUAL(run, actual,
 * expected, what) become EXPECT_TRUE_MSG(condition, what) and
 * EXPECT_STREQ_MSG(actual, expected, what): each failure is counted by
 * HaikuCode's harness and printed with Markedly's description, and a string
 * comparison prints both values with control characters made visible.
 */
#ifndef MARKEDLY_TEST_SUPPORT_H
#define MARKEDLY_TEST_SUPPORT_H


#include <cstdio>
#include <iostream>
#include <string>

#include "TestHarness.h"


namespace MarkedlyTest {


// Makes control characters and non-ASCII bytes visible in failure output.
inline std::string
Printable(const std::string& text)
{
	std::string out = "\"";
	for (size_t i = 0; i < text.size(); i++) {
		unsigned char c = (unsigned char)text[i];
		if (c == '\n')
			out += "\\n";
		else if (c == '\r')
			out += "\\r";
		else if (c == '\t')
			out += "\\t";
		else if (c == '"')
			out += "\\\"";
		else if (c == '\\')
			out += "\\\\";
		else if (c < 0x20 || c == 0x7F) {
			char buffer[8];
			snprintf(buffer, sizeof(buffer), "\\x%02X", c);
			out += buffer;
		} else
			out += (char)c;
	}
	return out + "\"";
}


inline void
Check(bool passed, const std::string& what, const char* file, int line)
{
	if (!passed)
		HaikuCodeTest::ReportFailure(file, line, "failed: " + what);
}


inline void
CheckEqual(const std::string& actual, const std::string& expected,
	const std::string& what, const char* file, int line)
{
	if (actual == expected)
		return;

	HaikuCodeTest::ReportFailure(file, line, "failed: " + what);
	std::cout << "      expected: " << Printable(expected)
		<< "\n      actual:   " << Printable(actual) << std::endl;
}


} // namespace MarkedlyTest


#define EXPECT_TRUE_MSG(condition, what) \
	MarkedlyTest::Check((condition), (what), __FILE__, __LINE__)

#define EXPECT_STREQ_MSG(actual, expected, what) \
	MarkedlyTest::CheckEqual((actual), (expected), (what), __FILE__, \
		__LINE__)


#endif // MARKEDLY_TEST_SUPPORT_H
