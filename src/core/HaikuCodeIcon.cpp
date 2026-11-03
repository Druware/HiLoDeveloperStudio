/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "HaikuCodeIcon.h"

#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>


namespace HaikuCode {


// Level-of-detail split used by Haiku's own icons: byte 21 (scale 0.329)
// separates the 16 pixel rendering from the 32 pixel and larger ones.
static const uint8_t kLodSplit = 21;

// The motif on the project file icon is drawn at half size, so its fine
// detail appears where the application icon's would at twice the render
// scale: byte 42 (scale 0.659, from about 42 pixels up).
static const uint8_t kHalfSizeLodSplit = 2 * kLodSplit;

static const int kOutlineWidth = 4;
static const int kSmallOutlineWidth = 6;


struct CurvePoint {
	HvifPoint		point;
	HvifPoint		in;
	HvifPoint		out;
};


// Where the toolbox motif is drawn: the point (x, y) of the application
// icon lands on (x * scale + left, y * scale + top). Shapes that only the
// larger renderings show start at detailLod. When accessoryLod is not 0,
// the window and the wrench start there too, leaving the tray alone in the
// renderings below it.
struct MotifPlacement {
	float			scale;
	float			left;
	float			top;
	uint8_t			detailLod;
	uint8_t			accessoryLod;
};


static const MotifPlacement kFullSize = { 1.0f, 0.0f, 0.0f, kLodSplit, 0 };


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


static HvifPoint
Place(const MotifPlacement& placement, const HvifPoint& point)
{
	return HvifPoint(point.first * placement.scale + placement.left,
		point.second * placement.scale + placement.top);
}


static std::vector<HvifPoint>
Place(const MotifPlacement& placement, const std::vector<HvifPoint>& points)
{
	std::vector<HvifPoint> placed;
	for (const HvifPoint& point : points)
		placed.push_back(Place(placement, point));
	return placed;
}


static std::vector<CurvePoint>
Place(const MotifPlacement& placement, const std::vector<CurvePoint>& points)
{
	std::vector<CurvePoint> placed;
	for (const CurvePoint& point : points) {
		placed.push_back(CurvePoint{ Place(placement, point.point),
			Place(placement, point.in), Place(placement, point.out) });
	}
	return placed;
}


static uint8_t
AddPlacedGradient(HvifIcon& icon, const MotifPlacement& placement, float x0,
	float y0, uint32_t rgb0, float x1, float y1, uint32_t rgb1)
{
	HvifPoint start = Place(placement, HvifPoint(x0, y0));
	HvifPoint end = Place(placement, HvifPoint(x1, y1));
	return AddGradient(icon, start.first, start.second, rgb0, end.first,
		end.second, rgb1);
}


// A detail line's width at the placement's scale, at least one unit.
static int
PlacedWidth(const MotifPlacement& placement, int width)
{
	int placed = (int)std::lround(width * placement.scale);
	return placed < 1 ? 1 : placed;
}


static void
DetailOnly(HvifShape& shape, const MotifPlacement& placement)
{
	SetLod(shape, placement.detailLod, 255);
}


static HvifShape&
AddAccessoryFill(HvifIcon& icon, uint8_t style, uint8_t path,
	const MotifPlacement& placement)
{
	HvifShape& shape = AddFill(icon, style, path);
	if (placement.accessoryLod != 0)
		SetLod(shape, placement.accessoryLod, 255);
	return shape;
}


static void
AddAccessoryOutline(HvifIcon& icon, uint8_t style, uint8_t path,
	const MotifPlacement& placement)
{
	if (placement.accessoryLod == 0) {
		AddOutline(icon, style, path);
		return;
	}
	SetLod(AddStroke(icon, style, path, kOutlineWidth),
		placement.accessoryLod, 255);
}


// The scene, in the Haiku perspective (left-front edges fall 1 per 2 to the
// right, right-side edges rise 1 per 1, verticals stay vertical): an open red
// toolbox tray whose near bottom corner is (36, 58), a code editor window
// standing in it and rising above the rim, and an open-end wrench leaning
// out of the tray toward the upper right. The coordinates are those of the
// application icon; the placement moves and scales them. Outlines keep
// their width at every scale.
static void
AddToolboxMotif(HvifIcon& icon, uint8_t black,
	const MotifPlacement& placement)
{
	const MotifPlacement& p = placement;

	// Shadow, falling to the right along the right floor edge.
	uint8_t shadowStyle = AddSolid(icon, 0x000000, 120);
	uint8_t shadowPath = AddPath(icon, Place(p,
		{ { 36, 58 }, { 40, 58 }, { 60, 38 }, { 56, 38 } }), true);
	AddFill(icon, shadowStyle, shadowPath);

	// The tray: silhouette outline, then the dark opening.
	uint8_t trayPath = AddPath(icon, Place(p,
		{ { 4, 28 }, { 4, 42 }, { 36, 58 }, { 56, 38 }, { 56, 24 },
			{ 26, 12 } }), true);
	AddOutline(icon, black, trayPath);

	uint8_t openingStyle = AddPlacedGradient(icon, p, 14, 18, 0x5a1010, 44,
		36, 0x3a0808);
	uint8_t openingPath = AddPath(icon, Place(p,
		{ { 4, 28 }, { 36, 42 }, { 56, 24 }, { 26, 12 } }), true);
	AddFill(icon, openingStyle, openingPath);

	// The window, parallel to the tray's front face; its lower part is
	// hidden by the tray front drawn later.
	uint8_t windowOutlinePath = AddPath(icon, Place(p,
		{ { 10, 4 }, { 22, 10 }, { 22, 14 }, { 40, 23 }, { 43, 20 },
			{ 43, 48 }, { 40, 51 }, { 10, 36 } }), true);
	AddAccessoryOutline(icon, black, windowOutlinePath, p);

	uint8_t windowStyle = AddPlacedGradient(icon, p, 12, 10, 0xffffff, 38,
		40, 0xe4e4e4);
	uint8_t windowPath = AddPath(icon, Place(p,
		{ { 10, 8 }, { 40, 23 }, { 40, 51 }, { 10, 36 } }), true);
	AddAccessoryFill(icon, windowStyle, windowPath, p);

	uint8_t flankStyle = AddSolid(icon, 0x8a8a8a);
	uint8_t flankPath = AddPath(icon, Place(p,
		{ { 40, 23 }, { 43, 20 }, { 43, 48 }, { 40, 51 } }), true);
	AddAccessoryFill(icon, flankStyle, flankPath, p);

	uint8_t tabStyle = AddPlacedGradient(icon, p, 10, 4, 0xffcb00, 22, 14,
		0xe0a800);
	uint8_t tabPath = AddPath(icon, Place(p,
		{ { 10, 4 }, { 22, 10 }, { 22, 14 }, { 10, 8 } }), true);
	AddAccessoryFill(icon, tabStyle, tabPath, p);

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
		uint8_t path = AddPath(icon, Place(p, { line.start, line.end }),
			false);
		DetailOnly(AddStroke(icon, style, path, PlacedWidth(p, 2)), p);
	}

