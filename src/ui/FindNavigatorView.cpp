/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "FindNavigatorView.h"

#include <Button.h>
#include <Catalog.h>
#include <CheckBox.h>
#include <LayoutBuilder.h>
#include <Looper.h>
#include <MessageFilter.h>
#include <OutlineListView.h>
#include <ScrollView.h>
#include <String.h>
#include <StringItem.h>
#include <StringView.h>
#include <TextControl.h>
#include <Window.h>
#include <algorithm>
#include <new>

#include "FileIcons.h"
#include "Messages.h"
#include "PluralText.h"
#include "ProjectEdit.h"
#include "ProjectSearch.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "FindNavigatorView"


enum {
	kMsgSearch					= 'fnSr',
	kMsgReplaceAllClicked		= 'fnRA',
	kMsgMatchSelected			= 'fnMS'
};


static const size_t kMaxExcerptBytes = 160;
static const size_t kExcerptContextBytes = 40;
static const char* const kEllipsis = "\xE2\x80\xA6";


// The line from its first non-blank byte, cut to about kMaxExcerptBytes
// around the match at column without splitting a UTF-8 sequence.
static BString
LineExcerpt(const std::string& line, int32 column)
{
	const size_t matchStart = column;
	size_t start = line.find_first_not_of(" \t");
	if (start == std::string::npos || start > matchStart)
		start = std::min(matchStart, line.size());
	const size_t textStart = start;

	size_t end = line.size();
	if (end - start > kMaxExcerptBytes) {
		if (matchStart > start + kExcerptContextBytes)
			start = matchStart - kExcerptContextBytes;
		end = std::min(end, start + kMaxExcerptBytes);
		while (start < end
			&& (static_cast<unsigned char>(line[start]) & 0xC0) == 0x80) {
			start++;
		}
		while (end > start && end < line.size()
			&& (static_cast<unsigned char>(line[end]) & 0xC0) == 0x80) {
			end--;
		}
	}

	BString excerpt;
	if (start > textStart)
		excerpt << kEllipsis;
	excerpt.Append(line.c_str() + start, end - start);
	if (end < line.size())
		excerpt << kEllipsis;
	return excerpt;
}


// Enter in the Find field searches. BTextControl only invokes on Enter when
// the text changed since the last invocation, and it also invokes when it
// loses focus, so the field has no invocation message and Enter is handled
// here instead. Escape is left to the field.
class EnterKeyFilter : public BMessageFilter {
public:
								EnterKeyFilter(BHandler* handler);

	virtual	filter_result		Filter(BMessage* message, BHandler** target);

private:
			BHandler*			fHandler;
};


EnterKeyFilter::EnterKeyFilter(BHandler* handler)
	:
	BMessageFilter(B_KEY_DOWN),
	fHandler(handler)
{
}


filter_result
EnterKeyFilter::Filter(BMessage* message, BHandler** /*target*/)
{
	const char* bytes;
	if (message->FindString("bytes", &bytes) != B_OK || bytes[0] != B_ENTER)
		return B_DISPATCH_MESSAGE;

	BLooper* looper = fHandler->Looper();
	if (looper != NULL)
		looper->PostMessage(kMsgSearch, fHandler);
	return B_SKIP_MESSAGE;
}


// A match in the results, under the item of its file.
class FindMatchItem : public BStringItem {
public:
								FindMatchItem(const char* label,
									const char* path, int32 line,
									int32 column, int32 length);

			const char*			Path() const;
									// Absolute.
			int32				Line() const;
			int32				Column() const;
			int32				Length() const;

private:
			BString				fPath;
			int32				fLine;
			int32				fColumn;
			int32				fLength;
};


FindMatchItem::FindMatchItem(const char* label, const char* path,
	int32 line, int32 column, int32 length)
	:
	BStringItem(label),
	fPath(path),
	fLine(line),
	fColumn(column),
	fLength(length)
{
}


const char*
FindMatchItem::Path() const
{
	return fPath.String();
}


int32
FindMatchItem::Line() const
{
	return fLine;
}


int32
FindMatchItem::Column() const
{
	return fColumn;
}


int32
FindMatchItem::Length() const
{
	return fLength;
}


