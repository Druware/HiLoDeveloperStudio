/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "HaikuCodeIcon.h"

#include <utility>
#include <vector>


namespace HaikuCode {


enum {
	kBorderStyle = 0,
	kBackgroundStyle,
	kChevronStyle
};

enum {
	kBorderPath = 0,
	kBackgroundPath,
	kLeftChevronPath,
	kRightChevronPath
};


static HvifPath
ClosedPath(const std::vector<std::pair<float, float>>& points)
{
	HvifPath path;
	path.points = points;
	path.closed = true;
	return path;
}


HvifIcon
HaikuCodeIcon()
{
	HvifIcon icon;
	icon.styles = {
		{ 30, 70, 160, 255 },
		{ 51, 102, 204, 255 },
		{ 255, 255, 255, 255 }
	};

	icon.paths = {
		ClosedPath({ { 4, 4 }, { 60, 4 }, { 60, 60 }, { 4, 60 } }),
		ClosedPath({ { 7, 7 }, { 57, 7 }, { 57, 57 }, { 7, 57 } }),
		ClosedPath({ { 25, 18 }, { 11, 32 }, { 25, 46 }, { 29, 42 },
			{ 19, 32 }, { 29, 22 } }),
		ClosedPath({ { 39, 18 }, { 53, 32 }, { 39, 46 }, { 35, 42 },
			{ 45, 32 }, { 35, 22 } })
	};

	icon.shapes = {
		{ kBorderStyle, { kBorderPath } },
		{ kBackgroundStyle, { kBackgroundPath } },
		{ kChevronStyle, { kLeftChevronPath, kRightChevronPath } }
	};
	return icon;
}


} // namespace HaikuCode
