/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "NavigatorIcons.h"

#include <cmath>
#include <cstdint>
#include <iterator>
#include <vector>


namespace HiLo {


// The navigator tab glyphs are drawn flat, unlike the application icon:
// they are read at 16 x 16 pixels, so each is a bold silhouette with
// Haiku's black outline (the path stroked under its fill, 4 units wide at
// 32 pixels and up, 6 below the level-of-detail split) and one or two
// lightly graded fills, without perspective, shadows or fine detail.

// Level-of-detail split used by Haiku's own icons: byte 21 (scale 0.329)
// separates the 16 pixel rendering from the 32 pixel and larger ones.
static const uint8_t kLodSplit = 21;

static const int kOutlineWidth = 4;
static const int kSmallOutlineWidth = 6;


struct CurvePoint {
	HvifPoint		point;
	HvifPoint		in;
	HvifPoint		out;
};


static HvifGradientStop
Stop(uint8_t offset, uint32_t rgb)
{
	return HvifGradientStop{ offset, (uint8_t)(rgb >> 16),
		(uint8_t)((rgb >> 8) & 0xff), (uint8_t)(rgb & 0xff), 255 };
}


static uint8_t
AddStyle(HvifIcon& icon, const HvifStyle& style)
{
	icon.styles.push_back(style);
	return (uint8_t)(icon.styles.size() - 1);
}


static uint8_t
AddSolid(HvifIcon& icon, uint32_t rgb)
{
	return AddStyle(icon, HvifStyle((uint8_t)(rgb >> 16),
		(uint8_t)((rgb >> 8) & 0xff), (uint8_t)(rgb & 0xff)));
}


static uint8_t
AddGradient(HvifIcon& icon, float x0, float y0, uint32_t rgb0, float x1,
	float y1, uint32_t rgb1)
{
	return AddStyle(icon, HvifLinearGradient(x0, y0, x1, y1,
		{ Stop(0, rgb0), Stop(255, rgb1) }));
}


static uint8_t
AddPath(HvifIcon& icon, const std::vector<HvifPoint>& points, bool closed)
{
	icon.paths.push_back(HvifPath(points, closed));
	return (uint8_t)(icon.paths.size() - 1);
}


static uint8_t
AddCurvedPath(HvifIcon& icon, const std::vector<CurvePoint>& points,
	bool closed)
{
	HvifPath path;
	path.closed = closed;
	for (const CurvePoint& point : points) {
		path.points.push_back(point.point);
		path.inHandles.push_back(point.in);
		path.outHandles.push_back(point.out);
	}
	icon.paths.push_back(path);
	return (uint8_t)(icon.paths.size() - 1);
}


// A circle of four cubic arcs, clockwise from the top, with the handle
// length rounded to whole units so that every coordinate stays one byte.
static uint8_t
AddCircle(HvifIcon& icon, float x, float y, float radius)
{
	float k = std::round(radius * 0.5523f);
	return AddCurvedPath(icon, {
		{ { x, y - radius }, { x - k, y - radius }, { x + k, y - radius } },
		{ { x + radius, y }, { x + radius, y - k }, { x + radius, y + k } },
		{ { x, y + radius }, { x + k, y + radius }, { x - k, y + radius } },
		{ { x - radius, y }, { x - radius, y + k }, { x - radius, y - k } }
	}, true);
}


static HvifShape&
AddFill(HvifIcon& icon, uint8_t style, uint8_t path)
{
	icon.shapes.push_back(HvifShape(style, { path }));
	return icon.shapes.back();
}


static HvifShape&
AddStroke(HvifIcon& icon, uint8_t style, uint8_t path, int width,
	uint8_t lineJoin = kHvifLineJoinMiter, uint8_t lineCap = kHvifLineCapButt)
{
	HvifShape& shape = AddFill(icon, style, path);
	shape.hasStroke = true;
	shape.stroke = HvifStroke{ width, lineJoin, lineCap, 4 };
	return shape;
}


static void
SetLod(HvifShape& shape, uint8_t minLod, uint8_t maxLod)
{
	shape.hasLod = true;
	shape.minLod = minLod;
	shape.maxLod = maxLod;
}


static void
SmallOnly(HvifShape& shape)
{
	SetLod(shape, 0, kLodSplit);
}


static void
LargeOnly(HvifShape& shape)
{
	SetLod(shape, kLodSplit, 255);
}


// Haiku's black outline of a filled path: the path stroked under its fill,
// so that only the outer half shows; thicker in the 16 pixel rendering.
static void
AddOutline(HvifIcon& icon, uint8_t style, uint8_t path,
	uint8_t lineJoin = kHvifLineJoinMiter)
{
	SmallOnly(AddStroke(icon, style, path, kSmallOutlineWidth, lineJoin));
	LargeOnly(AddStroke(icon, style, path, kOutlineWidth, lineJoin));
}


// The outline of a line drawn as a stroke of the given width: the same
// path stroked wider underneath, round so that it follows round caps.
static void
AddLineOutline(HvifIcon& icon, uint8_t style, uint8_t path, int width,
	uint8_t lineCap)
{
	SmallOnly(AddStroke(icon, style, path, width + kSmallOutlineWidth,
		kHvifLineJoinRound, lineCap));
	LargeOnly(AddStroke(icon, style, path, width + kOutlineWidth,
		kHvifLineJoinRound, lineCap));
}


// Project: a flat Haiku folder, its tab at the top left; a darker back
// with the tab and a lighter front flap over its lower part.
static HvifIcon
ProjectIcon()
{
	HvifIcon icon;
	uint8_t black = AddSolid(icon, 0x000000);

	uint8_t outlinePath = AddPath(icon,
		{ { 4, 10 }, { 24, 10 }, { 30, 17 }, { 60, 17 }, { 60, 55 },
			{ 4, 55 } }, true);
	AddOutline(icon, black, outlinePath);

	uint8_t backStyle = AddGradient(icon, 4, 10, 0xf2b33c, 40, 30,
		0xd8851a);
	AddFill(icon, backStyle, outlinePath);

	uint8_t frontStyle = AddGradient(icon, 0, 25, 0xffdc6e, 0, 55,
		0xf5a623);
	uint8_t frontPath = AddPath(icon,
		{ { 4, 25 }, { 60, 25 }, { 60, 55 }, { 4, 55 } }, true);
	AddFill(icon, frontStyle, frontPath);

	uint8_t edgeStyle = AddSolid(icon, 0xa85c08);
	uint8_t edgePath = AddPath(icon, { { 4, 25 }, { 60, 25 } }, false);
	LargeOnly(AddStroke(icon, edgeStyle, edgePath, 2));

	return icon;
}


// Source Control: a git branch, a trunk between two commits on the left
// and a branch curving up to a third commit on the right, in blue.
static HvifIcon
SourceControlIcon()
{
	HvifIcon icon;
	uint8_t black = AddSolid(icon, 0x000000);
	const int kLineWidth = 6;

	uint8_t trunkPath = AddPath(icon, { { 18, 11 }, { 18, 53 } }, false);
	uint8_t branchPath = AddCurvedPath(icon, {
		{ { 46, 15 }, { 46, 15 }, { 46, 32 } },
		{ { 18, 40 }, { 18, 28 }, { 18, 40 } }
	}, false);
	const uint8_t kCircles[] = {
		AddCircle(icon, 18, 11, 7),
		AddCircle(icon, 18, 53, 7),
		AddCircle(icon, 46, 15, 7)
	};

	AddLineOutline(icon, black, trunkPath, kLineWidth, kHvifLineCapButt);
	AddLineOutline(icon, black, branchPath, kLineWidth, kHvifLineCapButt);
	for (uint8_t circle : kCircles)
		AddOutline(icon, black, circle, kHvifLineJoinRound);

	uint8_t lineStyle = AddSolid(icon, 0x2f6bb8);
	AddStroke(icon, lineStyle, trunkPath, kLineWidth);
	AddStroke(icon, lineStyle, branchPath, kLineWidth);

	uint8_t commitStyle = AddGradient(icon, 12, 6, 0x6fa8ee, 24, 18,
		0x2a62ad);
	for (uint8_t circle : kCircles)
		AddFill(icon, commitStyle, circle);

	return icon;
}


// Symbols: a bold pair of curly braces in blue-grey.
static HvifIcon
SymbolsIcon()
{
	HvifIcon icon;
	uint8_t black = AddSolid(icon, 0x000000);
	const int kLineWidth = 7;

	// The left brace; the right one is its mirror image about x = 32.
	const CurvePoint kBrace[] = {
		{ { 23, 8 }, { 23, 8 }, { 17, 8 } },
		{ { 16, 15 }, { 16, 10 }, { 16, 15 } },
		{ { 16, 26 }, { 16, 26 }, { 16, 30 } },
		{ { 9, 32 }, { 13, 32 }, { 13, 32 } },
		{ { 16, 38 }, { 16, 34 }, { 16, 38 } },
		{ { 16, 49 }, { 16, 49 }, { 16, 54 } },
		{ { 23, 56 }, { 17, 56 }, { 23, 56 } }
	};
	std::vector<CurvePoint> left(std::begin(kBrace), std::end(kBrace));
	std::vector<CurvePoint> right;
	for (const CurvePoint& point : left) {
		right.push_back({ { 64 - point.point.first, point.point.second },
			{ 64 - point.in.first, point.in.second },
			{ 64 - point.out.first, point.out.second } });
	}
	uint8_t leftPath = AddCurvedPath(icon, left, false);
	uint8_t rightPath = AddCurvedPath(icon, right, false);

	AddLineOutline(icon, black, leftPath, kLineWidth, kHvifLineCapRound);
	AddLineOutline(icon, black, rightPath, kLineWidth, kHvifLineCapRound);

	uint8_t braceStyle = AddGradient(icon, 0, 8, 0x8496b4, 0, 56,
		0x56688a);
	AddStroke(icon, braceStyle, leftPath, kLineWidth, kHvifLineJoinRound,
		kHvifLineCapRound);
	AddStroke(icon, braceStyle, rightPath, kLineWidth, kHvifLineJoinRound,
		kHvifLineCapRound);

	return icon;
}


// Find: a magnifying glass, a steel rim around a pale blue lens at the
// upper left and a dark handle toward the lower right.
static HvifIcon
FindIcon()
{
	HvifIcon icon;
	uint8_t black = AddSolid(icon, 0x000000);
	const int kHandleWidth = 10;

	uint8_t handlePath = AddPath(icon, { { 38, 38 }, { 55, 55 } }, false);
	AddLineOutline(icon, black, handlePath, kHandleWidth, kHvifLineCapRound);
	uint8_t handleStyle = AddSolid(icon, 0x484848);
	AddStroke(icon, handleStyle, handlePath, kHandleWidth,
		kHvifLineJoinRound, kHvifLineCapRound);

	uint8_t rimPath = AddCircle(icon, 26, 26, 19);
	AddOutline(icon, black, rimPath, kHvifLineJoinRound);
	uint8_t rimStyle = AddGradient(icon, 10, 10, 0xe0e0e0, 42, 42,
		0x7c7c7c);
	AddFill(icon, rimStyle, rimPath);

	uint8_t lensStyle = AddGradient(icon, 14, 14, 0xffffff, 36, 36,
		0xa8d0f8);
	AddFill(icon, lensStyle, AddCircle(icon, 26, 26, 14));

	return icon;
}


// Issues: a yellow warning triangle with a black exclamation mark.
static HvifIcon
IssuesIcon()
{
	HvifIcon icon;
	uint8_t black = AddSolid(icon, 0x000000);

	uint8_t trianglePath = AddPath(icon,
		{ { 32, 6 }, { 60, 56 }, { 4, 56 } }, true);
	AddOutline(icon, black, trianglePath, kHvifLineJoinRound);
	uint8_t triangleStyle = AddGradient(icon, 0, 6, 0xffe760, 0, 56,
		0xf5b000);
	AddFill(icon, triangleStyle, trianglePath);

	uint8_t barPath = AddPath(icon,
		{ { 28, 20 }, { 36, 20 }, { 34, 40 }, { 30, 40 } }, true);
	AddFill(icon, black, barPath);
	AddFill(icon, black, AddCircle(icon, 32, 47, 4));

	return icon;
}


// Tests: Xcode's test diamond, a square standing on a corner, in teal
// green with a white check mark.
static HvifIcon
TestsIcon()
{
	HvifIcon icon;
	uint8_t black = AddSolid(icon, 0x000000);

	uint8_t diamondPath = AddPath(icon,
		{ { 32, 4 }, { 60, 32 }, { 32, 60 }, { 4, 32 } }, true);
	AddOutline(icon, black, diamondPath, kHvifLineJoinRound);
	uint8_t diamondStyle = AddGradient(icon, 0, 4, 0x4fd6a8, 0, 60,
		0x0f8a68);
	AddFill(icon, diamondStyle, diamondPath);

	// Bolder in the 16 pixel rendering, where 7 units are 1.75 pixels.
	uint8_t white = AddSolid(icon, 0xffffff);
	uint8_t checkPath = AddPath(icon, { { 19, 33 }, { 28, 42 }, { 45, 24 } },
		false);
	SmallOnly(AddStroke(icon, white, checkPath, 9, kHvifLineJoinRound,
		kHvifLineCapRound));
	LargeOnly(AddStroke(icon, white, checkPath, 7, kHvifLineJoinRound,
		kHvifLineCapRound));

	return icon;
}


// Debug: a ladybug seen from above, a black head and legs, a red body
// split down the middle and four black spots.
static HvifIcon
DebugIcon()
{
	HvifIcon icon;
	uint8_t black = AddSolid(icon, 0x000000);

	// The legs: three lines across the body, of which only the ends show.
	const float kLegY[] = { 30, 40, 50 };
	for (float y : kLegY) {
		uint8_t legPath = AddPath(icon, { { 4, y - 4 }, { 14, y },
			{ 50, y }, { 60, y - 4 } }, false);
		AddStroke(icon, black, legPath, 4, kHvifLineJoinRound);
	}

	uint8_t headPath = AddCircle(icon, 32, 16, 10);
	AddFill(icon, black, headPath);

	uint8_t bodyPath = AddCircle(icon, 32, 38, 21);
	AddOutline(icon, black, bodyPath, kHvifLineJoinRound);
	uint8_t bodyStyle = AddGradient(icon, 16, 20, 0xff5a46, 46, 58,
		0xc0180c);
	AddFill(icon, bodyStyle, bodyPath);

	uint8_t seamPath = AddPath(icon, { { 32, 17 }, { 32, 59 } }, false);
	SmallOnly(AddStroke(icon, black, seamPath, 4));
	LargeOnly(AddStroke(icon, black, seamPath, 3));

	const HvifPoint kSpots[] = { { 22, 31 }, { 42, 31 }, { 23, 46 },
		{ 41, 46 } };
	for (const HvifPoint& spot : kSpots)
		AddFill(icon, black, AddCircle(icon, spot.first, spot.second, 5));

	return icon;
}


// Breakpoints: the editor gutter's blue breakpoint tag, a rectangle with
// an arrow tip pointing right.
static HvifIcon
BreakpointsIcon()
{
	HvifIcon icon;
	uint8_t black = AddSolid(icon, 0x000000);

	uint8_t tagPath = AddPath(icon,
		{ { 4, 16 }, { 42, 16 }, { 60, 32 }, { 42, 48 }, { 4, 48 } }, true);
	AddOutline(icon, black, tagPath);

	// Around the gutter's tag colour, (28, 110, 220).
	uint8_t tagStyle = AddGradient(icon, 0, 16, 0x4f95f0, 0, 48, 0x1a64cc);
	AddFill(icon, tagStyle, tagPath);

	return icon;
}


// Chat: a pale speech bubble, a rounded rectangle with its tail at the
// bottom left, and three grey lines of text inside it at 32 pixels and up.
static HvifIcon
ChatIcon()
{
	HvifIcon icon;
	uint8_t black = AddSolid(icon, 0x000000);

	// Clockwise from the top left; the corners have a radius of 10 units.
	uint8_t bubblePath = AddCurvedPath(icon, {
		{ { 14, 8 }, { 8, 8 }, { 14, 8 } },
		{ { 50, 8 }, { 50, 8 }, { 56, 8 } },
		{ { 60, 18 }, { 60, 12 }, { 60, 18 } },
		{ { 60, 34 }, { 60, 34 }, { 60, 40 } },
		{ { 50, 44 }, { 56, 44 }, { 50, 44 } },
		{ { 30, 44 }, { 30, 44 }, { 30, 44 } },
		{ { 10, 58 }, { 10, 58 }, { 10, 58 } },
		{ { 14, 44 }, { 14, 44 }, { 8, 44 } },
		{ { 4, 34 }, { 4, 40 }, { 4, 34 } },
		{ { 4, 18 }, { 4, 18 }, { 4, 12 } }
	}, true);
	AddOutline(icon, black, bubblePath, kHvifLineJoinRound);
	uint8_t bubbleStyle = AddGradient(icon, 0, 8, 0xffffff, 0, 58,
		0xa9c3e6);
	AddFill(icon, bubbleStyle, bubblePath);

	uint8_t textStyle = AddSolid(icon, 0x5c6c84);
	const float kTextEnd[] = { 50, 50, 36 };
	for (int i = 0; i < 3; i++) {
		float y = 18 + 8 * i;
		uint8_t linePath = AddPath(icon, { { 14, y }, { kTextEnd[i], y } },
			false);
		LargeOnly(AddStroke(icon, textStyle, linePath, 4,
			kHvifLineJoinRound, kHvifLineCapRound));
	}

	return icon;
}


// File: a sheet of paper with its top right corner folded over, and three
// grey lines of text at 32 pixels and up.
static HvifIcon
FileIcon()
{
	HvifIcon icon;
	uint8_t black = AddSolid(icon, 0x000000);

	uint8_t pagePath = AddPath(icon,
		{ { 12, 4 }, { 40, 4 }, { 52, 16 }, { 52, 60 }, { 12, 60 } }, true);
	AddOutline(icon, black, pagePath);
	uint8_t pageStyle = AddGradient(icon, 12, 4, 0xffffff, 52, 60,
		0xd4d8de);
	AddFill(icon, pageStyle, pagePath);

	uint8_t foldPath = AddPath(icon, { { 40, 4 }, { 40, 16 }, { 52, 16 } },
		true);
	uint8_t foldStyle = AddSolid(icon, 0xa4abb6);
	AddFill(icon, foldStyle, foldPath);
	LargeOnly(AddStroke(icon, black, foldPath, 2, kHvifLineJoinRound));

	uint8_t textStyle = AddSolid(icon, 0x7a8494);
	const float kTextEnd[] = { 44, 44, 34 };
	for (int i = 0; i < 3; i++) {
		float y = 28 + 9 * i;
		uint8_t linePath = AddPath(icon, { { 20, y }, { kTextEnd[i], y } },
			false);
		LargeOnly(AddStroke(icon, textStyle, linePath, 4,
			kHvifLineJoinRound, kHvifLineCapRound));
	}

	return icon;
}


// History: a clock, a pale face in a steel-blue rim with black hands at a
// quarter past.
static HvifIcon
HistoryIcon()
{
	HvifIcon icon;
	uint8_t black = AddSolid(icon, 0x000000);

	uint8_t rimPath = AddCircle(icon, 32, 32, 27);
	AddOutline(icon, black, rimPath, kHvifLineJoinRound);
	uint8_t rimStyle = AddGradient(icon, 8, 8, 0x8fb2dc, 56, 56, 0x3a6aa8);
	AddFill(icon, rimStyle, rimPath);

	uint8_t faceStyle = AddGradient(icon, 12, 12, 0xffffff, 52, 52,
		0xdde6f2);
	AddFill(icon, faceStyle, AddCircle(icon, 32, 32, 21));

	// Bolder in the 16 pixel rendering.
	uint8_t handsPath = AddPath(icon, { { 32, 16 }, { 32, 32 }, { 45, 32 } },
		false);
	SmallOnly(AddStroke(icon, black, handsPath, 7, kHvifLineJoinRound,
		kHvifLineCapRound));
	LargeOnly(AddStroke(icon, black, handsPath, 5, kHvifLineJoinRound,
		kHvifLineCapRound));

	return icon;
}


// Quick Reference: a closed book seen from the front, a blue cover with a
// darker spine at the left over the white edge of its pages at the bottom.
static HvifIcon
QuickReferenceIcon()
{
	HvifIcon icon;
	uint8_t black = AddSolid(icon, 0x000000);

	uint8_t bookPath = AddPath(icon,
		{ { 10, 4 }, { 52, 4 }, { 52, 60 }, { 16, 60 }, { 10, 54 } }, true);
	AddOutline(icon, black, bookPath);
	uint8_t pagesStyle = AddSolid(icon, 0xf4f1e8);
	AddFill(icon, pagesStyle, bookPath);

	uint8_t coverPath = AddPath(icon,
		{ { 10, 4 }, { 52, 4 }, { 52, 50 }, { 10, 50 } }, true);
	uint8_t coverStyle = AddGradient(icon, 10, 4, 0x5f95e6, 52, 50,
		0x2453a8);
	AddFill(icon, coverStyle, coverPath);

	uint8_t spinePath = AddPath(icon,
		{ { 10, 4 }, { 18, 4 }, { 18, 50 }, { 10, 50 } }, true);
	uint8_t spineStyle = AddSolid(icon, 0x1a3d80);
	AddFill(icon, spineStyle, spinePath);

	uint8_t edgePath = AddPath(icon, { { 10, 50 }, { 52, 50 } }, false);
	LargeOnly(AddStroke(icon, black, edgePath, 2));

	return icon;
}


HvifIcon
NavigatorIconShapes(NavigatorIcon icon)
{
	switch (icon) {
		case NavigatorIcon::Project:
			return ProjectIcon();
		case NavigatorIcon::SourceControl:
			return SourceControlIcon();
		case NavigatorIcon::Symbols:
			return SymbolsIcon();
		case NavigatorIcon::Find:
			return FindIcon();
		case NavigatorIcon::Issues:
			return IssuesIcon();
		case NavigatorIcon::Tests:
			return TestsIcon();
		case NavigatorIcon::Debug:
			return DebugIcon();
		case NavigatorIcon::Breakpoints:
			return BreakpointsIcon();
		case NavigatorIcon::Chat:
			return ChatIcon();
	}
	return HvifIcon();
}


std::vector<uint8_t>
NavigatorIconData(NavigatorIcon icon)
{
	HvifIcon shapes = NavigatorIconShapes(icon);
	if (shapes.shapes.empty())
		return std::vector<uint8_t>();
	return EncodeHvif(shapes);
}


const char*
NavigatorIconName(NavigatorIcon icon)
{
	switch (icon) {
		case NavigatorIcon::Project:
			return "project";
		case NavigatorIcon::SourceControl:
			return "source-control";
		case NavigatorIcon::Symbols:
			return "symbols";
		case NavigatorIcon::Find:
			return "find";
		case NavigatorIcon::Issues:
			return "issues";
		case NavigatorIcon::Tests:
			return "tests";
		case NavigatorIcon::Debug:
			return "debug";
		case NavigatorIcon::Breakpoints:
			return "breakpoints";
		case NavigatorIcon::Chat:
			return "chat";
	}
	return "";
}


HvifIcon
InspectorIconShapes(InspectorIcon icon)
{
	switch (icon) {
		case InspectorIcon::File:
			return FileIcon();
		case InspectorIcon::History:
			return HistoryIcon();
		case InspectorIcon::QuickReference:
			return QuickReferenceIcon();
	}
	return HvifIcon();
}


std::vector<uint8_t>
InspectorIconData(InspectorIcon icon)
{
	HvifIcon shapes = InspectorIconShapes(icon);
	if (shapes.shapes.empty())
		return std::vector<uint8_t>();
	return EncodeHvif(shapes);
}


const char*
InspectorIconName(InspectorIcon icon)
{
	switch (icon) {
		case InspectorIcon::File:
			return "file";
		case InspectorIcon::History:
			return "history";
		case InspectorIcon::QuickReference:
			return "quick-reference";
	}
	return "";
}


} // namespace HiLo
