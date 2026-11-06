/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef HVIF_WRITER_H
#define HVIF_WRITER_H


#include <cstdint>
#include <string>
#include <utility>
#include <vector>


namespace HiLo {


// A writer for the subset of the Haiku Vector Icon Format (HVIF, "flat
// icon") that application icons need: solid colour and linear or circular
// gradient styles, straight or cubic Bezier paths, and shapes with an
// optional stroke, level-of-detail range and translation. Coordinates are
// on the 64x64 icon canvas, y pointing down.


typedef std::pair<float, float> HvifPoint;


enum {
	kHvifGradientLinear = 0,
	kHvifGradientCircular = 1
};


struct HvifGradientStop {
	uint8_t			offset;
		// 0 at the start of the gradient, 255 at its end
	uint8_t			r;
	uint8_t			g;
	uint8_t			b;
	uint8_t			a;
};


struct HvifStyle {
					HvifStyle();
					HvifStyle(uint8_t red, uint8_t green, uint8_t blue,
						uint8_t alpha = 255);

	// The solid colour, used when gradient is false.
	uint8_t			r;
	uint8_t			g;
	uint8_t			b;
	uint8_t			a;

	bool			gradient;
	uint8_t			gradientType;
	float			matrix[6];
		// Maps gradient space to icon space: x' = m0 x + m2 y + m4,
		// y' = m1 x + m3 y + m5. A linear gradient runs from x = -64 to
		// x = 64 in gradient space, a circular one from the origin to
		// radius 64.
	std::vector<HvifGradientStop> stops;
};


// A linear gradient that is at its first stop at (x0, y0) and at its last
// stop at (x1, y1); the two points must differ.
HvifStyle		HvifLinearGradient(float x0, float y0, float x1, float y1,
					const std::vector<HvifGradientStop>& stops);

// A circular gradient around (centerX, centerY) that reaches its last stop
// at the given radius.
HvifStyle		HvifCircularGradient(float centerX, float centerY,
					float radius, const std::vector<HvifGradientStop>& stops);


struct HvifPath {
					HvifPath();
					HvifPath(const std::vector<HvifPoint>& pathPoints,
						bool isClosed);

	std::vector<HvifPoint> points;
	bool			closed;

	// Bezier control handles: both empty, so that every segment is a
	// straight line, or one entry per point. The segment from point A to
	// point B is the cubic curve A, A's out handle, B's in handle, B; a
	// corner point has both handles equal to the point.
	std::vector<HvifPoint> inHandles;
	std::vector<HvifPoint> outHandles;
};


enum {
	kHvifLineJoinMiter = 0,
	kHvifLineJoinRound = 2,
	kHvifLineJoinBevel = 3
};

enum {
	kHvifLineCapButt = 0,
	kHvifLineCapSquare = 1,
	kHvifLineCapRound = 2
};


struct HvifStroke {
	int				width;
		// whole icon units, 1 to 127
	uint8_t			lineJoin;
	uint8_t			lineCap;
	uint8_t			miterLimit;
};


struct HvifShape {
					HvifShape();
					HvifShape(uint8_t styleIndex,
						const std::vector<uint8_t>& pathIndices);

	uint8_t			style;
	std::vector<uint8_t> paths;

	// When set, the paths are stroked instead of filled.
	bool			hasStroke;
	HvifStroke		stroke;

	// When set, the shape is drawn only at render scales from
	// minLod / 63.75 to maxLod / 63.75 (255 meaning no upper limit); the
	// scale is the bitmap width divided by 64.
	bool			hasLod;
	uint8_t			minLod;
	uint8_t			maxLod;

	bool			hasTranslation;
	float			translateX;
	float			translateY;
};


struct HvifIcon {
	std::vector<HvifStyle> styles;
	std::vector<HvifPath> paths;
	std::vector<HvifShape> shapes;
};


// Returns the encoded icon, or an empty vector when the icon cannot be
// encoded: more than 255 styles, paths, shapes, points per path, paths per
// shape or gradient stops; a gradient without stops or of another type than
// linear or circular; a path with fewer than 2 points or with handle lists
// that do not match its points; a stroke that HVIF cannot store; or a shape
// referring to a style or path that does not exist.
std::vector<uint8_t> EncodeHvif(const HvifIcon& icon);

// Appends the HVIF encoding of one coordinate, as Icon-O-Matic does.
void			AppendHvifCoordinate(std::vector<uint8_t>& bytes,
					float coordinate);

// Appends the HVIF 24-bit float encoding of the value (1 sign, 6 exponent
// and 17 mantissa bits, most significant byte first), as Icon-O-Matic does:
// values whose magnitude is below 2^-32 or at least 2^32 become zero.
void			AppendHvifFloat24(std::vector<uint8_t>& bytes, float value);

// Formats the bytes as an rdef "resource vector_icon { ... };" block with
// at most 64 hex digits per $"..." line.
std::string		HvifToRdefResource(const std::vector<uint8_t>& bytes);

// Formats the bytes as an rdef "resource(<id>, "<name>") #'VICN' array
// { ... };" block, the form for a vector icon that is found by its name,
// such as the "BEOS:<type>" icon an application supplies for a file type.
std::string		HvifToRdefResource(const std::vector<uint8_t>& bytes,
					int32_t id, const std::string& name);


} // namespace HiLo


#endif // HVIF_WRITER_H
