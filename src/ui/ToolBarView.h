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


class ToolBarView : public BGroupView {
public:
								ToolBarView();

			void				SetActivity(const char* text);
			void				SetSchemes(
									const std::vector<std::string>& names);
									// The pop-up of SchemeMenu.h; an empty
									// list shows "No Scheme".
			void				SetActiveScheme(const char* name,
									bool canDelete);
									// Marks the scheme and shows its name;
									// an empty name shows "No Scheme".
			const char*			SchemeName() const;
			void				SetPanesVisible(bool navigator,
									bool debugArea, bool inspector);
									// Shows the pane toggles pressed for
									// the visible panes, without invoking
									// them.
			void				SetStopEnabled(bool enabled);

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
