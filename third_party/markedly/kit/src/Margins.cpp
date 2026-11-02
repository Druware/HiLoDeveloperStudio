/*
 * Margins.cpp -- the margin rule, identical in every port.
 */
#include <markedlykit/Margins.h>

#include <algorithm>
#include <cmath>

namespace markedlykit {

namespace {

//! The widest proportional margin.
const int kMaximumProportionalMargin = 96;

//! The narrowest margin, unless the view is too narrow for it.
const int kMinimumMargin = 16;

struct ModeName {
	MarginMode			mode;
	const char*			key;
};

const ModeName kModeNames[] = {
	{ MarginMode::kProportional, "proportional" },
	{ MarginMode::kColumn80, "column80" },
	{ MarginMode::kColumn100, "column100" },
	{ MarginMode::kColumn120, "column120" },
	{ MarginMode::kColumn160, "column160" }
};

} // unnamed namespace


int
marginColumns(MarginMode mode)
{
	switch (mode) {
		case MarginMode::kProportional:
			return 0;
		case MarginMode::kColumn80:
			return 80;
		case MarginMode::kColumn100:
			return 100;
		case MarginMode::kColumn120:
			return 120;
		case MarginMode::kColumn160:
			return 160;
	}
	return 0;
}


int
sideMargin(double width, MarginMode mode, double zeroWidth)
{
	if (!(width > 0))
		return 0;

	// A very narrow view keeps three quarters of its width for text.
	int lo = std::min(kMinimumMargin, (int)std::floor(width / 4));

	int columns = marginColumns(mode);
	if (columns == 0) {
		// width * 6 / 100, not width * 0.06: a midpoint such as 1275 -> 76.5
		// is then exact, and std::round takes it away from zero.
		int margin = (int)std::round(width * 6 / 100);
		return std::clamp(margin, lo, kMaximumProportionalMargin);
	}

	int margin = (int)std::floor((width - columns * zeroWidth) / 2);
	return std::max(lo, margin);
}


const char*
marginModeKey(MarginMode mode)
{
	for (const ModeName& name : kModeNames) {
		if (name.mode == mode)
			return name.key;
	}
	return kModeNames[0].key;
}


bool
marginModeFromKey(const std::string& key, MarginMode& outMode)
{
	for (const ModeName& name : kModeNames) {
		if (key == name.key) {
			outMode = name.mode;
			return true;
		}
	}
	return false;
}

} // namespace markedlykit
