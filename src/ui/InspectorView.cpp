/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "InspectorView.h"

#include <Catalog.h>
#include <Entry.h>
#include <Font.h>
#include <LayoutBuilder.h>
#include <Node.h>
#include <NodeInfo.h>
#include <Path.h>
#include <StorageDefs.h>
#include <StringView.h>
#include <new>
#include <string.h>


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "InspectorView"


static BStringView*
LabelView(const char* label)
{
	BStringView* view = new (std::nothrow) BStringView(NULL, label);
	view->SetAlignment(B_ALIGN_RIGHT);
	return view;
}


static BStringView*
ValueView(const char* name)
{
	BStringView* view = new (std::nothrow) BStringView(name, "");
	view->SetTruncation(B_TRUNCATE_MIDDLE);
	view->SetExplicitMinSize(BSize(50, B_SIZE_UNSET));
	view->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	return view;
}


static BStringView*
HeadingView(const char* name, const char* text)
{
	BStringView* view = new (std::nothrow) BStringView(name, text);
	view->SetFont(be_bold_font);
	return view;
}


InspectorView::InspectorView()
	:
	BGroupView("inspector", B_VERTICAL, B_USE_HALF_ITEM_SPACING)
{
	// The pane must not cap the split view: its width comes from the split
	// weights and the window frame, not from its content.
	SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));

	fNameView = ValueView("name");
	fTypeView = ValueView("type");
	fPathView = ValueView("fullPath");

	BLayoutBuilder::Group<>(this)
		.SetInsets(B_USE_HALF_ITEM_INSETS)
		.Add(HeadingView("fileInspector", B_TRANSLATE("File Inspector")))
		.AddGrid(B_USE_HALF_ITEM_SPACING, B_USE_HALF_ITEM_SPACING)
			.Add(LabelView(B_TRANSLATE("Name")), 0, 0)
			.Add(fNameView, 1, 0)
			.Add(LabelView(B_TRANSLATE("Type")), 0, 1)
			.Add(fTypeView, 1, 1)
			.Add(LabelView(B_TRANSLATE("Full Path")), 0, 2)
			.Add(fPathView, 1, 2)
			.SetColumnWeight(1, 1.0f)
		.End()
		.AddStrut(B_USE_DEFAULT_SPACING)
		.Add(HeadingView("targetMembership",
			B_TRANSLATE("Target Membership")))
		.AddGlue();
}


void
InspectorView::SetFile(const entry_ref& ref)
{
	fNameView->SetText(ref.name);

	BPath path(&ref);
	fPathView->SetText(path.InitCheck() == B_OK ? path.Path() : "");

	char type[B_MIME_TYPE_LENGTH];
	BNode node(&ref);
	BNodeInfo info(&node);
	if (node.InitCheck() == B_OK && info.InitCheck() == B_OK
		&& info.GetType(type) == B_OK) {
		fTypeView->SetText(type);
		return;
	}

	const char* extension = ref.name != NULL ? strrchr(ref.name, '.') : NULL;
	if (extension != NULL && extension != ref.name && extension[1] != '\0')
		fTypeView->SetText(extension + 1);
	else
		fTypeView->SetText(B_TRANSLATE("Unknown"));
}


void
InspectorView::Clear()
{
	fNameView->SetText("");
	fTypeView->SetText("");
	fPathView->SetText("");
}
