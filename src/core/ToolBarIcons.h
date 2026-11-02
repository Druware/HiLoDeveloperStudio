/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef TOOL_BAR_ICONS_H
#define TOOL_BAR_ICONS_H


#include <cstdint>
#include <vector>

#include "HvifWriter.h"


namespace HaikuCode {


// The glyphs of the tool bar's buttons, in the order of the tool bar.
enum class ToolBarIcon {
	Run,
	Stop,
	Debug,
	Navigator,
	DebugArea,
	Inspector
};

static const int kToolBarIconCount = 6;


// The icon as an HvifIcon description, for previews and tests.
HvifIcon		ToolBarIconShapes(ToolBarIcon icon);

// The icon encoded as HVIF, ready for BIconUtils::GetVectorIcon(); empty
// when it cannot be encoded.
std::vector<uint8_t> ToolBarIconData(ToolBarIcon icon);

// A short lower-case name for previews and messages, such as "run" or
// "debug-area".
const char*		ToolBarIconName(ToolBarIcon icon);


} // namespace HaikuCode


#endif // TOOL_BAR_ICONS_H
