/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ToolBarIconsTest.h"

#include <cstdint>
#include <string>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "HvifDecoder.h"
#include "HvifWriter.h"
#include "NavigatorIcons.h"
#include "ToolBarIcons.h"


using namespace HiLo;
using namespace HiLoTest;


typedef std::vector<uint8_t> Bytes;


ToolBarIconsTest::ToolBarIconsTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
ToolBarIconsTest::TestEncode()
{
	std::vector<Bytes> encoded;
	for (int i = 0; i < kToolBarIconCount; i++) {
		ToolBarIcon icon = (ToolBarIcon)i;
		Bytes bytes = ToolBarIconData(icon);
		CPPUNIT_ASSERT(!bytes.empty());
		CPPUNIT_ASSERT(bytes.size() < 400);
		CPPUNIT_ASSERT(bytes == EncodeHvif(ToolBarIconShapes(icon)));
		CPPUNIT_ASSERT(bytes.size() >= 4 && bytes[0] == 'n' && bytes[1] == 'c'
			&& bytes[2] == 'i' && bytes[3] == 'f');

		HvifIcon shapes = ToolBarIconShapes(icon);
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
ToolBarIconsTest::TestDebugIsTheNavigatorLadybug()
{
	CPPUNIT_ASSERT(ToolBarIconData(ToolBarIcon::Debug)
		== NavigatorIconData(NavigatorIcon::Debug));
}


void
ToolBarIconsTest::TestNames()
{
	const char* kNames[] = { "build", "run", "stop", "debug", "navigator",
		"debug-area", "inspector", "continue", "pause", "step-over",
		"step-into", "step-out", "clear", "send", "new-conversation",
		"history", "compact", "restart" };
	CPPUNIT_ASSERT_EQUAL(kToolBarIconCount,
		(int)(sizeof(kNames) / sizeof(kNames[0])));
	for (int i = 0; i < kToolBarIconCount; i++) {
		CPPUNIT_ASSERT_EQUAL(std::string(kNames[i]),
			std::string(ToolBarIconName((ToolBarIcon)i)));
	}
}


// The debug area's glyphs, the Terminal tab's among them, carry Haiku's
// black outline twice, 6 units wide for the 16 pixel rendering and 4 units
// from the level-of-detail split up.
void
ToolBarIconsTest::TestDebugGlyphsHaveBothOutlines()
{
	const ToolBarIcon kIcons[] = { ToolBarIcon::Continue, ToolBarIcon::Pause,
		ToolBarIcon::StepOver, ToolBarIcon::StepInto, ToolBarIcon::StepOut,
		ToolBarIcon::Clear, ToolBarIcon::Restart };
	for (ToolBarIcon icon : kIcons) {
		HvifIcon shapes = ToolBarIconShapes(icon);
		bool small = false;
		bool large = false;
		for (const HvifShape& shape : shapes.shapes) {
			if (!shape.hasStroke || !shape.hasLod
				|| shapes.styles[shape.style].gradient
				|| shapes.styles[shape.style].r != 0
				|| shapes.styles[shape.style].g != 0
				|| shapes.styles[shape.style].b != 0) {
				continue;
			}
			if (shape.stroke.width == 6 && shape.maxLod == 21)
				small = true;
			if (shape.stroke.width == 4 && shape.minLod == 21
				&& shape.maxLod == 255) {
				large = true;
			}
		}
		CPPUNIT_ASSERT(small);
		CPPUNIT_ASSERT(large);
	}
}


CppUnit::Test*
ToolBarIconsTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("ToolBarIconsTest");
	suite->addTest(new CppUnit::TestCaller<ToolBarIconsTest>("Encode",
		&ToolBarIconsTest::TestEncode));
	suite->addTest(new CppUnit::TestCaller<ToolBarIconsTest>(
		"DebugIsTheNavigatorLadybug",
		&ToolBarIconsTest::TestDebugIsTheNavigatorLadybug));
	suite->addTest(new CppUnit::TestCaller<ToolBarIconsTest>("Names",
		&ToolBarIconsTest::TestNames));
	suite->addTest(new CppUnit::TestCaller<ToolBarIconsTest>(
		"DebugGlyphsHaveBothOutlines",
		&ToolBarIconsTest::TestDebugGlyphsHaveBothOutlines));
	return suite;
}
