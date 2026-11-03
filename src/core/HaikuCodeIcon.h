/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef HAIKU_CODE_ICON_H
#define HAIKU_CODE_ICON_H


#include "HvifWriter.h"


namespace HaikuCode {


// HaikuCode's application icon in the Haiku icon style: an open red toolbox
// tray holding an upright code editor window, with a steel wrench leaning
// out of it.
HvifIcon		HaikuCodeIcon();

// The icon of HaikuCode project files (.hcproj) in the same style: a Haiku
// document sheet with a folded corner, lying on a second sheet, with the
// application icon's toolbox at half size at its lower left.
HvifIcon		HaikuCodeProjectIcon();


} // namespace HaikuCode


#endif // HAIKU_CODE_ICON_H
