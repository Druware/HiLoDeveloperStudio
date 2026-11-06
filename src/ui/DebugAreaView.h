/*
 * Copyright 2026, HiLo Developer Studio contributors.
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
class BTabView;
class BTextControl;
class BTextView;
class TerminalPane;


// The debug area: two tabs. Debug has a row of debugger buttons, the
// Variables pane and the console with its input field; Terminal has a
// shell in the project directory, Haiku Terminal's own view with a scroll
// bar, started when the tab is first shown, and a Restart button that
// starts a new one. Enter in the input field posts kMsgConsoleInput
// with string "text" to the window. Expanding or collapsing a row of the
// Variables pane posts kMsgDebugExpandVariable with string "object" and
// bool "expanded" to the window.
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
									HiLo::Variable>& variables);
			void				ClearVariables();
			void				SetDebugControlsEnabled(bool stopped,
									bool running);
									// Continue and the steps while
									// stopped, Pause while running.
			void				SetTerminalDirectory(const char* directory);
									// Where the Terminal tab's shell
									// starts; a shell in another
									// directory is replaced when the tab
									// is shown, at once if it is.

private:
			BTabView*			fTabView;
			TerminalPane*		fTerminal;
			BButton*			fRestartButton;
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
