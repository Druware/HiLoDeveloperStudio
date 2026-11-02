/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef HVIF_DECODER_H
#define HVIF_DECODER_H


#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

#include "HvifWriter.h"


namespace HaikuCodeTest {


// A reader for what EncodeHvif() writes, following Haiku's
// FlatIconImporter (read_coord(), read_float_24() and the _Parse*()
// methods); Decode() must consume every byte.
class Reader {
public:
	Reader(const std::vector<uint8_t>& bytes)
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

	HaikuCode::HvifPoint Point()
	{
		float x = Coordinate();
		float y = Coordinate();
		return HaikuCode::HvifPoint(x, y);
	}

	float Float24()
	{
		uint32_t packed = Byte() << 16;
		packed |= Byte() << 8;
		packed |= Byte();
		if (packed == 0)
			return 0.0f;
		uint32_t sign = (packed & 0x800000) >> 23;
		int exponent = (int)((packed & 0x7e0000) >> 17) - 32;
		uint32_t mantissa = (packed & 0x1ffff) << 6;
		uint32_t bits = (sign << 31) | ((uint32_t)(exponent + 127) << 23)
			| mantissa;
		float value;
		memcpy(&value, &bits, sizeof(value));
		return value;
	}

	bool AtEnd() const { return !fFailed && fPosition == fBytes.size(); }
	bool Failed() const { return fFailed; }

private:
	const std::vector<uint8_t>& fBytes;
	size_t			fPosition;
	bool			fFailed;
};


inline bool
DecodeStyle(Reader& reader, HaikuCode::HvifStyle& style)
{
	uint8_t type = reader.Byte();
	if (type == 1 || type == 3) {
		style.r = reader.Byte();
		style.g = reader.Byte();
		style.b = reader.Byte();
		style.a = type == 1 ? reader.Byte() : 255;
		return true;
	}
	if (type != 2)
		return false;

	style.gradient = true;
	style.gradientType = reader.Byte();
	uint8_t flags = reader.Byte();
	if ((flags & ~0x16) != 0)
		return false;
	uint8_t stopCount = reader.Byte();
	if ((flags & 0x02) != 0) {
		for (float& value : style.matrix)
			value = reader.Float24();
	}
	bool alpha = (flags & 0x04) == 0;
	bool grays = (flags & 0x10) != 0;
	for (int i = 0; i < stopCount; i++) {
		HaikuCode::HvifGradientStop stop;
		stop.offset = reader.Byte();
		stop.r = reader.Byte();
		stop.g = grays ? stop.r : reader.Byte();
		stop.b = grays ? stop.r : reader.Byte();
		stop.a = alpha ? reader.Byte() : 255;
		style.stops.push_back(stop);
	}
	return true;
}


inline bool
DecodePath(Reader& reader, HaikuCode::HvifPath& path)
{
	uint8_t flags = reader.Byte();
	if ((flags & ~0x0e) != 0)
		return false;
	path.closed = (flags & 0x02) != 0;
	uint8_t pointCount = reader.Byte();

	if ((flags & 0x08) != 0) {
		// No curves: two coordinates per point, handles on the point.
		for (int i = 0; i < pointCount; i++)
			path.points.push_back(reader.Point());
		return true;
	}

	if ((flags & 0x04) == 0) {
		// Point, in handle, out handle for every point.
		for (int i = 0; i < pointCount; i++) {
			path.points.push_back(reader.Point());
			path.inHandles.push_back(reader.Point());
			path.outHandles.push_back(reader.Point());
		}
		return true;
	}

	// Path commands (PathCommandQueue::Read()).
	std::vector<uint8_t> commands;
	for (int i = 0; i < (pointCount + 3) / 4; i++)
		commands.push_back(reader.Byte());
	HaikuCode::HvifPoint last(0, 0);
	for (int i = 0; i < pointCount; i++) {
		uint8_t command = (commands[i / 4] >> (2 * (i % 4))) & 3;
		HaikuCode::HvifPoint point = last;
		HaikuCode::HvifPoint in;
		HaikuCode::HvifPoint out;
		if (command == 0)
			point.first = reader.Coordinate();
		else if (command == 1)
			point.second = reader.Coordinate();
		else
			point = reader.Point();
		if (command == 3) {
			in = reader.Point();
			out = reader.Point();
		} else {
			in = point;
			out = point;
		}
		path.points.push_back(point);
		path.inHandles.push_back(in);
		path.outHandles.push_back(out);
		last = point;
	}
	return true;
}


inline bool
DecodeShape(Reader& reader, HaikuCode::HvifShape& shape)
{
	if (reader.Byte() != 10)
		return false;
	shape.style = reader.Byte();
	uint8_t count = reader.Byte();
	for (int i = 0; i < count; i++)
		shape.paths.push_back(reader.Byte());

	uint8_t flags = reader.Byte();
	if ((flags & ~0x38) != 0)
		return false;
	if ((flags & 0x20) != 0) {
		shape.hasTranslation = true;
		shape.translateX = reader.Coordinate();
		shape.translateY = reader.Coordinate();
	}
	if ((flags & 0x08) != 0) {
		shape.hasLod = true;
		shape.minLod = reader.Byte();
		shape.maxLod = reader.Byte();
	}
	if ((flags & 0x10) != 0) {
		if (reader.Byte() != 1 || reader.Byte() != 23)
			return false;
		shape.hasStroke = true;
		shape.stroke.width = reader.Byte() - 128;
		uint8_t options = reader.Byte();
		shape.stroke.lineJoin = options & 15;
		shape.stroke.lineCap = options >> 4;
		shape.stroke.miterLimit = reader.Byte();
	}
	return true;
}


inline bool
Decode(const std::vector<uint8_t>& bytes, HaikuCode::HvifIcon& icon)
{
	Reader reader(bytes);
	if (reader.Byte() != 'n' || reader.Byte() != 'c' || reader.Byte() != 'i'
		|| reader.Byte() != 'f')
		return false;

	uint8_t styleCount = reader.Byte();
	for (int i = 0; i < styleCount; i++) {
		HaikuCode::HvifStyle style;
		if (!DecodeStyle(reader, style))
			return false;
		icon.styles.push_back(style);
	}

	uint8_t pathCount = reader.Byte();
	for (int i = 0; i < pathCount; i++) {
		HaikuCode::HvifPath path;
		if (!DecodePath(reader, path))
			return false;
		icon.paths.push_back(path);
	}

	uint8_t shapeCount = reader.Byte();
	for (int i = 0; i < shapeCount; i++) {
		HaikuCode::HvifShape shape;
		if (!DecodeShape(reader, shape))
			return false;
		icon.shapes.push_back(shape);
	}
	return reader.AtEnd();
}


} // namespace HaikuCodeTest


#endif // HVIF_DECODER_H
