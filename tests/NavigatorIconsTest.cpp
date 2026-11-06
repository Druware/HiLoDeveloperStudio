/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "NavigatorIconsTest.h"

#include <cstdint>
#include <string>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "HvifDecoder.h"
#include "HvifWriter.h"
#include "NavigatorIcons.h"


using namespace HiLo;
using namespace HiLoTest;


typedef std::vector<uint8_t> Bytes;


NavigatorIconsTest::NavigatorIconsTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
NavigatorIconsTest::TestEncode()
{
	std::vector<Bytes> encoded;
	for (int i = 0; i < kNavigatorIconCount; i++) {
		NavigatorIcon icon = (NavigatorIcon)i;
		Bytes bytes = NavigatorIconData(icon);
		CPPUNIT_ASSERT(!bytes.empty());
		CPPUNIT_ASSERT(bytes.size() < 350);
		CPPUNIT_ASSERT(bytes == EncodeHvif(NavigatorIconShapes(icon)));
		CPPUNIT_ASSERT(bytes.size() >= 4 && bytes[0] == 'n' && bytes[1] == 'c'
			&& bytes[2] == 'i' && bytes[3] == 'f');

		HvifIcon shapes = NavigatorIconShapes(icon);
		HvifIcon decoded;
		CPPUNIT_ASSERT(Decode(bytes, decoded));
		CPPUNIT_ASSERT_EQUAL(decoded.styles.size(), shapes.styles.size());
		CPPUNIT_ASSERT_EQUAL(decoded.paths.size(), shapes.paths.size());
		CPPUNIT_ASSERT_EQUAL(decoded.shapes.size(), shapes.shapes.size());
		for (size_t j = 0; j < shapes.paths.size()
				&& j < decoded.paths.size(); j++) {
			CPPUNIT_ASSERT(decoded.paths[j].points == shapes.paths[j].points);
			CPPUNIT_ASSERT_EQUAL(decoded.paths[j].closed,
				shapes.paths[j].closed);
		}
		for (size_t j = 0; j < shapes.shapes.size()
				&& j < decoded.shapes.size(); j++) {
			CPPUNIT_ASSERT_EQUAL(decoded.shapes[j].style,
				shapes.shapes[j].style);
			CPPUNIT_ASSERT(decoded.shapes[j].paths == shapes.shapes[j].paths);
			CPPUNIT_ASSERT_EQUAL(decoded.shapes[j].hasStroke,
				shapes.shapes[j].hasStroke);
			CPPUNIT_ASSERT_EQUAL(decoded.shapes[j].hasLod,
				shapes.shapes[j].hasLod);
		}

		encoded.push_back(bytes);
	}

	for (size_t i = 0; i < encoded.size(); i++) {
		for (size_t j = i + 1; j < encoded.size(); j++)
			CPPUNIT_ASSERT(encoded[i] != encoded[j]);
	}
}


void
NavigatorIconsTest::TestNames()
{
	const char* kNames[] = { "project", "source-control", "symbols", "find",
		"issues", "tests", "debug", "breakpoints", "chat" };
	CPPUNIT_ASSERT_EQUAL(kNavigatorIconCount,
		(int)(sizeof(kNames) / sizeof(kNames[0])));
	for (int i = 0; i < kNavigatorIconCount; i++) {
		CPPUNIT_ASSERT_EQUAL(std::string(kNames[i]),
			std::string(NavigatorIconName((NavigatorIcon)i)));
	}
}


// Xcode's test diamond: a closed four-point outline and an open check mark.
void
NavigatorIconsTest::TestTestsDiamond()
{
	HvifIcon icon = NavigatorIconShapes(NavigatorIcon::Tests);
	CPPUNIT_ASSERT_EQUAL((size_t)2, icon.paths.size());
	CPPUNIT_ASSERT(icon.paths[0].closed);
	CPPUNIT_ASSERT_EQUAL((size_t)4, icon.paths[0].points.size());
	CPPUNIT_ASSERT(!icon.paths[1].closed);
	CPPUNIT_ASSERT_EQUAL((size_t)3, icon.paths[1].points.size());
	CPPUNIT_ASSERT_EQUAL(std::string("tests"),
		std::string(NavigatorIconName(NavigatorIcon::Tests)));
}


void
NavigatorIconsTest::TestInspectorIcons()
{
	const char* kNames[] = { "file", "history", "quick-reference" };
	CPPUNIT_ASSERT_EQUAL(kInspectorIconCount,
		(int)(sizeof(kNames) / sizeof(kNames[0])));

	std::vector<Bytes> encoded;
	for (int i = 0; i < kNavigatorIconCount; i++)
		encoded.push_back(NavigatorIconData((NavigatorIcon)i));
	for (int i = 0; i < kInspectorIconCount; i++) {
		InspectorIcon icon = (InspectorIcon)i;
		CPPUNIT_ASSERT_EQUAL(std::string(kNames[i]),
			std::string(InspectorIconName(icon)));

		Bytes bytes = InspectorIconData(icon);
		CPPUNIT_ASSERT(!bytes.empty());
		CPPUNIT_ASSERT(bytes.size() < 350);
		CPPUNIT_ASSERT(bytes == EncodeHvif(InspectorIconShapes(icon)));

		HvifIcon shapes = InspectorIconShapes(icon);
		HvifIcon decoded;
		CPPUNIT_ASSERT(Decode(bytes, decoded));
		CPPUNIT_ASSERT_EQUAL(decoded.styles.size(), shapes.styles.size());
		CPPUNIT_ASSERT_EQUAL(decoded.paths.size(), shapes.paths.size());
		CPPUNIT_ASSERT_EQUAL(decoded.shapes.size(), shapes.shapes.size());
		for (size_t j = 0; j < shapes.paths.size()
				&& j < decoded.paths.size(); j++) {
			CPPUNIT_ASSERT(decoded.paths[j].points == shapes.paths[j].points);
		}

		for (const Bytes& other : encoded)
			CPPUNIT_ASSERT(bytes != other);
		encoded.push_back(bytes);
	}
}


CppUnit::Test*
NavigatorIconsTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("NavigatorIconsTest");
	suite->addTest(new CppUnit::TestCaller<NavigatorIconsTest>("Encode",
		&NavigatorIconsTest::TestEncode));
	suite->addTest(new CppUnit::TestCaller<NavigatorIconsTest>("Names",
		&NavigatorIconsTest::TestNames));
	suite->addTest(new CppUnit::TestCaller<NavigatorIconsTest>("TestsDiamond",
		&NavigatorIconsTest::TestTestsDiamond));
	suite->addTest(new CppUnit::TestCaller<NavigatorIconsTest>(
		"InspectorIcons", &NavigatorIconsTest::TestInspectorIcons));
	return suite;
}
