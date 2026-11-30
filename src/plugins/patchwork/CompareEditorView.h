// Derived from PatchWork (Druware), src/MergeWindow.h at commit 841cef5,
// which is MIT; see third_party/patchwork/PROVENANCE.md.
#ifndef COMPARE_EDITOR_VIEW_H
#define COMPARE_EDITOR_VIEW_H


#include <Alert.h>
#include <Path.h>
#include <String.h>

#include <string>
#include <vector>

#include "DiffModel.h"
#include "EditorPlugin.h"


class BButton;
class BFilePanel;
class BPopUpMenu;
class BStringView;
class BTextView;

namespace patchwork {
	class DiffTextView;
	class GutterView;
}


// The PatchWork comparison of two files in an editor tab: the left and
// right files read-only with every difference shaded and linked across a
// gutter, an editable merge pane built from each difference's choice, and
// Previous, Next, the choice and Save Patch below them. No file opens it;
// it is made on two files that differ and shown with
// EditorAreaView::ShowPluginView(). Save writes the merge to the right
// file; Save Patch writes "diff -u" of the two files to a file chosen in
// a save panel.
class CompareEditorView : public EditorPluginView {
public:
								CompareEditorView(const BPath& left,
									const BPath& right,
									const Comparison& comparison,
									const char* headPath = NULL);
									// comparison as CompareFiles() fills it
									// for files that differ. headPath, the
									// right file's path relative to its
									// repository root, when the left file
									// is its text in HEAD, which
									// WriteGitHeadFile() made: it is
									// removed with the view, and the
									// patch is labelled as git would.
	virtual						~CompareEditorView();

	virtual	void				AllAttached();
	virtual	void				MessageReceived(BMessage* message);

	virtual	status_t			OpenFile(const entry_ref& ref);
									// B_NOT_SUPPORTED: no file opens a
									// comparison.
	virtual	BString				Label() const;
									// "left ↔ right", the files' names.
	virtual	bool				IsDirty() const;
									// The merge differs from what was last
									// saved.
	virtual	status_t			Save();
									// Writes the merge to the right file,
									// atomically.

	// For the panes and the gutter.
			const std::vector<Hunk>& Hunks() const
									{ return fModel.hunks; }
			int					Selected() const { return fSelected; }
			patchwork::DiffTextView* LeftView() const { return fLeftView; }
			patchwork::DiffTextView* RightView() const
									{ return fRightView; }
			void				PaneScrolled(patchwork::DiffTextView* pane);
			void				MergeEdited();

private:
			void				_Select(int index);
			void				_SetChoice(Choice choice, bool confirmed);
			void				_Regenerate();
			void				_UpdateStatus();
			std::string			_MergeText() const;
			void				_ShowSavePatchPanel();
			void				_SavePatch(const BMessage* message);
			void				_ShowAlert(const char* title,
									const char* text, alert_type type);

			BPath				fLeftPath;
			BPath				fRightPath;
			BString				fHeadPath;
				// Empty unless the left file is the text in HEAD.
			Comparison			fModel;
			int					fSelected;
			std::vector<int>	fMergeLines;	// merge line of each hunk
			std::string			fGenerated;		// merge text last generated
			std::string			fSaved;			// merge text last saved
			bool				fDirty;
			bool				fFirstSelected;

			patchwork::DiffTextView* fLeftView;
			patchwork::DiffTextView* fRightView;
			patchwork::GutterView* fGutter;
			BTextView*			fMergeView;
			BStringView*		fStatus;
			BPopUpMenu*			fChoiceMenu;
			BButton*			fPreviousButton;
			BButton*			fNextButton;
			BButton*			fSavePatchButton;
			BFilePanel*			fSavePanel;
			bool				fSyncing;
};


#endif	// COMPARE_EDITOR_VIEW_H
