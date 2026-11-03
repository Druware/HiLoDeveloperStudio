/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "DiffView.h"

#include <Catalog.h>
#include <ControlLook.h>
#include <Font.h>
#include <InterfaceDefs.h>
#include <LayoutUtils.h>
#include <ScrollBar.h>
#include <algorithm>
#include <math.h>
#include <string>

#include "SyntaxTheme.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "DiffView"


static const int32 kTabColumns = 4;
static const int32 kMinDigits = 3;
// Like the text view's limits: the diff never sizes the window.
static const float kMinWidth = 200;
static const float kMinHeight = 100;


static int32
DigitCount(int32 number)
{
	int32 digits = 1;
	while (number >= 10) {
		number /= 10;
		digits++;
	}
	return digits;
}


// Expands tabs to the next multiple of kTabColumns, counting a UTF-8
// sequence as one column, and drops the '\r' of a CRLF line, which would
// otherwise show as a glyph.
static BString
ExpandTabs(const std::string& text)
{
	std::string line = text;
	if (!line.empty() && line.back() == '\r')
		line.erase(line.size() - 1);

	std::string expanded;
	int32 column = 0;
	for (char c : line) {
		if (c == '\t') {
			const int32 spaces = kTabColumns - column % kTabColumns;
			expanded.append(spaces, ' ');
			column += spaces;
			continue;
		}
		expanded += c;
		if (((unsigned char)c & 0xC0) != 0x80)
			column++;
	}
	return BString(expanded.c_str());
}


// B_SCROLL_VIEW_AWARE: the scroll bars are set here from the rows, not by
// the BScrollView from a preferred size that is kept small on purpose.
DiffView::DiffView()
	:
	BView("diff", B_WILL_DRAW | B_FRAME_EVENTS | B_SCROLL_VIEW_AWARE),
	fNumberWidth(0),
	fDataWidth(0)
{
	SetFont(be_fixed_font);
	// Draw() paints every pixel of the update rectangle.
	SetViewColor(B_TRANSPARENT_COLOR);

	font_height fontHeight;
	be_fixed_font->GetHeight(&fontHeight);
	fAscent = ceilf(fontHeight.ascent);
	fRowHeight = ceilf(fontHeight.ascent + fontHeight.descent
		+ fontHeight.leading) + 2;
	Clear();
}


void
DiffView::AttachedToWindow()
{
	BView::AttachedToWindow();
	_UpdateScrollBars();
}


void
DiffView::Draw(BRect updateRect)
{
	const rgb_color background = ui_color(B_DOCUMENT_BACKGROUND_COLOR);
	const rgb_color textColor = ui_color(B_DOCUMENT_TEXT_COLOR);

	if (fRows.empty()) {
		SetHighColor(background);
		FillRect(updateRect);

		const BRect bounds = Bounds();
		const char* label = B_TRANSLATE("No changes");
		font_height fontHeight;
		GetFontHeight(&fontHeight);
		const float x = bounds.left
			+ floorf((bounds.Width() - StringWidth(label)) / 2);
		const float y = bounds.top + floorf((bounds.Height()
			- fontHeight.ascent - fontHeight.descent) / 2) + fontHeight.ascent;
		SetHighColor(SyntaxTheme::DiffLineNumberColor());
		SetLowColor(background);
		DrawString(label, BPoint(std::max(bounds.left, x), y));
		return;
	}

	const float padding = be_control_look->DefaultLabelSpacing();
	const float newNumberRight = padding + fNumberWidth * 2 + padding;
	const float markerLeft = newNumberRight + padding;
	const float textLeft = _TextLeft();

	const int32 rowCount = fRows.size();
	const int32 firstRow = std::max((int32)0,
		(int32)floorf(updateRect.top / fRowHeight));
	const int32 lastRow = std::min(rowCount - 1,
		(int32)floorf(updateRect.bottom / fRowHeight));

	for (int32 index = firstRow; index <= lastRow; index++) {
		const Row& row = fRows[index];
		const float top = index * fRowHeight;
		const BRect rowFrame(updateRect.left, top, updateRect.right,
			top + fRowHeight - 1);

		rgb_color rowBackground = background;
		if (row.kind == kHunkRow)
			rowBackground = SyntaxTheme::DiffHunkBackground();
		else if (row.kind == kAddedRow)
			rowBackground = SyntaxTheme::DiffAddedBackground();
		else if (row.kind == kRemovedRow)
			rowBackground = SyntaxTheme::DiffRemovedBackground();
		SetHighColor(rowBackground);
		FillRect(rowFrame);
		SetLowColor(rowBackground);

		const float baseline = top + 1 + fAscent;
		if (row.kind == kHunkRow) {
			SetHighColor(SyntaxTheme::DiffHunkTextColor());
			DrawString(row.text.String(), BPoint(padding, baseline));
			continue;
		}

		SetHighColor(SyntaxTheme::DiffLineNumberColor());
		DrawString(row.oldNumber.String(), BPoint(padding + fNumberWidth
			- StringWidth(row.oldNumber.String()), baseline));
		DrawString(row.newNumber.String(), BPoint(newNumberRight
			- StringWidth(row.newNumber.String()), baseline));

		const char* marker = row.kind == kAddedRow ? "+"
			: row.kind == kRemovedRow ? "-" : " ";
		SetHighColor(textColor);
		DrawString(marker, BPoint(markerLeft, baseline));
		DrawString(row.text.String(), BPoint(textLeft, baseline));
	}

	const float rowsBottom = rowCount * fRowHeight;
	if (updateRect.bottom >= rowsBottom) {
		SetHighColor(background);
		FillRect(BRect(updateRect.left, std::max(updateRect.top, rowsBottom),
			updateRect.right, updateRect.bottom));
	}
}


