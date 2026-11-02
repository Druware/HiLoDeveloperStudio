/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include <cmath>
#include <cstdint>
#include <cstring>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "HaikuCodeIcon.h"
#include "HvifDecoder.h"
#include "HvifWriter.h"
#include "TestHarness.h"
#include "TestUtilities.h"


using namespace HaikuCode;
using namespace HaikuCodeTest;


typedef std::vector<uint8_t> Bytes;


static Bytes
Coordinate(float value)
{
	Bytes bytes;
	AppendHvifCoordinate(bytes, value);
	return bytes;
}


static Bytes
Float24(float value)
{
	Bytes bytes;
	AppendHvifFloat24(bytes, value);
	return bytes;
}


// The two-byte form of FlatIconFormat.cpp's write_coord():
// (uint16)((coord + 128.0) * 102.0) | 0x8000, high byte first.
static Bytes
TwoByteCoordinate(float value)
{
	uint16_t encoded = (uint16_t)((value + 128.0) * 102.0) | 0x8000;
	return Bytes{ (uint8_t)(encoded >> 8), (uint8_t)(encoded & 0xff) };
}


static Bytes
Concatenate(const std::vector<Bytes>& parts)
{
	Bytes bytes;
	for (const Bytes& part : parts)
		bytes.insert(bytes.end(), part.begin(), part.end());
	return bytes;
}


static bool
Near(float value, float expected)
{
	return std::fabs(value - expected)
		<= 1e-4f * std::fmax(1.0f, std::fabs(expected));
}


static HvifIcon
Triangle()
{
	HvifIcon icon;
	icon.styles = { { 255, 0, 0, 255 } };
	icon.paths = { { { { 0, 0 }, { 32, 0 }, { 16, 32 } }, true } };
	icon.shapes = { { 0, { 0 } } };
	return icon;
}


static HvifPath
CurvedPath(const std::vector<HvifPoint>& points,
	const std::vector<HvifPoint>& inHandles,
	const std::vector<HvifPoint>& outHandles, bool closed)
{
	HvifPath path(points, closed);
	path.inHandles = inHandles;
	path.outHandles = outHandles;
	return path;
}


// Section 8.2 of the HVIF notes: a "D" with a vertical orange gradient and
// a white open polyline stroked 3 wide, round join and cap, translated by
// (0, 4) and shown from 32 pixels on.
static HvifIcon
Example()
{
	HvifIcon icon;
	icon.styles = {
		HvifLinearGradient(32, 8, 32, 56,
			{ { 0, 255, 200, 0, 255 }, { 255, 255, 80, 0, 255 } }),
		HvifStyle(255, 255, 255)
	};
	icon.paths = {
		CurvedPath({ { 16, 8 }, { 40, 8 }, { 56, 24 }, { 56, 56 },
				{ 16, 56 } },
			{ { 16, 8 }, { 40, 8 }, { 56, 15 }, { 56, 56 }, { 16, 56 } },
			{ { 16, 8 }, { 49, 8 }, { 56, 24 }, { 56, 56 }, { 16, 56 } },
			true),
		HvifPath({ { 20, 40 }, { 32, 28 }, { 44, 40 } }, false)
	};
	HvifShape line(1, { 1 });
	line.hasTranslation = true;
	line.translateX = 0;
	line.translateY = 4;
	line.hasLod = true;
	line.minLod = 31;
	line.maxLod = 255;
	line.hasStroke = true;
	line.stroke = HvifStroke{ 3, kHvifLineJoinRound, kHvifLineCapRound, 4 };
	icon.shapes = { HvifShape(0, { 0 }), line };
	return icon;
}


static const Bytes kExampleGradientBytes = {
	0x02, 0x00, 0x06, 0x02,
	0x00, 0x00, 0x00, 0x3d, 0x00, 0x00, 0xbd, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x4a, 0x00, 0x00, 0x4a, 0x00, 0x00,
	0x00, 0xff, 0xc8, 0x00, 0xff, 0xff, 0x50, 0x00
};

static const Bytes kExampleCurvedPathBytes = {
	0x06, 0x05, 0x7e, 0x00,
	0x30, 0x28,
	0x48, 0x28, 0x48, 0x28, 0x51, 0x28,
	0x58, 0x38, 0x58, 0x2f, 0x58, 0x38,
	0x58,
	0x30
};

static const Bytes kExampleShapeBytes = {
	0x0a, 0x01, 0x01, 0x01, 0x38,
	0x20, 0x24,
	0x1f, 0xff,
	0x01, 0x17, 0x83, 0x22, 0x04
};


