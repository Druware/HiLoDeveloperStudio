/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "EditorSettingsView.h"

#include <Catalog.h>
#include <CheckBox.h>
#include <LayoutBuilder.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <String.h>
#include <StringView.h>
#include <TextControl.h>
#include <Window.h>
#include <ctype.h>
#include <math.h>
#include <new>
#include <stdlib.h>
#include <string.h>

#include "SyntaxTheme.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "EditorSettingsView"


enum {
	kMsgFamilyChosen		= 'esFm',
		// string "family", empty for the system's fixed font
	kMsgStyleChosen			= 'esSt',
		// string "style"
	kMsgSizeChosen			= 'esSz',
		// float "size", 0 for the system's fixed font size
	kMsgColumnMarkerToggled	= 'esCm'
};


static const float kSizes[] = {
	8, 9, 10, 11, 12, 13, 14, 15, 16, 18, 20, 22, 24, 28, 32, 36
};

// Code, so not translated: brackets and the characters that are easily
// mistaken for one another.
static const char* const kSample = "if (count[i] != 0) { l1 = O0; }";


static BString
SizeLabel(float size)
{
	BString label;
	label.SetToFormat("%g", size);
	return label;
}


EditorSettingsView::EditorSettingsView(
	const HiLo::EditorPreferences& preferences)
	:
	BGroupView("editorSettings", B_VERTICAL),
	fPreferences(HiLo::SanitizedEditorPreferences(preferences))
{
	fFamilyMenu = new (std::nothrow) BPopUpMenu("family");
	fFamilyField = new (std::nothrow) BMenuField("family",
		B_TRANSLATE("Font:"), fFamilyMenu);
	fStyleMenu = new (std::nothrow) BPopUpMenu("style");
	fStyleField = new (std::nothrow) BMenuField("style",
		B_TRANSLATE("Style:"), fStyleMenu);
	fSizeMenu = new (std::nothrow) BPopUpMenu("size");
	fSizeField = new (std::nothrow) BMenuField("size",
		B_TRANSLATE("Size:"), fSizeMenu);
	_BuildFamilyMenu();
	_BuildStyleMenu();
	_BuildSizeMenu();

	fSampleView = new (std::nothrow) BStringView("sample", kSample);
	fSampleView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));

	fColumnMarkerBox = new (std::nothrow) BCheckBox("columnMarker",
		B_TRANSLATE("Show a column marker after column:"),
		new (std::nothrow) BMessage(kMsgColumnMarkerToggled));
	fColumnMarkerBox->SetValue(fPreferences.showColumnMarker
		? B_CONTROL_ON : B_CONTROL_OFF);
	BString column;
	column << fPreferences.columnMarker;
	fColumnControl = new (std::nothrow) BTextControl("column", NULL,
		column.String(), NULL);
	// Digits only; the control characters stay, for editing.
	for (uint32 c = 0x20; c < 0x7f; c++) {
		if (!isdigit(c))
			fColumnControl->TextView()->DisallowChar(c);
	}
	fColumnControl->TextView()->SetMaxBytes(3);
	fColumnControl->SetExplicitMaxSize(
		BSize(StringWidth("00000") * 2, B_SIZE_UNSET));

	fCurrentLineBox = new (std::nothrow) BCheckBox("currentLine",
		B_TRANSLATE("Highlight the current line"), NULL);
	fCurrentLineBox->SetValue(fPreferences.highlightCurrentLine
		? B_CONTROL_ON : B_CONTROL_OFF);

	BLayoutBuilder::Group<>(this)
		.AddGrid()
			.AddMenuField(fFamilyField, 0, 0)
			.AddMenuField(fStyleField, 0, 1)
			.AddMenuField(fSizeField, 0, 2)
			.SetColumnWeight(1, 1.0f)
		.End()
		.Add(fSampleView)
		.AddStrut(B_USE_ITEM_SPACING)
		.AddGroup(B_HORIZONTAL)
			.Add(fColumnMarkerBox)
			.Add(fColumnControl)
			.AddGlue()
		.End()
		.Add(fCurrentLineBox)
		.AddGlue();

	_UpdateControls();
	_UpdateSample();
}


// The controls would target the window otherwise.
void
EditorSettingsView::AttachedToWindow()
{
	BGroupView::AttachedToWindow();
	fFamilyMenu->SetTargetForItems(this);
	fStyleMenu->SetTargetForItems(this);
	fSizeMenu->SetTargetForItems(this);
	fColumnMarkerBox->SetTarget(this);
}


void
EditorSettingsView::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgFamilyChosen:
			fPreferences.fontFamily = message->GetString("family", "");
			fPreferences.fontStyle.clear();
			_BuildStyleMenu();
			_UpdateSample();
			break;

		case kMsgStyleChosen:
			fPreferences.fontStyle = message->GetString("style", "");
			_UpdateSample();
			break;

		case kMsgSizeChosen:
			fPreferences.fontSize = message->GetFloat("size", 0);
			_UpdateSample();
			break;

		case kMsgColumnMarkerToggled:
			_UpdateControls();
			break;

		default:
			BGroupView::MessageReceived(message);
			break;
	}
}


// An empty column field keeps the column that was set.
HiLo::EditorPreferences
EditorSettingsView::Preferences() const
{
	HiLo::EditorPreferences preferences = fPreferences;
	preferences.showColumnMarker
		= fColumnMarkerBox->Value() == B_CONTROL_ON;
	if (fColumnControl->Text()[0] != '\0')
		preferences.columnMarker = atoi(fColumnControl->Text());
	preferences.highlightCurrentLine
		= fCurrentLineBox->Value() == B_CONTROL_ON;
	return HiLo::SanitizedEditorPreferences(preferences);
}