void
DiffView::FrameResized(float newWidth, float newHeight)
{
	BView::FrameResized(newWidth, newHeight);
	_UpdateScrollBars();
	// "No changes" is centred in the bounds.
	if (fRows.empty())
		Invalidate();
}


BSize
DiffView::MinSize()
{
	return BLayoutUtils::ComposeSize(ExplicitMinSize(),
		BSize(kMinWidth, kMinHeight));
}


BSize
DiffView::MaxSize()
{
	return BLayoutUtils::ComposeSize(ExplicitMaxSize(),
		BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));
}


BSize
DiffView::PreferredSize()
{
	return BLayoutUtils::ComposeSize(ExplicitPreferredSize(),
		BSize(kMinWidth, kMinHeight));
}


// The rows are built once here, so that drawing only paints them. The
// scroll position stays as far as the new rows reach: a refresh while the
// view is shown does not jump back to the top.
void
DiffView::SetDiff(const HaikuCode::LineDiff& diff)
{
	fRows.clear();
	int32 largestLine = 0;
	for (const HaikuCode::DiffHunk& hunk : diff.hunks) {
		largestLine = std::max(largestLine, (int32)std::max(
			hunk.oldStart + hunk.oldCount, hunk.newStart + hunk.newCount));

		Row header;
		header.kind = kHunkRow;
		header.text = HaikuCode::HunkHeader(hunk).c_str();
		fRows.push_back(header);

		for (const HaikuCode::DiffLine& line : hunk.lines) {
			Row row;
			switch (line.kind) {
				case HaikuCode::DiffLineKind::Added:
					row.kind = kAddedRow;
					break;
				case HaikuCode::DiffLineKind::Removed:
					row.kind = kRemovedRow;
					break;
				case HaikuCode::DiffLineKind::Context:
					row.kind = kContextRow;
					break;
			}
			if (line.oldLine > 0)
				row.oldNumber << line.oldLine;
			if (line.newLine > 0)
				row.newNumber << line.newLine;
			row.text = ExpandTabs(line.text);
			fRows.push_back(row);
		}
	}

	BString zeros;
	zeros.Append('0', std::max(kMinDigits, DigitCount(largestLine)));
	fNumberWidth = ceilf(be_fixed_font->StringWidth(zeros.String()));

	const float padding = be_control_look->DefaultLabelSpacing();
	const float textLeft = _TextLeft();
	fDataWidth = 0;
	for (const Row& row : fRows) {
		const float left = row.kind == kHunkRow ? padding : textLeft;
		fDataWidth = std::max(fDataWidth, ceilf(left
			+ be_fixed_font->StringWidth(row.text.String()) + padding));
	}

	_UpdateScrollBars();
	Invalidate();
}


void
DiffView::Clear()
{
	SetDiff(HaikuCode::LineDiff());
}


// Data height is rows times the row height, data width the widest row; the
// ranges clamp the scroll position, which the scroll bars apply to the view.
void
DiffView::_UpdateScrollBars()
{
	if (Window() == NULL)
		return;

	const BRect bounds = Bounds();
	const float visibleWidth = bounds.Width() + 1;
	const float visibleHeight = bounds.Height() + 1;
	const float dataHeight = fRows.size() * fRowHeight;
	const float charWidth = be_fixed_font->StringWidth(" ");

	BScrollBar* bar = ScrollBar(B_VERTICAL);
	if (bar != NULL) {
		bar->SetRange(0, std::max(0.0f, dataHeight - visibleHeight));
		bar->SetProportion(dataHeight > 0
			? std::min(1.0f, visibleHeight / dataHeight) : 1.0f);
		bar->SetSteps(fRowHeight,
			std::max(fRowHeight, visibleHeight - fRowHeight));
	}

	bar = ScrollBar(B_HORIZONTAL);
	if (bar != NULL) {
		bar->SetRange(0, std::max(0.0f, fDataWidth - visibleWidth));
		bar->SetProportion(fDataWidth > 0
			? std::min(1.0f, visibleWidth / fDataWidth) : 1.0f);
		bar->SetSteps(charWidth * kTabColumns,
			std::max(charWidth, visibleWidth - charWidth * kTabColumns));
	}
}


// From the left: the old and the new line number, right-aligned in their
// columns, the marker, the text.
float
DiffView::_TextLeft() const
{
	const float padding = be_control_look->DefaultLabelSpacing();
	return padding + fNumberWidth * 2 + padding * 2
		+ be_fixed_font->StringWidth("+") + padding;
}
