/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include <cstdint>
#include <string>
#include <vector>

#include "HvifDecoder.h"
#include "HvifWriter.h"
#include "NavigatorIcons.h"
#include "TestHarness.h"
#include "ToolBarIcons.h"


using namespace HaikuCode;
using namespace HaikuCodeTest;


typedef std::vector<uint8_t> Bytes;


TEST(ToolBarIconsEncode)
{
	std::vector<Bytes> encoded;
	for (int i = 0; i < kToolBarIconCount; i++) {
		ToolBarIcon icon = (ToolBarIcon)i;
		Bytes bytes = ToolBarIconData(icon);
		EXPECT_FALSE(bytes.empty());
		EXPECT_TRUE(bytes.size() < 400);
		EXPECT_TRUE(bytes == EncodeHvif(ToolBarIconShapes(icon)));
		EXPECT_TRUE(bytes.size() >= 4 && bytes[0] == 'n' && bytes[1] == 'c'
			&& bytes[2] == 'i' && bytes[3] == 'f');

		HvifIcon shapes = ToolBarIconShapes(icon);
		HvifIcon decoded;
		EXPECT_TRUE(Decode(bytes, decoded));
		EXPECT_EQ(decoded.styles.size(), shapes.styles.size());
		EXPECT_EQ(decoded.paths.size(), shapes.paths.size());
		EXPECT_EQ(decoded.shapes.size(), shapes.shapes.size());
		for (size_t j = 0; j < shapes.paths.size()
				&& j < decoded.paths.size(); j++) {
			EXPECT_TRUE(decoded.paths[j].points == shapes.paths[j].points);
			EXPECT_EQ(decoded.paths[j].closed, shapes.paths[j].closed);
		}
		for (size_t j = 0; j < shapes.shapes.size()
				&& j < decoded.shapes.size(); j++) {
			EXPECT_EQ(decoded.shapes[j].style, shapes.shapes[j].style);
			EXPECT_TRUE(decoded.shapes[j].paths == shapes.shapes[j].paths);
			EXPECT_EQ(decoded.shapes[j].hasStroke,
				shapes.shapes[j].hasStroke);
			EXPECT_EQ(decoded.shapes[j].hasLod, shapes.shapes[j].hasLod);
		}

		encoded.push_back(bytes);
	}

	for (size_t i = 0; i < encoded.size(); i++) {
		for (size_t j = i + 1; j < encoded.size(); j++)
			EXPECT_TRUE(encoded[i] != encoded[j]);
	}
}


TEST(ToolBarIconsDebugIsTheNavigatorLadybug)
{
	EXPECT_TRUE(ToolBarIconData(ToolBarIcon::Debug)
		== NavigatorIconData(NavigatorIcon::Debug));
}


TEST(ToolBarIconsNames)
{
	const char* kNames[] = { "run", "stop", "debug", "navigator",
		"debug-area", "inspector", "continue", "pause", "step-over",
		"step-into", "step-out", "clear" };
	EXPECT_EQ((int)(sizeof(kNames) / sizeof(kNames[0])), kToolBarIconCount);
	for (int i = 0; i < kToolBarIconCount; i++) {
		EXPECT_EQ(std::string(ToolBarIconName((ToolBarIcon)i)),
			std::string(kNames[i]));
	}
}


// The debug area's glyphs carry Haiku's black outline twice, 6 units wide
// for the 16 pixel rendering and 4 units from the level-of-detail split up.
TEST(ToolBarIconsDebugGlyphsHaveBothOutlines)
{
	const ToolBarIcon kIcons[] = { ToolBarIcon::Continue, ToolBarIcon::Pause,
		ToolBarIcon::StepOver, ToolBarIcon::StepInto, ToolBarIcon::StepOut,
		ToolBarIcon::Clear };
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
		EXPECT_TRUE(small);
		EXPECT_TRUE(large);
	}
}
