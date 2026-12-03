/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ToolBarIcons.h"

#include <cmath>
#include <cstdint>
#include <vector>

#include "NavigatorIcons.h"


namespace HiLo {


// The tool bar glyphs are drawn flat like the navigator tab glyphs: they
// are read at 16 x 16 pixels, so each is a bold silhouette with Haiku's
// black outline (the path stroked under its fill, 4 units wide at 32
// pixels and up, 6 below the level-of-detail split) and lightly graded
// fills.

// Level-of-detail split used by Haiku's own icons: byte 21 (scale 0.329)
// separates the 16 pixel rendering from the 32 pixel and larger ones.
static const uint8_t kLodSplit = 21;

static const int kOutlineWidth = 4;
static const int kSmallOutlineWidth = 6;

// The window of the three pane toggles, and the size of its panes. Left
// and top edges at 3 modulo 4 units and right and bottom edges at 1 modulo
// 4 put the outer edge of the 6 unit outline on the pixel grid at 16 x 16
// pixels; the panes end on it too and take a third of the window's inside.
static const float kWindowLeft = 3;
static const float kWindowTop = 7;
static const float kWindowRight = 61;
static const float kWindowBottom = 57;
static const float kWindowRadius = 6;
static const float kSidePaneWidth = 21;
static const float kBottomPaneHeight = 17;


enum class Pane {
	Left,
	Bottom,
	Right
};


enum class Step {
	Over,
	Into,
	Out
};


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


// Appends a corner of a rounded rectangle: the arc from the end of one edge
// to the start of the next, both given as the corner moved by the radius
// along its edge; a square corner, where both equal the corner, is a single
// point.
static void
AddCorner(HvifPath& path, HvifPoint corner, HvifPoint from, HvifPoint to)
{
	if (from == corner) {
		path.points.push_back(corner);
		path.inHandles.push_back(corner);
		path.outHandles.push_back(corner);
		return;
	}

	// The handles are 0.5523 of the radius, rounded to whole units so that
	// every coordinate stays one byte.
	const float kHandle = 0.5523f;
	HvifPoint fromHandle(
		from.first + std::round((corner.first - from.first) * kHandle),
		from.second + std::round((corner.second - from.second) * kHandle));
	HvifPoint toHandle(
		to.first + std::round((corner.first - to.first) * kHandle),
		to.second + std::round((corner.second - to.second) * kHandle));

	path.points.push_back(from);
	path.inHandles.push_back(from);
	path.outHandles.push_back(fromHandle);
	path.points.push_back(to);
	path.inHandles.push_back(toHandle);
	path.outHandles.push_back(to);
}


// A rectangle, clockwise from the top left, whose corners are rounded by
// the given radii (0 for a square corner).
static uint8_t
AddRoundedRect(HvifIcon& icon, float left, float top, float right,
	float bottom, float topLeft, float topRight, float bottomRight,
	float bottomLeft)
{
	HvifPath path;
	path.closed = true;
	AddCorner(path, { left, top }, { left, top + topLeft },
		{ left + topLeft, top });
	AddCorner(path, { right, top }, { right - topRight, top },
		{ right, top + topRight });
	AddCorner(path, { right, bottom }, { right, bottom - bottomRight },
		{ right - bottomRight, bottom });
	AddCorner(path, { left, bottom }, { left + bottomLeft, bottom },
		{ left, bottom - bottomLeft });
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
	uint8_t lineJoin, uint8_t lineCap = kHvifLineCapButt)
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


// Haiku's black outline of a filled path: the path stroked under its fill,
// so that only the outer half shows; thicker in the 16 pixel rendering.
static void
AddOutline(HvifIcon& icon, uint8_t style, uint8_t path, uint8_t lineJoin)
{
	SetLod(AddStroke(icon, style, path, kSmallOutlineWidth, lineJoin), 0,
		kLodSplit);
	SetLod(AddStroke(icon, style, path, kOutlineWidth, lineJoin), kLodSplit,
		255);
}


// The outline of a line drawn as a stroke of the given width: the same
// path stroked wider underneath, round so that it follows round caps.
static void
AddLineOutline(HvifIcon& icon, uint8_t style, uint8_t path, int width,
	uint8_t lineCap)
{
	SetLod(AddStroke(icon, style, path, width + kSmallOutlineWidth,
		kHvifLineJoinRound, lineCap), 0, kLodSplit);
	SetLod(AddStroke(icon, style, path, width + kOutlineWidth,
		kHvifLineJoinRound, lineCap), kLodSplit, 255);
}


// Run: a solid green triangle pointing right, as on Haiku's media
// controls.
static HvifIcon
RunIcon()
{
	HvifIcon icon;
	uint8_t black = AddSolid(icon, 0x000000);

	uint8_t trianglePath = AddPath(icon,
		{ { 11, 7 }, { 55, 32 }, { 11, 57 } }, true);
	AddOutline(icon, black, trianglePath, kHvifLineJoinRound);
	uint8_t triangleStyle = AddGradient(icon, 0, 7, 0x8ee67a, 0, 57,
		0x2c9a24);
	AddFill(icon, triangleStyle, trianglePath);

	return icon;
}


// Stop: a solid red-orange square.
static HvifIcon
StopIcon()
{
	HvifIcon icon;
	uint8_t black = AddSolid(icon, 0x000000);

	uint8_t squarePath = AddPath(icon,
		{ { 11, 11 }, { 53, 11 }, { 53, 53 }, { 11, 53 } }, true);
	AddOutline(icon, black, squarePath, kHvifLineJoinMiter);
	uint8_t squareStyle = AddGradient(icon, 0, 11, 0xff8a5c, 0, 53,
		0xd8400e);
	AddFill(icon, squareStyle, squarePath);

	return icon;
}


// Build: a hammer tilted to the right, a wooden handle with a round end
// under a steel head, like Xcode's.
static HvifIcon
BuildIcon()
{
	HvifIcon icon;
	uint8_t black = AddSolid(icon, 0x000000);
	const int kHandleWidth = 8;

	uint8_t handlePath = AddPath(icon, { { 37, 27 }, { 11, 53 } }, false);
	AddLineOutline(icon, black, handlePath, kHandleWidth,
		kHvifLineCapRound);
	uint8_t handleStyle = AddGradient(icon, 0, 27, 0xe8b070, 0, 57,
		0x9a5a24);
	AddStroke(icon, handleStyle, handlePath, kHandleWidth,
		kHvifLineJoinRound, kHvifLineCapRound);

	uint8_t headPath = AddPath(icon,
		{ { 32, 6 }, { 58, 32 }, { 48, 42 }, { 22, 16 } }, true);
	AddOutline(icon, black, headPath, kHvifLineJoinMiter);
	uint8_t headStyle = AddGradient(icon, 0, 6, 0xe4e8ee, 0, 42,
		0x5c6672);
	AddFill(icon, headStyle, headPath);

	return icon;
}


// The pane toggles: a light window with rounded corners whose left, bottom
// or right pane is filled dark, like Xcode's.
static HvifIcon
PaneIcon(Pane pane)
{
	HvifIcon icon;
	uint8_t black = AddSolid(icon, 0x000000);
	const float r = kWindowRadius;

	uint8_t windowPath = AddRoundedRect(icon, kWindowLeft, kWindowTop,
		kWindowRight, kWindowBottom, r, r, r, r);
	AddOutline(icon, black, windowPath, kHvifLineJoinRound);
	uint8_t windowStyle = AddGradient(icon, 0, kWindowTop, 0xffffff, 0,
		kWindowBottom, 0xd4d9e0);
	AddFill(icon, windowStyle, windowPath);

	uint8_t panePath;
	switch (pane) {
		case Pane::Left:
			panePath = AddRoundedRect(icon, kWindowLeft, kWindowTop,
				kWindowLeft + kSidePaneWidth, kWindowBottom, r, 0, 0, r);
			break;
		case Pane::Bottom:
			panePath = AddRoundedRect(icon, kWindowLeft,
				kWindowBottom - kBottomPaneHeight, kWindowRight,
				kWindowBottom, 0, 0, r, r);
			break;
		case Pane::Right:
		default:
			panePath = AddRoundedRect(icon, kWindowRight - kSidePaneWidth,
				kWindowTop, kWindowRight, kWindowBottom, 0, r, r, 0);
			break;
	}
	uint8_t paneStyle = AddGradient(icon, 0, kWindowTop, 0x6a7c98, 0,
		kWindowBottom, 0x34435c);
	AddFill(icon, paneStyle, panePath);

	return icon;
}


// Continue: Run's green triangle behind a bar, the media controls' "skip
// on" in Xcode's form, for resuming a paused program.
static HvifIcon
ContinueIcon()
{
	HvifIcon icon;
	uint8_t black = AddSolid(icon, 0x000000);

	uint8_t barPath = AddPath(icon,
		{ { 7, 7 }, { 17, 7 }, { 17, 57 }, { 7, 57 } }, true);
	uint8_t trianglePath = AddPath(icon,
		{ { 23, 7 }, { 59, 32 }, { 23, 57 } }, true);
	AddOutline(icon, black, barPath, kHvifLineJoinMiter);
	AddOutline(icon, black, trianglePath, kHvifLineJoinRound);

	uint8_t greenStyle = AddGradient(icon, 0, 7, 0x8ee67a, 0, 57,
		0x2c9a24);
	AddFill(icon, greenStyle, barPath);
	AddFill(icon, greenStyle, trianglePath);

	return icon;
}


// Pause: two upright bars in neutral grey, the media controls' pause.
static HvifIcon
PauseIcon()
{
	HvifIcon icon;
	uint8_t black = AddSolid(icon, 0x000000);

	uint8_t leftPath = AddPath(icon,
		{ { 11, 11 }, { 25, 11 }, { 25, 53 }, { 11, 53 } }, true);
	uint8_t rightPath = AddPath(icon,
		{ { 39, 11 }, { 53, 11 }, { 53, 53 }, { 39, 53 } }, true);
	AddOutline(icon, black, leftPath, kHvifLineJoinMiter);
	AddOutline(icon, black, rightPath, kHvifLineJoinMiter);

	uint8_t barStyle = AddGradient(icon, 0, 11, 0xe4e4e4, 0, 53,
		0x8a8a8a);
	AddFill(icon, barStyle, leftPath);
	AddFill(icon, barStyle, rightPath);

	return icon;
}


// The steps, as in Xcode: a blue-grey arrow and a dark grey dot for the
// current line; Step Over arcs over the dot, Step Into points down into
// it and Step Out points up away from it. The straight arrows are one
// outlined polygon; Step Over's arc is a stroke with a round tail, ending
// under its arrow head.
static HvifIcon
StepIcon(Step step)
{
	HvifIcon icon;
	uint8_t black = AddSolid(icon, 0x000000);
	const int kShaftWidth = 8;

	uint8_t dotPath = AddCircle(icon, 32, 54, 6);
	AddOutline(icon, black, dotPath, kHvifLineJoinRound);

	uint8_t arcPath = 0;
	uint8_t arrowPath;
	switch (step) {
		case Step::Over:
			arcPath = AddCurvedPath(icon, {
				{ { 10, 44 }, { 10, 44 }, { 10, 8 } },
				{ { 50, 30 }, { 50, 10 }, { 50, 30 } }
			}, false);
			arrowPath = AddPath(icon,
				{ { 37, 27 }, { 63, 27 }, { 50, 42 } }, true);
			AddLineOutline(icon, black, arcPath, kShaftWidth,
				kHvifLineCapRound);
			break;
		case Step::Into:
			arrowPath = AddPath(icon,
				{ { 27, 3 }, { 37, 3 }, { 37, 19 }, { 49, 19 }, { 32, 36 },
					{ 15, 19 }, { 27, 19 } }, true);
			break;
		case Step::Out:
		default:
			arrowPath = AddPath(icon,
				{ { 32, 3 }, { 49, 21 }, { 37, 21 }, { 37, 37 }, { 27, 37 },
					{ 27, 21 }, { 15, 21 } }, true);
			break;
	}
	AddOutline(icon, black, arrowPath, kHvifLineJoinMiter);

	uint8_t dotStyle = AddGradient(icon, 0, 48, 0x8a8a8a, 0, 60, 0x3a3a3a);
	AddFill(icon, dotStyle, dotPath);

	uint8_t arrowStyle = AddGradient(icon, 0, 4, 0x9fb2d0, 0, 42,
		0x52668a);
	if (step == Step::Over) {
		AddStroke(icon, arrowStyle, arcPath, kShaftWidth,
			kHvifLineJoinRound, kHvifLineCapRound);
	}
	AddFill(icon, arrowStyle, arrowPath);

	return icon;
}


// Clear: a grey disc with a white cross, the clear button of a search
// field.
static HvifIcon
ClearIcon()
{
	HvifIcon icon;
	uint8_t black = AddSolid(icon, 0x000000);

	uint8_t discPath = AddCircle(icon, 32, 32, 27);
	AddOutline(icon, black, discPath, kHvifLineJoinRound);
	uint8_t discStyle = AddGradient(icon, 0, 5, 0xc4c4c4, 0, 59, 0x6a6a6a);
	AddFill(icon, discStyle, discPath);

	// Bolder in the 16 pixel rendering, as the tests' check mark.
	uint8_t white = AddSolid(icon, 0xffffff);
	uint8_t crossPath = AddPath(icon, { { 21, 21 }, { 43, 43 } }, false);
	uint8_t otherPath = AddPath(icon, { { 43, 21 }, { 21, 43 } }, false);
	const uint8_t kStrokes[] = { crossPath, otherPath };
	for (uint8_t path : kStrokes) {
		SetLod(AddStroke(icon, white, path, 9, kHvifLineJoinRound,
			kHvifLineCapRound), 0, kLodSplit);
		SetLod(AddStroke(icon, white, path, 7, kHvifLineJoinRound,
			kHvifLineCapRound), kLodSplit, 255);
	}

	return icon;
}


// Send: a blue disc with a white arrow pointing up, as chat fields have.
static HvifIcon
SendIcon()
{
	HvifIcon icon;
	uint8_t black = AddSolid(icon, 0x000000);

	uint8_t discPath = AddCircle(icon, 32, 32, 27);
	AddOutline(icon, black, discPath, kHvifLineJoinRound);
	uint8_t discStyle = AddGradient(icon, 0, 5, 0x7ab4ff, 0, 59, 0x1f5fc8);
	AddFill(icon, discStyle, discPath);

	uint8_t white = AddSolid(icon, 0xffffff);
	uint8_t arrowPath = AddPath(icon,
		{ { 32, 13 }, { 49, 31 }, { 38, 31 }, { 38, 51 }, { 26, 51 },
			{ 26, 31 }, { 15, 31 } }, true);
	AddFill(icon, white, arrowPath);

	return icon;
}


// New Conversation: a light speech bubble with a green plus.
static HvifIcon
NewConversationIcon()
{
	HvifIcon icon;
	uint8_t black = AddSolid(icon, 0x000000);

	uint8_t bubblePath = AddRoundedRect(icon, 5, 7, 59, 45, 9, 9, 9, 9);
	uint8_t tailPath = AddPath(icon,
		{ { 15, 41 }, { 13, 57 }, { 29, 41 } }, true);
	AddOutline(icon, black, tailPath, kHvifLineJoinRound);
	AddOutline(icon, black, bubblePath, kHvifLineJoinRound);
	uint8_t bubbleStyle = AddGradient(icon, 0, 7, 0xffffff, 0, 57,
		0xd4d9e0);
	AddFill(icon, bubbleStyle, tailPath);
	AddFill(icon, bubbleStyle, bubblePath);

	// Bolder in the 16 pixel rendering, as Clear's cross.
	uint8_t green = AddSolid(icon, 0x2c9a24);
	uint8_t upright = AddPath(icon, { { 32, 15 }, { 32, 37 } }, false);
	uint8_t across = AddPath(icon, { { 21, 26 }, { 43, 26 } }, false);
	const uint8_t kStrokes[] = { upright, across };
	for (uint8_t path : kStrokes) {
		SetLod(AddStroke(icon, green, path, 9, kHvifLineJoinRound,
			kHvifLineCapRound), 0, kLodSplit);
		SetLod(AddStroke(icon, green, path, 7, kHvifLineJoinRound,
			kHvifLineCapRound), kLodSplit, 255);
	}

	return icon;
}


// History: a clock face with its hands, for the saved conversations.
static HvifIcon
HistoryIcon()
{
	HvifIcon icon;
	uint8_t black = AddSolid(icon, 0x000000);

	uint8_t facePath = AddCircle(icon, 32, 32, 27);
	AddOutline(icon, black, facePath, kHvifLineJoinRound);
	uint8_t faceStyle = AddGradient(icon, 0, 5, 0xffffff, 0, 59, 0xc8ced8);
	AddFill(icon, faceStyle, facePath);

	uint8_t hands = AddSolid(icon, 0x34435c);
	uint8_t handsPath = AddPath(icon, { { 32, 14 }, { 32, 32 }, { 45, 41 } },
		false);
	SetLod(AddStroke(icon, hands, handsPath, 8, kHvifLineJoinRound,
		kHvifLineCapRound), 0, kLodSplit);
	SetLod(AddStroke(icon, hands, handsPath, 6, kHvifLineJoinRound,
		kHvifLineCapRound), kLodSplit, 255);

	return icon;
}


// Compact: New Conversation's light speech bubble with two dark chevrons
// that point at each other, pressing the conversation together.
static HvifIcon
CompactIcon()
{
	HvifIcon icon;
	uint8_t black = AddSolid(icon, 0x000000);

	uint8_t bubblePath = AddRoundedRect(icon, 5, 7, 59, 45, 9, 9, 9, 9);
	uint8_t tailPath = AddPath(icon,
		{ { 15, 41 }, { 13, 57 }, { 29, 41 } }, true);
	AddOutline(icon, black, tailPath, kHvifLineJoinRound);
	AddOutline(icon, black, bubblePath, kHvifLineJoinRound);
	uint8_t bubbleStyle = AddGradient(icon, 0, 7, 0xffffff, 0, 57,
		0xd4d9e0);
	AddFill(icon, bubbleStyle, tailPath);
	AddFill(icon, bubbleStyle, bubblePath);

	// Bolder in the 16 pixel rendering, as History's hands.
	uint8_t chevrons = AddSolid(icon, 0x34435c);
	uint8_t topPath = AddPath(icon, { { 21, 14 }, { 32, 22 }, { 43, 14 } },
		false);
	uint8_t bottomPath = AddPath(icon,
		{ { 21, 38 }, { 32, 30 }, { 43, 38 } }, false);
	const uint8_t kStrokes[] = { topPath, bottomPath };
	for (uint8_t path : kStrokes) {
		SetLod(AddStroke(icon, chevrons, path, 8, kHvifLineJoinRound,
			kHvifLineCapRound), 0, kLodSplit);
		SetLod(AddStroke(icon, chevrons, path, 6, kHvifLineJoinRound,
			kHvifLineCapRound), kLodSplit, 255);
	}

	return icon;
}


// Restart: a green arrow going round three quarters of a circle, from the
// right counterclockwise to its head at the top, which points on into the
// gap: start again.
static HvifIcon
RestartIcon()
{
	HvifIcon icon;
	uint8_t black = AddSolid(icon, 0x000000);
	const int kShaftWidth = 8;

	// The quarter arcs of a circle of radius 20 around (32, 33), handles
	// rounded as AddCircle() does.
	uint8_t arcPath = AddCurvedPath(icon, {
		{ { 32, 13 }, { 32, 13 }, { 21, 13 } },
		{ { 12, 33 }, { 12, 22 }, { 12, 44 } },
		{ { 32, 53 }, { 21, 53 }, { 43, 53 } },
		{ { 52, 33 }, { 52, 44 }, { 52, 33 } }
	}, false);
	uint8_t arrowPath = AddPath(icon,
		{ { 29, 3 }, { 45, 13 }, { 29, 23 } }, true);
	AddLineOutline(icon, black, arcPath, kShaftWidth, kHvifLineCapRound);
	AddOutline(icon, black, arrowPath, kHvifLineJoinMiter);

	uint8_t greenStyle = AddGradient(icon, 0, 3, 0x8ee67a, 0, 57,
		0x2c9a24);
	AddStroke(icon, greenStyle, arcPath, kShaftWidth, kHvifLineJoinRound,
		kHvifLineCapRound);
	AddFill(icon, greenStyle, arrowPath);

	return icon;
}


HvifIcon
ToolBarIconShapes(ToolBarIcon icon)
{
	switch (icon) {
		case ToolBarIcon::Build:
			return BuildIcon();
		case ToolBarIcon::Run:
			return RunIcon();
		case ToolBarIcon::Stop:
			return StopIcon();
		case ToolBarIcon::Debug:
			return NavigatorIconShapes(NavigatorIcon::Debug);
		case ToolBarIcon::Navigator:
			return PaneIcon(Pane::Left);
		case ToolBarIcon::DebugArea:
			return PaneIcon(Pane::Bottom);
		case ToolBarIcon::Inspector:
			return PaneIcon(Pane::Right);
		case ToolBarIcon::Continue:
			return ContinueIcon();
		case ToolBarIcon::Pause:
			return PauseIcon();
		case ToolBarIcon::StepOver:
			return StepIcon(Step::Over);
		case ToolBarIcon::StepInto:
			return StepIcon(Step::Into);
		case ToolBarIcon::StepOut:
			return StepIcon(Step::Out);
		case ToolBarIcon::Clear:
			return ClearIcon();
		case ToolBarIcon::Send:
			return SendIcon();
		case ToolBarIcon::NewConversation:
			return NewConversationIcon();
		case ToolBarIcon::History:
			return HistoryIcon();
		case ToolBarIcon::Compact:
			return CompactIcon();
		case ToolBarIcon::Restart:
			return RestartIcon();
	}
	return HvifIcon();
}


std::vector<uint8_t>
ToolBarIconData(ToolBarIcon icon)
{
	HvifIcon shapes = ToolBarIconShapes(icon);
	if (shapes.shapes.empty())
		return std::vector<uint8_t>();
	return EncodeHvif(shapes);
}


const char*
ToolBarIconName(ToolBarIcon icon)
{
	switch (icon) {
		case ToolBarIcon::Build:
			return "build";
		case ToolBarIcon::Run:
			return "run";
		case ToolBarIcon::Stop:
			return "stop";
		case ToolBarIcon::Debug:
			return "debug";
		case ToolBarIcon::Navigator:
			return "navigator";
		case ToolBarIcon::DebugArea:
			return "debug-area";
		case ToolBarIcon::Inspector:
			return "inspector";
		case ToolBarIcon::Continue:
			return "continue";
		case ToolBarIcon::Pause:
			return "pause";
		case ToolBarIcon::StepOver:
			return "step-over";
		case ToolBarIcon::StepInto:
			return "step-into";
		case ToolBarIcon::StepOut:
			return "step-out";
		case ToolBarIcon::Clear:
			return "clear";
		case ToolBarIcon::Send:
			return "send";
		case ToolBarIcon::NewConversation:
			return "new-conversation";
		case ToolBarIcon::History:
			return "history";
		case ToolBarIcon::Compact:
			return "compact";
		case ToolBarIcon::Restart:
			return "restart";
	}
	return "";
}


} // namespace HiLo
