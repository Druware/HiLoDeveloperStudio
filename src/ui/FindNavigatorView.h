/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef FIND_NAVIGATOR_VIEW_H
#define FIND_NAVIGATOR_VIEW_H


#include <GroupView.h>

#include <functional>
#include <string>

#include "Project.h"


// The Find navigator: project-wide find and replace. Selecting a match
// posts kMsgOpenFileAtLine to the window; Replace All posts
// kMsgReplaceAll, the window replaces in the editor and calls Search().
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

			void				SetProject(const HaikuCode::Project& project);
									// Remembers the directory and file
									// list; clears the results.
			void				Clear();
									// No project: clears everything.
			void				SetTextProvider(
									const TextProvider& provider);
			void				FocusField(const char* initialText);
									// NULL keeps the current text.
			void				Search();
									// Runs the current query; a no-op
									// while it is empty.
};


#endif	// FIND_NAVIGATOR_VIEW_H
