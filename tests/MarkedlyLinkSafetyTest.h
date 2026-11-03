// Part of Markedly (Druware Software Designs), copied from libs/markedlykit
// at commit 80fb040; see third_party/markedly/PROVENANCE.md for the licence.
// Ported to HaikuCode's test harness from
// libs/markedlykit/tests/LinkSafetyTests.cpp.
#ifndef MARKEDLY_LINK_SAFETY_TEST_H
#define MARKEDLY_LINK_SAFETY_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class MarkedlyLinkSafetyTest : public CppUnit::TestCase {
public:
								MarkedlyLinkSafetyTest(std::string name = "");

			void				TestTable();
			void				TestRunsOnTheDecodedHref();
			void				TestSchemeGrammar();

	static	CppUnit::Test*		suite();
};


#endif // MARKEDLY_LINK_SAFETY_TEST_H
