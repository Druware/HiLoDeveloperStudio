/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef SOURCE_CONTROL_NAVIGATOR_VIEW_H
#define SOURCE_CONTROL_NAVIGATOR_VIEW_H


#include <GroupView.h>

#include "Project.h"


// The Source Control navigator: the git branch and the changed files of
// the project's repository, with a commit field. Selecting a file posts
// kMsgOpenFileAtLine to the window; git output goes out as kMsgLogLine.
class SourceControlNavigatorView : public BGroupView {
public:
								SourceControlNavigatorView();
	virtual						~SourceControlNavigatorView();

	virtual	void				AttachedToWindow();
	virtual	void				MessageReceived(BMessage* message);

			void				SetProject(const HaikuCode::Project& project);
									// Remembers the directory and
									// refreshes.
			void				Clear();
			void				Refresh();
									// Runs git status again; coalesced
									// while git runs.
};


#endif	// SOURCE_CONTROL_NAVIGATOR_VIEW_H