	// The tray front and right faces, over the window's lower part.
	uint8_t frontStyle = AddPlacedGradient(icon, p, 6, 30, 0xf26a52, 34, 56,
		0xb8301e);
	uint8_t frontPath = AddPath(icon, Place(p,
		{ { 4, 42 }, { 36, 58 }, { 36, 42 }, { 4, 28 } }), true);
	AddFill(icon, frontStyle, frontPath);

	uint8_t sideStyle = AddPlacedGradient(icon, p, 40, 38, 0x7a1414, 54, 46,
		0x9c2424);
	uint8_t sidePath = AddPath(icon, Place(p,
		{ { 36, 58 }, { 56, 38 }, { 56, 24 }, { 36, 42 } }), true);
	AddFill(icon, sideStyle, sidePath);

	uint8_t lipStyle = AddSolid(icon, 0xf89480);
	uint8_t lipPath = AddPath(icon, Place(p,
		{ { 4, 28 }, { 36, 42 }, { 36, 45 }, { 4, 31 } }), true);
	DetailOnly(AddFill(icon, lipStyle, lipPath), p);

	uint8_t sideLipStyle = AddSolid(icon, 0xa82c2c);
	uint8_t sideLipPath = AddPath(icon, Place(p,
		{ { 36, 42 }, { 56, 24 }, { 56, 27 }, { 36, 45 } }), true);
	DetailOnly(AddFill(icon, sideLipStyle, sideLipPath), p);

	uint8_t rimStyle = AddSolid(icon, 0x6a0e0e);
	uint8_t rimPath = AddPath(icon, Place(p,
		{ { 4, 28 }, { 36, 42 }, { 56, 24 } }), false);
	DetailOnly(AddStroke(icon, rimStyle, rimPath, PlacedWidth(p, 2)), p);

	uint8_t latchStyle = AddSolid(icon, 0x4a0a0a);
	uint8_t latchPath = AddPath(icon, Place(p,
		{ { 17, 40 }, { 23, 43 }, { 23, 47 }, { 17, 44 } }), true);
	DetailOnly(AddFill(icon, latchStyle, latchPath), p);

	// The wrench: a handle along the 1:1 axis and a round head of radius 7
	// around (52, 15) whose jaw opens along the axis; the outline is
	// symmetric about the axis.
	uint8_t wrenchPath = AddCurvedPath(icon, Place(p, {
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
	}));
	AddAccessoryOutline(icon, black, wrenchPath, p);

	uint8_t steelStyle = AddPlacedGradient(icon, p, 46, 12, 0xececec, 58, 24,
		0x8a8a8a);
	AddAccessoryFill(icon, steelStyle, wrenchPath, p);
}


HvifIcon
HaikuCodeIcon()
{
	HvifIcon icon;
	uint8_t black = AddSolid(icon, 0x000000);
	AddToolboxMotif(icon, black, kFullSize);
	return icon;
}