TEST(HvifWriterSmallIconBytes)
{
	Bytes expected = {
		0x6e, 0x63, 0x69, 0x66,
		0x01, 0x03, 0xff, 0x00, 0x00,
		0x01, 0x0a, 0x03, 0x20, 0x20, 0x40, 0x20, 0x30, 0x40,
		0x01, 0x0a, 0x00, 0x01, 0x00, 0x00
	};
	EXPECT_TRUE(EncodeHvif(Triangle()) == expected);

	HvifIcon translucent = Triangle();
	translucent.styles[0] = { 1, 2, 3, 128 };
	translucent.paths[0].closed = false;
	Bytes bytes = EncodeHvif(translucent);
	EXPECT_EQ(bytes.size(), expected.size() + 1);
	if (bytes.size() > 11) {
		EXPECT_TRUE(Bytes(bytes.begin() + 4, bytes.begin() + 10)
			== (Bytes{ 0x01, 0x01, 1, 2, 3, 128 }));
		EXPECT_EQ(bytes[11], 0x08);
	}

	// Handles that all sit on their points still make a straight path.
	HvifIcon corners = Triangle();
	corners.paths[0].inHandles = corners.paths[0].points;
	corners.paths[0].outHandles = corners.paths[0].points;
	EXPECT_TRUE(EncodeHvif(corners) == expected);
}


TEST(HvifWriterCoordinates)
{
	// One byte, coord + 32, for whole numbers in [-32, 95].
	EXPECT_TRUE(Coordinate(0) == Bytes{ 0x20 });
	EXPECT_TRUE(Coordinate(10) == Bytes{ 0x2a });
	EXPECT_TRUE(Coordinate(-32) == Bytes{ 0x00 });
	EXPECT_TRUE(Coordinate(95) == Bytes{ 0x7f });

	// Two bytes otherwise.
	EXPECT_TRUE(Coordinate(96) == TwoByteCoordinate(96));
	EXPECT_TRUE(Coordinate(96) == (Bytes{ 0xd9, 0x40 }));
	EXPECT_TRUE(Coordinate(1.5f) == TwoByteCoordinate(1.5f));
	EXPECT_TRUE(Coordinate(1.5f) == (Bytes{ 0xb3, 0x99 }));
	EXPECT_TRUE(Coordinate(-40) == (Bytes{ 0xa3, 0x10 }));

	// Clamped to [-128, 192].
	EXPECT_TRUE(Coordinate(-500) == (Bytes{ 0x80, 0x00 }));
	EXPECT_TRUE(Coordinate(500) == TwoByteCoordinate(192));
}


TEST(HvifWriterFloat24)
{
	EXPECT_TRUE(Float24(0.0f) == (Bytes{ 0x00, 0x00, 0x00 }));
	EXPECT_TRUE(Float24(1.0f) == (Bytes{ 0x40, 0x00, 0x00 }));
	EXPECT_TRUE(Float24(-1.0f) == (Bytes{ 0xc0, 0x00, 0x00 }));
	EXPECT_TRUE(Float24(0.5f) == (Bytes{ 0x3e, 0x00, 0x00 }));
	EXPECT_TRUE(Float24(64.0f) == (Bytes{ 0x4c, 0x00, 0x00 }));
	EXPECT_TRUE(Float24(2.5f) == (Bytes{ 0x42, 0x80, 0x00 }));
	EXPECT_TRUE(Float24(-2.5f) == (Bytes{ 0xc2, 0x80, 0x00 }));
	EXPECT_TRUE(Float24(0.375f) == (Bytes{ 0x3d, 0x00, 0x00 }));
	EXPECT_TRUE(Float24(0.1f) == (Bytes{ 0x39, 0x33, 0x33 }));

	// Out of range values become zero rather than saturating.
	EXPECT_TRUE(Float24(1e10f) == (Bytes{ 0x00, 0x00, 0x00 }));
	EXPECT_TRUE(Float24(1e-12f) == (Bytes{ 0x00, 0x00, 0x00 }));
	EXPECT_TRUE(Float24(INFINITY) == (Bytes{ 0x00, 0x00, 0x00 }));

	// Decoding with the importer's formula gives the value back.
	for (float value : { 0.0f, 1.0f, -1.0f, 0.5f, 64.0f, 2.5f, 0.375f,
			32.0f, -0.1875f, 21.25f }) {
		Bytes bytes = Float24(value);
		Reader reader(bytes);
		EXPECT_TRUE(reader.Float24() == value);
		EXPECT_TRUE(reader.AtEnd());
	}
}


