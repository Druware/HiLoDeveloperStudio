/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "PreviewSyncTest.h"

#include <cstdint>
#include <string>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "PreviewSync.h"


using namespace HiLo;


// Two headings in a document of 40 lines and a preview of 500 bytes.
static const std::vector<PreviewAnchor> kAnchors = {
	{ 10, 100 },
	{ 20, 300 }
};


// "line:offset" for each anchor, so failures print readably.
static std::string
Describe(const std::vector<PreviewAnchor>& anchors)
{
	std::string description;
	for (const PreviewAnchor& anchor : anchors) {
		if (!description.empty())
			description += " ";
		description += std::to_string(anchor.editorLine) + ":"
			+ std::to_string(anchor.previewOffset);
	}
	return description;
}


PreviewSyncTest::PreviewSyncTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
PreviewSyncTest::TestAtAnchors()
{
	CPPUNIT_ASSERT_EQUAL(100, PreviewOffsetForLine(10, 40, kAnchors, 500));
	CPPUNIT_ASSERT_EQUAL(300, PreviewOffsetForLine(20, 40, kAnchors, 500));

	// An anchor on the first line replaces the start point.
	std::vector<PreviewAnchor> first = { { 0, 7 }, { 10, 107 } };
	CPPUNIT_ASSERT_EQUAL(7, PreviewOffsetForLine(0, 20, first, 200));
	CPPUNIT_ASSERT_EQUAL(57, PreviewOffsetForLine(5, 20, first, 200));
}


void
PreviewSyncTest::TestBetweenAnchors()
{
	CPPUNIT_ASSERT_EQUAL(200, PreviewOffsetForLine(15, 40, kAnchors, 500));
	CPPUNIT_ASSERT_EQUAL(140, PreviewOffsetForLine(12, 40, kAnchors, 500));
	CPPUNIT_ASSERT_EQUAL(280, PreviewOffsetForLine(19, 40, kAnchors, 500));
}


void
PreviewSyncTest::TestEdges()
{
	// Before the first anchor from (0, 0), after the last to the end.
	CPPUNIT_ASSERT_EQUAL(0, PreviewOffsetForLine(0, 40, kAnchors, 500));
	CPPUNIT_ASSERT_EQUAL(50, PreviewOffsetForLine(5, 40, kAnchors, 500));
	CPPUNIT_ASSERT_EQUAL(400, PreviewOffsetForLine(30, 40, kAnchors, 500));
	CPPUNIT_ASSERT_EQUAL(490, PreviewOffsetForLine(39, 40, kAnchors, 500));
	CPPUNIT_ASSERT_EQUAL(500, PreviewOffsetForLine(40, 40, kAnchors, 500));

	// Lines outside the document are clamped to it.
	CPPUNIT_ASSERT_EQUAL(0, PreviewOffsetForLine(-3, 40, kAnchors, 500));
	CPPUNIT_ASSERT_EQUAL(500, PreviewOffsetForLine(100, 40, kAnchors, 500));

	// So is an anchor past the end of the preview.
	std::vector<PreviewAnchor> past = { { 10, 900 } };
	CPPUNIT_ASSERT_EQUAL(500, PreviewOffsetForLine(10, 40, past, 500));
	CPPUNIT_ASSERT_EQUAL(500, PreviewOffsetForLine(20, 40, past, 500));
}


void
PreviewSyncTest::TestNoAnchors()
{
	std::vector<PreviewAnchor> none;
	CPPUNIT_ASSERT_EQUAL(0, PreviewOffsetForLine(0, 10, none, 1000));
	CPPUNIT_ASSERT_EQUAL(300, PreviewOffsetForLine(3, 10, none, 1000));
	CPPUNIT_ASSERT_EQUAL(500, PreviewOffsetForLine(5, 10, none, 1000));
	CPPUNIT_ASSERT_EQUAL(1000, PreviewOffsetForLine(10, 10, none, 1000));
	CPPUNIT_ASSERT_EQUAL(0, PreviewOffsetForLine(0, 1, none, 1000));
	CPPUNIT_ASSERT_EQUAL(0, PreviewOffsetForLine(3, 0, none, 1000));
}


void
PreviewSyncTest::TestOutOfOrderAnchors()
{
	// An anchor going back in line, one going back in offset and a second
	// one on the same line are ignored.
	std::vector<PreviewAnchor> anchors = {
		{ 10, 100 }, { 5, 90 }, { 15, 80 }, { 10, 150 }, { 20, 300 }
	};
	CPPUNIT_ASSERT_EQUAL(100, PreviewOffsetForLine(10, 40, anchors, 500));
	CPPUNIT_ASSERT_EQUAL(200, PreviewOffsetForLine(15, 40, anchors, 500));
	CPPUNIT_ASSERT_EQUAL(50, PreviewOffsetForLine(5, 40, anchors, 500));
}


