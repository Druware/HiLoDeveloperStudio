/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "HvifWriter.h"


namespace HaikuCode {


// From Haiku's src/libs/icon/flat_icon/FlatIconFormat.{h,cpp}.
static const uint8_t kMagic[] = { 'n', 'c', 'i', 'f' };
	// FLAT_ICON_MAGIC 'ficn' written as a little-endian uint32
static const uint8_t kStyleTypeSolidColor = 1;
static const uint8_t kStyleTypeSolidColorNoAlpha = 3;
static const uint8_t kShapeTypePathSource = 10;
static const uint8_t kPathFlagClosed = 1 << 1;
static const uint8_t kPathFlagNoCurves = 1 << 3;

static const size_t kMaxCount = 255;
static const size_t kBytesPerLine = 32;


void
AppendHvifCoordinate(std::vector<uint8_t>& bytes, float coordinate)
{
	// This mirrors write_coord() in FlatIconFormat.cpp.
	if (coordinate < -128.0)
		coordinate = -128.0;
	if (coordinate > 192.0)
		coordinate = 192.0;

	if (int(coordinate * 100.0) == (int)coordinate * 100
		&& coordinate >= -32.0 && coordinate <= 95.0) {
		bytes.push_back((uint8_t)(coordinate + 32.0));
		return;
	}

	uint16_t value = (uint16_t)((coordinate + 128.0) * 102.0);
	value |= 0x8000;
	bytes.push_back((uint8_t)(value >> 8));
	bytes.push_back((uint8_t)(value & 0xff));
}


std::vector<uint8_t>
EncodeHvif(const HvifIcon& icon)
{
	if (icon.styles.size() > kMaxCount || icon.paths.size() > kMaxCount
		|| icon.shapes.size() > kMaxCount)
		return std::vector<uint8_t>();

	std::vector<uint8_t> bytes(kMagic, kMagic + sizeof(kMagic));

	bytes.push_back((uint8_t)icon.styles.size());
	for (const HvifStyle& style : icon.styles) {
		if (style.a == 255) {
			bytes.push_back(kStyleTypeSolidColorNoAlpha);
			bytes.insert(bytes.end(), { style.r, style.g, style.b });
		} else {
			bytes.push_back(kStyleTypeSolidColor);
			bytes.insert(bytes.end(), { style.r, style.g, style.b, style.a });
		}
	}

	bytes.push_back((uint8_t)icon.paths.size());
	for (const HvifPath& path : icon.paths) {
		if (path.points.size() > kMaxCount)
			return std::vector<uint8_t>();
		uint8_t flags = kPathFlagNoCurves;
		if (path.closed)
			flags |= kPathFlagClosed;
		bytes.push_back(flags);
		bytes.push_back((uint8_t)path.points.size());
		for (const std::pair<float, float>& point : path.points) {
			AppendHvifCoordinate(bytes, point.first);
			AppendHvifCoordinate(bytes, point.second);
		}
	}

	bytes.push_back((uint8_t)icon.shapes.size());
	for (const HvifShape& shape : icon.shapes) {
		if (shape.style >= icon.styles.size()
			|| shape.paths.size() > kMaxCount)
			return std::vector<uint8_t>();
		bytes.push_back(kShapeTypePathSource);
		bytes.push_back(shape.style);
		bytes.push_back((uint8_t)shape.paths.size());
		for (uint8_t path : shape.paths) {
			if (path >= icon.paths.size())
				return std::vector<uint8_t>();
			bytes.push_back(path);
		}
		bytes.push_back(0);
			// shape flags: no transformation, hinting or LOD scale
	}
	return bytes;
}


std::string
HvifToRdefResource(const std::vector<uint8_t>& bytes)
{
	static const char kHexDigits[] = "0123456789ABCDEF";

	std::string text = "resource vector_icon {\n";
	for (size_t start = 0; start < bytes.size(); start += kBytesPerLine) {
		text += "\t$\"";
		for (size_t i = start; i < bytes.size() && i < start + kBytesPerLine;
				i++) {
			text += kHexDigits[bytes[i] >> 4];
			text += kHexDigits[bytes[i] & 0x0f];
		}
		text += "\"\n";
	}
	text += "};\n";
	return text;
}


} // namespace HaikuCode
