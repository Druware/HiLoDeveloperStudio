/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef TOOL_BAR_VIEW_H
#define TOOL_BAR_VIEW_H


#include <GroupView.h>
#include <String.h>

#include <string>
#include <vector>


class BButton;
class BMenuField;
class BPopUpMenu;
class BStringView;


// The window's tool bar: Build, Run, Stop and Debug, the scheme pop-up,
// the activity status and the pane toggles.
class ToolBarView : public BGroupView {
public:
								ToolBarView();

			void				SetActivity(const char* text);
									// The status text, such as "Ready".
			void				SetSchemes(
									const std::vector<std::string>& names);
									// The pop-up of SchemeMenu.h; an empty
									// list shows "No Scheme".
			void				SetActiveScheme(const char* name,
									bool canDelete);
									// Marks the scheme and shows its name;
									// an empty name shows "No Scheme".
			const char*			SchemeName() const;
									// The active scheme's, or "No Scheme".
			void				SetPanesVisible(bool navigator,
									bool debugArea, bool inspector);
									// Shows the pane toggles pressed for
									// the visible panes, without invoking
									// them.
			void				SetStopEnabled(bool enabled);
									// While an action or a debug session
									// runs.

private:
			BPopUpMenu*			fSchemeMenu;
			BMenuField*			fSchemeField;
			BString				fSchemeName;
			BStringView*		fActivityView;
			BButton*			fStopButton;
			BButton*			fNavigatorButton;
			BButton*			fDebugAreaButton;
			BButton*			fInspectorButton;
};


#endif	// TOOL_BAR_VIEW_H
