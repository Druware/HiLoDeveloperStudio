/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef ICON_TAB_VIEW_H
#define ICON_TAB_VIEW_H


#include <String.h>
#include <TabView.h>

#include <cstdint>
#include <vector>


class BBitmap;


// A tab that shows an icon instead of its label. The label still names the
// tab, for the tooltip and for scripting; it is drawn only when there is no
// icon. The tab owns the icon.
class IconTab : public BTab {
public:
								IconTab(BView* view, const char* label,
									BBitmap* icon);
	virtual						~IconTab();

	virtual	void				DrawFocusMark(BView* owner, BRect frame);
	virtual	void				DrawLabel(BView* owner, BRect frame);

private:
			BBitmap*			fIcon;
};


// The icon tabs of a narrow pane, the Navigator's and the Inspector's:
// tabs of equal width that share the strip at the top, never narrower than
// an icon with some spacing, with the tab's label as its tooltip.
class IconTabView : public BTabView {
public:
								IconTabView(const char* name);

			void				AddIconTab(BView* view, const char* label,
									const std::vector<uint8_t>& iconData);
									// iconData: HVIF; a tab whose icon
									// cannot be rendered shows its label.

	virtual	BRect				TabFrame(int32 index) const;
	virtual	BSize				MinSize();
	virtual	bool				GetToolTipAt(BPoint point, BToolTip** _tip);

private:
			float				_MinimumTabWidth() const;

			BString				fToolTipLabel;
};


#endif	// ICON_TAB_VIEW_H
