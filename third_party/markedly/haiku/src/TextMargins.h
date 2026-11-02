/*
 * TextMargins.h -- the margins of the editor and the preview, as BTextView
 * insets.
 *
 * Both views keep 16 at the top and bottom and give their left and right
 * insets the kit's sideMargin() for their own current width, recomputed on
 * every resize and font change. The mode is app-wide (MarkedlyApp keeps and
 * saves it); windows hear of a change as kMsgMarginsChanged.
 */
#ifndef MARKEDLY_TEXT_MARGINS_H
#define MARKEDLY_TEXT_MARGINS_H

#include <Font.h>
#include <Size.h>

#include <markedlykit/Margins.h>

class BMessage;
class BTextView;

namespace markedly {

/*!	Sets \a view's insets for \a mode at its current width; \a font is the
	view's body font, whose "0" is the column modes' character width. Does
	nothing when the insets are already those, so it is cheap on every resize.
	Returns whether they changed.
*/
bool ApplyTextMargins(BTextView* view, markedlykit::MarginMode mode,
	const BFont& font);

/*!	\a minSize, BTextView's minimum size for \a view, without the left and
	right insets BTextView adds to it. They follow the width, so they must not
	hold it up: a wide margin would otherwise stop the window, or the split
	divider, from making the view narrower than the margin it had.
*/
BSize MinSizeWithoutMargins(const BTextView* view, BSize minSize);

//! Adds \a mode to \a message as its "margins" field.
void AddMarginMode(BMessage* message, markedlykit::MarginMode mode);

//! Reads the "margins" field. Returns false, leaving \a outMode untouched,
//! when it is missing or names no mode.
bool FindMarginMode(const BMessage* message, markedlykit::MarginMode& outMode);

} // namespace markedly

#endif // MARKEDLY_TEXT_MARGINS_H
