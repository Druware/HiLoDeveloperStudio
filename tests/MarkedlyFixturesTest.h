// Part of Markedly (Druware Software Designs), copied from libs/markedlykit
// at commit 80fb040; see third_party/markedly/PROVENANCE.md for the licence.
// Ported to HaikuCode's test harness from
// libs/markedlykit/tests/FixtureTests.cpp.
#ifndef MARKEDLY_FIXTURES_TEST_H
#define MARKEDLY_FIXTURES_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class MarkedlyFixturesTest : public CppUnit::TestCase {
public:
								MarkedlyFixturesTest(std::string name = "");

			void				TestArePaired();
			void				TestMatchByteForByte();

	static	CppUnit::Test*		suite();
};


#endif // MARKEDLY_FIXTURES_TEST_H