TEST(HvifWriterGradientStyleBytes)
{
	// Linear from (32, 8) to (32, 56): matrix [0, 0.375, -0.375, 0, 32, 32],
	// opaque colour stops without an alpha byte.
	HvifIcon icon = Example();
	Bytes bytes = EncodeHvif(icon);
	EXPECT_TRUE(bytes.size() > 5 + kExampleGradientBytes.size());
	if (bytes.size() > 5 + kExampleGradientBytes.size()) {
		EXPECT_TRUE(Bytes(bytes.begin() + 5,
				bytes.begin() + 5 + kExampleGradientBytes.size())
			== kExampleGradientBytes);
	}

	// Grey stops with alpha: GRAYS | TRANSFORM, one grey and one alpha byte
	// per stop; circular gradient matrix [r/64, 0, 0, r/64, cx, cy].
	icon = Triangle();
	icon.styles[0] = HvifCircularGradient(32, 16, 32,
		{ { 0, 200, 200, 200, 255 }, { 128, 10, 10, 10, 64 } });
	bytes = EncodeHvif(icon);
	Bytes expected = Concatenate({
		{ 0x02, 0x01, 0x12, 0x02 },
		Float24(0.5f), Float24(0), Float24(0), Float24(0.5f),
		Float24(32), Float24(16),
		{ 0x00, 200, 255, 128, 10, 64 }
	});
	EXPECT_TRUE(bytes.size() > 5 + expected.size());
	if (bytes.size() > 5 + expected.size()) {
		EXPECT_TRUE(Bytes(bytes.begin() + 5,
			bytes.begin() + 5 + expected.size()) == expected);
	}

	// Coloured stops with alpha: TRANSFORM only, R G B A per stop.
	icon.styles[0] = HvifLinearGradient(0, 0, 64, 0,
		{ { 0, 1, 2, 3, 4 } });
	bytes = EncodeHvif(icon);
	expected = Concatenate({
		{ 0x02, 0x00, 0x02, 0x01 },
		Float24(0.5f), Float24(0), Float24(-0.0f), Float24(0.5f),
		Float24(32), Float24(0),
		{ 0x00, 1, 2, 3, 4 }
	});
	EXPECT_TRUE(bytes.size() > 5 + expected.size());
	if (bytes.size() > 5 + expected.size()) {
		EXPECT_TRUE(Bytes(bytes.begin() + 5,
			bytes.begin() + 5 + expected.size()) == expected);
	}
}


TEST(HvifWriterLinearGradientGeometry)
{
	// Inverting the matrix must map P0 to gradient x = -64, P1 to 64 and the
	// middle to 0, with y = 0 along the line.
	HvifStyle style = HvifLinearGradient(10, 20, 50, 40,
		{ { 0, 0, 0, 0, 255 } });
	const float* m = style.matrix;
	float determinant = m[0] * m[3] - m[1] * m[2];
	struct Case {
		float x;
		float y;
		float gradientX;
	};
	for (const Case& test : { Case{ 10, 20, -64 }, Case{ 50, 40, 64 },
			Case{ 30, 30, 0 } }) {
		float dx = test.x - m[4];
		float dy = test.y - m[5];
		float gx = (dx * m[3] - dy * m[2]) / determinant;
		float gy = (dy * m[0] - dx * m[1]) / determinant;
		EXPECT_TRUE(Near(gx, test.gradientX));
		EXPECT_TRUE(Near(gy, 0));
	}
}


