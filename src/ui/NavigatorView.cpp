/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "NavigatorView.h"

#include <Bitmap.h>
#include <Catalog.h>
#include <ControlLook.h>
#include <Font.h>
#include <IconUtils.h>
#include <LayoutBuilder.h>
#include <String.h>
#include <TabView.h>
#include <Window.h>
#include <algorithm>
#include <math.h>
#include <new>
#include <vector>

#include "BreakpointsNavigatorView.h"
#include "ChatNavigatorView.h"
#include "DebugNavigatorView.h"
#include "FindNavigatorView.h"
#include "IssuesNavigatorView.h"
#include "Messages.h"
#include "NavigatorIcons.h"
#include "ProjectNavigatorView.h"
#include "SourceControlNavigatorView.h"
#include "SymbolsNavigatorView.h"
#include "TestsNavigatorView.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "NavigatorView"


// A tab that shows an icon instead of its label. The label still names the
// tab, for the tooltip and for scripting; it is drawn only when there is no
// icon.
class NavigatorTab : public BTab {
public:
								NavigatorTab(BView* view, const char* label,
									BBitmap* icon);
	virtual						~NavigatorTab();

	virtual	void				DrawFocusMark(BView* owner, BRect frame);
	virtual	void				DrawLabel(BView* owner, BRect frame);

private:
			BBitmap*			fIcon;
};


// The navigator selector: icon tabs of equal width that share the strip,
// with the tab's label as its tooltip. A click on a tab goes through the
// window, like the View > Navigators menu.
class NavigatorTabView : public BTabView {
public:
								NavigatorTabView();

	virtual	void				Select(int32 index);
			// Selects without telling the window, for the window's own
			// switches.
			void				SelectQuietly(int32 index);

	virtual	BRect				TabFrame(int32 index) const;
	virtual	BSize				MinSize();
	virtual	bool				GetToolTipAt(BPoint point, BToolTip** _tip);

private:
			float				_MinimumTabWidth() const;

private:
			BString				fToolTipLabel;
};


// The side of a tab icon in pixels: 16 at the default 12 point font.
static float
NavigatorIconSize()
{
	return ceilf(be_plain_font->Size() * 4.0f / 3.0f);
}


