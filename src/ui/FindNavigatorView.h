/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef FIND_NAVIGATOR_VIEW_H
#define FIND_NAVIGATOR_VIEW_H


#include <GroupView.h>

#include <functional>
#include <string>
#include <vector>

#include "Project.h"


class BButton;
class BCheckBox;
class BOutlineListView;
class BStringView;
class BTextControl;


// The Find navigator: project-wide find and replace, of plain text or of
// a regular expression (see ProjectSearch.h). Selecting a match
// posts kMsgOpenFileAtLine to the window; Replace All posts
// kMsgReplaceAll, the window replaces in the editor and calls Search().
// Every method is called on the window thread.
class FindNavigatorView : public BGroupView {
public:
	// Returns true and the text of a document the editor has open, so
	// that unsaved edits are searched; false lets the search read the
	// file from disk.
	typedef std::function<bool(const std::string& absolutePath,
		std::string& text)> TextProvider;

								FindNavigatorView();
	virtual						~FindNavigatorView();

	virtual	void				AttachedToWindow();
	virtual	void				MessageReceived(BMessage* message);

			void				SetProject(const HiLo::Project& project);
									// Remembers the directory and file
									// list, then searches again when the
									// query is not empty (so that a saved
									// project keeps the results fresh) and
									// clears the results otherwise.
			void				Clear();
									// No project: clears the results and
									// disables the controls; the field
									// texts are kept.
			void				SetTextProvider(
									const TextProvider& provider);
			void				FocusField(const char* initialText);
									// NULL keeps the current text.
			void				Search();
									// Runs the current query synchronously;
									// an empty query clears the results.

private:
			void				_ClearResults();
			void				_SetStatus(const char* status);
			void				_UpdateControls();
			void				_MatchSelected();
			void				_ReplaceAll();

			BTextControl*		fFindControl;
			BTextControl*		fReplaceControl;
			BCheckBox*			fMatchCaseBox;
			BCheckBox*			fRegexBox;
			BButton*			fFindButton;
			BButton*			fReplaceAllButton;
			BOutlineListView*	fListView;
			BStringView*		fStatusView;

			bool				fHasProject;
			std::string			fDirectory;
			std::vector<std::string> fFiles;
									// Project-relative.
			TextProvider		fTextProvider;

			// The query of the current results and the absolute paths of
			// the files with matches.
			std::string			fResultQuery;
			bool				fResultMatchCase;
			bool				fResultRegex;
			std::vector<std::string> fResultPaths;
};


#endif	// FIND_NAVIGATOR_VIEW_H
