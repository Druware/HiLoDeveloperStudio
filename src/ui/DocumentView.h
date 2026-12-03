/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef DOCUMENT_VIEW_H
#define DOCUMENT_VIEW_H


#include <Entry.h>
#include <GroupView.h>
#include <Path.h>

#include <set>
#include <string>
#include <vector>

#include "FileChange.h"
#include "LineDiff.h"
#include "MarkdownLayout.h"
#include "SourceTextView.h"
#include "SymbolScanner.h"


class BCardView;
class BMenuField;
class BMessageRunner;
class BPopUpMenu;
class BSplitView;
class BString;
class BStringView;
class BuildRunner;
class DiffView;
class JsonPreviewView;
class MarkdownPreviewView;


// One open file in an editor tab: the jump bar (path and symbols), the
// gutter and the source text view. A Markdown document has no gutter, wraps
// its lines and shows its rendered preview beside the text in a split; a
// JSON document shows the structured preview of its value tree beside the
// text. The pane layout of either shows the text, the preview or both. In
// a git repository the text is compared with HEAD: the gutter marks the
// changed lines, and the Changes view, shown instead of the editor, lists
// the diff. A read-only document cannot be edited, so it never becomes
// modified, and its jump bar says that it is read-only.
class DocumentView : public BGroupView {
public:
								DocumentView(HiLo::SourceLanguage language
									= HiLo::SourceLanguage::None,
									bool readOnly = false);
	virtual						~DocumentView();

	virtual	void				AttachedToWindow();
	virtual	void				MessageReceived(BMessage* message);

			status_t			OpenFile(const entry_ref& ref);
									// Loads the file, unmodified, without
									// undo history, its language by its
									// extension, and compares it with
									// HEAD again; B_FILE_TOO_LARGE from
									// 2 GB on.
			status_t			Save();
									// Asks first when the file changed on
									// disk since it was loaded or saved;
									// B_CANCELED when the user cancels.
			bool				IsModified() const;
			bool				IsReadOnly() const;
			const char*			CurrentPath() const;
									// NULL until a file is open.
			const entry_ref&	Ref() const;
			bool				CheckDiskChange(BString& logLine);
									// Compares the file on disk with the
									// one loaded or saved last: reloads an
									// unmodified document, asks before
									// reloading a modified one. True when
									// the text was reloaded; logLine gets
									// a line for the console, or "".
			void				GoToLine(int32 line);
									// Lines are numbered from 1; selects
									// the line without its newline.
			void				SelectRange(int32 line, int32 column,
									int32 length);
									// The column is a byte offset from 0
									// within the 1-based line; a length
									// of 0 places the caret.
			void				SetAnnotations(const std::vector<
									SourceTextView::Annotation>&
										annotations);
									// The issues shown in the text; a JSON
									// document adds its parse error.
			void				ClearAnnotations();
									// All but a JSON parse error.
			void				SetBreakpointLines(
									const std::set<int32>& lines);
			void				SetExecutionLine(int32 line);
									// 1-based; 0 for none.
			SourceTextView*		TextView() const;
			HiLo::SourceLanguage Language() const;
									// Of the file, by its extension.

			bool				HasPreview() const;
									// True for a Markdown or a JSON
									// document.
			void				SetPaneLayout(MarkdownLayout layout);
									// Does nothing without a preview.
			MarkdownLayout		PaneLayout() const;
									// kEditorOnly without a preview.
			bool				IsPreviewVisible() const;
									// False without a preview.
			void				RevealEditor();
									// Preview Only becomes Editor and
									// Preview, and the Changes view gives
									// way to the editor; for what acts on
									// the text.

			void				RefreshChanges();
									// Reads the file from HEAD again, in
									// the background; coalesced while git
									// runs.
			bool				HasChanges() const;
									// The text, unsaved edits included,
									// differs from HEAD.
			bool				IsShowingChanges() const;
									// The Changes view is shown instead of
									// the editor.
			void				SetChangesVisible(bool visible);
									// The editor keeps its selection and
									// scroll position meanwhile.