TEST(HvifWriterCurvedPathBytes)
{
	// The "D" path of the example: commands LINE, CURVE, CURVE, V_LINE
	// (0x7e, first point in the low bits) and H_LINE (0x00), then the
	// coordinates.
	Bytes bytes = EncodeHvif(Example());
	size_t pathStart = 5 + kExampleGradientBytes.size() + 4 + 1;
	EXPECT_TRUE(bytes.size() > pathStart + kExampleCurvedPathBytes.size());
	if (bytes.size() > pathStart + kExampleCurvedPathBytes.size()) {
		EXPECT_TRUE(Bytes(bytes.begin() + pathStart,
				bytes.begin() + pathStart + kExampleCurvedPathBytes.size())
			== kExampleCurvedPathBytes);
	}

	// The previous point starts out as (0, 0): a first point with x = 0 is
	// a vertical line, then a horizontal line, then an open curve.
	HvifIcon icon = Triangle();
	icon.paths[0] = CurvedPath({ { 0, 10 }, { 10, 10 }, { 20, 30 } },
		{ { 0, 10 }, { 10, 10 }, { 15, 30 } },
		{ { 0, 10 }, { 10, 10 }, { 20, 30 } }, false);
	bytes = EncodeHvif(icon);
	Bytes expected = {
		0x04, 0x03, 0x31,
		0x2a,
		0x2a,
		0x34, 0x3e, 0x2f, 0x3e, 0x34, 0x3e
	};
	EXPECT_TRUE(bytes.size() > 10 + expected.size());
	if (bytes.size() > 10 + expected.size()) {
		EXPECT_TRUE(Bytes(bytes.begin() + 10,
			bytes.begin() + 10 + expected.size()) == expected);
	}

	HvifIcon decoded;
	EXPECT_TRUE(Decode(bytes, decoded));
	if (decoded.paths.size() == 1) {
		EXPECT_TRUE(decoded.paths[0].points == icon.paths[0].points);
		EXPECT_TRUE(decoded.paths[0].inHandles == icon.paths[0].inHandles);
		EXPECT_TRUE(decoded.paths[0].outHandles
			== icon.paths[0].outHandles);
		EXPECT_FALSE(decoded.paths[0].closed);
	}
}


TEST(HvifWriterShapeBytes)
{
	// Flags 0x38 (translation, LOD, transformers), translation (0, 4), LOD
	// 31..255, one stroke: width 3 + 128, round cap << 4 | round join,
	// miter limit 4.
	Bytes bytes = EncodeHvif(Example());
	EXPECT_EQ(bytes.size(), 88u);
	EXPECT_TRUE(bytes.size() > kExampleShapeBytes.size());
	if (bytes.size() > kExampleShapeBytes.size()) {
		EXPECT_TRUE(Bytes(bytes.end() - kExampleShapeBytes.size(),
			bytes.end()) == kExampleShapeBytes);
	}

	// The whole example as hand-assembled in the HVIF notes.
	Bytes expected = Concatenate({
		{ 0x6e, 0x63, 0x69, 0x66, 0x02 },
		kExampleGradientBytes,
		{ 0x03, 0xff, 0xff, 0xff, 0x02 },
		kExampleCurvedPathBytes,
		{ 0x08, 0x03, 0x34, 0x48, 0x40, 0x3c, 0x4c, 0x48, 0x02 },
		{ 0x0a, 0x00, 0x01, 0x00, 0x00 },
		kExampleShapeBytes
	});
	EXPECT_TRUE(bytes == expected);

	// A stroke alone, miter join and butt cap.
	HvifIcon icon = Triangle();
	icon.shapes[0].hasStroke = true;
	icon.shapes[0].stroke = HvifStroke{ 4, kHvifLineJoinMiter,
		kHvifLineCapButt, 4 };
	bytes = EncodeHvif(icon);
	EXPECT_TRUE(bytes.size() > 10);
	if (bytes.size() > 10) {
		EXPECT_TRUE(Bytes(bytes.end() - 10, bytes.end())
			== (Bytes{ 0x0a, 0x00, 0x01, 0x00, 0x10, 0x01, 0x17, 0x84,
				0x00, 0x04 }));
	}

	HvifIcon decoded;
	EXPECT_TRUE(Decode(EncodeHvif(Example()), decoded));
	if (decoded.shapes.size() == 2) {
		const HvifShape& shape = decoded.shapes[1];
		EXPECT_TRUE(shape.hasTranslation && shape.translateX == 0
			&& shape.translateY == 4);
		EXPECT_TRUE(shape.hasLod && shape.minLod == 31
			&& shape.maxLod == 255);
		EXPECT_TRUE(shape.hasStroke && shape.stroke.width == 3
			&& shape.stroke.lineJoin == kHvifLineJoinRound
			&& shape.stroke.lineCap == kHvifLineCapRound
			&& shape.stroke.miterLimit == 4);
		EXPECT_FALSE(decoded.shapes[0].hasStroke);
	}
	if (decoded.styles.size() == 2) {
		const HvifStyle& style = decoded.styles[0];
		EXPECT_TRUE(style.gradient);
		EXPECT_EQ(style.gradientType, kHvifGradientLinear);
		for (int i = 0; i < 6; i++)
			EXPECT_TRUE(Near(style.matrix[i], Example().styles[0].matrix[i]));
		EXPECT_EQ(style.stops.size(), 2u);
	}
}


