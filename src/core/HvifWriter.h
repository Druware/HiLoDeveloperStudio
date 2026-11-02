/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef HVIF_WRITER_H
#define HVIF_WRITER_H


#include <cstdint>
#include <string>
#include <utility>
#include <vector>


namespace HaikuCode {


// A minimal writer for the Haiku Vector Icon Format (HVIF, "flat icon"),
// limited to solid colour styles and straight-line paths. Coordinates are
// on the 64x64 icon canvas.


struct HvifStyle {
	uint8_t			r;
	uint8_t			g;
	uint8_t			b;
	uint8_t			a;
};


struct HvifPath {
	std::vector<std::pair<float, float>> points;
	bool			closed;
};


struct HvifShape {
	uint8_t			style;
	std::vector<uint8_t> paths;
};


struct HvifIcon {
	std::vector<HvifStyle> styles;
	std::vector<HvifPath> paths;
	std::vector<HvifShape> shapes;
};


// Returns the encoded icon, or an empty vector when the icon cannot be
// encoded: more than 255 styles, paths, shapes, points per path or paths per
// shape, or a shape referring to a style or path that does not exist.
std::vector<uint8_t> EncodeHvif(const HvifIcon& icon);

// Appends the HVIF encoding of one coordinate, as Icon-O-Matic does.
void			AppendHvifCoordinate(std::vector<uint8_t>& bytes,
					float coordinate);

// Formats the bytes as an rdef "resource vector_icon { ... };" block with
// at most 64 hex digits per $"..." line.
std::string		HvifToRdefResource(const std::vector<uint8_t>& bytes);


} // namespace HaikuCode


#endif // HVIF_WRITER_H
