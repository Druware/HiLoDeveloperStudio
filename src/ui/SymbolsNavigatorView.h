/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef SYMBOLS_NAVIGATOR_VIEW_H
#define SYMBOLS_NAVIGATOR_VIEW_H


#include <GroupView.h>

#include "Project.h"


// The Symbols navigator: every definition in the project, from ctags
// when it is installed and from SymbolScanner otherwise. Selecting one
// posts kMsgOpenFileAtLine to the window; notes go out as kMsgLogLine.
class SymbolsNavigatorView : public BGroupView {
public:
								SymbolsNavigatorView();
	virtual						~SymbolsNavigatorView();

	virtual	void				AttachedToWindow();
	virtual	void				MessageReceived(BMessage* message);

			void				SetProject(const HaikuCode::Project& project);
									// Remembers the directory and file
									// list and starts a scan.
			void				Clear();
			void				Refresh();
									// Rescans; coalesced while a scan
									// runs.
};


#endif	// SYMBOLS_NAVIGATOR_VIEW_H
