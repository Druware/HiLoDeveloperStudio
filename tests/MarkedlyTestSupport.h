// Part of Markedly (Druware Software Designs), copied from libs/markedlykit
// at commit 80fb040; see third_party/markedly/PROVENANCE.md for the licence.
// Ported to HaikuCode's test harness from libs/markedlykit/tests/TestSupport.h
// and TestMain.cpp.
/*
 * MarkedlyTestSupport.h -- the part of Markedly's test support that the
 * ported markedlykit tests need on top of CppUnit.
 *
 * Markedly's CHECK(run, condition, what) and CHECK_EQUAL(run, actual,
 * expected, what) become CPPUNIT_ASSERT_MESSAGE(what, condition) and
 * CPPUNIT_ASSERT_EQUAL_MESSAGE(what, Printable(expected), Printable(actual)).
 * Printable() is one to one, so the Printable() forms are equal exactly when
 * the strings are, and a failure prints both values on one line with control
 * characters made visible.
 */
#ifndef MARKEDLY_TEST_SUPPORT_H
#define MARKEDLY_TEST_SUPPORT_H


#include <cstdio>
#include <string>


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


} // namespace MarkedlyTest


#endif // MARKEDLY_TEST_SUPPORT_H