// Returns NULL when the icon cannot be rendered; the tab then shows its
// label.
static BBitmap*
CreateNavigatorIcon(HaikuCode::NavigatorIcon icon)
{
	const std::vector<uint8_t> data = HaikuCode::NavigatorIconData(icon);
	if (data.empty())
		return NULL;

	const float size = NavigatorIconSize();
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
NavigatorTab::NavigatorTab(BView* view, const char* label, BBitmap* icon)
	:
	BTab(view),
	fIcon(icon)
{
	SetLabel(label);
}


NavigatorTab::~NavigatorTab()
{
	delete fIcon;
}


// Underlines the icon, where the base class underlines the label.
void
NavigatorTab::DrawFocusMark(BView* owner, BRect frame)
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
NavigatorTab::DrawLabel(BView* owner, BRect frame)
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
NavigatorTabView::NavigatorTabView()
	:
	BTabView("navigatorTabs", B_WIDTH_AS_USUAL)
{
}


void
NavigatorTabView::Select(int32 index)
{
	BTabView::Select(index);

	// The window uncollapses the pane and refreshes what needs it, then
	// comes back through SelectQuietly().
	if (Window() == NULL || Selection() < 0)
		return;

	BMessage message(kMsgShowNavigator);
	message.AddInt32("index", Selection());
	Window()->PostMessage(&message);
}


void
NavigatorTabView::SelectQuietly(int32 index)
{
	BTabView::Select(index);
}


// Equal widths that share the strip, as the pane is too narrow for the
// base class's widths; never narrower than an icon with some spacing. The
// pane only uses tabs at the top.
BRect
NavigatorTabView::TabFrame(int32 index) const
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
NavigatorTabView::MinSize()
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
NavigatorTabView::GetToolTipAt(BPoint point, BToolTip** _tip)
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
NavigatorTabView::_MinimumTabWidth() const
{
	return NavigatorIconSize() + be_control_look->DefaultLabelSpacing();
}


NavigatorView::NavigatorView()
	:
	BGroupView("navigator", B_VERTICAL, 0)
{
	// The pane must not cap the split view: its width comes from the split
	// weights and the window frame, not from its content.
	SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));

	fProjectNavigator = new (std::nothrow) ProjectNavigatorView();
	fSourceControlNavigator = new (std::nothrow) SourceControlNavigatorView();
	fSymbolsNavigator = new (std::nothrow) SymbolsNavigatorView();
	fFindNavigator = new (std::nothrow) FindNavigatorView();
	fIssuesNavigator = new (std::nothrow) IssuesNavigatorView();
	fTestsNavigator = new (std::nothrow) TestsNavigatorView();
	fDebugNavigator = new (std::nothrow) DebugNavigatorView();
	fBreakpointsNavigator = new (std::nothrow) BreakpointsNavigatorView();
	fChatNavigator = new (std::nothrow) ChatNavigatorView();

	// In the order of the enum, which is also the order of the tabs.
	BView* views[kNavigatorCount] = {
		fProjectNavigator,
		fSourceControlNavigator,
		fSymbolsNavigator,
		fFindNavigator,
		fIssuesNavigator,
		fTestsNavigator,
		fDebugNavigator,
		fBreakpointsNavigator,
		fChatNavigator
	};
	const char* labels[kNavigatorCount] = {
		B_TRANSLATE_COMMENT("Project", "Navigator tab tooltip"),
		B_TRANSLATE("Source Control"),
		B_TRANSLATE_COMMENT("Symbols", "Navigator tab tooltip"),
		B_TRANSLATE_COMMENT("Find",
			"Navigator tab tooltip: find in project"),
		B_TRANSLATE_COMMENT("Issues", "Navigator tab tooltip"),
		B_TRANSLATE_COMMENT("Tests", "Navigator tab tooltip"),
		B_TRANSLATE_COMMENT("Debug",
			"Navigator tab tooltip: the call stack while debugging"),
		B_TRANSLATE("Breakpoints"),
		B_TRANSLATE_COMMENT("Chat", "Navigator tab tooltip")
	};
	const HaikuCode::NavigatorIcon icons[kNavigatorCount] = {
		HaikuCode::NavigatorIcon::Project,
		HaikuCode::NavigatorIcon::SourceControl,
		HaikuCode::NavigatorIcon::Symbols,
		HaikuCode::NavigatorIcon::Find,
		HaikuCode::NavigatorIcon::Issues,
		HaikuCode::NavigatorIcon::Tests,
		HaikuCode::NavigatorIcon::Debug,
		HaikuCode::NavigatorIcon::Breakpoints,
		HaikuCode::NavigatorIcon::Chat
	};

	fTabView = new (std::nothrow) NavigatorTabView();
	fTabView->SetBorder(B_NO_BORDER);
	// A tab view's maximum is its container's, which the lists would cap.
	fTabView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));
	for (int32 i = 0; i < kNavigatorCount; i++) {
		BBitmap* icon = CreateNavigatorIcon(icons[i]);
		NavigatorTab* tab = new (std::nothrow) NavigatorTab(views[i],
			labels[i], icon);
		if (tab == NULL)
			delete icon;
		// Without a tab of its own, the view gets a plain one.
		fTabView->AddTab(views[i], tab);
	}

	BLayoutBuilder::Group<>(this)
		.Add(fTabView);

	ShowNavigator(kProjectNavigator);
}


void
NavigatorView::ShowNavigator(int32 index)
{
	if (index < 0 || index >= kNavigatorCount)
		return;

	fTabView->SelectQuietly(index);
}


int32
NavigatorView::VisibleNavigator() const
{
	return fTabView->Selection();
}


ProjectNavigatorView*
NavigatorView::ProjectNavigator() const
{
	return fProjectNavigator;
}


SourceControlNavigatorView*
NavigatorView::SourceControlNavigator() const
{
	return fSourceControlNavigator;
}


SymbolsNavigatorView*
NavigatorView::SymbolsNavigator() const
{
	return fSymbolsNavigator;
}


FindNavigatorView*
NavigatorView::FindNavigator() const
{
	return fFindNavigator;
}


IssuesNavigatorView*
NavigatorView::IssuesNavigator() const
{
	return fIssuesNavigator;
}


TestsNavigatorView*
NavigatorView::TestsNavigator() const
{
	return fTestsNavigator;
}


BreakpointsNavigatorView*
NavigatorView::BreakpointsNavigator() const
{
	return fBreakpointsNavigator;
}


DebugNavigatorView*
NavigatorView::DebugNavigator() const
{
	return fDebugNavigator;
}


ChatNavigatorView*
NavigatorView::ChatNavigator() const
{
	return fChatNavigator;
}