TEST(HvifWriterRejectsInvalidIcons)
{
	HvifIcon icon = Triangle();
	icon.shapes[0].style = 1;
	EXPECT_TRUE(EncodeHvif(icon).empty());

	icon = Triangle();
	icon.shapes[0].paths = { 0, 1 };
	EXPECT_TRUE(EncodeHvif(icon).empty());

	icon = Triangle();
	icon.paths[0].points.resize(256, { 1, 1 });
	EXPECT_TRUE(EncodeHvif(icon).empty());
	icon.paths[0].points.resize(255);
	EXPECT_FALSE(EncodeHvif(icon).empty());

	// Too many styles, paths, shapes or paths per shape.
	icon = Triangle();
	icon.styles.resize(256, icon.styles[0]);
	EXPECT_TRUE(EncodeHvif(icon).empty());
	icon.styles.resize(255);
	EXPECT_FALSE(EncodeHvif(icon).empty());

	icon = Triangle();
	icon.paths.resize(256, icon.paths[0]);
	EXPECT_TRUE(EncodeHvif(icon).empty());
	icon.paths.resize(255);
	EXPECT_FALSE(EncodeHvif(icon).empty());

	icon = Triangle();
	icon.shapes.resize(256, icon.shapes[0]);
	EXPECT_TRUE(EncodeHvif(icon).empty());
	icon.shapes.resize(255);
	EXPECT_FALSE(EncodeHvif(icon).empty());

	icon = Triangle();
	icon.shapes[0].paths.resize(256, 0);
	EXPECT_TRUE(EncodeHvif(icon).empty());

	// A path needs two points.
	icon = Triangle();
	icon.paths[0].points.resize(1);
	EXPECT_TRUE(EncodeHvif(icon).empty());
	icon.paths[0].points.clear();
	EXPECT_TRUE(EncodeHvif(icon).empty());
	icon.paths[0].points = { { 1, 1 }, { 2, 2 } };
	EXPECT_FALSE(EncodeHvif(icon).empty());

	// Handles must match the points.
	icon = Triangle();
	icon.paths[0].inHandles = icon.paths[0].points;
	EXPECT_TRUE(EncodeHvif(icon).empty());
	icon.paths[0].outHandles = { { 1, 1 } };
	EXPECT_TRUE(EncodeHvif(icon).empty());

	// Gradients need 1 to 255 stops and a supported type.
	icon = Triangle();
	icon.styles[0] = HvifLinearGradient(0, 0, 64, 64, {});
	EXPECT_TRUE(EncodeHvif(icon).empty());
	icon.styles[0].stops.resize(256, { 0, 1, 2, 3, 255 });
	EXPECT_TRUE(EncodeHvif(icon).empty());
	icon.styles[0].stops.resize(255);
	EXPECT_FALSE(EncodeHvif(icon).empty());
	icon.styles[0].gradientType = 2;
	EXPECT_TRUE(EncodeHvif(icon).empty());

	// Strokes HVIF cannot store.
	icon = Triangle();
	icon.shapes[0].hasStroke = true;
	icon.shapes[0].stroke.width = 0;
	EXPECT_TRUE(EncodeHvif(icon).empty());
	icon.shapes[0].stroke.width = 128;
	EXPECT_TRUE(EncodeHvif(icon).empty());
	icon.shapes[0].stroke.width = 127;
	EXPECT_FALSE(EncodeHvif(icon).empty());
	icon.shapes[0].stroke.lineJoin = 16;
	EXPECT_TRUE(EncodeHvif(icon).empty());
}


TEST(HvifWriterRdefResource)
{
	Bytes bytes;
	for (int i = 0; i < 70; i++)
		bytes.push_back((uint8_t)(i * 7));
	std::string text = HvifToRdefResource(bytes);

	std::string hex;
	static const char kDigits[] = "0123456789ABCDEF";
	for (uint8_t byte : bytes) {
		hex += kDigits[byte >> 4];
		hex += kDigits[byte & 15];
	}
	EXPECT_EQ(text, "resource vector_icon {\n"
		"\t$\"" + hex.substr(0, 64) + "\"\n"
		"\t$\"" + hex.substr(64, 64) + "\"\n"
		"\t$\"" + hex.substr(128) + "\"\n"
		"};\n");
}


static bool
WholeNumber(float value)
{
	return value == std::floor(value);
}


