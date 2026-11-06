/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef NAVIGATOR_ICONS_H
#define NAVIGATOR_ICONS_H


#include <cstdint>
#include <vector>

#include "HvifWriter.h"


namespace HiLo {


// The glyphs of the navigator pane's tabs, in the order of the navigators.
enum class NavigatorIcon {
	Project,
	SourceControl,
	Symbols,
	Find,
	Issues,
	Tests,
	Debug,
	Breakpoints,
	Chat
};

static const int kNavigatorIconCount = 9;


// The icon as an HvifIcon description, for previews and tests.
HvifIcon		NavigatorIconShapes(NavigatorIcon icon);

// The icon encoded as HVIF, ready for BIconUtils::GetVectorIcon(); empty
// when it cannot be encoded.
std::vector<uint8_t> NavigatorIconData(NavigatorIcon icon);

// A short lower-case name for previews and messages, such as "project" or
// "source-control".
const char*		NavigatorIconName(NavigatorIcon icon);


// The glyphs of the Inspector pane's tabs, in the order of its tabs, drawn
// as the navigator's are.
enum class InspectorIcon {
	File,
	History,
	QuickReference
};

static const int kInspectorIconCount = 3;


// The icon as an HvifIcon description, for previews and tests.
HvifIcon		InspectorIconShapes(InspectorIcon icon);
// The icon encoded as HVIF; empty when it cannot be encoded.
std::vector<uint8_t> InspectorIconData(InspectorIcon icon);
// "file", "history" or "quick-reference".
const char*		InspectorIconName(InspectorIcon icon);


} // namespace HiLo


#endif // NAVIGATOR_ICONS_H
