/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "GutterView.h"

#include <Catalog.h>
#include <ControlLook.h>
#include <Font.h>
#include <LayoutUtils.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <String.h>
#include <Window.h>
#include <algorithm>
#include <math.h>

#include "DocumentView.h"
#include "Messages.h"
#include "SourceTextView.h"
#include "SyntaxTheme.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "GutterView"


static const int32 kMinDigits = 3;
// From the left: the breakpoint column, the issue marker, the numbers.
static const float kBreakpointColumnWidth = 14;
static const float kMarkerInset = kBreakpointColumnWidth + 3;
static const float kMarkerDiameter = 6;
static const float kTagPointWidth = 5;
// The change bar at the left edge, under the breakpoint tag.
static const float kChangeBarWidth = 3;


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


GutterView::GutterView(SourceTextView* textView)
	:
	BView("gutter", B_WILL_DRAW),
	fTextView(textView),
	fDigits(kMinDigits)
{
	const BFont font(SyntaxTheme::EditorFont());
	SetFont(&font);
	// Draw() paints every pixel of the update rectangle.
	SetViewColor(B_TRANSPARENT_COLOR);
}


void
GutterView::Draw(BRect updateRect)
{
	const BRect bounds = Bounds();
	SetHighColor(SyntaxTheme::GutterBackground());
	FillRect(updateRect);
	SetHighColor(tint_color(SyntaxTheme::GutterBackground(),
		B_DARKEN_1_TINT));
	StrokeLine(BPoint(bounds.right, updateRect.top),
		BPoint(bounds.right, updateRect.bottom));

	// The gutter does not scroll: its y is the text view's y minus the
	// text view's scroll offset.
	// Below the text view (next to its horizontal scroll bar) no numbers
	// are drawn.
	const BRect textBounds = fTextView->Bounds();
	const float scrollTop = textBounds.top;
	const float bottom = std::min(updateRect.bottom, textBounds.Height());
	if (bottom < updateRect.top)
		return;

	const int32 lineCount = fTextView->NumberedLineCount();
	const int32 firstLine
		= fTextView->LineAt(BPoint(0, scrollTop + updateRect.top));
	const int32 lastLine = std::min(lineCount - 1,
		fTextView->LineAt(BPoint(0, scrollTop + bottom)));
	const int32 currentLine = fTextView->CurrentLine();
	const float padding = be_control_look->DefaultLabelSpacing();

	font_height fontHeight;
	GetFontHeight(&fontHeight);
	const float baseline = ceilf(fontHeight.ascent) + 1;

	const std::set<int32>& breakpoints = fTextView->BreakpointLines();
	const int32 executionLine = fTextView->ExecutionLine();
	const std::vector<HiLo::LineChange>& changes
		= fTextView->LineChanges();
	std::vector<HiLo::LineChange>::const_iterator change
		= std::lower_bound(changes.begin(), changes.end(), firstLine + 1,
			[](const HiLo::LineChange& item, int32 value) {
				return item.line < value;
			});

	for (int32 line = firstLine; line <= lastLine; line++) {
		BRect lineFrame = fTextView->LineFrame(line);
		float top = lineFrame.top - scrollTop;
		const float middle = top + lineFrame.Height() / 2;

		while (change != changes.end() && change->line < line + 1)
			change++;
		if (change != changes.end() && change->line == line + 1) {
			SetHighColor(SyntaxTheme::ChangeBarColor(change->kind));
			FillRect(BRect(0, top, kChangeBarWidth - 1,
				top + lineFrame.Height()));
		}

		const bool hasBreakpoint = breakpoints.count(line + 1) > 0;
		if (hasBreakpoint) {
			// An Xcode-like tag behind the number, pointed on the right.
			const float tagRight = bounds.right - 2;
			BRect body(1, top + 1, tagRight - kTagPointWidth,
				top + lineFrame.Height() - 1);
			SetHighColor(SyntaxTheme::BreakpointColor());
			FillRoundRect(body, 2, 2);
			FillTriangle(BPoint(body.right, body.top),
				BPoint(tagRight, middle), BPoint(body.right, body.bottom));
		}

		if (line + 1 == executionLine) {
			SetHighColor(SyntaxTheme::ExecutionMarkerColor());
			const float half = std::min(5.0f, lineFrame.Height() / 2 - 1);
			FillTriangle(BPoint(3, middle - half), BPoint(3 + 2 * half, middle),
				BPoint(3, middle + half));
		}

		const SourceTextView::Annotation* annotation
			= fTextView->AnnotationAt(line);
		if (annotation != NULL) {
			SetHighColor(SyntaxTheme::AnnotationColor(annotation->severity));
			FillEllipse(BPoint(kMarkerInset + kMarkerDiameter / 2, middle),
				kMarkerDiameter / 2, kMarkerDiameter / 2);
		}

		BString number;
		number << line + 1;
		float left = bounds.right - padding - StringWidth(number.String());
		if (hasBreakpoint)
			SetHighColor(255, 255, 255);
		else {
			SetHighColor(line == currentLine
				? SyntaxTheme::GutterCurrentLineTextColor()
				: SyntaxTheme::GutterTextColor());
		}
		DrawString(number.String(), BPoint(left, top + baseline));
	}
}


