/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "HvifSvgTest.h"

#include <cstddef>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "HaikuCodeIcon.h"
#include "HvifSvg.h"
#include "HvifWriter.h"
#include "TestUtilities.h"


using namespace HaikuCode;
using namespace HaikuCodeTest;


static size_t
CountOf(const std::string& text, const std::string& part)
{
	size_t count = 0;
	for (size_t at = text.find(part); at != std::string::npos;
			at = text.find(part, at + part.size())) {
		count++;
	}
	return count;
}


// The text of every <path .../> element, in document order.
static std::vector<std::string>
PathElements(const std::string& svg)
{
	std::vector<std::string> paths;
	for (size_t at = svg.find("<path "); at != std::string::npos;
			at = svg.find("<path ", at + 1)) {
		size_t end = svg.find("/>", at);
		if (end == std::string::npos)
			break;
		paths.push_back(svg.substr(at, end + 2 - at));
	}
	return paths;
}


// The element from "<name" up to its closing tag, or an empty string.
static std::string
Element(const std::string& svg, const std::string& name)
{
	size_t start = svg.find("<" + name);
	size_t end = svg.find("</" + name + ">", start);
	if (start == std::string::npos || end == std::string::npos)
		return std::string();
	return svg.substr(start, end + name.size() + 3 - start);
}


// A trivial well-formedness check: an XML declaration and comments are
// skipped, every other start tag is closed in order by its end tag or by
// "/>", and everything lives inside one <svg> element.
static bool
Balanced(const std::string& svg)
{
	std::vector<std::string> open;
	int roots = 0;
	size_t at = 0;
	while ((at = svg.find('<', at)) != std::string::npos) {
		if (svg.compare(at, 4, "<!--") == 0) {
			at = svg.find("-->", at);
			if (at == std::string::npos)
				return false;
			continue;
		}
		size_t end = svg.find('>', at);
		if (end == std::string::npos)
			return false;
		std::string tag = svg.substr(at + 1, end - at - 1);
		at = end;
		if (tag.empty() || tag[0] == '?')
			continue;
		if (tag[0] == '/') {
			if (open.empty() || open.back() != tag.substr(1))
				return false;
			open.pop_back();
			continue;
		}
		std::string name = tag.substr(0, tag.find_first_of(" \t\n/"));
		if (open.empty()) {
			if (name != "svg")
				return false;
			roots++;
		}
		if (tag.back() != '/')
			open.push_back(name);
	}
	return open.empty() && roots == 1;
}


// Every url(#id) the SVG refers to is defined by an id="id" attribute.
static bool
ReferencesDefined(const std::string& svg)
{
	std::set<std::string> defined;
	for (size_t at = svg.find(" id=\""); at != std::string::npos;
			at = svg.find(" id=\"", at + 1)) {
		size_t start = at + 5;
		defined.insert(svg.substr(start, svg.find('"', start) - start));
	}
	for (size_t at = svg.find("url(#"); at != std::string::npos;
			at = svg.find("url(#", at + 1)) {
		size_t start = at + 5;
		if (defined.count(svg.substr(start, svg.find(')', start) - start))
				== 0) {
			return false;
		}
	}
	return true;
}


