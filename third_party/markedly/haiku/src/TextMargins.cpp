/*
 * TextMargins.cpp
 */
#include "TextMargins.h"

#include <Message.h>
#include <TextView.h>

namespace markedly {

bool
ApplyTextMargins(BTextView* view, markedlykit::MarginMode mode,
	const BFont& font)
{
	// Only the column modes need the character width, and measuring asks the
	// app_server, so a proportional resize does not.
	float zeroWidth = markedlykit::marginColumns(mode) > 0
		? font.StringWidth("0") : 0.0f;
	float side = (float)markedlykit::sideMargin(view->Bounds().Width(), mode,
		zeroWidth);
	float topBottom = (float)markedlykit::kTopBottomMargin;

	float left = 0;
	float top = 0;
	float right = 0;
	float bottom = 0;
	view->GetInsets(&left, &top, &right, &bottom);
	if (left == side && right == side && top == topBottom
		&& bottom == topBottom) {
		return false;
	}

	// SetInsets() stores the insets, invalidates the layout and the view, and
	// nothing more (read in Haiku's TextView.cpp): it does not resize the view
	// and so cannot call FrameResized() again. The layout pass it schedules
	// re-lays the text out with the new insets (BTextView::DoLayout) and
	// leaves the frame alone, because MinSizeWithoutMargins() keeps the
	// minimum independent of them. Even a repeated FrameResized() at the same
	// width would find the insets already right and stop above.
	// VERIFY: the frame is unchanged by that layout pass, and DoLayout()
	// re-wraps the text with the new insets.
	view->SetInsets(side, topBottom, side, topBottom);
	return true;
}


BSize
MinSizeWithoutMargins(const BTextView* view, BSize minSize)
{
	// VERIFY: BTextView's minimum width is three line heights plus the left
	// and right insets (BTextView::_ValidateLayoutData, Haiku master), and no
	// explicit minimum is set on these views.
	float left = 0;
	float right = 0;
	view->GetInsets(&left, NULL, &right, NULL);
	minSize.width -= left + right;
	if (minSize.width < 0)
		minSize.width = 0;
	return minSize;
}


void
AddMarginMode(BMessage* message, markedlykit::MarginMode mode)
{
	message->AddString("margins", markedlykit::marginModeKey(mode));
}


bool
FindMarginMode(const BMessage* message, markedlykit::MarginMode& outMode)
{
	const char* key = NULL;
	if (message->FindString("margins", &key) != B_OK || key == NULL)
		return false;
	return markedlykit::marginModeFromKey(key, outMode);
}

} // namespace markedly
