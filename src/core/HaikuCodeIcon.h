/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef HAIKU_CODE_ICON_H
#define HAIKU_CODE_ICON_H


#include "HvifWriter.h"


namespace HaikuCode {


// HaikuCode's application icon in the Haiku icon style: the HiLo "H", a
// BeOS yellow and a BeOS blue square pillar joined by a green glass
// crossbar, with a pale blue disc behind it in the largest renderings.
HvifIcon		HaikuCodeIcon();

// The icon of HaikuCode project files (.hcproj) in the same style: a Haiku
// document sheet with a folded corner, lying on a second sheet, with the
// application icon's H at half size at its lower left.
HvifIcon		HaikuCodeProjectIcon();


} // namespace HaikuCode


#endif // HAIKU_CODE_ICON_H
