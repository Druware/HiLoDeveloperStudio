/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "JsonPreviewView.h"

#include <Catalog.h>
#include <LayoutBuilder.h>
#include <Message.h>
#include <OutlineListView.h>
#include <ScrollView.h>
#include <String.h>
#include <StringItem.h>
#include <new>
#include <string>

#include "Messages.h"
#include "PluralText.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "JsonPreviewView"


// Containers this deep or deeper start collapsed the first time their path
// is shown.
static const uint32 kCollapsedLevel = 2;


// A row of the tree: where its value starts in the text, and the path that
// identifies it across re-parses.
class JsonRowItem : public BStringItem {
public:
								JsonRowItem(const char* label,
									const HaikuCode::JsonOutlineRow& row);

			const std::string&	Path() const;
			int32				Offset() const;
			bool				IsContainer() const;

private:
			std::string			fPath;
			int32				fOffset;
			bool				fIsContainer;
};


JsonRowItem::JsonRowItem(const char* label,
	const HaikuCode::JsonOutlineRow& row)
	:
	BStringItem(label, row.depth, true),
	fPath(row.path),
	fOffset(row.offset),
	fIsContainer(row.kind == HaikuCode::JsonOutlineKind::Object
		|| row.kind == HaikuCode::JsonOutlineKind::Array)
{
}


const std::string&
JsonRowItem::Path() const
{
	return fPath;
}


int32
JsonRowItem::Offset() const
{
	return fOffset;
}


bool
JsonRowItem::IsContainer() const
{
	return fIsContainer;
}


// "key {3 members}", "[0] [2 items]", "key: \"text\"" or "[1]: 42"; the
// root has no prefix.
static BString
RowLabel(const HaikuCode::JsonOutlineRow& row)
{
	BString prefix;
	if (row.index >= 0)
		prefix << "[" << row.index << "]";
	else if (row.depth > 0)
		prefix = row.key.c_str();

	BString label;
	switch (row.kind) {
		case HaikuCode::JsonOutlineKind::Object:
			if (row.depth > 0)
				label << prefix << " ";
			label << "{" << PluralText(
				B_TRANSLATE("{0, plural, one{# member} other{# members}}"),
				row.childCount) << "}";
			break;

		case HaikuCode::JsonOutlineKind::Array:
			if (row.depth > 0)
				label << prefix << " ";
			label << "[" << PluralText(
				B_TRANSLATE("{0, plural, one{# item} other{# items}}"),
				row.childCount) << "]";
			break;

		case HaikuCode::JsonOutlineKind::String:
		case HaikuCode::JsonOutlineKind::Number:
		case HaikuCode::JsonOutlineKind::Bool:
		case HaikuCode::JsonOutlineKind::Null:
			if (row.depth > 0)
				label << prefix << ": ";
			label << row.text.c_str();
			break;
	}
	return label;
}


JsonPreviewView::JsonPreviewView(BHandler* target)
	:
	BGroupView("jsonPreviewView", B_VERTICAL, 0),
	fTarget(target),
	fListView(NULL)
{
	// One side of a split: the split weights and the window frame size it,
	// not the size of the tree.
	SetExplicitMinSize(BSize(100, 60));
	SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));

	fListView = new (std::nothrow) BOutlineListView("jsonPreview",
		B_SINGLE_SELECTION_LIST);
	// Fixed limits, so neither the rows nor their absence size the split.
	fListView->SetExplicitMinSize(BSize(100, 60));
	fListView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));
	fListView->SetSelectionMessage(
		new (std::nothrow) BMessage(kMsgJsonRowSelected));

	BScrollView* scrollView = new (std::nothrow) BScrollView(
		"jsonPreviewScroll", fListView, 0, false, true, B_NO_BORDER);

	BLayoutBuilder::Group<>(this)
		.Add(scrollView);
}


JsonPreviewView::~JsonPreviewView()
{
	_EmptyList();
}


void
JsonPreviewView::AttachedToWindow()
{
	BGroupView::AttachedToWindow();
	fListView->SetTarget(fTarget);
}


// Every item is added at the end in row order, so that it follows its
// parent and its outline level places it; then containers are collapsed
// from the last to the first, children before their parents. This does not
// rely on AddItem() hiding the children of a collapsed superitem.
void
JsonPreviewView::SetRows(const std::vector<HaikuCode::JsonOutlineRow>& rows)
{
	_RememberExpandedStates();
	_EmptyList();

	for (const HaikuCode::JsonOutlineRow& row : rows) {
		JsonRowItem* item = new (std::nothrow) JsonRowItem(
			RowLabel(row).String(), row);
		// A missing row would put the following ones under the wrong
		// parent, so the tree ends there.
		if (item == NULL)
			break;
		if (!fListView->AddItem(item)) {
			delete item;
			break;
		}
	}

	for (int32 i = fListView->FullListCountItems() - 1; i >= 0; i--) {
		JsonRowItem* item = dynamic_cast<JsonRowItem*>(
			fListView->FullListItemAt(i));
		if (item == NULL || !item->IsContainer())
			continue;

		std::map<std::string, bool>::const_iterator found
			= fExpanded.find(item->Path());
		const bool expanded = found != fExpanded.end()
			? found->second : item->OutlineLevel() < kCollapsedLevel;
		if (!expanded)
			fListView->Collapse(item);
	}
}


void
JsonPreviewView::SetError(const char* message)
{
	_RememberExpandedStates();
	_EmptyList();

	BStringItem* item = new (std::nothrow) BStringItem(message);
	if (item != NULL && !fListView->AddItem(item))
		delete item;
}


int32
JsonPreviewView::SelectedOffset() const
{
	const int32 index = fListView->CurrentSelection();
	if (index < 0)
		return -1;

	JsonRowItem* item = dynamic_cast<JsonRowItem*>(fListView->ItemAt(index));
	return item != NULL ? item->Offset() : -1;
}


// Of the containers shown, before they are removed; the error row has none.
void
JsonPreviewView::_RememberExpandedStates()
{
	for (int32 i = 0; i < fListView->FullListCountItems(); i++) {
		JsonRowItem* item = dynamic_cast<JsonRowItem*>(
			fListView->FullListItemAt(i));
		if (item != NULL && item->IsContainer())
			fExpanded[item->Path()] = item->IsExpanded();
	}
}


void
JsonPreviewView::_EmptyList()
{
	// Removing from the end deletes children before their parents, so every
	// item is removed exactly once.
	for (int32 i = fListView->FullListCountItems() - 1; i >= 0; i--)
		delete fListView->RemoveItem(i);
}
