/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef SCHEME_MENU_H
#define SCHEME_MENU_H


#include <string>
#include <vector>


class BMenu;


// The scheme selector, as the tool bar's pop-up and Product > Scheme show
// it: one item per available scheme (kMsgSelectScheme with its "name"),
// stored and default ones alike, then a separator and Edit Scheme..., New
// Scheme... and Delete Scheme. Neither menu is in radio mode, so that
// choosing a command marks nothing and leaves a pop-up's label alone:
// MarkActiveScheme() marks the active scheme and enables the commands.
// Without schemes the menu holds a disabled "No Scheme" item instead.
void			FillSchemeMenu(BMenu* menu,
					const std::vector<std::string>& names);

// Marks the item of the scheme named name, and only that one. Edit and New
// are enabled when there is an active scheme, Delete when it is a stored
// one (canDelete).
void			MarkActiveScheme(BMenu* menu, const char* name,
					bool canDelete);


#endif	// SCHEME_MENU_H
