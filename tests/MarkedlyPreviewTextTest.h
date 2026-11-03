// Part of Markedly (Druware Software Designs), copied from libs/markedlykit
// at commit 80fb040; see third_party/markedly/PROVENANCE.md for the licence.
// Ported to HaikuCode's test harness from
// libs/markedlykit/tests/PreviewTextTests.cpp.
#ifndef MARKEDLY_PREVIEW_TEXT_TEST_H
#define MARKEDLY_PREVIEW_TEXT_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class MarkedlyPreviewTextTest : public CppUnit::TestCase {
public:
								MarkedlyPreviewTextTest(std::string name = "");

			void				TestCodePointCount();
			void				TestImagePlaceholder();
			void				TestDisplayText();
			void				TestMarkers();
			void				TestTables();

	static	CppUnit::Test*		suite();
};


#endif // MARKEDLY_PREVIEW_TEXT_TEST_H
