/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "IconButtons.h"

#include <Bitmap.h>
#include <Button.h>
#include <ControlLook.h>
#include <Font.h>
#include <IconUtils.h>
#include <MenuField.h>
#include <PopUpMenu.h>
#include <algorithm>
#include <math.h>
#include <new>


// Returns NULL when the icon cannot be rendered.
static BBitmap*
CreateIcon(const std::vector<uint8_t>& data, float size)
{
	if (data.empty())
		return NULL;

	BBitmap* bitmap = new (std::nothrow) BBitmap(BRect(0, 0, size - 1,
		size - 1), B_RGBA32);
	if (bitmap == NULL)
		return NULL;

	if (bitmap->InitCheck() != B_OK
		|| BIconUtils::GetVectorIcon(data.data(), data.size(), bitmap)
			!= B_OK) {
		delete bitmap;
		return NULL;
	}
	return bitmap;
}


float
IconButtonHeight()
{
	// A BMenuField's preferred height only depends on its fonts and the
	// control look, not on its menu's items or on a window, so a temporary
	// field gives the tool bar's height; it is asked once.
	static float sHeight = -1;
	if (sHeight >= 0)
		return sHeight;

	BPopUpMenu* menu = new (std::nothrow) BPopUpMenu("height");
	BMenuField* field = menu != NULL
		? new (std::nothrow) BMenuField("height", NULL, menu) : NULL;
	if (field == NULL) {
		delete menu;
		return B_SIZE_UNSET;
	}

	sHeight = field->PreferredSize().height;
	// The field owns and deletes the menu.
	delete field;
	return sHeight;
}


float
IconButtonIconSize(float buttonHeight)
{
	float left, top, right, bottom;
	be_control_look->GetInsets(BControlLook::B_BUTTON_FRAME,
		BControlLook::B_BUTTON_BACKGROUND, 0, left, top, right, bottom);
	return std::min(ceilf(be_plain_font->Size() * 4.0f / 3.0f),
		buttonHeight + 1 - top - bottom);
}


BButton*
NewIconButton(const char* name, const std::vector<uint8_t>& iconData,
	const char* label, uint32 what, float height)
{
	BButton* button = new (std::nothrow) BButton(name, NULL,
		new (std::nothrow) BMessage(what));
	if (button == NULL)
		return NULL;

	BBitmap* bitmap = height >= 0
		? CreateIcon(iconData, IconButtonIconSize(height)) : NULL;
	if (bitmap != NULL && button->SetIcon(bitmap) == B_OK)
		button->SetExplicitSize(BSize(height, height));
	else {
		button->SetLabel(label);
		button->SetExplicitSize(BSize(B_SIZE_UNSET, height));
	}
	// SetIcon() keeps a copy.
	delete bitmap;

	button->SetToolTip(label);
	return button;
}


void
SetButtonIcon(BButton* button, const std::vector<uint8_t>& iconData,
	const char* label, float height)
{
	if (button == NULL)
		return;

	button->SetToolTip(label);
	if (button->Label() != NULL && button->Label()[0] != '\0') {
		button->SetLabel(label);
		return;
	}
	BBitmap* bitmap = height >= 0
		? CreateIcon(iconData, IconButtonIconSize(height)) : NULL;
	if (bitmap != NULL)
		button->SetIcon(bitmap);
	// SetIcon() keeps a copy.
	delete bitmap;
}
