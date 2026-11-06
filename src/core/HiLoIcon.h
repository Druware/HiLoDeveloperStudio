/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef HILO_ICON_H
#define HILO_ICON_H


#include "HvifWriter.h"


namespace HiLo {


// HiLo's application icon in the Haiku icon style: the HiLo "H", a
// BeOS yellow and a BeOS blue square pillar joined by a green glass
// crossbar, with a pale blue disc behind it in the largest renderings.
HvifIcon		HiLoIcon();

// The icon of HiLo project files (.hiloproj) in the same style: a Haiku
// document sheet with a folded corner, lying on a second sheet, with the
// application icon's H at half size at its lower left.
HvifIcon		HiLoProjectIcon();


} // namespace HiLo


#endif // HILO_ICON_H
