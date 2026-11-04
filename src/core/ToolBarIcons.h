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


// The glyphs of the icon buttons: those of the tool bar, in its order,
// then those of the debug area's button row, in its order, then those of
// the Chat navigator, then that of the Terminal tab.
enum class ToolBarIcon {
	Build,
	Run,
	Stop,
	Debug,
	Navigator,
	DebugArea,
	Inspector,
	Continue,
	Pause,
	StepOver,
	StepInto,
	StepOut,
	Clear,
	Send,
	NewConversation,
	History,
	Restart
};

static const int kToolBarIconCount = 17;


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
