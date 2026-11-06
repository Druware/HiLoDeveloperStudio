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

// The backdrop disc behind the application icon's H only appears in the
// largest renderings: byte 96 (scale 1.506, from about 96 pixels up).
static const uint8_t kBackdropLod = 96;

static const int kOutlineWidth = 4;
static const int kSmallOutlineWidth = 6;


struct CurvePoint {
	HvifPoint		point;
	HvifPoint		in;
	HvifPoint		out;
};


// Where the H motif is drawn: the point (x, y) of the application icon
// lands on (x * scale + left, y * scale + top). Shapes that only the larger
// renderings show start at detailLod. When accessoryLod is not 0, the
// crossbar starts there too, leaving the two pillars alone in the
// renderings below it. When backdropLod is not 0, the backdrop disc is
// drawn from there up; otherwise it is left out.
struct MotifPlacement {
	float			scale;
	float			left;
	float			top;
	uint8_t			detailLod;
	uint8_t			accessoryLod;
	uint8_t			backdropLod;
};


static const MotifPlacement kFullSize
	= { 1.0f, 0.0f, 0.0f, kLodSplit, 0, kBackdropLod };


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


// One square pillar of the H: its silhouette, then its left-front, right
// and top faces, then (in the larger renderings) its inner edges in a dark
// shade of its colour. The points are the left-bottom, near-bottom and
// right-bottom floor corners, the matching top corners and the back corner
// of the top face, in the application icon's coordinates.
struct Pillar {
	HvifPoint		leftBottom;
	HvifPoint		nearBottom;
	HvifPoint		rightBottom;
	HvifPoint		leftTop;
	HvifPoint		nearTop;
	HvifPoint		rightTop;
	HvifPoint		backTop;
	uint32_t		frontLight;
	uint32_t		frontDark;
	uint32_t		sideDark;
	uint32_t		sideLight;
	uint32_t		topLight;
	uint32_t		topDark;
	uint32_t		edge;
};


static void
AddPillar(HvifIcon& icon, uint8_t black, const MotifPlacement& placement,
	const Pillar& pillar)
{
	const MotifPlacement& p = placement;
	const Pillar& q = pillar;

	uint8_t silhouettePath = AddPath(icon, Place(p,
		{ q.leftTop, q.leftBottom, q.nearBottom, q.rightBottom, q.rightTop,
			q.backTop }), true);
	AddOutline(icon, black, silhouettePath);

	// Lighter at the top left, darker toward the near bottom corner.
	uint8_t frontStyle = AddPlacedGradient(icon, p, q.leftTop.first,
		q.leftTop.second, q.frontLight, q.nearBottom.first,
		q.nearBottom.second, q.frontDark);
	uint8_t frontPath = AddPath(icon, Place(p,
		{ q.leftTop, q.leftBottom, q.nearBottom, q.nearTop }), true);
	AddFill(icon, frontStyle, frontPath);

	// The darkest face, darkest where it meets the lit faces.
	uint8_t sideStyle = AddPlacedGradient(icon, p, q.nearTop.first,
		q.nearTop.second, q.sideDark, q.rightBottom.first,
		q.rightBottom.second, q.sideLight);
	uint8_t sidePath = AddPath(icon, Place(p,
		{ q.nearTop, q.nearBottom, q.rightBottom, q.rightTop }), true);
	AddFill(icon, sideStyle, sidePath);

	// Lighter on the left.
	uint8_t topStyle = AddPlacedGradient(icon, p, q.leftTop.first,
		q.leftTop.second, q.topLight, q.rightTop.first, q.rightTop.second,
		q.topDark);
	uint8_t topPath = AddPath(icon, Place(p,
		{ q.leftTop, q.nearTop, q.rightTop, q.backTop }), true);
	AddFill(icon, topStyle, topPath);

	uint8_t edgeStyle = AddSolid(icon, q.edge);
	uint8_t rimPath = AddPath(icon, Place(p,
		{ q.leftTop, q.nearTop, q.rightTop }), false);
	uint8_t cornerPath = AddPath(icon, Place(p,
		{ q.nearTop, q.nearBottom }), false);
	HvifShape edges(edgeStyle, { rimPath, cornerPath });
	edges.hasStroke = true;
	edges.stroke = HvifStroke{ PlacedWidth(p, 2), kHvifLineJoinMiter,
		kHvifLineCapButt, 4 };
	DetailOnly(edges, p);
	icon.shapes.push_back(edges);
}


