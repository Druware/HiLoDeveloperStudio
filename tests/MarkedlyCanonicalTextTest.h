// Part of Markedly (Druware Software Designs), copied from libs/markedlykit
// at commit 80fb040; see third_party/markedly/PROVENANCE.md for the licence.
// Ported to HaikuCode's test harness from
// libs/markedlykit/tests/CanonicalTextTests.cpp.
#ifndef MARKEDLY_CANONICAL_TEXT_TEST_H
#define MARKEDLY_CANONICAL_TEXT_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class MarkedlyCanonicalTextTest : public CppUnit::TestCase {
public:
							MarkedlyCanonicalTextTest(std::string name = "");

			void				TestQuotesWithFourEscapes();
			void				TestQuotesOnlyTextAttributes();
			void				TestSpecExample();
			void				TestNodeLines();
			void				TestKindNames();

	static	CppUnit::Test*		suite();
};


#endif // MARKEDLY_CANONICAL_TEXT_TEST_H
