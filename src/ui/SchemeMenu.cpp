/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "SchemeMenu.h"

#include <Catalog.h>
#include <Menu.h>
#include <MenuItem.h>
#include <new>
#include <string.h>

#include "Messages.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "SchemeMenu"


void
FillSchemeMenu(BMenu* menu, const std::vector<std::string>& names)
{
	for (int32 i = menu->CountItems() - 1; i >= 0; i--)
		delete menu->RemoveItem(i);

	if (names.empty()) {
		BMenuItem* item = new (std::nothrow) BMenuItem(
			B_TRANSLATE("No Scheme"), NULL);
		if (item != NULL) {
			item->SetEnabled(false);
			menu->AddItem(item);
		}
	}
	for (const std::string& name : names) {
		BMessage* message = new (std::nothrow) BMessage(kMsgSelectScheme);
		if (message != NULL)
			message->AddString("name", name.c_str());
		menu->AddItem(new (std::nothrow) BMenuItem(name.c_str(), message));
	}

	menu->AddSeparatorItem();
	menu->AddItem(new (std::nothrow) BMenuItem(
		B_TRANSLATE("Edit Scheme" B_UTF8_ELLIPSIS),
		new (std::nothrow) BMessage(kMsgEditScheme)));
	menu->AddItem(new (std::nothrow) BMenuItem(
		B_TRANSLATE("New Scheme" B_UTF8_ELLIPSIS),
		new (std::nothrow) BMessage(kMsgNewScheme)));
	menu->AddItem(new (std::nothrow) BMenuItem(B_TRANSLATE("Delete Scheme"),
		new (std::nothrow) BMessage(kMsgDeleteScheme)));
	MarkActiveScheme(menu, "", false);
}


void
MarkActiveScheme(BMenu* menu, const char* name, bool canDelete)
{
	bool found = false;
	for (int32 i = 0; i < menu->CountItems(); i++) {
		BMenuItem* item = menu->ItemAt(i);
		BMessage* message = item->Message();
		if (message == NULL)
			continue;

		switch (message->what) {
			case kMsgSelectScheme:
			{
				const bool active = name[0] != '\0'
					&& strcmp(message->GetString("name", ""), name) == 0;
				item->SetMarked(active);
				found = found || active;
				break;
			}
			case kMsgEditScheme:
			case kMsgNewScheme:
				item->SetEnabled(found);
				break;
			case kMsgDeleteScheme:
				item->SetEnabled(found && canDelete);
				break;
		}
	}
}