TEST(HvifWriterHaikuCodeIcon)
{
	HvifIcon icon = HaikuCodeIcon();
	EXPECT_TRUE(icon.shapes.size() >= 12 && icon.shapes.size() <= 30);

	Bytes bytes = EncodeHvif(icon);
	EXPECT_FALSE(bytes.empty());
	EXPECT_TRUE(bytes.size() < 1200);

	HvifIcon decoded;
	EXPECT_TRUE(Decode(bytes, decoded));
	EXPECT_EQ(decoded.styles.size(), icon.styles.size());
	EXPECT_EQ(decoded.paths.size(), icon.paths.size());
	EXPECT_EQ(decoded.shapes.size(), icon.shapes.size());

	for (size_t i = 0; i < icon.paths.size() && i < decoded.paths.size();
			i++) {
		const HvifPath& path = icon.paths[i];
		EXPECT_TRUE(decoded.paths[i].points == path.points);
		EXPECT_EQ(decoded.paths[i].closed, path.closed);
		if (!path.inHandles.empty()) {
			EXPECT_TRUE(decoded.paths[i].inHandles == path.inHandles);
			EXPECT_TRUE(decoded.paths[i].outHandles == path.outHandles);
		}

		// Whole units on the canvas, so that every coordinate is one byte.
		std::vector<HvifPoint> all = path.points;
		all.insert(all.end(), path.inHandles.begin(), path.inHandles.end());
		all.insert(all.end(), path.outHandles.begin(),
			path.outHandles.end());
		for (const HvifPoint& point : all) {
			EXPECT_TRUE(WholeNumber(point.first)
				&& WholeNumber(point.second));
			EXPECT_TRUE(point.first >= 0 && point.first <= 64);
			EXPECT_TRUE(point.second >= 0 && point.second <= 64);
		}
	}

	for (size_t i = 0; i < icon.shapes.size() && i < decoded.shapes.size();
			i++) {
		const HvifShape& shape = decoded.shapes[i];
		EXPECT_EQ(shape.style, icon.shapes[i].style);
		EXPECT_TRUE(shape.paths == icon.shapes[i].paths);
		EXPECT_TRUE(shape.style < decoded.styles.size());
		EXPECT_FALSE(shape.paths.empty());
		for (uint8_t path : shape.paths)
			EXPECT_TRUE(path < decoded.paths.size());
		EXPECT_EQ(shape.hasStroke, icon.shapes[i].hasStroke);
		EXPECT_FALSE(shape.hasTranslation);

		// Only the small (0..21) and large (21..255) variants.
		if (shape.hasLod) {
			EXPECT_TRUE((shape.minLod == 0 && shape.maxLod == 21)
				|| (shape.minLod == 21 && shape.maxLod == 255));
		}

		// Outline centre-lines stay inside x 2..60, y 3..60.
		if (shape.hasStroke && shape.stroke.width >= 4) {
			for (uint8_t path : icon.shapes[i].paths) {
				for (const HvifPoint& point : icon.paths[path].points) {
					EXPECT_TRUE(point.first >= 2 && point.first <= 60);
					EXPECT_TRUE(point.second >= 3 && point.second <= 60);
				}
			}
		}
	}

	// The shadow is the first shape and the only translucent one.
	int translucent = 0;
	for (const HvifStyle& style : icon.styles) {
		if (!style.gradient && style.a != 255)
			translucent++;
		for (const HvifGradientStop& stop : style.stops)
			EXPECT_EQ(stop.a, 255);
	}
	EXPECT_EQ(translucent, 1);
	if (!icon.shapes.empty())
		EXPECT_TRUE(icon.styles[icon.shapes[0].style].a < 255);

	// The resource in HaikuCode.rdef is the current encoding.
	EXPECT_TRUE(Contains(ReadTextFile(SourcePath("resources/HaikuCode.rdef")),
		HvifToRdefResource(bytes)));

	std::istringstream lines(HvifToRdefResource(bytes));
	std::string line;
	std::getline(lines, line);
	EXPECT_EQ(line, "resource vector_icon {");
	while (std::getline(lines, line) && line != "};") {
		bool valid = line.size() >= 5 && line.size() <= 64 + 4
			&& line.compare(0, 3, "\t$\"") == 0 && line.back() == '"'
			&& line.find_first_not_of("0123456789ABCDEF", 3)
				== line.size() - 1;
		EXPECT_TRUE(valid);
	}
	EXPECT_EQ(line, "};");
	EXPECT_FALSE(std::getline(lines, line));
}