// The HiLo "H": two square pillars of the same size, the BeOS yellow one
// at the left and further back, the BeOS blue one at the right and nearer,
// joined at mid height by a green glass crossbar that runs from the yellow
// pillar's right side into the blue pillar's front. As the author asked,
// this departs from Haiku's floor perspective (left-front edges falling 1
// per 2): the front faces are wide and nearly face the viewer, the yellow
// one level with the horizon and the blue one falling 3 per 14, so that
// each pillar opens well past a square corner; the narrow right sides
// recede up and to the right, rising 5 per 6. Only the yellow front opens:
// the back edge of its top falls 3 per 13, square to the blue pillar's
// (3 per 14), so its top face is not a parallelogram. That back edge would
// leave the canvas at the blue pillar's height, so both pillars are 42
// units tall at the front. The left edge of the yellow top rises 8 per 10,
// parallel to the blue top's (5 per 6), so the yellow front is 17 wide.
// The yellow pillar's inner foot (19, 53) and the blue pillar's inner foot
// (38, 57) lie on one floor line, which the blue pillar's front foot
// continues to its near corner (52, 60) and along which the crossbar runs.
// Verticals stay vertical.
// Where the bar passes in front of the yellow side its faces are mixed
// with the yellow, which reads as glass while every body shape stays
// opaque. In the largest renderings a pale blue disc stands behind the
// whole H. The coordinates are those of the application icon; the
// placement moves and scales them. Outlines keep their width at every
// scale.
static void
AddHiLoMotif(HvifIcon& icon, uint8_t black, const MotifPlacement& placement)
{
	const MotifPlacement& p = placement;

	// The backdrop disc, a circle of radius 28 around (32, 31), the middle
	// of the H.
	if (p.backdropLod != 0) {
		uint8_t discStyle = AddStyle(icon, HvifCircularGradient(
			27 * p.scale + p.left, 24 * p.scale + p.top, 40 * p.scale,
			{ Stop(0, 0xe4f2fa), Stop(255, 0x9fcde8) }));
		uint8_t discPath = AddCurvedPath(icon, Place(p, {
			{ { 32, 3 }, { 17, 3 }, { 47, 3 } },
			{ { 60, 31 }, { 60, 16 }, { 60, 46 } },
			{ { 32, 59 }, { 47, 59 }, { 17, 59 } },
			{ { 4, 31 }, { 4, 46 }, { 4, 16 } }
		}));
		SetLod(AddFill(icon, discStyle, discPath), p.backdropLod, 255);
	}

	// Shadows, falling to the right along the right sides' floor edges.
	uint8_t shadowStyle = AddSolid(icon, 0x000000, 120);
	uint8_t nearShadowPath = AddPath(icon, Place(p,
		{ { 52, 60 }, { 56, 60 }, { 62, 55 }, { 58, 55 } }), true);
	uint8_t farShadowPath = AddPath(icon, Place(p,
		{ { 19, 53 }, { 24, 53 }, { 30, 48 }, { 25, 48 } }), true);
	icon.shapes.push_back(HvifShape(shadowStyle,
		{ nearShadowPath, farShadowPath }));

	AddPillar(icon, black, p, Pillar{
		{ 2, 53 }, { 19, 53 }, { 25, 48 },
		{ 2, 11 }, { 19, 11 }, { 25, 6 }, { 12, 3 },
		0xf9dc72, 0xe0a82a, 0xa67812, 0xc8961e, 0xfcefb8, 0xf2d26a,
		0x7a5608 });

	// The crossbar, 12 units tall: its left end lies against the yellow
	// pillar's right side, 1 unit behind its front, it is 5 units deep,
	// its long edges fall 1 per 5 along the floor line between the feet,
	// and its right end is hidden in the blue pillar.
	uint8_t barPath = AddPath(icon, Place(p,
		{ { 20, 26 }, { 25, 22 }, { 45, 26 }, { 45, 38 }, { 40, 42 },
			{ 20, 38 } }), true);
	AddAccessoryOutline(icon, black, barPath, p);

	uint8_t barFrontStyle = AddPlacedGradient(icon, p, 20, 26, 0x74cc74, 40,
		42, 0x48a448);
	uint8_t barFrontPath = AddPath(icon, Place(p,
		{ { 20, 26 }, { 20, 38 }, { 40, 42 }, { 40, 30 } }), true);
	AddAccessoryFill(icon, barFrontStyle, barFrontPath, p);

	uint8_t barTopStyle = AddPlacedGradient(icon, p, 25, 22, 0xc4edbc, 45,
		26, 0x94d68c);
	uint8_t barTopPath = AddPath(icon, Place(p,
		{ { 20, 26 }, { 25, 22 }, { 45, 26 }, { 40, 30 } }), true);
	AddAccessoryFill(icon, barTopStyle, barTopPath, p);

	// The yellow side seen through the glass, up to the pillar's far edge.
	uint8_t glassFrontStyle = AddPlacedGradient(icon, p, 20, 26, 0x98bc46,
		25, 39, 0x7a9a30);
	uint8_t glassFrontPath = AddPath(icon, Place(p,
		{ { 20, 26 }, { 20, 38 }, { 25, 39 }, { 25, 27 } }), true);
	AddAccessoryFill(icon, glassFrontStyle, glassFrontPath, p);

	uint8_t glassTopStyle = AddSolid(icon, 0xc8d888);
	uint8_t glassTopPath = AddPath(icon, Place(p,
		{ { 20, 26 }, { 25, 22 }, { 25, 27 } }), true);
	AddAccessoryFill(icon, glassTopStyle, glassTopPath, p);

	uint8_t glassEdgeStyle = AddSolid(icon, 0x4e7a26);
	uint8_t glassEdgePath = AddPath(icon, Place(p,
		{ { 25, 22 }, { 25, 39 } }), false);
	HvifShape& glassEdge = AddStroke(icon, glassEdgeStyle, glassEdgePath,
		PlacedWidth(p, 2));
	DetailOnly(glassEdge, p);

	AddPillar(icon, black, p, Pillar{
		{ 38, 57 }, { 52, 60 }, { 58, 55 },
		{ 38, 15 }, { 52, 18 }, { 58, 13 }, { 44, 10 },
		0x5a8ce4, 0x2756b4, 0x163878, 0x2a4e9c, 0xb0ccf5, 0x7ea4ea,
		0x10285c });
}


HvifIcon
HaikuCodeIcon()
{
	HvifIcon icon;
	uint8_t black = AddSolid(icon, 0x000000);
	AddHiLoMotif(icon, black, kFullSize);
	return icon;
}


HvifIcon
HaikuCodeProjectIcon()
{
	// Haiku's document sheets lie flat on the floor: a parallelogram whose
	// near-left edge falls toward the near corner and whose near-right edge
	// rises toward the right corner, with a second sheet peeking out below
	// it (the shape of Haiku's own text, source code and Makefile icons).
	// This sheet has its far corner folded over, and the H motif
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
	// 16 pixels the two pillars alone, and never the backdrop disc.
	AddHiLoMotif(icon, black,
		MotifPlacement{ 0.5f, 2.0f, 30.0f, kHalfSizeLodSplit, kLodSplit, 0 });

	return icon;
}


} // namespace HaikuCode
