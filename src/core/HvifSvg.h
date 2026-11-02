/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef HVIF_SVG_H
#define HVIF_SVG_H


#include <string>

#include "HvifWriter.h"


namespace HaikuCode {


// Returns HaikuCode's icon document for the icon as a standalone SVG file
// (XML declaration, MIT licence comment, title "HaikuCode", a 64x64
// viewBox shown at 512x512) holding the shapes that Haiku draws at the
// given render scale: the bitmap width divided by 64, so 1.0 is the full
// detail variant and 0.25 the 16 pixel one.
//
// The SVG reproduces Haiku's pixels rather than the raw HVIF values:
// every colour goes through the 8-bit gamma 2.2 round trip of Haiku's icon
// renderer, and each gradient segment is sampled from the 256-entry
// colour table that Haiku builds with its eased ("smooth") interpolation,
// as 8 linear SVG segments. Translucent colours keep their alpha, which is
// how the icon composites onto a window; inside the icon, Haiku blends
// them and the anti-aliased edges in linear light, which SVG does not.
//
// Returns an empty string when EncodeHvif() cannot encode the icon.
std::string		HvifIconToSvg(const HvifIcon& icon, float scale);


} // namespace HaikuCode


#endif // HVIF_SVG_H