void
GutterView::MouseDown(BPoint where)
{
	if (where.y > fTextView->Bounds().Height())
		return;

	BPoint point(0, where.y + fTextView->Bounds().top);
	int32 line = fTextView->LineAt(point);
	if (line >= fTextView->NumberedLineCount())
		return;

	// The secondary button shows the line's breakpoint menu anywhere in the
	// gutter, the primary one toggles a breakpoint in the breakpoint
	// column; the window owns them.
	DocumentView* document = fTextView->Document();
	const bool hasFile = document != NULL && document->CurrentPath() != NULL
		&& Window() != NULL;
	int32 buttons = 0;
	if (Window() != NULL && Window()->CurrentMessage() != NULL)
		Window()->CurrentMessage()->FindInt32("buttons", &buttons);
	if ((buttons & B_SECONDARY_MOUSE_BUTTON) != 0) {
		if (hasFile)
			_ShowBreakpointMenu(document->CurrentPath(), line + 1, where);
		return;
	}
	if (where.x < kBreakpointColumnWidth) {
		if (!hasFile)
			return;
		BMessage message(kMsgToggleBreakpoint);
		message.AddString("path", document->CurrentPath());
		message.AddInt32("line", line + 1);
		Window()->PostMessage(&message);
		return;
	}

	fTextView->MakeFocus(true);
	fTextView->Select(fTextView->OffsetAt(line),
		fTextView->OffsetAt(line + 1));
}


BSize
GutterView::MinSize()
{
	return BLayoutUtils::ComposeSize(ExplicitMinSize(), BSize(_Width(), 0));
}


BSize
GutterView::MaxSize()
{
	return BLayoutUtils::ComposeSize(ExplicitMaxSize(),
		BSize(_Width(), B_SIZE_UNLIMITED));
}


BSize
GutterView::PreferredSize()
{
	return BLayoutUtils::ComposeSize(ExplicitPreferredSize(),
		BSize(_Width(), 0));
}


void
GutterView::LinesChanged()
{
	int32 digits = std::max(kMinDigits,
		DigitCount(fTextView->NumberedLineCount()));
	if (digits != fDigits) {
		fDigits = digits;
		InvalidateLayout();
	}
	Invalidate();
}


// Edit Condition... and Delete Breakpoint for a line with a breakpoint, Add
// Conditional Breakpoint... for one without.
void
GutterView::_ShowBreakpointMenu(const char* path, int32 line, BPoint where)
{
	BPopUpMenu* menu = new (std::nothrow) BPopUpMenu("breakpoint", false,
		false);
	if (menu == NULL)
		return;

	const bool exists = fTextView->BreakpointLines().count(line) > 0;
	BMessage* edit = new (std::nothrow) BMessage(kMsgEditBreakpointCondition);
	if (edit != NULL) {
		edit->AddString("path", path);
		edit->AddInt32("line", line);
		edit->AddBool("add", !exists);
	}
	menu->AddItem(new (std::nothrow) BMenuItem(exists
		? B_TRANSLATE("Edit Condition" B_UTF8_ELLIPSIS)
		: B_TRANSLATE("Add Conditional Breakpoint" B_UTF8_ELLIPSIS), edit));
	if (exists) {
		BMessage* remove = new (std::nothrow) BMessage(kMsgDeleteBreakpoint);
		if (remove != NULL) {
			remove->AddString("path", path);
			remove->AddInt32("line", line);
		}
		menu->AddItem(new (std::nothrow) BMenuItem(
			B_TRANSLATE("Delete Breakpoint"), remove));
	}
	menu->SetTargetForItems(Window());
	menu->SetAsyncAutoDestruct(true);
	menu->Go(ConvertToScreen(where), true, false, true);
}


void
GutterView::EditorFontChanged()
{
	const BFont font(SyntaxTheme::EditorFont());
	SetFont(&font);
	InvalidateLayout();
	Invalidate();
}


float
GutterView::_Width() const
{
	BString zeros;
	zeros.Append('0', fDigits);
	// The marker space is always reserved, so numbers never move when
	// markers appear.
	return ceilf(kMarkerInset + kMarkerDiameter
		+ StringWidth(zeros.String())
		+ 2 * be_control_look->DefaultLabelSpacing()) + 1;
}
