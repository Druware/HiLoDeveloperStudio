/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef DEBUG_AREA_VIEW_H
#define DEBUG_AREA_VIEW_H


#include <GroupView.h>
#include <String.h>

#include <vector>

#include "DebugSession.h"


class BButton;
class BOutlineListView;
class BTextControl;
class BTextView;


// The debug area: a row of debugger buttons, the Variables pane and the
// console with its input field. Enter in the input field posts
// kMsgConsoleInput with string "text" to the window. Expanding or
// collapsing a row of the Variables pane posts kMsgDebugExpandVariable with
// string "object" and bool "expanded" to the window.
class DebugAreaView : public BGroupView {
public:
								DebugAreaView();

	virtual	void				AttachedToWindow();
	virtual	void				MessageReceived(BMessage* message);

			void				AppendLine(const char* line);
			void				Clear();
			BString				ConsoleText() const;

			// Fills the pane with the rows, keeping the scroll position and
			// the selected row.
			void				SetVariables(const std::vector<
									HaikuCode::Variable>& variables);
			void				ClearVariables();
			void				SetDebugControlsEnabled(bool stopped,
									bool running);
									// Continue and the steps while
									// stopped, Pause while running.

private:
			BButton*			fClearButton;
			BButton*			fContinueButton;
			BButton*			fPauseButton;
			BButton*			fStepOverButton;
			BButton*			fStepIntoButton;
			BButton*			fStepOutButton;
			BOutlineListView*	fVariablesView;
			BTextView*			fConsoleView;
			BTextControl*		fInputControl;
};


#endif	// DEBUG_AREA_VIEW_H