			void				TextChanged();
			void				CaretMoved();
			void				EditorScrolled();
			void				BreakpointsMoved(int32 firstLine,
									int32 lineDelta);
									// All called by the text view; see
									// HiLo::MovedBreakpointLine().

private:
			// One git process at a time: file info finds the repository
			// and the file's path in it, show reads the file from HEAD.
			enum ChangesStep {
				kChangesStepNone,
				kChangesStepFileInfo,
				kChangesStepShow
			};

			void				_ScrollToLine(int32 line);
			void				_RescanSymbols();
			void				_MarkSymbol();
			void				_RenderPreview();
			void				_SchedulePreviewSync();
			void				_SyncPreview();
			void				_ScheduleJsonUpdate();
			void				_UpdateJsonPreview();
			void				_ShowParseAnnotation();
			void				_JumpToSelectedRow();
			bool				_IsSplitItemVisible(int32 index) const;
			status_t			_ReadDiskStamp(
									HiLo::FileStamp& stamp) const;
									// A missing file is B_OK with a stamp
									// that does not exist.
			bool				_AskToReload();
			bool				_ConfirmOverwrite();
			status_t			_Reload();
			void				_StartChangesRefresh();
			void				_StartChangesStep(ChangesStep step);
			void				_ChangesStepFinished(int32 exitCode);
			void				_FileInfoFinished(int32 exitCode);
			void				_ShowFinished(int32 exitCode);
			void				_ChangesFailed(const char* error);
			void				_ChangesSequenceEnded();
			void				_ScheduleChangesUpdate();
			void				_TellWindow(uint32 what);
									// With the path, when there is one.
			void				_UpdateChanges();
			void				_RecomputeChanges();

			BStringView*		fPathView;
			BPopUpMenu*			fSymbolMenu;
			BMenuField*			fSymbolField;
			SourceTextView*		fTextView;
			BSplitView*			fPreviewSplit;
									// NULL unless Markdown or JSON.
			MarkdownPreviewView* fPreview;
									// NULL unless Markdown.
			JsonPreviewView*	fJsonPreview;
									// NULL unless JSON.
			entry_ref			fRef;
			BPath				fPath;
			HiLo::SourceLanguage fLanguage;
			std::vector<HiLo::Symbol> fSymbols;
			BMessageRunner*		fRescanRunner;
			BMessageRunner*		fPreviewSyncRunner;
									// Pending while a preview sync waits.
			BMessageRunner*		fJsonUpdateRunner;
									// Pending while a JSON update waits.
			BMessageRunner*		fEditedRunner;
									// Pending until typing pauses, then the
									// window hears kMsgDocumentEdited.
			bool				fHasParseError;
			SourceTextView::Annotation fParseAnnotation;
									// Of the last JSON parse, when it
									// failed.
			bool				fReadOnly;
			bool				fReportedModified;
			HiLo::FileStamp fDiskStamp;
									// Of the file as loaded or saved last,
									// or as last seen after Keep Mine.
			bool				fDiskChangedSinceLoad;
									// Keep Mine: the next Save warns.
			bool				fReportedDeleted;

			BCardView*			fCards;
				// The editor, or the Changes view.
			DiffView*			fDiffView;
			BuildRunner*		fGitRunner;
				// Created on attachment.
			BMessageRunner*		fChangesRunner;
				// Pending while a recomputation waits for typing to pause.
			std::string			fGitRoot;
			std::string			fGitPath;
				// Relative to fGitRoot.
			std::vector<std::string> fCommittedLines;
			std::vector<std::string> fGitOutput;
				// The lines of the running step.
			bool				fCommittedKnown;
				// fCommittedLines are those of HEAD (none for a file not
				// in HEAD), or the file is in no repository.
			bool				fInRepository;
			bool				fChangesErrorLogged;
				// git's failure was logged for this file.
			HiLo::LineDiff		fChanges;
			ChangesStep			fChangesStep;
			int32				fChangesGeneration;
				// Bumped when a file is opened or reloaded.
			int32				fChangesRunGeneration;
				// fChangesGeneration when the running sequence started.
			bool				fChangesRefreshPending;
};


#endif	// DOCUMENT_VIEW_H