// The system's fixed font, then the fixed-width families; a family that is
// set but not among them, such as one that was uninstalled, is listed too.
void
EditorSettingsView::_BuildFamilyMenu()
{
	font_family systemFamily;
	font_style systemStyle;
	be_fixed_font->GetFamilyAndStyle(&systemFamily, &systemStyle);
	BString label(B_TRANSLATE("System fixed font (%family%)"));
	label.ReplaceFirst("%family%", systemFamily);
	BMessage* message = new (std::nothrow) BMessage(kMsgFamilyChosen);
	message->AddString("family", "");
	BMenuItem* item = new (std::nothrow) BMenuItem(label.String(), message);
	item->SetMarked(fPreferences.fontFamily.empty());
	fFamilyMenu->AddItem(item);
	fFamilyMenu->AddSeparatorItem();

	bool listed = fPreferences.fontFamily.empty();
	const int32 count = count_font_families();
	for (int32 i = 0; i < count; i++) {
		font_family family;
		uint32 flags;
		if (get_font_family(i, &family, &flags) != B_OK
			|| (flags & B_IS_FIXED) == 0) {
			continue;
		}
		message = new (std::nothrow) BMessage(kMsgFamilyChosen);
		message->AddString("family", family);
		item = new (std::nothrow) BMenuItem(family, message);
		if (fPreferences.fontFamily == family) {
			item->SetMarked(true);
			listed = true;
		}
		fFamilyMenu->AddItem(item);
	}

	if (!listed) {
		message = new (std::nothrow) BMessage(kMsgFamilyChosen);
		message->AddString("family", fPreferences.fontFamily.c_str());
		item = new (std::nothrow) BMenuItem(fPreferences.fontFamily.c_str(),
			message);
		item->SetMarked(true);
		fFamilyMenu->AddItem(item);
	}
}


// The styles of the family chosen, the one set marked, else "Regular",
// else the first; the system's fixed font shows its own style, disabled.
void
EditorSettingsView::_BuildStyleMenu()
{
	while (BMenuItem* item = fStyleMenu->RemoveItem((int32)0))
		delete item;

	if (fPreferences.fontFamily.empty()) {
		font_family family;
		font_style style;
		be_fixed_font->GetFamilyAndStyle(&family, &style);
		BMenuItem* item = new (std::nothrow) BMenuItem(style, NULL);
		item->SetMarked(true);
		fStyleMenu->AddItem(item);
		fStyleField->SetEnabled(false);
		return;
	}

	font_family family;
	strlcpy(family, fPreferences.fontFamily.c_str(), sizeof(family));
	BMenuItem* marked = NULL;
	BMenuItem* regular = NULL;
	const int32 count = count_font_styles(family);
	for (int32 i = 0; i < count; i++) {
		font_style style;
		if (get_font_style(family, i, &style) != B_OK)
			continue;
		BMessage* message = new (std::nothrow) BMessage(kMsgStyleChosen);
		message->AddString("style", style);
		BMenuItem* item = new (std::nothrow) BMenuItem(style, message);
		fStyleMenu->AddItem(item);
		if (fPreferences.fontStyle == style)
			marked = item;
		if (strcmp(style, "Regular") == 0)
			regular = item;
	}
	if (marked == NULL)
		marked = regular != NULL ? regular : fStyleMenu->ItemAt(0);
	if (marked != NULL) {
		marked->SetMarked(true);
		fPreferences.fontStyle = marked->Label();
	}
	fStyleField->SetEnabled(fStyleMenu->CountItems() > 0);
	if (Window() != NULL)
		fStyleMenu->SetTargetForItems(this);
}


// The system's size, then the usual sizes and the one set if it is not
// among them.
void
EditorSettingsView::_BuildSizeMenu()
{
	BString label(B_TRANSLATE("System size (%size%)"));
	label.ReplaceFirst("%size%", SizeLabel(be_fixed_font->Size()));
	BMessage* message = new (std::nothrow) BMessage(kMsgSizeChosen);
	message->AddFloat("size", 0);
	BMenuItem* item = new (std::nothrow) BMenuItem(label.String(), message);
	item->SetMarked(fPreferences.fontSize == 0);
	fSizeMenu->AddItem(item);
	fSizeMenu->AddSeparatorItem();

	bool listed = fPreferences.fontSize == 0;
	for (float size : kSizes) {
		if (!listed && fPreferences.fontSize < size) {
			message = new (std::nothrow) BMessage(kMsgSizeChosen);
			message->AddFloat("size", fPreferences.fontSize);
			item = new (std::nothrow) BMenuItem(
				SizeLabel(fPreferences.fontSize).String(), message);
			item->SetMarked(true);
			fSizeMenu->AddItem(item);
			listed = true;
		}
		message = new (std::nothrow) BMessage(kMsgSizeChosen);
		message->AddFloat("size", size);
		item = new (std::nothrow) BMenuItem(SizeLabel(size).String(),
			message);
		if (fPreferences.fontSize == size) {
			item->SetMarked(true);
			listed = true;
		}
		fSizeMenu->AddItem(item);
	}
	if (!listed) {
		message = new (std::nothrow) BMessage(kMsgSizeChosen);
		message->AddFloat("size", fPreferences.fontSize);
		item = new (std::nothrow) BMenuItem(
			SizeLabel(fPreferences.fontSize).String(), message);
		item->SetMarked(true);
		fSizeMenu->AddItem(item);
	}
}


void
EditorSettingsView::_UpdateControls()
{
	fColumnControl->SetEnabled(fColumnMarkerBox->Value() == B_CONTROL_ON);
}


void
EditorSettingsView::_UpdateSample()
{
	const BFont font(SyntaxTheme::FontFor(fPreferences));
	fSampleView->SetFont(&font);
	fSampleView->InvalidateLayout();
	fSampleView->Invalidate();
}
