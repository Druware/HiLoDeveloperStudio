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


using namespace HaikuCode;
using namespace HaikuCodeTest;


typedef std::vector<uint8_t> Bytes;


TEST(NavigatorIconsEncode)
{
	std::vector<Bytes> encoded;
	for (int i = 0; i < kNavigatorIconCount; i++) {
		NavigatorIcon icon = (NavigatorIcon)i;
		Bytes bytes = NavigatorIconData(icon);
		EXPECT_FALSE(bytes.empty());
		EXPECT_TRUE(bytes.size() < 600);
		EXPECT_TRUE(bytes == EncodeHvif(NavigatorIconShapes(icon)));
		EXPECT_TRUE(bytes.size() >= 4 && bytes[0] == 'n' && bytes[1] == 'c'
			&& bytes[2] == 'i' && bytes[3] == 'f');

		HvifIcon shapes = NavigatorIconShapes(icon);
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


TEST(NavigatorIconsNames)
{
	const char* kNames[] = { "project", "source-control", "symbols", "find",
		"issues", "debug", "breakpoints" };
	EXPECT_EQ((int)(sizeof(kNames) / sizeof(kNames[0])), kNavigatorIconCount);
	for (int i = 0; i < kNavigatorIconCount; i++) {
		EXPECT_EQ(std::string(NavigatorIconName((NavigatorIcon)i)),
			std::string(kNames[i]));
	}
}
