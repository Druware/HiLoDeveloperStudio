/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "IconTabView.h"

#include <Bitmap.h>
#include <ControlLook.h>
#include <Font.h>
#include <IconUtils.h>
#include <algorithm>
#include <math.h>
#include <new>


// The side of a tab icon in pixels: 16 at the default 12 point font.
static float
TabIconSize()
{
	return ceilf(be_plain_font->Size() * 4.0f / 3.0f);
}


// Returns NULL when the icon cannot be rendered; the tab then shows its
// label.
static BBitmap*
CreateTabIcon(const std::vector<uint8_t>& data)
{
	if (data.empty())
		return NULL;

	const float size = TabIconSize();
	BBitmap* bitmap = new (std::nothrow) BBitmap(BRect(0, 0, size - 1,
		size - 1), B_RGBA32);
	if (bitmap == NULL)
		return NULL;

	if (bitmap->InitCheck() != B_OK
		|| BIconUtils::GetVectorIcon(data.data(), data.size(), bitmap)
			!= B_OK) {
		delete bitmap;
		return NULL;
	}
	return bitmap;
}


// The tab must hold its view already, so that the label set here is not
// replaced by the view's name when BTabView::AddTab() hands the view over.
IconTab::IconTab(BView* view, const char* label, BBitmap* icon)
	:
	BTab(view),
	fIcon(icon)
{
	SetLabel(label);
}


IconTab::~IconTab()
{
	delete fIcon;
}


// Underlines the icon, where the base class underlines the label.
void
IconTab::DrawFocusMark(BView* owner, BRect frame)
{
	if (fIcon == NULL) {
		BTab::DrawFocusMark(owner, frame);
		return;
	}

	const float width = fIcon->Bounds().Width();
	const float left = floorf((frame.left + frame.right - width) / 2.0f);
	const float y = frame.bottom - (IsSelected() ? 3 : 2);
	owner->SetHighColor(ui_color(B_KEYBOARD_NAVIGATION_COLOR));
	owner->StrokeLine(BPoint(left, y), BPoint(left + width, y));
}


void
IconTab::DrawLabel(BView* owner, BRect frame)
{
	if (fIcon == NULL) {
		BTab::DrawLabel(owner, frame);
		return;
	}

	const BRect bounds = fIcon->Bounds();
	const BPoint where(floorf((frame.left + frame.right - bounds.Width())
			/ 2.0f),
		floorf((frame.top + frame.bottom - bounds.Height()) / 2.0f));

	const drawing_mode mode = owner->DrawingMode();
	source_alpha alpha;
	alpha_function function;
	owner->GetBlendingMode(&alpha, &function);

	owner->SetDrawingMode(B_OP_ALPHA);
	owner->SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
	owner->DrawBitmap(fIcon, where);

	owner->SetBlendingMode(alpha, function);
	owner->SetDrawingMode(mode);
}


// The width setting does not matter: TabFrame() places the tabs.
IconTabView::IconTabView(const char* name)
	:
	BTabView(name, B_WIDTH_AS_USUAL)
{
}


// Without a tab of its own, the view gets a plain one.
void
IconTabView::AddIconTab(BView* view, const char* label,
	const std::vector<uint8_t>& iconData)
{
	BBitmap* icon = CreateTabIcon(iconData);
	IconTab* tab = new (std::nothrow) IconTab(view, label, icon);
	if (tab == NULL)
		delete icon;
	AddTab(view, tab);
}


// Equal widths that share the strip, as the pane is too narrow for the
// base class's widths; never narrower than an icon with some spacing. The
// panes only use tabs at the top.
BRect
IconTabView::TabFrame(int32 index) const
{
	const int32 count = CountTabs();
	if (index < 0 || index >= count)
		return BRect();

	const float offset = BControlLook::ComposeSpacing(B_USE_WINDOW_SPACING);
	const float width = std::max(_MinimumTabWidth(),
		floorf((Bounds().Width() - 2 * offset) / count));
	return BRect(offset + index * width, 0.0f,
		offset + (index + 1) * width - 1, TabHeight());
}


// The base class takes its minimum from the container alone, so a narrow
// pane would cut off the last tabs. The strip's own minimum is added here
// rather than as an explicit minimum, which would replace the container's.
BSize
IconTabView::MinSize()
{
	BSize size = BTabView::MinSize();
	const float strip = 2 * BControlLook::ComposeSpacing(B_USE_WINDOW_SPACING)
		+ CountTabs() * _MinimumTabWidth();
	if (size.width < strip)
		size.width = strip;
	return size;
}


// The tooltip names the tab under the pointer. Its text is only replaced
// when the pointer moves to another tab; there is none over the container
// or past the last tab.
bool
IconTabView::GetToolTipAt(BPoint point, BToolTip** _tip)
{
	for (int32 i = 0; i < CountTabs(); i++) {
		if (!TabFrame(i).Contains(point))
			continue;

		const char* label = TabAt(i)->Label();
		if (fToolTipLabel != label) {
			fToolTipLabel = label;
			SetToolTip(label);
		}
		*_tip = ToolTip();
		return *_tip != NULL;
	}

	*_tip = NULL;
	return false;
}


float
IconTabView::_MinimumTabWidth() const
{
	return TabIconSize() + be_control_look->DefaultLabelSpacing();
}