void
PreviewSyncTest::TestFindAnchors()
{
	std::string preview =
		"Title\n"
		"An introduction that mentions Usage.\n"
		"Usage\n"
		"Run it.\n"
		"\xE2\x80\xA2 Item heading\n";
	std::vector<PreviewAnchor> anchors = FindPreviewAnchors(
		{ "Title", "Usage", "Item heading" }, { 0, 4, 9 }, preview);

	// "Usage" at the start of a line wins over the mention before it; a
	// heading after a list bullet is found inside its line.
	CPPUNIT_ASSERT_EQUAL("0:0 4:" + std::to_string(preview.find("Usage\n"))
		+ " 9:" + std::to_string(preview.find("Item heading")),
		Describe(anchors));
}


void
PreviewSyncTest::TestDuplicateHeadings()
{
	std::string preview = "Intro\nNotes\nText\nNotes\nMore\nNotes\nEnd\n";
	std::vector<PreviewAnchor> anchors = FindPreviewAnchors(
		{ "Notes", "Notes", "End", "Notes" }, { 2, 8, 12, 14 }, preview);

	// In order: the first two "Notes" take the first two occurrences; the
	// last one comes after "End" in the editor but not in the preview.
	size_t first = preview.find("Notes");
	size_t second = preview.find("Notes", first + 1);
	CPPUNIT_ASSERT_EQUAL("2:" + std::to_string(first) + " 8:"
		+ std::to_string(second) + " 12:" + std::to_string(preview.find("End")),
		Describe(anchors));
}


void
PreviewSyncTest::TestMissingHeading()
{
	std::string preview = "Alpha\nBody\nGamma\n";
	std::vector<PreviewAnchor> anchors = FindPreviewAnchors(
		{ "Alpha", "Beta *em*", "", "Gamma" }, { 0, 3, 5, 7 }, preview);
	CPPUNIT_ASSERT_EQUAL("0:0 7:" + std::to_string(preview.find("Gamma")),
		Describe(anchors));

	// Fewer lines than texts: the extra texts have no line.
	anchors = FindPreviewAnchors({ "Alpha", "Gamma" }, { 0 }, preview);
	CPPUNIT_ASSERT_EQUAL(std::string("0:0"), Describe(anchors));
}


void
PreviewSyncTest::TestEmptyPreview()
{
	std::vector<PreviewAnchor> anchors = FindPreviewAnchors(
		{ "Title" }, { 0 }, std::string());
	CPPUNIT_ASSERT(anchors.empty());
	CPPUNIT_ASSERT_EQUAL(0, PreviewOffsetForLine(5, 10, anchors, 0));
	CPPUNIT_ASSERT_EQUAL(0, PreviewOffsetForLine(5, 10, kAnchors, 0));
}


CppUnit::Test*
PreviewSyncTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("PreviewSyncTest");
	suite->addTest(new CppUnit::TestCaller<PreviewSyncTest>("AtAnchors",
		&PreviewSyncTest::TestAtAnchors));
	suite->addTest(new CppUnit::TestCaller<PreviewSyncTest>(
		"BetweenAnchors", &PreviewSyncTest::TestBetweenAnchors));
	suite->addTest(new CppUnit::TestCaller<PreviewSyncTest>("Edges",
		&PreviewSyncTest::TestEdges));
	suite->addTest(new CppUnit::TestCaller<PreviewSyncTest>("NoAnchors",
		&PreviewSyncTest::TestNoAnchors));
	suite->addTest(new CppUnit::TestCaller<PreviewSyncTest>(
		"OutOfOrderAnchors", &PreviewSyncTest::TestOutOfOrderAnchors));
	suite->addTest(new CppUnit::TestCaller<PreviewSyncTest>("FindAnchors",
		&PreviewSyncTest::TestFindAnchors));
	suite->addTest(new CppUnit::TestCaller<PreviewSyncTest>(
		"DuplicateHeadings", &PreviewSyncTest::TestDuplicateHeadings));
	suite->addTest(new CppUnit::TestCaller<PreviewSyncTest>(
		"MissingHeading", &PreviewSyncTest::TestMissingHeading));
	suite->addTest(new CppUnit::TestCaller<PreviewSyncTest>("EmptyPreview",
		&PreviewSyncTest::TestEmptyPreview));
	return suite;
}
