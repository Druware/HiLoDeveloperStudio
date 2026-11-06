/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "FileIcons.h"

#include <Bitmap.h>
#include <ControlLook.h>
#include <Entry.h>
#include <Font.h>
#include <InterfaceDefs.h>
#include <Mime.h>
#include <Node.h>
#include <NodeInfo.h>
#include <View.h>
#include <map>
#include <math.h>
#include <new>
#include <string>


static const char* const kFolderMimeType = "application/x-vnd.Be-directory";


// The icon of each MIME type rendered so far, NULL for a type without one.
static std::map<std::string, BBitmap*> sIcons;


// The vector icons are rendered at the size of the bitmap; the size passed
// along must match it, as B_MINI_ICON does at 16 pixels.
static icon_size
IconSizeConstant()
{
	return static_cast<icon_size>(static_cast<int32>(FileIcons::IconSize()));
}


static BBitmap*
NewIconBitmap()
{
	const float size = FileIcons::IconSize();
	BBitmap* bitmap = new (std::nothrow) BBitmap(BRect(0, 0, size - 1,
		size - 1), B_RGBA32);
	if (bitmap != NULL && bitmap->InitCheck() != B_OK) {
		delete bitmap;
		return NULL;
	}
	return bitmap;
}


// The icon of a MIME type as Tracker finds it for a file of that type: the
// type's own, the one its preferred application gives it, or the
// supertype's.
static status_t
GetTypeIcon(const char* type, BBitmap* icon)
{
	const icon_size which = IconSizeConstant();
	BMimeType mimeType(type);
	if (mimeType.InitCheck() != B_OK)
		return B_BAD_VALUE;
	if (mimeType.GetIcon(icon, which) == B_OK)
		return B_OK;

	char signature[B_MIME_TYPE_LENGTH];
	if (mimeType.GetPreferredApp(signature) == B_OK) {
		BMimeType application(signature);
		if (application.GetIconForType(type, icon, which) == B_OK)
			return B_OK;
	}

	BMimeType supertype;
	if (mimeType.GetSupertype(&supertype) == B_OK
		&& supertype.GetIcon(icon, which) == B_OK) {
		return B_OK;
	}
	return B_ERROR;
}


// Renders the icon of a type on its first use. For a file with the type
// set, nodeInfo gives Tracker's icon for the file; otherwise the type's
// icon is used.
static const BBitmap*
CachedIcon(const char* type, const BNodeInfo* nodeInfo)
{
	std::map<std::string, BBitmap*>::const_iterator found = sIcons.find(type);
	if (found != sIcons.end())
		return found->second;

	BBitmap* icon = NewIconBitmap();
	if (icon != NULL) {
		const status_t status = nodeInfo != NULL
			? nodeInfo->GetTrackerIcon(icon, IconSizeConstant())
			: GetTypeIcon(type, icon);
		if (status != B_OK) {
			delete icon;
			icon = NULL;
		}
	}
	sIcons[type] = icon;
	return icon;
}


IconStringItem::IconStringItem(const char* label, const BBitmap* icon)
	:
	BStringItem(label),
	fIcon(icon),
	fTextBaseline(0)
{
}


// Takes effect when the item is next drawn.
void
IconStringItem::SetIcon(const BBitmap* icon)
{
	fIcon = icon;
}


// As BStringItem::DrawItem(), with the icon between the left edge and the
// label. BListView::DrawItem() has set the text colour.
void
IconStringItem::DrawItem(BView* owner, BRect frame, bool complete)
{
	if (Text() == NULL)
		return;

	const rgb_color lowColor = owner->LowColor();
	if (IsSelected() || complete) {
		const rgb_color color = IsSelected()
			? ui_color(B_LIST_SELECTED_BACKGROUND_COLOR) : owner->ViewColor();
		owner->SetLowColor(color);
		owner->FillRect(frame, B_SOLID_LOW);
	} else
		owner->SetLowColor(owner->ViewColor());

	const float spacing = be_control_look->DefaultLabelSpacing();
	const float iconLeft = frame.left + spacing;
	if (fIcon != NULL) {
		const BPoint where(iconLeft, floorf((frame.top + frame.bottom
			- fIcon->Bounds().Height()) / 2.0f));

		const drawing_mode mode = owner->DrawingMode();
		source_alpha alpha;
		alpha_function function;
		owner->GetBlendingMode(&alpha, &function);

		owner->SetDrawingMode(B_OP_ALPHA);
		owner->SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
		owner->DrawBitmap(fIcon, where);

		owner->SetBlendingMode(alpha, function);
		owner->SetDrawingMode(mode);
	}

	owner->MovePenTo(iconLeft + FileIcons::IconSize() + spacing,
		frame.top + fTextBaseline);
	owner->DrawString(Text());

	owner->SetLowColor(lowColor);
}


// Leaves room for the icon before the label, and makes the row high enough
// for it, with the label centred.
void
IconStringItem::Update(BView* owner, const BFont* font)
{
	BStringItem::Update(owner, font);

	const float iconSize = FileIcons::IconSize();
	SetWidth(Width() + iconSize + be_control_look->DefaultLabelSpacing());

	fTextBaseline = BaselineOffset();
	const float minimumHeight = iconSize + 2;
	if (Height() < minimumHeight) {
		fTextBaseline += floorf((minimumHeight - Height()) / 2.0f);
		SetHeight(minimumHeight);
	}
}


float
FileIcons::IconSize()
{
	return ceilf(be_plain_font->Size() * 4.0f / 3.0f);
}


// A file without a type gets the icon of the type the registrar guesses
// for it, as Tracker sets that type when it shows the file.
const BBitmap*
FileIcons::ForPath(const char* absolutePath)
{
	BEntry entry(absolutePath, true);
	entry_ref ref;
	if (!entry.Exists() || entry.GetRef(&ref) != B_OK)
		return GenericFile();
	if (entry.IsDirectory())
		return Folder();

	BNode node(&ref);
	BNodeInfo nodeInfo(&node);
	char type[B_MIME_TYPE_LENGTH];
	const BBitmap* icon = NULL;
	if (nodeInfo.InitCheck() == B_OK && nodeInfo.GetType(type) == B_OK)
		icon = CachedIcon(type, &nodeInfo);
	else {
		BMimeType guessed;
		if (BMimeType::GuessMimeType(&ref, &guessed) == B_OK
			&& guessed.Type() != NULL) {
			icon = CachedIcon(guessed.Type(), NULL);
		}
	}
	return icon != NULL ? icon : GenericFile();
}


const BBitmap*
FileIcons::Folder()
{
	return CachedIcon(kFolderMimeType, NULL);
}


const BBitmap*
FileIcons::GenericFile()
{
	return CachedIcon(B_FILE_MIME_TYPE, NULL);
}