// A filled linear gradient triangle, a small-only stroked line, a
// large-only translucent curved shape and a large-only circular gradient.
static HvifIcon
SmallIcon()
{
	HvifIcon icon;
	icon.styles.push_back(HvifLinearGradient(0, 32, 64, 32,
		{ { 0, 0, 0, 0, 255 }, { 255, 255, 255, 255, 255 } }));
	icon.styles.push_back(HvifStyle(0, 0, 0));
	icon.styles.push_back(HvifStyle(255, 0, 0, 128));
	icon.styles.push_back(HvifCircularGradient(32, 32, 16,
		{ { 0, 255, 203, 0, 255 }, { 255, 224, 168, 0, 255 } }));

	icon.paths.push_back(HvifPath({ { 8, 56 }, { 32, 8 }, { 56, 56 } },
		true));
	icon.paths.push_back(HvifPath({ { 8, 8 }, { 56, 8 } }, false));
	HvifPath curved({ { 16, 16 }, { 48, 16 } }, true);
	curved.inHandles = { { 16, 16 }, { 48, 16 } };
	curved.outHandles = { { 16, 0 }, { 48, 32 } };
	icon.paths.push_back(curved);

	icon.shapes.push_back(HvifShape(0, { 0 }));

	HvifShape line(1, { 1 });
	line.hasStroke = true;
	line.stroke = HvifStroke{ 3, kHvifLineJoinRound, kHvifLineCapRound, 4 };
	line.hasLod = true;
	line.minLod = 0;
	line.maxLod = 21;
	icon.shapes.push_back(line);

	HvifShape translucent(2, { 2 });
	translucent.hasLod = true;
	translucent.minLod = 21;
	translucent.maxLod = 255;
	translucent.hasTranslation = true;
	translucent.translateX = 2;
	translucent.translateY = -3;
	icon.shapes.push_back(translucent);

	HvifShape circle(3, { 0 });
	circle.hasLod = true;
	circle.minLod = 21;
	circle.maxLod = 255;
	icon.shapes.push_back(circle);
	return icon;
}


HvifSvgTest::HvifSvgTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
HvifSvgTest::TestDocument()
{
	std::string svg = HvifIconToSvg(SmallIcon(), 1.0f);
	const std::string declaration
		= "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
	CPPUNIT_ASSERT_EQUAL(0, svg.compare(0, declaration.size(), declaration));
	CPPUNIT_ASSERT(Contains(svg, "\tCopyright 2026, HaikuCode contributors.\n"
		"\tAll rights reserved. Distributed under the terms of the MIT"
		" License.\n"));
	CPPUNIT_ASSERT(Contains(svg, "<svg xmlns=\"http://www.w3.org/2000/svg\""
		" width=\"512\" height=\"512\" viewBox=\"0 0 64 64\">"));
	CPPUNIT_ASSERT(Contains(svg, "<title>HaikuCode</title>"));
	CPPUNIT_ASSERT(!Contains(svg, "shape-rendering"));
	CPPUNIT_ASSERT(Balanced(svg));
	CPPUNIT_ASSERT(ReferencesDefined(svg));
	CPPUNIT_ASSERT_EQUAL(std::string("</svg>\n"), svg.substr(svg.size() - 7));
}


void
HvifSvgTest::TestShapes()
{
	std::vector<std::string> paths = PathElements(HvifIconToSvg(SmallIcon(),
		1.0f));
	CPPUNIT_ASSERT_EQUAL((size_t)3, paths.size());

	// The gradient fill.
	CPPUNIT_ASSERT(Contains(paths[0], "d=\"M8 56 L32 8 L56 56 Z\""));
	CPPUNIT_ASSERT(Contains(paths[0],
		"fill=\"url(#s0)\" fill-rule=\"nonzero\"/>"));

	// The translucent curved shape, with its translation.
	CPPUNIT_ASSERT(Contains(paths[1],
		"d=\"M16 16 C16 0 48 16 48 16 C48 32 16 16 16 16 Z\""));
	CPPUNIT_ASSERT(Contains(paths[1], "fill=\"#ff0000\" fill-rule=\"nonzero\""
		" fill-opacity=\"0.501961\" transform=\"translate(2 -3)\"/>"));

	// The circular gradient.
	CPPUNIT_ASSERT(Contains(paths[2], "fill=\"url(#s3)\""));
}


