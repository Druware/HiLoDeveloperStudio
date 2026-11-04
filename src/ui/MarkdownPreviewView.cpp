/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "MarkdownPreviewView.h"

#include <Catalog.h>
#include <LayoutBuilder.h>
#include <Message.h>
#include <ScrollBar.h>
#include <ScrollView.h>
#include <Window.h>
#include <algorithm>
#include <exception>
#include <new>
#include <stdio.h>
#include <string.h>
#include <string>

#include <markedlykit/MarkdownParser.h>
#include <markedlykit/RenderTree.h>

#include "PreviewView.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "MarkdownPreviewView"


// Larger documents are not parsed: the preview renders on the window
// thread and its BTextView would hold the whole rendered text.
static const int32 kLargeFileBytes = 2 * 1024 * 1024;


// Markedly's preview, with dropped files sent on to the window like the
// source editor does. BTextView refuses drops on a read-only view and does
// not pass them on to the window itself.
class MarkdownPreviewTextView : public markedly::PreviewView {
public:
								MarkdownPreviewTextView();

	virtual	void				MessageReceived(BMessage* message);
};


MarkdownPreviewTextView::MarkdownPreviewTextView()
	:
	markedly::PreviewView("markdownPreview")
{
}


void
MarkdownPreviewTextView::MessageReceived(BMessage* message)
{
	if (message->what == B_SIMPLE_DATA && message->HasRef("refs")
		&& Window() != NULL) {
		Window()->PostMessage(message);
		return;
	}

	markedly::PreviewView::MessageReceived(message);
}


// The text the kit expects: UTF-8 without a BOM, with "\n" line ends.
static std::string
NormalizedMarkdown(const char* text, int32 length)
{
	std::string normalized;
	if (text == NULL || length <= 0)
		return normalized;

	int32 index = 0;
	if (length >= 3 && memcmp(text, "\xEF\xBB\xBF", 3) == 0)
		index = 3;

	normalized.reserve(length - index);
	for (; index < length; index++) {
		if (text[index] != '\r') {
			normalized += text[index];
			continue;
		}
		normalized += '\n';
		if (index + 1 < length && text[index + 1] == '\n')
			index++;
	}
	return normalized;
}


// A document of one paragraph holding \a text.
static markedlykit::RenderNode
PlaceholderTree(const char* text)
{
	markedlykit::RenderNode textNode(markedlykit::NodeKind::kText);
	textNode.literal = text;
	markedlykit::RenderNode paragraph(markedlykit::NodeKind::kParagraph);
	paragraph.children.push_back(textNode);
	markedlykit::RenderNode document(markedlykit::NodeKind::kDocument);
	document.children.push_back(paragraph);
	return document;
}


MarkdownPreviewView::MarkdownPreviewView(border_style border)
	:
	BGroupView("markdownPreviewView", B_VERTICAL, 0),
	fPreview(NULL),
	fSyncRequested(false),
	fSyncLine(0),
	fSyncLineCount(0),
	fSyncAnchorsValid(false)
{
	// One side of a split: the split weights and the window frame size it,
	// not the length of the document. The preview itself keeps its own
	// minimum, which leaves out its width-dependent margins.
	SetExplicitMinSize(BSize(100, 60));
	SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));

	fPreview = new (std::nothrow) MarkdownPreviewTextView();

	BScrollView* scrollView = new (std::nothrow) BScrollView(
		"markdownPreviewScroll", fPreview, 0, false, true, border);

	BLayoutBuilder::Group<>(this)
		.Add(scrollView);
}


// Re-rendering keeps the scroll position (markedly::PreviewView::_Render()
// restores it); after a SyncToEditorLine() the synced place is restored
// instead, found again in the new text.
void
MarkdownPreviewView::SetMarkdown(const char* text, int32 length)
{
	try {
		if (length > kLargeFileBytes) {
			fPreview->SetTree(PlaceholderTree(
				B_TRANSLATE("Preview disabled for large files")));
		} else {
			fPreview->SetTree(markedlykit::parse(NormalizedMarkdown(text,
				length)));
		}
		fSyncAnchorsValid = false;
		if (fSyncRequested)
			_ScrollToSyncedLine();
	} catch (const markedlykit::ParseError& error) {
		fprintf(stderr, "HaikuCode: Markdown parse failed, preview kept: "
			"%s\n", error.what());
	} catch (const std::bad_alloc& error) {
		fprintf(stderr, "HaikuCode: out of memory, Markdown preview kept: "
			"%s\n", error.what());
	} catch (const std::exception& error) {
		fprintf(stderr, "HaikuCode: Markdown preview failed, preview kept: "
			"%s\n", error.what());
	}
}


void
MarkdownPreviewView::SyncToEditorLine(int32 line, int32 lineCount,
	const std::vector<std::string>& headingTexts,
	const std::vector<int32>& headingLines)
{
	std::vector<int32_t> lines(headingLines.begin(), headingLines.end());
	if (headingTexts != fSyncHeadingTexts || lines != fSyncHeadingLines) {
		fSyncHeadingTexts = headingTexts;
		fSyncHeadingLines.swap(lines);
		fSyncAnchorsValid = false;
	}
	fSyncLine = line;
	fSyncLineCount = lineCount;
	fSyncRequested = true;
	_ScrollToSyncedLine();
}


// The scroll bar's range ends where the last line is at the bottom of the
// visible rectangle; a reader about a line above it counts as at the end.
bool
MarkdownPreviewView::IsScrolledToBottom() const
{
	if (fPreview == NULL)
		return true;
	BScrollBar* bar = fPreview->ScrollBar(B_VERTICAL);
	if (bar == NULL)
		return true;

	float min = 0;
	float max = 0;
	bar->GetRange(&min, &max);
	return fPreview->Bounds().top >= max - fPreview->LineHeight(0);
}


// As markedly::PreviewView::_Render() clamps, after the scroll bar's range
// has followed the new text.
void
MarkdownPreviewView::ScrollToBottom()
{
	if (fPreview == NULL)
		return;
	BScrollBar* bar = fPreview->ScrollBar(B_VERTICAL);
	if (bar == NULL)
		return;

	float min = 0;
	float max = 0;
	bar->GetRange(&min, &max);
	fPreview->ScrollTo(BPoint(0, max));
}


// Puts the top of the preview line holding the synced offset at the top of
// the visible rectangle, as far as the end of the text allows.
void
MarkdownPreviewView::_ScrollToSyncedLine()
{
	if (fPreview == NULL)
		return;

	int32 length = fPreview->TextLength();
	if (!fSyncAnchorsValid) {
		fSyncAnchors = HaikuCode::FindPreviewAnchors(fSyncHeadingTexts,
			fSyncHeadingLines, std::string(fPreview->Text(), length));
		fSyncAnchorsValid = true;
	}
	int32 offset = HaikuCode::PreviewOffsetForLine(fSyncLine,
		fSyncLineCount, fSyncAnchors, length);

	// PointAt() gives the top of the offset's line in view coordinates, the
	// text rectangle's top inset included.
	float top = 0;
	float bottom = 0;
	fPreview->GetInsets(NULL, &top, NULL, &bottom);
	float y = fPreview->PointAt(offset).y - fPreview->TextRect().top;
	float contentHeight = top + bottom
		+ fPreview->TextHeight(0, std::max(fPreview->CountLines() - 1,
			(int32)0));
	float maxY = std::max(contentHeight - fPreview->Bounds().Height(), 0.0f);
	fPreview->ScrollTo(BPoint(0, std::min(std::max(y, 0.0f), maxY)));
}
