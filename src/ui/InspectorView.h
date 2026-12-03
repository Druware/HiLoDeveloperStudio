/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef INSPECTOR_VIEW_H
#define INSPECTOR_VIEW_H


#include <GroupView.h>
#include <Messenger.h>
#include <String.h>

#include <map>
#include <string>
#include <vector>

#include "GitChanges.h"
#include "Project.h"
#include "QuickReference.h"
#include "SymbolIndex.h"


struct entry_ref;
class BCheckBox;
class BListView;
class BStringView;
class BuildRunner;
class IconTabView;
class MarkdownPreviewView;


// The right-hand pane, three icon tabs (IconTabView, their names as
// tooltips):
// - File: the file of the current document and its target membership.
// - History: the commits that changed that file (git log --follow), one
//   line each with the short hash, the date and the subject. A click on
//   one opens a window with the whole commit (git show --stat); a commit
//   whose window is open brings it to the front. Read when the tab is
//   shown, and again when another file is shown there.
// - Quick Reference: what is known about the name at the editor's caret
//   (HiLo::FindQuickReference), rendered as Markdown: its declarations
//   with their comments and parameters, the values of enum parameters,
//   links to the Haiku Book and the Be Book for the Haiku headers, and the
//   lines of the project's documents that mention it, after what the
//   language server says about it (SetServerReference()). The Haiku headers
//   are indexed with ctags the first time they are needed. Selecting the
//   tab posts kMsgQuickReferenceShown to the window, which then calls
//   SetQuickReference().
class InspectorView : public BGroupView {
public:
								InspectorView();
	virtual						~InspectorView();

	virtual	void				AttachedToWindow();
	virtual	void				MessageReceived(BMessage* message);

			void				SetFile(const entry_ref& ref);
									// The File tab shows the file's name,
									// path and type; the History tab, when
									// it is selected, reloads.
			void				SetProjectFile(
									const HiLo::Project* project,
									const char* relativePath);
									// One check box per target under
									// Target Membership; NULL removes them.
			void				Clear();
									// The File and History tabs'.

			bool				IsQuickReferenceShown() const;
									// Its tab is selected.
			void				SetQuickReference(
									const HiLo::SymbolReference& reference,
									const std::vector<HiLo::IndexedSymbol>&
										projectSymbols,
									const std::string& projectDirectory,
									const std::vector<std::string>&
										documents);
									// An empty name shows a hint.
									// Another name drops the server's
									// text.
			void				SetServerReference(
									const std::string& markdown);
									// A language server's hover text for
									// the name, shown under its title.

private:
			enum HeaderIndexState {
				kHeadersNotIndexed,
				kHeadersIndexing,
				kHeadersIndexed,
				kHeadersFailed
			};

			void				_TabSelected(int32 index);
			void				_LoadHistory();
			void				_ClearHistory();
			void				_HistoryLine(const char* line);
			void				_HistoryFinished(int32 exitCode);
			void				_ShowCommit(int32 index);

			void				_IndexHeaders();
			void				_HeadersIndexed(int32 exitCode);
			void				_ShowQuickReference();

			IconTabView*		fTabView;
			BStringView*		fNameView;
			BStringView*		fTypeView;
			BStringView*		fPathView;
			BGroupView*			fMembershipGroup;
			std::vector<BCheckBox*> fMembershipBoxes;
			BString				fRelativePath;
			BString				fFilePath;
				// Absolute; the file the File tab shows.

			BListView*			fHistoryView;
			BStringView*		fHistoryStatus;
			BuildRunner*		fHistoryRunner;
			std::vector<HiLo::GitCommit> fCommits;
			BString				fHistoryPath;
				// The file whose history is listed or being read.
			bool				fHistoryRestart;
				// The running git log was stopped for another file: its
				// output is dropped and its end starts the next one.
			std::map<std::string, BMessenger> fCommitWindows;
				// By commit hash.

			MarkdownPreviewView* fReferenceView;
			HiLo::SymbolReference fReference;
			std::vector<HiLo::IndexedSymbol> fProjectSymbols;
			std::string			fProjectDirectory;
			std::vector<std::string> fDocuments;
			std::string			fServerReference;
			bool				fReferenceShown;
				// fReference is shown as it is now; reset when the headers
				// are indexed.

			BuildRunner*		fHeaderRunner;
			HeaderIndexState	fHeaderState;
			std::vector<HiLo::IndexedSymbol> fHeaderSymbols;
			std::string			fHeaderDirectory;
			std::string			fHeaderTagsPath;
};


#endif	// INSPECTOR_VIEW_H