void
HvifSvgTest::TestStroke()
{
	std::vector<std::string> paths = PathElements(HvifIconToSvg(SmallIcon(),
		0.25f));
	CPPUNIT_ASSERT_EQUAL((size_t)2, paths.size());

	CPPUNIT_ASSERT(Contains(paths[0], "fill=\"url(#s0)\""));
	CPPUNIT_ASSERT(Contains(paths[1], "d=\"M8 8 L56 8\""));
	CPPUNIT_ASSERT(Contains(paths[1], "fill=\"none\" stroke=\"#000000\""
		" stroke-width=\"3\" stroke-linejoin=\"round\""
		" stroke-linecap=\"round\" stroke-miterlimit=\"4\"/>"));

	// Translucent strokes use stroke-opacity.
	HvifIcon icon = SmallIcon();
	icon.styles[1].a = 51;
	CPPUNIT_ASSERT(Contains(HvifIconToSvg(icon, 0.25f),
		"stroke-miterlimit=\"4\" stroke-opacity=\"0.2\"/>"));
}


void
HvifSvgTest::TestLevelOfDetail()
{
	std::string small = HvifIconToSvg(SmallIcon(), 0.25f);
	std::string large = HvifIconToSvg(SmallIcon(), 1.0f);

	// 16 pixels: the stroked line (up to 21 / 63.75) but neither large-only
	// shape, nor the gradient only they use.
	CPPUNIT_ASSERT_EQUAL((size_t)2, CountOf(small, "<path "));
	CPPUNIT_ASSERT(Contains(small, "stroke-width=\"3\""));
	CPPUNIT_ASSERT(!Contains(small, "#ff0000"));
	CPPUNIT_ASSERT(!Contains(small, "radialGradient"));
	CPPUNIT_ASSERT(ReferencesDefined(small));
	CPPUNIT_ASSERT(Balanced(small));

	// 64 pixels: the large-only shapes but not the line.
	CPPUNIT_ASSERT_EQUAL((size_t)3, CountOf(large, "<path "));
	CPPUNIT_ASSERT(!Contains(large, "stroke-width"));
	CPPUNIT_ASSERT(Contains(large, "#ff0000"));
	CPPUNIT_ASSERT(Contains(large, "<radialGradient"));

	// Shapes without a level of detail show at every scale.
	CPPUNIT_ASSERT(Contains(HvifIconToSvg(SmallIcon(), 8.0f), "url(#s0)"));
}


void
HvifSvgTest::TestGradients()
{
	std::string svg = HvifIconToSvg(SmallIcon(), 1.0f);

	std::string linear = Element(svg, "linearGradient");
	CPPUNIT_ASSERT(Contains(linear, "<linearGradient id=\"s0\""
		" gradientUnits=\"userSpaceOnUse\" x1=\"-64\" y1=\"0\" x2=\"64\""
		" y2=\"0\"\n\t\t\tgradientTransform=\"matrix(0.5 0 0 0.5 32 32)\">"));

	// Two HVIF stops become 8 eased segments sampled from Haiku's
	// 256-entry table and passed through its 8-bit gamma 2.2 round trip,
	// which maps the darkest values to black.
	CPPUNIT_ASSERT_EQUAL((size_t)9, CountOf(linear, "<stop "));
	static const char* kStops[] = {
		"offset=\"0\" stop-color=\"#000000\"",
		"offset=\"0.125\" stop-color=\"#000000\"",
		"offset=\"0.25\" stop-color=\"#222222\"",
		"offset=\"0.375\" stop-color=\"#484848\"",
		"offset=\"0.5\" stop-color=\"#818181\"",
		"offset=\"0.625\" stop-color=\"#b9b9b9\"",
		"offset=\"0.75\" stop-color=\"#e0e0e0\"",
		"offset=\"0.875\" stop-color=\"#f8f8f8\"",
		"offset=\"1\" stop-color=\"#ffffff\""
	};
	size_t at = 0;
	for (const char* stop : kStops) {
		at = linear.find(stop, at);
		CPPUNIT_ASSERT(at != std::string::npos);
	}
	CPPUNIT_ASSERT(!Contains(linear, "stop-opacity"));

	std::string circular = Element(svg, "radialGradient");
	CPPUNIT_ASSERT(Contains(circular, "<radialGradient id=\"s3\""
		" gradientUnits=\"userSpaceOnUse\" cx=\"0\" cy=\"0\" r=\"64\""
		"\n\t\t\tgradientTransform=\"matrix(0.25 0 0 0.25 32 32)\">"));
	CPPUNIT_ASSERT_EQUAL((size_t)9, CountOf(circular, "<stop "));
	CPPUNIT_ASSERT(Contains(circular, "offset=\"0\" stop-color=\"#ffcb00\""));
	CPPUNIT_ASSERT(Contains(circular, "offset=\"1\" stop-color=\"#e0a800\""));

	// Three stops, given out of order and translucent: sorted, 8 samples per
	// segment, and pads outside the stops.
	HvifIcon icon = SmallIcon();
	icon.styles[0].stops = { { 192, 255, 255, 255, 255 },
		{ 64, 0, 0, 0, 255 }, { 128, 255, 255, 255, 0 } };
	linear = Element(HvifIconToSvg(icon, 1.0f), "linearGradient");
	CPPUNIT_ASSERT_EQUAL((size_t)17, CountOf(linear, "<stop "));
	CPPUNIT_ASSERT(Contains(linear,
		"<stop offset=\"0.25098\" stop-color=\"#000000\"/>"));
	CPPUNIT_ASSERT(Contains(linear, "<stop offset=\"0.501961\""
		" stop-color=\"#ffffff\" stop-opacity=\"0\"/>"));
	CPPUNIT_ASSERT(Contains(linear,
		"<stop offset=\"0.752941\" stop-color=\"#ffffff\"/>"));
}


