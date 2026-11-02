/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "GutterView.h"

#include <ControlLook.h>
#include <Font.h>
#include <LayoutUtils.h>
#include <String.h>
#include <algorithm>
#include <math.h>

#include "SourceTextView.h"
#include "SyntaxTheme.h"


static const int32 kMinDigits = 3;
static const float kMarkerInset = 3;
static const float kMarkerDiameter = 6;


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
	SetFont(be_fixed_font);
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

	for (int32 line = firstLine; line <= lastLine; line++) {
		BRect lineFrame = fTextView->LineFrame(line);
		float top = lineFrame.top - scrollTop;

		const SourceTextView::Annotation* annotation
			= fTextView->AnnotationAt(line);
		if (annotation != NULL) {
			SetHighColor(SyntaxTheme::AnnotationColor(annotation->severity));
			FillEllipse(BPoint(kMarkerInset + kMarkerDiameter / 2,
					top + lineFrame.Height() / 2),
				kMarkerDiameter / 2, kMarkerDiameter / 2);
		}

		BString number;
		number << line + 1;
		float left = bounds.right - padding - StringWidth(number.String());
		SetHighColor(line == currentLine
			? SyntaxTheme::GutterCurrentLineTextColor()
			: SyntaxTheme::GutterTextColor());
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


float
GutterView::_Width() const
{
	BString zeros;
	zeros.Append('0', fDigits);
	// The marker space is always reserved, so numbers never move when
	// markers appear.
	return ceilf(kMarkerInset + kMarkerDiameter
		+ be_fixed_font->StringWidth(zeros.String())
		+ 2 * be_control_look->DefaultLabelSpacing()) + 1;
}
