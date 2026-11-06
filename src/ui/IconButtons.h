/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef ICON_BUTTONS_H
#define ICON_BUTTONS_H


#include <SupportDefs.h>

#include <cstdint>
#include <vector>


class BButton;


// The icon-only buttons of the tool bar and the debug area's button row.

// The height of an icon button (a BSize height, one less than the
// pixels): the preferred height of a BMenuField, so that the buttons are
// as tall as the tool bar's scheme field. B_SIZE_UNSET when out of
// memory, which gives labelled buttons of their preferred height.
float			IconButtonHeight();

// The side of a button icon in pixels: 16 at the default 12 point font,
// as on the navigator's tabs, but no more than fits inside the frame and
// background insets of a button of the given height.
float			IconButtonIconSize(float buttonHeight);

// An icon-only button, square at the given height, showing the HVIF icon
// with the label as its tool tip; it shows the label instead when the
// icon cannot be rendered. Returns NULL when out of memory.
BButton*		NewIconButton(const char* name,
					const std::vector<uint8_t>& iconData, const char* label,
					uint32 what, float height);

// Gives an icon button of the given height another icon and tool tip, as
// for a button that toggles between two actions; a button that shows its
// label, as its icon could not be rendered, gets the label instead.
void			SetButtonIcon(BButton* button,
					const std::vector<uint8_t>& iconData, const char* label,
					float height);


#endif	// ICON_BUTTONS_H