void
HvifSvgTest::TestRejectsInvalidIcons()
{
	HvifIcon icon = SmallIcon();
	icon.shapes[0].style = 9;
	CPPUNIT_ASSERT_EQUAL(std::string(), HvifIconToSvg(icon, 1.0f));

	icon = SmallIcon();
	icon.styles[0].stops.clear();
	CPPUNIT_ASSERT_EQUAL(std::string(), HvifIconToSvg(icon, 1.0f));
}


void
HvifSvgTest::TestHaikuCodeIcon()
{
	HvifIcon icon = HaikuCodeIcon();
	for (float scale : { 0.25f, 0.5f, 1.0f, 4.0f }) {
		std::string svg = HvifIconToSvg(icon, scale);
		CPPUNIT_ASSERT(Balanced(svg));
		CPPUNIT_ASSERT(ReferencesDefined(svg));
		CPPUNIT_ASSERT(CountOf(svg, "<path ") >= 10);
	}

	// The checked-in SVG is the current icon.
	CPPUNIT_ASSERT(ReadTextFile(SourcePath("resources/HaikuCode.svg"))
		== HvifIconToSvg(icon, 1.0f));
}


CppUnit::Test*
HvifSvgTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("HvifSvgTest");
	suite->addTest(new CppUnit::TestCaller<HvifSvgTest>("Document",
		&HvifSvgTest::TestDocument));
	suite->addTest(new CppUnit::TestCaller<HvifSvgTest>("Shapes",
		&HvifSvgTest::TestShapes));
	suite->addTest(new CppUnit::TestCaller<HvifSvgTest>("Stroke",
		&HvifSvgTest::TestStroke));
	suite->addTest(new CppUnit::TestCaller<HvifSvgTest>("LevelOfDetail",
		&HvifSvgTest::TestLevelOfDetail));
	suite->addTest(new CppUnit::TestCaller<HvifSvgTest>("Gradients",
		&HvifSvgTest::TestGradients));
	suite->addTest(new CppUnit::TestCaller<HvifSvgTest>("RejectsInvalidIcons",
		&HvifSvgTest::TestRejectsInvalidIcons));
	suite->addTest(new CppUnit::TestCaller<HvifSvgTest>("HaikuCodeIcon",
		&HvifSvgTest::TestHaikuCodeIcon));
	return suite;
}
