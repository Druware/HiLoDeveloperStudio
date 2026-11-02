/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef SYMBOLS_NAVIGATOR_VIEW_H
#define SYMBOLS_NAVIGATOR_VIEW_H


#include <GroupView.h>

#include <string>
#include <vector>

#include "Project.h"
#include "SymbolIndex.h"


class BListView;
class BStringView;
class BTextControl;
class BuildRunner;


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

private:
			void				_StartScan();
			void				_ScanFinished(int32 exitCode);
			void				_ShowSymbols(
									std::vector<HaikuCode::IndexedSymbol>
										symbols,
									const char* note);
			void				_ApplyFilter();
			void				_EmptyList();
			void				_UpdateStatus();
			void				_OpenSelection();
			void				_Log(const char* line);

			BTextControl*		fFilterControl;
			BListView*			fListView;
			BStringView*		fStatusView;
			BuildRunner*		fRunner;

			bool				fHasProject;
			std::string			fDirectory;
			std::vector<std::string> fFiles;
			std::vector<HaikuCode::IndexedSymbol> fSymbols;
			std::string			fNote;
									// Shown instead of the count when the
									// built-in outline stands in for ctags.

			std::string			fOutput;
			bool				fRunning;
			bool				fScanPending;
			uint32				fGeneration;
			uint32				fRunGeneration;
			bool				fMissingCtagsLogged;
};


#endif	// SYMBOLS_NAVIGATOR_VIEW_H