HvifIcon
HaikuCodeProjectIcon()
{
	// Haiku's document sheets lie flat on the floor: a parallelogram whose
	// near-left edge falls toward the near corner and whose near-right edge
	// rises toward the right corner, with a second sheet peeking out below
	// it (the shape of Haiku's own text, source code and Makefile icons).
	// This sheet has its far corner folded over, and the toolbox motif
	// stands at its lower left, where Haiku puts the emblem of a document
	// type, at half size.
	HvifIcon icon;

	uint8_t black = AddSolid(icon, 0x000000);

	// Shadow of the two sheets, falling to the right.
	uint8_t shadowStyle = AddSolid(icon, 0x000000, 130);
	uint8_t shadowPath = AddPath(icon,
		{ { 26, 56 }, { 31, 56 }, { 63, 37 }, { 59, 37 } }, true);
	uint8_t cornerShadowPath = AddPath(icon,
		{ { 58, 26 }, { 62, 26 }, { 59, 30 } }, true);
	icon.shapes.push_back(HvifShape(shadowStyle,
		{ shadowPath, cornerShadowPath }));

	// The lower sheet, darker where the upper one shades it.
	uint8_t lowerPath = AddCurvedPath(icon, {
		{ { 6, 30 }, { 6, 30 }, { 6, 30 } },
		{ { 17, 43 }, { 12, 36 }, { 22, 49 } },
		{ { 26, 56 }, { 26, 56 }, { 26, 56 } },
		{ { 59, 37 }, { 59, 37 }, { 59, 37 } },
		{ { 32, 15 }, { 32, 15 }, { 32, 15 } }
	});
	AddOutline(icon, black, lowerPath);

	uint8_t lowerStyle = AddStyle(icon, HvifCircularGradient(26, 36, 32,
		{ Stop(124, 0x7588ad), Stop(255, 0xcee5ff) }));
	AddFill(icon, lowerStyle, lowerPath);

	// The upper sheet, its far corner cut along the fold.
	uint8_t upperPath = AddCurvedPath(icon, {
		{ { 3, 31 }, { 3, 31 }, { 3, 31 } },
		{ { 19, 42 }, { 11, 36 }, { 27, 48 } },
		{ { 36, 53 }, { 36, 53 }, { 36, 53 } },
		{ { 58, 26 }, { 58, 26 }, { 58, 26 } },
		{ { 33, 13 }, { 33, 13 }, { 33, 13 } },
		{ { 20, 15 }, { 20, 15 }, { 20, 15 } }
	});
	AddOutline(icon, black, upperPath);

	uint8_t paperStyle = AddStyle(icon, HvifLinearGradient(30, 2, 42, 50,
		{ Stop(0, 0xbfdef4), Stop(189, 0xffffff), Stop(255, 0xe7eefb) }));
	AddFill(icon, paperStyle, upperPath);

	// The folded corner shows the back of the sheet, outlined in a darker
	// shade of the paper rather than black so that it reads as thin.
	uint8_t foldPath = AddPath(icon, { { 20, 15 }, { 33, 13 }, { 27, 19 } },
		true);
	uint8_t foldEdgeStyle = AddSolid(icon, 0x5f7f9f);
	AddStroke(icon, foldEdgeStyle, foldPath, 2);
	uint8_t foldStyle = AddGradient(icon, 22, 14, 0xffffff, 30, 19,
		0xa9c4e4);
	AddFill(icon, foldStyle, foldPath);

	// Text lines along the right floor axis, as on Haiku's text icons:
	// hairlines from 32 pixels up, fewer and thicker ones below.
	uint8_t textStyle = AddGradient(icon, 30, 44, 0x2c5a85, 50, 24,
		0x5296cb);
	uint8_t line1 = AddPath(icon, { { 34, 40 }, { 48, 26 } }, false);
	uint8_t line2 = AddPath(icon, { { 37, 42 }, { 47, 32 } }, false);
	uint8_t line3 = AddPath(icon, { { 40, 44 }, { 52, 32 } }, false);
	uint8_t line4 = AddPath(icon, { { 30, 37 }, { 40, 27 } }, false);
	HvifShape large(textStyle, { line4, line1, line2, line3 });
	large.hasStroke = true;
	large.stroke = HvifStroke{ 1, kHvifLineJoinMiter, kHvifLineCapButt, 4 };
	LargeOnly(large);
	icon.shapes.push_back(large);
	HvifShape small(textStyle, { line1, line3 });
	small.hasStroke = true;
	small.stroke = HvifStroke{ 2, kHvifLineJoinMiter, kHvifLineCapButt, 4 };
	SetLod(small, 0, kLodSplit);
	icon.shapes.push_back(small);

	// The motif, its near bottom corner on the sheet's near-left edge; at
	// 16 pixels the tray alone.
	AddToolboxMotif(icon, black,
		MotifPlacement{ 0.5f, 2.0f, 30.0f, kHalfSizeLodSplit, kLodSplit });

	return icon;
}


} // namespace HaikuCode