FindNavigatorView::FindNavigatorView()
	:
	BGroupView("findNavigator", B_VERTICAL, 0),
	fHasProject(false),
	fResultMatchCase(false),
	fResultRegex(false)
{
	fFindControl = new (std::nothrow) BTextControl("findText",
		B_TRANSLATE("Find:"), "", NULL);
	fFindControl->TextView()->AddFilter(
		new (std::nothrow) EnterKeyFilter(this));
	fReplaceControl = new (std::nothrow) BTextControl("replaceText",
		B_TRANSLATE("Replace:"), "", NULL);

	fMatchCaseBox = new (std::nothrow) BCheckBox("matchCase",
		B_TRANSLATE("Match case"), NULL);
	fMatchCaseBox->SetExplicitAlignment(
		BAlignment(B_ALIGN_LEFT, B_ALIGN_VERTICAL_CENTER));
	fRegexBox = new (std::nothrow) BCheckBox("regex",
		B_TRANSLATE("Regular expression"), NULL);
	fRegexBox->SetToolTip(B_TRANSLATE("An ECMAScript regular expression, "
		"matched within each line; the replacement may use $1, $2 and so "
		"on for its groups and $& for the whole match."));

	fFindButton = new (std::nothrow) BButton("find",
		B_TRANSLATE_COMMENT("Find", "Button: search the project"),
		new (std::nothrow) BMessage(kMsgSearch));
	fReplaceAllButton = new (std::nothrow) BButton("replaceAll",
		B_TRANSLATE("Replace All"),
		new (std::nothrow) BMessage(kMsgReplaceAllClicked));

	fListView = new (std::nothrow) BOutlineListView("findResults");
	// Fixed limits, so neither the items nor their absence size the pane.
	fListView->SetExplicitMinSize(BSize(160, 100));
	fListView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));
	fListView->SetSelectionMessage(
		new (std::nothrow) BMessage(kMsgMatchSelected));

	BScrollView* scrollView = new (std::nothrow) BScrollView(
		"findResultsScroll", fListView, 0, false, true, B_FANCY_BORDER);

	fStatusView = new (std::nothrow) BStringView("findStatus", "");
	// Neither the text width nor its maximum may size the navigator pane.
	fStatusView->SetTruncation(B_TRUNCATE_END);
	fStatusView->SetExplicitMinSize(BSize(50, B_SIZE_UNSET));
	fStatusView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));

	BLayoutBuilder::Group<>(this)
		.AddGroup(B_VERTICAL, B_USE_HALF_ITEM_SPACING, 0.0f)
			.SetInsets(B_USE_HALF_ITEM_INSETS)
			.AddGrid(B_USE_HALF_ITEM_SPACING, B_USE_HALF_ITEM_SPACING)
				.AddTextControl(fFindControl, 0, 0)
				.AddTextControl(fReplaceControl, 0, 1)
				.SetColumnWeight(1, 1.0f)
			.End()
			.AddGroup(B_HORIZONTAL, B_USE_HALF_ITEM_SPACING)
				.Add(fMatchCaseBox)
				.Add(fRegexBox)
				.AddGlue()
			.End()
			.AddGroup(B_HORIZONTAL, B_USE_HALF_ITEM_SPACING)
				.Add(fFindButton)
				.Add(fReplaceAllButton)
				.AddGlue()
			.End()
		.End()
		.AddGroup(B_VERTICAL, 0, 1.0f)
			.SetInsets(B_USE_HALF_ITEM_INSETS, 0, B_USE_HALF_ITEM_INSETS, 0)
			.Add(scrollView)
		.End()
		.AddGroup(B_HORIZONTAL, 0, 0.0f)
			.SetInsets(B_USE_HALF_ITEM_INSETS)
			.Add(fStatusView)
		.End();

	Clear();
}


FindNavigatorView::~FindNavigatorView()
{
	_ClearResults();
}


void
FindNavigatorView::AttachedToWindow()
{
	BGroupView::AttachedToWindow();
	fFindButton->SetTarget(this);
	fReplaceAllButton->SetTarget(this);
	fListView->SetTarget(this);
}


void
FindNavigatorView::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgSearch:
			Search();
			break;

		case kMsgReplaceAllClicked:
			_ReplaceAll();
			break;

		case kMsgMatchSelected:
			_MatchSelected();
			break;

		default:
			BGroupView::MessageReceived(message);
			break;
	}
}


void
FindNavigatorView::SetProject(const HaikuCode::Project& project)
{
	fHasProject = true;
	fDirectory = project.directory;
	fFiles = HaikuCode::AllFiles(project);

	fFindControl->SetEnabled(true);
	fReplaceControl->SetEnabled(true);
	fMatchCaseBox->SetEnabled(true);
	fRegexBox->SetEnabled(true);
	fFindButton->SetEnabled(true);

	// Search() clears the results and the status for an empty query.
	Search();
}


void
FindNavigatorView::Clear()
{
	fHasProject = false;
	fDirectory.clear();
	fFiles.clear();
	_ClearResults();

	fFindControl->SetEnabled(false);
	fReplaceControl->SetEnabled(false);
	fMatchCaseBox->SetEnabled(false);
	fRegexBox->SetEnabled(false);
	fFindButton->SetEnabled(false);
	_UpdateControls();
	_SetStatus(B_TRANSLATE("No project"));
}


void
FindNavigatorView::SetTextProvider(const TextProvider& provider)
{
	fTextProvider = provider;
}


void
FindNavigatorView::FocusField(const char* initialText)
{
	if (initialText != NULL)
		fFindControl->SetText(initialText);
	fFindControl->MakeFocus(true);
	fFindControl->TextView()->SelectAll();
}


