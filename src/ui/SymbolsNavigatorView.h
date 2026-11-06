/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef SYMBOLS_NAVIGATOR_VIEW_H
#define SYMBOLS_NAVIGATOR_VIEW_H


#include <GroupView.h>

#include <map>
#include <string>
#include <vector>

#include "Project.h"
#include "SymbolIndex.h"


class BListItem;
class BOutlineListView;
class BStringView;
class BTextControl;
class BuildRunner;


// The Symbols navigator: every definition in the project, from ctags
// when it is installed and from SymbolScanner otherwise, as an outline of
// the whole project nested by namespace and scope, whatever file each
// symbol is in (BuildSymbolOutline). Namespaces, classes and the other
// scopes start collapsed; while the filter holds text everything is
// expanded. Which rows the user expanded or collapsed is kept across
// rescans. Selecting a row posts kMsgOpenFileAtLine to the window; notes
// go out as kMsgLogLine.
class SymbolsNavigatorView : public BGroupView {
public:
								SymbolsNavigatorView();
	virtual						~SymbolsNavigatorView();

	virtual	void				AttachedToWindow();
	virtual	void				MessageReceived(BMessage* message);

			void				SetProject(const HiLo::Project& project);
									// Remembers the directory and file
									// list and starts a scan.
			void				Clear();
			void				Refresh();
									// Rescans; coalesced while a scan
									// runs.
			const std::vector<HiLo::IndexedSymbol>& Symbols() const;
									// The project's symbols of the last
									// scan, paths project-relative.

private:
			void				_StartScan();
			void				_ScanFinished(int32 exitCode);
			void				_ShowSymbols(
									std::vector<HiLo::IndexedSymbol>
										symbols,
									const char* note);
			void				_ApplyFilter();
			void				_AddNodes(const std::vector<
									HiLo::SymbolNode>& nodes,
									BListItem* parent,
									const std::string& parentKey,
									bool filtered);
									// parent NULL: the top level.
			void				_RememberExpanded();
			void				_EmptyList();
			void				_UpdateStatus();
			void				_OpenSelection();
			void				_Log(const char* line);

			BTextControl*		fFilterControl;
			BOutlineListView*	fListView;
			BStringView*		fStatusView;
			BuildRunner*		fRunner;

			bool				fHasProject;
			std::string			fDirectory;
			std::vector<std::string> fFiles;
			std::vector<HiLo::IndexedSymbol> fSymbols;
			std::string			fNote;
									// Shown instead of the count when the
									// built-in outline stands in for ctags.
			size_t				fShownCount;
			std::map<std::string, bool> fExpanded;
									// By row key (the names from the top
									// level down to the row), the state
									// last seen without a filter.
			bool				fListFiltered;
									// The list was built for a filter, so
									// its states are not remembered.

			std::string			fOutput;
			bool				fRunning;
			bool				fScanPending;
			uint32				fGeneration;
			uint32				fRunGeneration;
			bool				fMissingCtagsLogged;
};


#endif	// SYMBOLS_NAVIGATOR_VIEW_H
