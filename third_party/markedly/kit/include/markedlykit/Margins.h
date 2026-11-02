/*
 * Margins.h -- the margins of the editor and the preview.
 *
 * The top and bottom margins are fixed. The left and right margins are equal
 * and follow the width of the view they belong to, by one of five modes the
 * user picks in View > Margins: proportional to the width, or wide enough to
 * centre a column of 80, 100, 120 or 160 characters. The arithmetic is here
 * so it is tested without Haiku; the views only measure their width and
 * font and apply the result as insets.
 */
#ifndef MARKEDLYKIT_MARGINS_H
#define MARKEDLYKIT_MARGINS_H

#include <string>

namespace markedlykit {

enum class MarginMode {
	kProportional,		//!< the default
	kColumn80,
	kColumn100,
	kColumn120,
	kColumn160
};

const MarginMode kDefaultMarginMode = MarginMode::kProportional;

//! The top and bottom margin of both views, whatever the mode.
const int kTopBottomMargin = 16;

//! N for a Readable Column mode; 0 for kProportional.
int marginColumns(MarginMode mode);

/*!	The left (and right) margin, in whole units, of a view \a width wide.

	Let lo = min(16, floor(width / 4)); a width of 0 or less gives 0.
	kProportional: clamp(round(width * 6 / 100), lo, 96), rounding half away
	from zero. A column of N characters: max(lo, floor((width - N *
	\a zeroWidth) / 2)).

	\param zeroWidth The advance width of "0" in the view's own body font at
		its current size (the CSS `ch` unit). Unused by kProportional.
*/
int sideMargin(double width, MarginMode mode, double zeroWidth);

//! The name \a mode is stored and sent under: "proportional", "column80",
//! "column100", "column120", "column160".
const char* marginModeKey(MarginMode mode);

//! The mode named \a key. Returns false, leaving \a outMode untouched, for
//! any other string.
bool marginModeFromKey(const std::string& key, MarginMode& outMode);

} // namespace markedlykit

#endif // MARKEDLYKIT_MARGINS_H
