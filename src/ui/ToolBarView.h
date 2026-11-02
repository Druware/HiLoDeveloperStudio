/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef TOOL_BAR_VIEW_H
#define TOOL_BAR_VIEW_H


#include <GroupView.h>

#include <string>
#include <vector>


class BButton;
class BPopUpMenu;
class BStringView;


class ToolBarView : public BGroupView {
public:
								ToolBarView();

			void				SetActivity(const char* text);
			void				SetSchemes(
									const std::vector<std::string>& names);
									// An empty list shows "No Scheme".
			void				SetActiveScheme(const char* name);
			const char*			SchemeName() const;
			void				SetPanesVisible(bool navigator,
									bool debugArea, bool inspector);
									// Shows the pane toggles pressed for
									// the visible panes, without invoking
									// them.

private:
			void				_AddNoSchemeItem();

			BPopUpMenu*			fSchemeMenu;
			BStringView*		fActivityView;
			BButton*			fNavigatorButton;
			BButton*			fDebugAreaButton;
			BButton*			fInspectorButton;
};


#endif	// TOOL_BAR_VIEW_H
