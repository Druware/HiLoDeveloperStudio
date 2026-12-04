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
class BListView;
class BOutlineListView;
class BTab;
class BTabView;
class BTextControl;
class BTextView;
class TerminalPane;


// The debug area: the tabs Output, Terminal and, only while a debug session
// runs (SetDebugVisible()), Debug. Output has the Console, which takes all
// build, run and debugger output, with its input field and a Clear button.
// Debug has a row of debugger buttons over a split: at the left the tabs
// Variables, Watches, Threads and Registers, at the right the tab Memory.
// Terminal has a shell in the project directory, Haiku Terminal's own view with a
// scroll bar, started when the tab is first shown, and a Restart button
// that starts a new one. Enter in the input field posts kMsgConsoleInput
// with string "text" to the window. Expanding or collapsing a row of the
// Variables or Watches pane posts kMsgDebugExpandVariable with string
// "object" and bool "expanded" to the window. A local's context menu in the
// Variables pane has Add to Watches, and Add or Enter in the Watches tab's
// field adds the expression typed: both post kMsgAddWatch with string
// "expression". Remove, Delete or Backspace, or Remove Watch in the context
// menu of a watch, posts kMsgRemoveWatch with int32 "index". A thread
// chosen in the Threads list posts kMsgDebugThreadSelected with int32
// "index" (ThreadAt()); the window ignores the thread that is current
// already, which is marked and selected. The row after the children shown
// of a large value (HiLo::Variable::more), clicked or with Enter, posts
// kMsgDebugShowMore with string "object". Registers whose value changed
// since the last stop are drawn in the failure color; a double-click on one
// (or Enter) shows the Memory tab and reads the memory the register points
// at. Read, or Enter in the address field, posts kMsgDebugReadMemory with
// the address expression while the program is paused; the window reads it
// again at each stop while the field is not empty.
class DebugAreaView : public BGroupView {
public:
								DebugAreaView();
	virtual						~DebugAreaView();

	virtual	void				AttachedToWindow();
	virtual	void				MessageReceived(BMessage* message);

			void				AppendLine(const char* line);
									// To the Console, with a newline, and
									// scrolls to the end.
			void				Clear();
									// Empties the Console.
			BString				ConsoleText() const;
									// The Console's whole text.

			// Fills the pane with the rows, keeping the scroll position and
			// the selected row.
			void				SetVariables(const std::vector<
									HiLo::Variable>& variables);
			void				ClearVariables();
			void				SetWatches(const std::vector<
									HiLo::Variable>& watches);
									// As SetVariables(), a root row for each
									// watch expression in order; a row
									// without value and type shows only the
									// expression.
			void				SetDebugVisible(bool visible);
									// Adds the Debug tab and selects it, or
									// removes it; the Output tab is then
									// selected if Debug was.
			void				ShowWatches();
									// Selects the Watches tab and focuses
									// its field; does nothing while the
									// Debug tab is not shown.
			void				SetThreads(
									const std::vector<HiLo::DebugThread>&
										threads);
									// Replaces the list and selects the
									// current thread.
			const HiLo::DebugThread* ThreadAt(int32 index) const;
									// The thread of a Threads row, or NULL.
			void				SetRegisters(
									const std::vector<HiLo::Register>&
										registers);
									// Replaces the list, keeping its
									// scroll position.
			void				SetMemory(const HiLo::MemoryBlock& memory);
									// Shows the block as a hex dump, or
									// gdb's error.
			void				SetPaused(bool paused);
									// Read is enabled only while paused;
									// otherwise the Memory tab says so.
			void				ClearThreadsAndRegisters();
									// And the memory; the address stays.
			BString				MemoryExpression() const;
									// The address field's text, trimmed.
			void				SetDebugControlsEnabled(bool stopped,
									bool running);
									// Continue and the steps while
									// stopped, Pause while running.
			bool				IsInTerminal(BView* view) const;
									// The view is the Terminal tab's shell
									// or inside it.
			void				SetTerminalDirectory(const char* directory);
									// Where the Terminal tab's shell
									// starts; a shell in another
									// directory is replaced when the tab
									// is shown, at once if it is.

private:
			void				_SetMemoryText(const char* text);
			void				_AddWatch();
			void				_UpdateWatchButtons();

			BTabView*			fTabView;
			BTabView*			fStateTabs;
			BTabView*			fOutputTabs;
			TerminalPane*		fTerminal;
			BButton*			fRestartButton;
			BButton*			fClearButton;
			BButton*			fContinueButton;
			BButton*			fPauseButton;
			BButton*			fStepOverButton;
			BButton*			fStepIntoButton;
			BButton*			fStepOutButton;
			BOutlineListView*	fVariablesView;
			BOutlineListView*	fWatchesView;
			BTextControl*		fWatchControl;
			BButton*			fAddWatchButton;
			BButton*			fRemoveWatchButton;
			BTextView*			fConsoleView;
			BTextControl*		fInputControl;
			BListView*			fThreadsView;
			BListView*			fRegistersView;
			BTextControl*		fAddressControl;
			BButton*			fReadButton;
			BTextView*			fMemoryView;
			std::vector<HiLo::DebugThread> fThreads;
			std::vector<HiLo::Register> fRegisters;
			BTab*				fDebugTab;
									// Owns the Debug pane while the
									// tab view does not.
			bool				fDebugShown;
			bool				fPaused;
};


#endif	// DEBUG_AREA_VIEW_H
