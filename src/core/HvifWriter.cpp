/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "HvifWriter.h"

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>


namespace HiLo {


// From Haiku's src/libs/icon/flat_icon/FlatIconFormat.{h,cpp}.
static const uint8_t kMagic[] = { 'n', 'c', 'i', 'f' };
	// FLAT_ICON_MAGIC 'ficn' written as a little-endian uint32
static const uint8_t kStyleTypeSolidColor = 1;
static const uint8_t kStyleTypeGradient = 2;
static const uint8_t kStyleTypeSolidColorNoAlpha = 3;
static const uint8_t kShapeTypePathSource = 10;
static const uint8_t kTransformerTypeStroke = 23;

static const uint8_t kGradientFlagTransform = 1 << 1;
static const uint8_t kGradientFlagNoAlpha = 1 << 2;
static const uint8_t kGradientFlagGrays = 1 << 4;

static const uint8_t kPathFlagClosed = 1 << 1;
static const uint8_t kPathFlagUsesCommands = 1 << 2;
static const uint8_t kPathFlagNoCurves = 1 << 3;

static const uint8_t kPathCommandHLine = 0;
static const uint8_t kPathCommandVLine = 1;
static const uint8_t kPathCommandLine = 2;
static const uint8_t kPathCommandCurve = 3;

static const uint8_t kShapeFlagLodScale = 1 << 3;
static const uint8_t kShapeFlagHasTransformers = 1 << 4;
static const uint8_t kShapeFlagTranslation = 1 << 5;

static const size_t kMaxCount = 255;
static const size_t kBytesPerLine = 32;


HvifStyle::HvifStyle()
	:
	r(0),
	g(0),
	b(0),
	a(255),
	gradient(false),
	gradientType(kHvifGradientLinear),
	matrix{ 1, 0, 0, 1, 0, 0 }
{
}


HvifStyle::HvifStyle(uint8_t red, uint8_t green, uint8_t blue, uint8_t alpha)
	:
	r(red),
	g(green),
	b(blue),
	a(alpha),
	gradient(false),
	gradientType(kHvifGradientLinear),
	matrix{ 1, 0, 0, 1, 0, 0 }
{
}


HvifStyle
HvifLinearGradient(float x0, float y0, float x1, float y1,
	const std::vector<HvifGradientStop>& stops)
{
	// Gradient space x = -64 must land on (x0, y0) and x = 64 on (x1, y1):
	// scale by length / 128, rotate onto the direction, move to the middle.
	float dx = x1 - x0;
	float dy = y1 - y0;

	HvifStyle style;
	style.gradient = true;
	style.gradientType = kHvifGradientLinear;
	style.matrix[0] = dx / 128;
	style.matrix[1] = dy / 128;
	style.matrix[2] = -dy / 128;
	style.matrix[3] = dx / 128;
	style.matrix[4] = (x0 + x1) / 2;
	style.matrix[5] = (y0 + y1) / 2;
	style.stops = stops;
	return style;
}


HvifStyle
HvifCircularGradient(float centerX, float centerY, float radius,
	const std::vector<HvifGradientStop>& stops)
{
	HvifStyle style;
	style.gradient = true;
	style.gradientType = kHvifGradientCircular;
	style.matrix[0] = radius / 64;
	style.matrix[1] = 0;
	style.matrix[2] = 0;
	style.matrix[3] = radius / 64;
	style.matrix[4] = centerX;
	style.matrix[5] = centerY;
	style.stops = stops;
	return style;
}


HvifPath::HvifPath()
	:
	closed(false)
{
}


HvifPath::HvifPath(const std::vector<HvifPoint>& pathPoints, bool isClosed)
	:
	points(pathPoints),
	closed(isClosed)
{
}


HvifShape::HvifShape()
	:
	style(0),
	hasStroke(false),
	stroke{ 1, kHvifLineJoinMiter, kHvifLineCapButt, 4 },
	hasLod(false),
	minLod(0),
	maxLod(255),
	hasTranslation(false),
	translateX(0),
	translateY(0)
{
}


HvifShape::HvifShape(uint8_t styleIndex,
	const std::vector<uint8_t>& pathIndices)
	:
	style(styleIndex),
	paths(pathIndices),
	hasStroke(false),
	stroke{ 1, kHvifLineJoinMiter, kHvifLineCapButt, 4 },
	hasLod(false),
	minLod(0),
	maxLod(255),
	hasTranslation(false),
	translateX(0),
	translateY(0)
{
}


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


void
AppendHvifFloat24(std::vector<uint8_t>& bytes, float value)
{
	// This mirrors write_float_24() in FlatIconFormat.cpp: the top 17
	// mantissa bits are kept (truncated) and the exponent is rebiased by 32.
	uint32_t bits;
	memcpy(&bits, &value, sizeof(bits));
	uint32_t sign = bits >> 31;
	int exponent = (int)((bits >> 23) & 0xff) - 127;
	uint32_t mantissa = bits & 0x7fffff;

	if (exponent >= 32 || exponent < -32) {
		bytes.insert(bytes.end(), { 0, 0, 0 });
		return;
	}

	uint32_t packed = (sign << 23) | ((uint32_t)(exponent + 32) << 17)
		| (mantissa >> 6);
	bytes.push_back((uint8_t)(packed >> 16));
	bytes.push_back((uint8_t)((packed >> 8) & 0xff));
	bytes.push_back((uint8_t)(packed & 0xff));
}


// Compares the coordinates as the importer sees them, after encoding.
static bool
SameCoordinate(float first, float second)
{
	std::vector<uint8_t> firstBytes;
	std::vector<uint8_t> secondBytes;
	AppendHvifCoordinate(firstBytes, first);
	AppendHvifCoordinate(secondBytes, second);
	return firstBytes == secondBytes;
}


static bool
SamePoint(const HvifPoint& first, const HvifPoint& second)
{
	return SameCoordinate(first.first, second.first)
		&& SameCoordinate(first.second, second.second);
}


static bool
IsCorner(const HvifPath& path, size_t index)
{
	if (path.inHandles.empty())
		return true;
	return SamePoint(path.inHandles[index], path.points[index])
		&& SamePoint(path.outHandles[index], path.points[index]);
}


static void
AppendPoint(std::vector<uint8_t>& bytes, const HvifPoint& point)
{
	AppendHvifCoordinate(bytes, point.first);
	AppendHvifCoordinate(bytes, point.second);
}


static bool
AppendStyle(std::vector<uint8_t>& bytes, const HvifStyle& style)
{
	if (!style.gradient) {
		if (style.a == 255) {
			bytes.push_back(kStyleTypeSolidColorNoAlpha);
			bytes.insert(bytes.end(), { style.r, style.g, style.b });
		} else {
			bytes.push_back(kStyleTypeSolidColor);
			bytes.insert(bytes.end(), { style.r, style.g, style.b, style.a });
		}
		return true;
	}

	if (style.stops.empty() || style.stops.size() > kMaxCount
		|| (style.gradientType != kHvifGradientLinear
			&& style.gradientType != kHvifGradientCircular))
		return false;

	bool opaque = true;
	bool grays = true;
	for (const HvifGradientStop& stop : style.stops) {
		if (stop.a != 255)
			opaque = false;
		if (stop.r != stop.g || stop.g != stop.b)
			grays = false;
	}

	uint8_t flags = kGradientFlagTransform;
	if (opaque)
		flags |= kGradientFlagNoAlpha;
	if (grays)
		flags |= kGradientFlagGrays;

	bytes.push_back(kStyleTypeGradient);
	bytes.push_back(style.gradientType);
	bytes.push_back(flags);
	bytes.push_back((uint8_t)style.stops.size());
	for (float value : style.matrix)
		AppendHvifFloat24(bytes, value);
	for (const HvifGradientStop& stop : style.stops) {
		bytes.push_back(stop.offset);
		if (grays)
			bytes.push_back(stop.r);
		else
			bytes.insert(bytes.end(), { stop.r, stop.g, stop.b });
		if (!opaque)
			bytes.push_back(stop.a);
	}
	return true;
}


static bool
AppendPath(std::vector<uint8_t>& bytes, const HvifPath& path)
{
	size_t count = path.points.size();
	if (count < 2 || count > kMaxCount)
		return false;
	if (path.inHandles.size() != path.outHandles.size()
		|| (!path.inHandles.empty() && path.inHandles.size() != count))
		return false;

	bool straight = true;
	for (size_t i = 0; i < count; i++) {
		if (!IsCorner(path, i))
			straight = false;
	}

	uint8_t flags = path.closed ? kPathFlagClosed : 0;
	if (straight) {
		// Two coordinates per point.
		bytes.push_back(flags | kPathFlagNoCurves);
		bytes.push_back((uint8_t)count);
		for (const HvifPoint& point : path.points)
			AppendPoint(bytes, point);
		return true;
	}

	// Path commands: all 2-bit commands first, four per byte with the first
	// point in the low bits, then each point's coordinates. The line
	// commands take the missing coordinate from the previous point, which
	// starts out as (0, 0); see PathCommandQueue.cpp.
	std::vector<uint8_t> commands((count + 3) / 4, 0);
	std::vector<uint8_t> coordinates;
	HvifPoint last(0, 0);
	for (size_t i = 0; i < count; i++) {
		const HvifPoint& point = path.points[i];
		uint8_t command;
		if (!IsCorner(path, i)) {
			command = kPathCommandCurve;
			AppendPoint(coordinates, point);
			AppendPoint(coordinates, path.inHandles[i]);
			AppendPoint(coordinates, path.outHandles[i]);
		} else if (SameCoordinate(point.first, last.first)) {
			command = kPathCommandVLine;
			AppendHvifCoordinate(coordinates, point.second);
		} else if (SameCoordinate(point.second, last.second)) {
			command = kPathCommandHLine;
			AppendHvifCoordinate(coordinates, point.first);
		} else {
			command = kPathCommandLine;
			AppendPoint(coordinates, point);
		}
		commands[i / 4] |= command << (2 * (i % 4));
		last = point;
	}

	bytes.push_back(flags | kPathFlagUsesCommands);
	bytes.push_back((uint8_t)count);
	bytes.insert(bytes.end(), commands.begin(), commands.end());
	bytes.insert(bytes.end(), coordinates.begin(), coordinates.end());
	return true;
}


static bool
AppendShape(std::vector<uint8_t>& bytes, const HvifShape& shape,
	const HvifIcon& icon)
{
	if (shape.style >= icon.styles.size() || shape.paths.size() > kMaxCount)
		return false;
	if (shape.hasStroke && (shape.stroke.width < 1
			|| shape.stroke.width > 127 || shape.stroke.lineJoin > 15
			|| shape.stroke.lineCap > 15))
		return false;

	bytes.push_back(kShapeTypePathSource);
	bytes.push_back(shape.style);
	bytes.push_back((uint8_t)shape.paths.size());
	for (uint8_t path : shape.paths) {
		if (path >= icon.paths.size())
			return false;
		bytes.push_back(path);
	}

	uint8_t flags = 0;
	if (shape.hasTranslation)
		flags |= kShapeFlagTranslation;
	if (shape.hasLod)
		flags |= kShapeFlagLodScale;
	if (shape.hasStroke)
		flags |= kShapeFlagHasTransformers;
	bytes.push_back(flags);

	// The optional blocks always come in this order, whatever the flag bits.
	if (shape.hasTranslation) {
		AppendHvifCoordinate(bytes, shape.translateX);
		AppendHvifCoordinate(bytes, shape.translateY);
	}
	if (shape.hasLod)
		bytes.insert(bytes.end(), { shape.minLod, shape.maxLod });
	if (shape.hasStroke) {
		bytes.push_back(1);
			// transformer count
		bytes.push_back(kTransformerTypeStroke);
		bytes.push_back((uint8_t)(shape.stroke.width + 128));
		bytes.push_back((uint8_t)((shape.stroke.lineCap << 4)
			| shape.stroke.lineJoin));
		bytes.push_back(shape.stroke.miterLimit);
	}
	return true;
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
		if (!AppendStyle(bytes, style))
			return std::vector<uint8_t>();
	}

	bytes.push_back((uint8_t)icon.paths.size());
	for (const HvifPath& path : icon.paths) {
		if (!AppendPath(bytes, path))
			return std::vector<uint8_t>();
	}

	bytes.push_back((uint8_t)icon.shapes.size());
	for (const HvifShape& shape : icon.shapes) {
		if (!AppendShape(bytes, shape, icon))
			return std::vector<uint8_t>();
	}
	return bytes;
}


// The bytes as $"..." lines and the closing brace of an rdef resource.
static std::string
RdefHexBody(const std::vector<uint8_t>& bytes)
{
	static const char kHexDigits[] = "0123456789ABCDEF";

	std::string text;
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


std::string
HvifToRdefResource(const std::vector<uint8_t>& bytes)
{
	return "resource vector_icon {\n" + RdefHexBody(bytes);
}


std::string
HvifToRdefResource(const std::vector<uint8_t>& bytes, int32_t id,
	const std::string& name)
{
	return "resource(" + std::to_string(id) + ", \"" + name
		+ "\") #'VICN' array {\n" + RdefHexBody(bytes);
}


} // namespace HiLo
