// Part of Markedly (Druware Software Designs), copied from libs/markedlykit
// at commit 80fb040; see third_party/markedly/PROVENANCE.md for the licence.
// Ported to HaikuCode's test harness from
// libs/markedlykit/tests/AdapterTests.cpp.
#ifndef MARKEDLY_ADAPTER_TEST_H
#define MARKEDLY_ADAPTER_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class MarkedlyAdapterTest : public CppUnit::TestCase {
public:
								MarkedlyAdapterTest(std::string name = "");

			void				TestH1FlagSet();
			void				TestH2TightItemsGetAParagraph();
			void				TestH3Entities();
			void				TestH4AutolinkTrailingPunctuation();
			void				TestH5CodeBlocks();
			void				TestH6ImageAlt();
			void				TestH7Tasks();
			void				TestH9BreaksHtmlTables();
			void				TestH10AndRobustness();

	static	CppUnit::Test*		suite();
};


#endif // MARKEDLY_ADAPTER_TEST_H
