/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "HvifSvg.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>


namespace HiLo {


// Haiku's icon renderer (src/libs/icon/IconRenderer.cpp) converts every
// colour with agg::gamma_lut<int8u, int8u>(2.2)'s dir() table before it
// blends and converts the finished bitmap back with inv(), both tables
// 8 bits wide; gradients are drawn from a 256-entry colour table.
static const double kRendererGamma = 2.2;
static const int kGradientTableSize = 256;
static const int kSamplesPerSegment = 8;


struct Color {
	uint8_t			r;
	uint8_t			g;
	uint8_t			b;
	uint8_t			a;
};


static std::string
Number(double value)
{
	// Turns -0, which %g prints as "-0", into 0.
	if (value == 0)
		value = 0;
	char text[32];
	snprintf(text, sizeof(text), "%g", value);
	return text;
}


static std::string
Point(const HvifPoint& point)
{
	return Number(point.first) + " " + Number(point.second);
}


// agg::gamma_lut::dir() followed by inv(), each rounded with uround().
static uint8_t
GammaRoundTrip(uint8_t value)
{
	unsigned linear = (unsigned)(std::pow(value / 255.0, kRendererGamma)
		* 255.0 + 0.5);
	return (uint8_t)(std::pow(linear / 255.0, 1.0 / kRendererGamma) * 255.0
		+ 0.5);
}


static std::string
Hex(uint8_t r, uint8_t g, uint8_t b)
{
	char text[8];
	snprintf(text, sizeof(text), "#%02x%02x%02x", GammaRoundTrip(r),
		GammaRoundTrip(g), GammaRoundTrip(b));
	return text;
}


// gauss() in src/libs/icon/style/GradientTransformable.cpp.
static double
Ease(double f)
{
	if (f > 0.0) {
		if (f < 0.5)
			return 1.0 - 2.0 * f * f;
		f = 1.0 - f;
		return 2.0 * f * f;
	}
	return 1.0;
}


static uint8_t
Blend(uint8_t from, uint8_t to, float f, float t)
{
	return (uint8_t)std::floor(from * f + to * t + 0.5);
}


// Gradient::MakeGradient() for the default INTERPOLATION_SMOOTH, with the
// stops sorted by offset as Gradient::AddColor() keeps them.
static std::vector<Color>
GradientTable(const std::vector<HvifGradientStop>& stops,
	std::vector<float>& offsets)
{
	std::vector<HvifGradientStop> sorted = stops;
	std::stable_sort(sorted.begin(), sorted.end(),
		[](const HvifGradientStop& a, const HvifGradientStop& b) {
			return a.offset < b.offset;
		});

	offsets.clear();
	for (const HvifGradientStop& stop : sorted)
		offsets.push_back((float)(stop.offset / 255.0));

	const int count = kGradientTableSize;
	std::vector<Color> table(count);
	const HvifGradientStop* from = &sorted[0];
	int index = (int)std::floor((float)(count * offsets[0] + 0.5));
	index = std::min(std::max(index, 0), count);
	for (int i = 0; i < index; i++)
		table[i] = Color{ from->r, from->g, from->b, from->a };

	for (size_t next = 1; next < sorted.size(); next++) {
		const HvifGradientStop* to = &sorted[next];
		int offset = (int)std::floor((float)((count - 1) * offsets[next]
			+ 0.5));
		if (offset >= count)
			offset = count - 1;
		int dist = offset - index;
		for (int i = index; i <= offset; i++) {
			float f = (float)(offset - i) / (float)(dist + 1);
			f = (float)Ease(1.0 - f);
			float t = 1.0f - f;
			table[i] = Color{ Blend(from->r, to->r, f, t),
				Blend(from->g, to->g, f, t), Blend(from->b, to->b, f, t),
				Blend(from->a, to->a, f, t) };
		}
		index = offset + 1;
		from = to;
	}
	for (int i = std::max(index, 0); i < count; i++)
		table[i] = Color{ from->r, from->g, from->b, from->a };
	return table;
}


// A pixel at gradient position p shows table entry floor(256 p), clamped
// (agg::span_gradient).
static const Color&
Sample(const std::vector<Color>& table, double position)
{
	int entry = (int)(position * kGradientTableSize);
	return table[std::min(std::max(entry, 0), kGradientTableSize - 1)];
}


static std::string
StopElement(double position, const Color& color)
{
	std::string element = "\t\t\t<stop offset=\"" + Number(position)
		+ "\" stop-color=\"" + Hex(color.r, color.g, color.b) + "\"";
	if (color.a != 255)
		element += " stop-opacity=\"" + Number(color.a / 255.0) + "\"";
	return element + "/>\n";
}


static std::string
GradientElement(const HvifStyle& style, size_t index)
{
	// In gradient space a linear gradient runs along x from -64 to 64 and
	// a circular one from the origin to radius 64; the style's matrix maps
	// that space onto the shape, as gradientTransform does.
	bool circular = style.gradientType == kHvifGradientCircular;
	std::string element = std::string("\t\t<")
		+ (circular ? "radialGradient" : "linearGradient") + " id=\"s"
		+ std::to_string(index) + "\" gradientUnits=\"userSpaceOnUse\""
		+ (circular ? " cx=\"0\" cy=\"0\" r=\"64\""
			: " x1=\"-64\" y1=\"0\" x2=\"64\" y2=\"0\"")
		+ "\n\t\t\tgradientTransform=\"matrix(";
	for (int i = 0; i < 6; i++)
		element += (i > 0 ? " " : "") + Number(style.matrix[i]);
	element += ")\">\n";

	// Outside the stops SVG pads with the end colours, as the table does.
	std::vector<float> offsets;
	std::vector<Color> table = GradientTable(style.stops, offsets);
	element += StopElement(offsets[0], Sample(table, offsets[0]));
	for (size_t i = 1; i < offsets.size(); i++) {
		double start = offsets[i - 1];
		double end = offsets[i];
		int samples = end > start ? kSamplesPerSegment : 1;
		for (int k = 1; k <= samples; k++) {
			double position = k == samples ? end
				: start + (end - start) * k / samples;
			element += StopElement(position, Sample(table, position));
		}
	}
	return element + (circular ? "\t\t</radialGradient>\n"
		: "\t\t</linearGradient>\n");
}


static std::string
PathData(const HvifPath& path)
{
	bool curved = !path.inHandles.empty();
	std::string data = "M" + Point(path.points[0]);
	size_t count = path.points.size();
	size_t segments = path.closed ? count : count - 1;
	for (size_t i = 1; i <= segments; i++) {
		size_t from = i - 1;
		size_t to = i % count;
		bool straight = !curved
			|| (path.outHandles[from] == path.points[from]
				&& path.inHandles[to] == path.points[to]);
		if (!straight) {
			data += " C" + Point(path.outHandles[from]) + " "
				+ Point(path.inHandles[to]) + " " + Point(path.points[to]);
		} else if (to != 0)
			data += " L" + Point(path.points[to]);
	}
	if (path.closed)
		data += " Z";
	return data;
}


static bool
Visible(const HvifShape& shape, float scale)
{
	// PathSourceShape::Visible() in Haiku's icon library.
	if (!shape.hasLod)
		return true;
	float minimum = shape.minLod / 63.75f;
	float maximum = shape.maxLod / 63.75f;
	return scale >= minimum && (scale <= maximum || maximum >= 4.0f);
}


static std::string
ShapeElement(const HvifIcon& icon, const HvifShape& shape)
{
	// agg::line_join_e and agg::line_cap_e; SVG's miter falls back to a
	// bevel past the limit like miter_join_revert, AGG's miter_join clips
	// the miter instead.
	static const char* kJoins[] = { "miter", "miter", "round", "bevel",
		"miter" };
	static const char* kCaps[] = { "butt", "square", "round" };

	const HvifStyle& style = icon.styles[shape.style];
	std::string paint;
	std::string opacity;
	if (style.gradient)
		paint = "url(#s" + std::to_string(shape.style) + ")";
	else {
		paint = Hex(style.r, style.g, style.b);
		if (style.a != 255)
			opacity = Number(style.a / 255.0);
	}

	std::string data;
	for (uint8_t path : shape.paths)
		data += (data.empty() ? "" : " ") + PathData(icon.paths[path]);

	std::string element = "\t<path d=\"" + data + "\"\n\t\t";
	if (shape.hasStroke) {
		const HvifStroke& stroke = shape.stroke;
		element += "fill=\"none\" stroke=\"" + paint + "\" stroke-width=\""
			+ std::to_string(stroke.width) + "\" stroke-linejoin=\""
			+ (stroke.lineJoin < 5 ? kJoins[stroke.lineJoin] : "miter")
			+ "\" stroke-linecap=\""
			+ (stroke.lineCap < 3 ? kCaps[stroke.lineCap] : "butt")
			+ "\" stroke-miterlimit=\""
			+ std::to_string(std::max((int)stroke.miterLimit, 1)) + "\"";
		if (!opacity.empty())
			element += " stroke-opacity=\"" + opacity + "\"";
	} else {
		element += "fill=\"" + paint + "\" fill-rule=\"nonzero\"";
		if (!opacity.empty())
			element += " fill-opacity=\"" + opacity + "\"";
	}
	if (shape.hasTranslation) {
		element += " transform=\"translate(" + Number(shape.translateX) + " "
			+ Number(shape.translateY) + ")\"";
	}
	return element + "/>\n";
}


std::string
HvifIconToSvg(const HvifIcon& icon, float scale)
{
	if (EncodeHvif(icon).empty())
		return std::string();

	std::string svg = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
		"<!--\n"
		"\tCopyright 2026, HiLo Developer Studio contributors.\n"
		"\tAll rights reserved. Distributed under the terms of the MIT"
			" License.\n"
		"\n"
		"\tGenerated by tools/make-icon from src/core/HiLoIcon.cpp;"
			" run\n"
		"\t\"make -f Makefile.host icon\" instead of editing this file.\n"
		"-->\n"
		"<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"512\""
			" height=\"512\" viewBox=\"0 0 64 64\">\n"
		"\t<title>HiLo</title>\n";

	std::vector<bool> used(icon.styles.size(), false);
	for (const HvifShape& shape : icon.shapes) {
		if (Visible(shape, scale))
			used[shape.style] = true;
	}
	std::string definitions;
	for (size_t i = 0; i < icon.styles.size(); i++) {
		if (used[i] && icon.styles[i].gradient)
			definitions += GradientElement(icon.styles[i], i);
	}
	if (!definitions.empty())
		svg += "\t<defs>\n" + definitions + "\t</defs>\n";

	for (const HvifShape& shape : icon.shapes) {
		if (Visible(shape, scale))
			svg += ShapeElement(icon, shape);
	}
	return svg + "</svg>\n";
}


} // namespace HiLo