// Synchronous on the window thread: the projects are small, and the text
// provider reads the editor's views, which only this thread may touch.
void
FindNavigatorView::Search()
{
	_ClearResults();
	_UpdateControls();
	if (!fHasProject) {
		_SetStatus(B_TRANSLATE("No project"));
		return;
	}

	const std::string query = fFindControl->Text();
	if (query.empty()) {
		_SetStatus("");
		return;
	}

	const bool matchCase = fMatchCaseBox->Value() == B_CONTROL_ON;
	const bool regex = fRegexBox->Value() == B_CONTROL_ON;
	std::string error;
	if (regex && !HaikuCode::IsValidRegex(query, error)) {
		BString status(B_TRANSLATE("Invalid regular expression: %error%"));
		status.ReplaceFirst("%error%", error.c_str());
		_SetStatus(status.String());
		return;
	}
	const std::vector<HaikuCode::SearchMatch> matches
		= HaikuCode::SearchFiles(fDirectory, fFiles, query, matchCase,
			fTextProvider, regex);

	fResultQuery = query;
	fResultMatchCase = matchCase;
	fResultRegex = regex;
	size_t first = 0;
	while (first < matches.size()) {
		const std::string& relativePath = matches[first].path;
		size_t end = first + 1;
		while (end < matches.size() && matches[end].path == relativePath)
			end++;

		const std::string path = fDirectory + "/" + relativePath;
		fResultPaths.push_back(path);

		BString count;
		count << static_cast<int32>(end - first);
		BString fileLabel(B_TRANSLATE("%path% (%count%)"));
		fileLabel.ReplaceFirst("%path%", relativePath.c_str());
		fileLabel.ReplaceFirst("%count%", count.String());
		IconStringItem* fileItem = new (std::nothrow) IconStringItem(
			fileLabel.String(), FileIcons::ForPath(path.c_str()));
		if (fileItem != NULL && !fListView->AddItem(fileItem)) {
			delete fileItem;
			fileItem = NULL;
		}

		// AddUnder() inserts right after the superitem, before its other
		// children, so the matches are added last to first.
		for (size_t i = end; i > first && fileItem != NULL; i--) {
			const HaikuCode::SearchMatch& match = matches[i - 1];
			BString line;
			line << match.line;
			BString label(B_TRANSLATE("%line%: %text%"));
			label.ReplaceFirst("%line%", line.String());
			label.ReplaceFirst("%text%",
				LineExcerpt(match.lineText, match.column).String());
			FindMatchItem* item = new (std::nothrow) FindMatchItem(
				label.String(), path.c_str(), match.line, match.column,
				match.length);
			if (item != NULL && !fListView->AddUnder(item, fileItem))
				delete item;
		}
		first = end;
	}

	_UpdateControls();
	if (matches.empty()) {
		_SetStatus(B_TRANSLATE("No matches"));
		return;
	}

	const BString matchCount = PluralText(
		B_TRANSLATE("{0, plural, one{# match} other{# matches}}"),
		static_cast<int32>(matches.size()));
	const BString fileCount = PluralText(
		B_TRANSLATE("{0, plural, one{# file} other{# files}}"),
		static_cast<int32>(fResultPaths.size()));
	BString status(B_TRANSLATE_COMMENT("%matches% in %files%",
		"Find navigator status, such as \"3 matches in 2 files\""));
	status.ReplaceFirst("%matches%", matchCount.String());
	status.ReplaceFirst("%files%", fileCount.String());
	_SetStatus(status.String());
}


void
FindNavigatorView::_ClearResults()
{
	// Removing from the end deletes children before their parents, so every
	// item is removed exactly once.
	for (int32 i = fListView->FullListCountItems() - 1; i >= 0; i--)
		delete fListView->RemoveItem(i);

	fResultQuery.clear();
	fResultMatchCase = false;
	fResultRegex = false;
	fResultPaths.clear();
}


void
FindNavigatorView::_SetStatus(const char* status)
{
	fStatusView->SetText(status);
}


void
FindNavigatorView::_UpdateControls()
{
	fReplaceAllButton->SetEnabled(fHasProject && !fResultPaths.empty());
}


void
FindNavigatorView::_MatchSelected()
{
	FindMatchItem* item = dynamic_cast<FindMatchItem*>(
		fListView->ItemAt(fListView->CurrentSelection()));
	if (item == NULL || Window() == NULL)
		return;

	BMessage message(kMsgOpenFileAtLine);
	message.AddString("path", item->Path());
	message.AddInt32("line", item->Line());
	message.AddInt32("column", item->Column());
	message.AddInt32("length", item->Length());
	Window()->PostMessage(&message);
}


// Searches again first, so that the files replaced in are those of the
// current query and the current text, as the results then show.
void
FindNavigatorView::_ReplaceAll()
{
	Search();
	if (fResultPaths.empty() || Window() == NULL)
		return;

	BMessage message(kMsgReplaceAll);
	message.AddString("query", fResultQuery.c_str());
	message.AddString("replacement", fReplaceControl->Text());
	message.AddBool("matchCase", fResultMatchCase);
	message.AddBool("regex", fResultRegex);
	for (const std::string& path : fResultPaths)
		message.AddString("path", path.c_str());
	Window()->PostMessage(&message);
}
