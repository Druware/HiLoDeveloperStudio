/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "HaikuCodeIcon.h"

#include <cstdint>
#include <utility>
#include <vector>


namespace HaikuCode {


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
AddSolid(HvifIcon& icon, uint32_t rgb, uint8_t alpha = 255)
{
	return AddStyle(icon, HvifStyle((uint8_t)(rgb >> 16),
		(uint8_t)((rgb >> 8) & 0xff), (uint8_t)(rgb & 0xff), alpha));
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
AddCurvedPath(HvifIcon& icon, const std::vector<CurvePoint>& points)
{
	HvifPath path;
	path.closed = true;
	for (const CurvePoint& point : points) {
		path.points.push_back(point.point);
		path.inHandles.push_back(point.in);
		path.outHandles.push_back(point.out);
	}
	icon.paths.push_back(path);
	return (uint8_t)(icon.paths.size() - 1);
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
LargeOnly(HvifShape& shape)
{
	SetLod(shape, kLodSplit, 255);
}


// Haiku's black outline: the path stroked under its fill, so that only the
// outer half shows; thicker in the 16 pixel rendering.
static void
AddOutline(HvifIcon& icon, uint8_t style, uint8_t path)
{
	SetLod(AddStroke(icon, style, path, kSmallOutlineWidth), 0, kLodSplit);
	LargeOnly(AddStroke(icon, style, path, kOutlineWidth));
}


HvifIcon
HaikuCodeIcon()
{
	// The scene, in the Haiku perspective (left-front edges fall 1 per 2 to
	// the right, right-side edges rise 1 per 1, verticals stay vertical):
	// an open red toolbox tray whose near bottom corner is (36, 58), a code
	// editor window standing in it and rising above the rim, and an
	// open-end wrench leaning out of the tray toward the upper right.
	HvifIcon icon;

	uint8_t black = AddSolid(icon, 0x000000);

	// Shadow, falling to the right along the right floor edge.
	uint8_t shadowStyle = AddSolid(icon, 0x000000, 120);
	uint8_t shadowPath = AddPath(icon,
		{ { 36, 58 }, { 40, 58 }, { 60, 38 }, { 56, 38 } }, true);
	AddFill(icon, shadowStyle, shadowPath);

	// The tray: silhouette outline, then the dark opening.
	uint8_t trayPath = AddPath(icon,
		{ { 4, 28 }, { 4, 42 }, { 36, 58 }, { 56, 38 }, { 56, 24 },
			{ 26, 12 } }, true);
	AddOutline(icon, black, trayPath);

	uint8_t openingStyle = AddGradient(icon, 14, 18, 0x5a1010, 44, 36,
		0x3a0808);
	uint8_t openingPath = AddPath(icon,
		{ { 4, 28 }, { 36, 42 }, { 56, 24 }, { 26, 12 } }, true);
	AddFill(icon, openingStyle, openingPath);

	// The window, parallel to the tray's front face; its lower part is
	// hidden by the tray front drawn later.
	uint8_t windowOutlinePath = AddPath(icon,
		{ { 10, 4 }, { 22, 10 }, { 22, 14 }, { 40, 23 }, { 43, 20 },
			{ 43, 48 }, { 40, 51 }, { 10, 36 } }, true);
	AddOutline(icon, black, windowOutlinePath);

	uint8_t windowStyle = AddGradient(icon, 12, 10, 0xffffff, 38, 40,
		0xe4e4e4);
	uint8_t windowPath = AddPath(icon,
		{ { 10, 8 }, { 40, 23 }, { 40, 51 }, { 10, 36 } }, true);
	AddFill(icon, windowStyle, windowPath);

	uint8_t flankStyle = AddSolid(icon, 0x8a8a8a);
	uint8_t flankPath = AddPath(icon,
		{ { 40, 23 }, { 43, 20 }, { 43, 48 }, { 40, 51 } }, true);
	AddFill(icon, flankStyle, flankPath);

	uint8_t tabStyle = AddGradient(icon, 10, 4, 0xffcb00, 22, 14, 0xe0a800);
	uint8_t tabPath = AddPath(icon,
		{ { 10, 4 }, { 22, 10 }, { 22, 14 }, { 10, 8 } }, true);
	AddFill(icon, tabStyle, tabPath);

	// Code lines, indented like code, only where they can be seen.
	struct CodeLine {
		HvifPoint	start;
		HvifPoint	end;
		uint32_t	rgb;
	};
	const CodeLine kCodeLines[] = {
		{ { 14, 13 }, { 32, 22 }, 0x336698 },
		{ { 18, 19 }, { 30, 25 }, 0x43ae39 },
		{ { 18, 23 }, { 38, 33 }, 0xff7600 },
		{ { 14, 25 }, { 24, 30 }, 0x505050 }
	};
	for (const CodeLine& line : kCodeLines) {
		uint8_t style = AddSolid(icon, line.rgb);
		uint8_t path = AddPath(icon, { line.start, line.end }, false);
		LargeOnly(AddStroke(icon, style, path, 2));
	}

	// The tray front and right faces, over the window's lower part.
	uint8_t frontStyle = AddGradient(icon, 6, 30, 0xf26a52, 34, 56,
		0xb8301e);
	uint8_t frontPath = AddPath(icon,
		{ { 4, 42 }, { 36, 58 }, { 36, 42 }, { 4, 28 } }, true);
	AddFill(icon, frontStyle, frontPath);

	uint8_t sideStyle = AddGradient(icon, 40, 38, 0x7a1414, 54, 46,
		0x9c2424);
	uint8_t sidePath = AddPath(icon,
		{ { 36, 58 }, { 56, 38 }, { 56, 24 }, { 36, 42 } }, true);
	AddFill(icon, sideStyle, sidePath);

	uint8_t lipStyle = AddSolid(icon, 0xf89480);
	uint8_t lipPath = AddPath(icon,
		{ { 4, 28 }, { 36, 42 }, { 36, 45 }, { 4, 31 } }, true);
	LargeOnly(AddFill(icon, lipStyle, lipPath));

	uint8_t sideLipStyle = AddSolid(icon, 0xa82c2c);
	uint8_t sideLipPath = AddPath(icon,
		{ { 36, 42 }, { 56, 24 }, { 56, 27 }, { 36, 45 } }, true);
	LargeOnly(AddFill(icon, sideLipStyle, sideLipPath));

	uint8_t rimStyle = AddSolid(icon, 0x6a0e0e);
	uint8_t rimPath = AddPath(icon, { { 4, 28 }, { 36, 42 }, { 56, 24 } },
		false);
	LargeOnly(AddStroke(icon, rimStyle, rimPath, 2));

	uint8_t latchStyle = AddSolid(icon, 0x4a0a0a);
	uint8_t latchPath = AddPath(icon,
		{ { 17, 40 }, { 23, 43 }, { 23, 47 }, { 17, 44 } }, true);
	LargeOnly(AddFill(icon, latchStyle, latchPath));

	// The wrench: a handle along the 1:1 axis and a round head of radius 7
	// around (52, 15) whose jaw opens along the axis; the outline is
	// symmetric about the axis.
	uint8_t wrenchPath = AddCurvedPath(icon, {
		{ { 37, 26 }, { 37, 26 }, { 35, 28 } },
		{ { 41, 30 }, { 39, 32 }, { 41, 30 } },
		{ { 48, 23 }, { 48, 23 }, { 49, 22 } },
		{ { 52, 22 }, { 50, 22 }, { 56, 22 } },
		{ { 59, 14 }, { 59, 18 }, { 59, 14 } },
		{ { 55, 18 }, { 55, 18 }, { 53, 20 } },
		{ { 49, 18 }, { 51, 20 }, { 47, 16 } },
		{ { 49, 12 }, { 47, 14 }, { 49, 12 } },
		{ { 53, 8 }, { 53, 8 }, { 49, 8 } },
		{ { 45, 15 }, { 45, 11 }, { 45, 17 } },
		{ { 44, 19 }, { 45, 18 }, { 44, 19 } }
	});
	AddOutline(icon, black, wrenchPath);

	uint8_t steelStyle = AddGradient(icon, 46, 12, 0xececec, 58, 24,
		0x8a8a8a);
	AddFill(icon, steelStyle, wrenchPath);

	return icon;
}


} // namespace HaikuCode
