/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */

// Prints HaikuCode's vector icon. Run it with "make -f Makefile.host icon".
//
//	make-icon			the rdef resource block for resources/HaikuCode.rdef
//	make-icon hvif		the raw HVIF bytes
//	make-icon svg [scale]
//						an SVG preview of the shapes visible at the given
//						render scale (bitmap width / 64, default 1.0)
//
// The SVG is an approximation for looking at the design on a machine
// without Haiku: Haiku eases the colour interpolation between gradient
// stops and blends in a gamma 2.2 space, while SVG interpolates linearly,
// so gradients look a little different there. Haiku's rendering is the
// reference.


#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include <vector>

#include "HaikuCodeIcon.h"
#include "HvifWriter.h"


using namespace HaikuCode;


static std::string
Number(float value)
{
	char text[32];
	snprintf(text, sizeof(text), "%g", value);
	return text;
}


static std::string
Point(const HvifPoint& point)
{
	return Number(point.first) + " " + Number(point.second);
}


static std::string
Color(uint8_t r, uint8_t g, uint8_t b)
{
	char text[8];
	snprintf(text, sizeof(text), "#%02x%02x%02x", r, g, b);
	return text;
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
		if (curved) {
			data += " C" + Point(path.outHandles[from]) + " "
				+ Point(path.inHandles[to]) + " " + Point(path.points[to]);
		} else if (to != 0)
			data += " L" + Point(path.points[to]);
	}
	if (path.closed)
		data += " Z";
	return data;
}


static std::string
GradientElement(const HvifStyle& style, size_t index)
{
	// In gradient space a linear gradient runs along x from -64 to 64 and
	// a circular one from the origin to radius 64; the style's matrix maps
	// that space onto the shape, as gradientTransform does.
	std::string element;
	if (style.gradientType == kHvifGradientCircular) {
		element = "<radialGradient id=\"s" + std::to_string(index)
			+ "\" gradientUnits=\"userSpaceOnUse\" cx=\"0\" cy=\"0\""
			" r=\"64\"";
	} else {
		element = "<linearGradient id=\"s" + std::to_string(index)
			+ "\" gradientUnits=\"userSpaceOnUse\" x1=\"-64\" y1=\"0\""
			" x2=\"64\" y2=\"0\"";
	}
	element += " gradientTransform=\"matrix(";
	for (int i = 0; i < 6; i++)
		element += (i > 0 ? " " : "") + Number(style.matrix[i]);
	element += ")\">\n";
	for (const HvifGradientStop& stop : style.stops) {
		element += "\t\t<stop offset=\"" + Number(stop.offset / 255.0f)
			+ "\" stop-color=\"" + Color(stop.r, stop.g, stop.b) + "\"";
		if (stop.a != 255)
			element += " stop-opacity=\"" + Number(stop.a / 255.0f) + "\"";
		element += "/>\n";
	}
	element += style.gradientType == kHvifGradientCircular
		? "\t</radialGradient>\n" : "\t</linearGradient>\n";
	return element;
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
IconToSvg(const HvifIcon& icon, float scale)
{
	static const char* kJoins[] = { "miter", "miter", "round", "bevel",
		"miter" };
	static const char* kCaps[] = { "butt", "square", "round" };

	std::string svg = "<svg xmlns=\"http://www.w3.org/2000/svg\""
		" width=\"64\" height=\"64\" viewBox=\"0 0 64 64\">\n\t<defs>\n";
	for (size_t i = 0; i < icon.styles.size(); i++) {
		if (icon.styles[i].gradient)
			svg += "\t" + GradientElement(icon.styles[i], i);
	}
	svg += "\t</defs>\n";

	for (const HvifShape& shape : icon.shapes) {
		if (!Visible(shape, scale))
			continue;

		const HvifStyle& style = icon.styles[shape.style];
		std::string paint;
		std::string opacity;
		if (style.gradient)
			paint = "url(#s" + std::to_string(shape.style) + ")";
		else {
			paint = Color(style.r, style.g, style.b);
			if (style.a != 255)
				opacity = Number(style.a / 255.0f);
		}

		std::string data;
		for (uint8_t path : shape.paths)
			data += (data.empty() ? "" : " ") + PathData(icon.paths[path]);

		std::string element = "\t<path d=\"" + data + "\"";
		if (shape.hasStroke) {
			element += " fill=\"none\" stroke=\"" + paint + "\""
				" stroke-width=\"" + std::to_string(shape.stroke.width)
				+ "\" stroke-linejoin=\""
				+ kJoins[shape.stroke.lineJoin % 5]
				+ "\" stroke-linecap=\"" + kCaps[shape.stroke.lineCap % 3]
				+ "\" stroke-miterlimit=\""
				+ std::to_string(shape.stroke.miterLimit) + "\"";
			if (!opacity.empty())
				element += " stroke-opacity=\"" + opacity + "\"";
		} else {
			element += " fill=\"" + paint + "\"";
			if (!opacity.empty())
				element += " fill-opacity=\"" + opacity + "\"";
		}
		if (shape.hasTranslation) {
			element += " transform=\"translate(" + Number(shape.translateX)
				+ " " + Number(shape.translateY) + ")\"";
		}
		svg += element + "/>\n";
	}
	svg += "</svg>\n";
	return svg;
}


int
main(int argc, char** argv)
{
	HvifIcon icon = HaikuCodeIcon();
	std::vector<uint8_t> bytes = EncodeHvif(icon);
	if (bytes.empty()) {
		fprintf(stderr, "make-icon: the icon cannot be encoded\n");
		return 1;
	}

	if (argc == 1) {
		fputs(HvifToRdefResource(bytes).c_str(), stdout);
		return 0;
	}
	if (argc == 2 && strcmp(argv[1], "hvif") == 0) {
		if (fwrite(bytes.data(), 1, bytes.size(), stdout) != bytes.size())
			return 1;
		return 0;
	}
	if ((argc == 2 || argc == 3) && strcmp(argv[1], "svg") == 0) {
		float scale = argc == 3 ? strtof(argv[2], NULL) : 1.0f;
		fputs(IconToSvg(icon, scale).c_str(), stdout);
		return 0;
	}

	fprintf(stderr, "usage: make-icon [hvif | svg [scale]]\n");
	return 1;
}
