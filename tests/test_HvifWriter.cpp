/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include <cstdint>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "HaikuCodeIcon.h"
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


// The two-byte form of FlatIconFormat.cpp's write_coord():
// (uint16)((coord + 128.0) * 102.0) | 0x8000, high byte first.
static Bytes
TwoByteCoordinate(float value)
{
	uint16_t encoded = (uint16_t)((value + 128.0) * 102.0) | 0x8000;
	return Bytes{ (uint8_t)(encoded >> 8), (uint8_t)(encoded & 0xff) };
}


// A reader for the subset EncodeHvif() writes, following Haiku's
// FlatIconImporter: it must consume every byte.
class Reader {
public:
	Reader(const Bytes& bytes)
		:
		fBytes(bytes),
		fPosition(0),
		fFailed(false)
	{
	}

	uint8_t Byte()
	{
		if (fPosition >= fBytes.size()) {
			fFailed = true;
			return 0;
		}
		return fBytes[fPosition++];
	}

	float Coordinate()
	{
		uint8_t value = Byte();
		if ((value & 128) == 0)
			return (float)value - 32.0f;
		uint16_t coordinate = (uint16_t)(((value & 127) << 8) | Byte());
		return (float)(coordinate / 102.0 - 128.0);
	}

	bool AtEnd() const { return !fFailed && fPosition == fBytes.size(); }
	bool Failed() const { return fFailed; }

private:
	const Bytes&	fBytes;
	size_t			fPosition;
	bool			fFailed;
};


static bool
Decode(const Bytes& bytes, HvifIcon& icon)
{
	Reader reader(bytes);
	if (reader.Byte() != 'n' || reader.Byte() != 'c' || reader.Byte() != 'i'
		|| reader.Byte() != 'f')
		return false;

	uint8_t styleCount = reader.Byte();
	for (int i = 0; i < styleCount; i++) {
		uint8_t type = reader.Byte();
		if (type != 1 && type != 3)
			return false;
		HvifStyle style = { reader.Byte(), reader.Byte(), reader.Byte(),
			255 };
		if (type == 1)
			style.a = reader.Byte();
		icon.styles.push_back(style);
	}

	uint8_t pathCount = reader.Byte();
	for (int i = 0; i < pathCount; i++) {
		uint8_t flags = reader.Byte();
		if ((flags & ~0x0a) != 0 || (flags & 0x08) == 0)
			return false;
		HvifPath path;
		path.closed = (flags & 0x02) != 0;
		uint8_t pointCount = reader.Byte();
		for (int p = 0; p < pointCount; p++) {
			float x = reader.Coordinate();
			float y = reader.Coordinate();
			path.points.push_back({ x, y });
		}
		icon.paths.push_back(path);
	}

	uint8_t shapeCount = reader.Byte();
	for (int i = 0; i < shapeCount; i++) {
		if (reader.Byte() != 10)
			return false;
		HvifShape shape;
		shape.style = reader.Byte();
		uint8_t count = reader.Byte();
		for (int p = 0; p < count; p++)
			shape.paths.push_back(reader.Byte());
		if (reader.Byte() != 0)
			return false;
		icon.shapes.push_back(shape);
	}
	return reader.AtEnd();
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


TEST(HvifWriterHaikuCodeIcon)
{
	HvifIcon icon = HaikuCodeIcon();
	EXPECT_TRUE(icon.styles.size() >= 2 && icon.styles.size() <= 3);
	EXPECT_TRUE(icon.shapes.size() >= 3 && icon.shapes.size() <= 4);

	Bytes bytes = EncodeHvif(icon);
	EXPECT_FALSE(bytes.empty());
	EXPECT_TRUE(bytes.size() < 1024);

	HvifIcon decoded;
	EXPECT_TRUE(Decode(bytes, decoded));
	EXPECT_EQ(decoded.styles.size(), icon.styles.size());
	EXPECT_EQ(decoded.paths.size(), icon.paths.size());
	EXPECT_EQ(decoded.shapes.size(), icon.shapes.size());
	for (size_t i = 0; i < icon.paths.size() && i < decoded.paths.size();
			i++) {
		EXPECT_TRUE(decoded.paths[i].points == icon.paths[i].points);
		EXPECT_TRUE(decoded.paths[i].closed);
	}
	for (size_t i = 0; i < icon.shapes.size() && i < decoded.shapes.size();
			i++) {
		EXPECT_EQ(decoded.shapes[i].style, icon.shapes[i].style);
		EXPECT_TRUE(decoded.shapes[i].paths == icon.shapes[i].paths);
	}

	// Every point lies on the 64x64 canvas.
	for (const HvifPath& path : icon.paths) {
		for (const std::pair<float, float>& point : path.points) {
			EXPECT_TRUE(point.first >= 0 && point.first <= 64);
			EXPECT_TRUE(point.second >= 0 && point.second <= 64);
		}
	}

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
