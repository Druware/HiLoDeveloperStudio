// Derived from I Have Issues (Druware Software Designs),
// apps/Haiku/src/ui/MainWindow.cpp at commit fe3d470, whose source is MIT;
// see third_party/ihaveissues/PROVENANCE.md.
#ifndef ISSUES_EDITOR_VIEW_H
#define ISSUES_EDITOR_VIEW_H


#include <Entry.h>
#include <Path.h>

#include <string>

#include <issueskit/IssueModel.h>

#include "EditorPlugin.h"


class BButton;
class BOutlineListView;
class BStringItem;

namespace ihaveissues {
	class IssueDetailPane;
}


// The editor plugin of .issues documents: the list and detail pane of I
// Have Issues (third_party/ihaveissues), with the issues grouped into Open
// and Resolved, Add, Edit and Delete below them, and the selected issue
// beside them, whose notes, resolution and status are edited in place.
extern const EditorPlugin kIssuesEditorPlugin;


class IssuesEditorView : public EditorPluginView {
public:
								IssuesEditorView();
	virtual						~IssuesEditorView();

	virtual	void				AllAttached();
	virtual	void				MessageReceived(BMessage* message);

	virtual	status_t			OpenFile(const entry_ref& ref);
									// B_BAD_DATA for a file that is not an
									// issues document.
	virtual	const char*			Path() const;
	virtual	BString				Label() const;
	virtual	bool				IsDirty() const;
	virtual	status_t			Save();
									// Writes the document encoded again,
									// atomically.

private:
			void				_EmptyList();
			void				_RebuildList();
			void				_SelectionChanged();
			const issueskit::Issue* _SelectedIssue() const;

			void				_AddIssue();
			void				_EditIssue();
			void				_DeleteIssue();
			void				_ApplyIssue(const issueskit::Issue& issue);
			void				_HandleIssueEdited(BMessage* message);
			issueskit::Issue*	_IssueFromMessage(BMessage* message);
			void				_HandleTextEdited(BMessage* message);
			void				_HandleStatusChange(BMessage* message);
			void				_Edited();
			void				_ShowError(const char* title,
									const std::string& message);

			entry_ref			fRef;
			BPath				fPath;
			issueskit::IssuesDocumentModel fModel;
			bool				fDirty;
			std::string			fSelectedIssueID;

			BOutlineListView*	fListView;
			BStringItem*		fOpenGroup;
			BStringItem*		fResolvedGroup;
			ihaveissues::IssueDetailPane* fDetailPane;
			BButton*			fAddButton;
			BButton*			fEditButton;
			BButton*			fDeleteButton;
};


#endif	// ISSUES_EDITOR_VIEW_H
