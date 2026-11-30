/*
 * IssueDetailPane.h -- the right-hand pane of a document window.
 *
 * Stacks, top to bottom:
 *   - the read-only IssueDetailView (header rows, Description, Steps,
 *     Environment, Comments, Related Issues, Remote Links);
 *   - an action row: a "Resolve As..." pop-up for an unresolved issue, or a
 *     "Reopen" button for a resolved one;
 *   - two labelled editors, "Notes / Investigation" and "Resolution Notes".
 *
 * DEVIATION from Apple and WPF, which put the two editors between Environment
 * and Comments: a BTextView cannot host embedded controls, so here they sit
 * below the read-only text, which leaves those two sections out so nothing is
 * shown twice. Documented in the README.
 *
 * The pane never changes the model. Every edit goes to the document window as a
 * message carrying the issue's uuid (see AppMessages.h), and the window applies
 * it. Edits are sent per keystroke, as on macOS and WPF.
 *
 * The editors are written to by the pane only when the issue shown changes, or
 * when the model's text for it differs from theirs (a reload, the issue editor's
 * Save). Typing therefore never repopulates them, and the caret, selection,
 * scroll position and undo history stay put.
 */
#ifndef IHAVEISSUES_ISSUE_DETAIL_PANE_H
#define IHAVEISSUES_ISSUE_DETAIL_PANE_H

#include <View.h>

#include <issueskit/IssueModel.h>

class BButton;
class BMenuField;
class BPopUpMenu;

namespace ihaveissues {

class IssueDetailView;

class IssueDetailPane : public BView {
public:
	/*!	\param target Receives kMsgNotesEdited, kMsgResolutionEdited,
			kMsgResolveAs and kMsgReopen. It must belong to the same looper as
			this pane: they are delivered synchronously (see _Deliver).
	*/
								IssueDetailPane(const char* name,
									BHandler* target);
	virtual						~IssueDetailPane();

	virtual	void				AttachedToWindow();
	virtual	void				MessageReceived(BMessage* message);

	//! Shows one issue. \a model resolves relations to their target titles.
			void				SetIssue(const issueskit::Issue& issue,
									const issueskit::IssuesDocumentModel&
										model);

	//! Shows the "nothing selected" placeholder, with the actions and editors
	//! hidden.
			void				Clear();

private:
			class EditorView;

			void				_EditorChanged(EditorView* editor);
			void				_Deliver(BMessage& message);
	static	void				_SetShown(BView* view, bool& shown,
									bool wanted);

			BHandler*			fTarget;
			//! The uuid of the issue shown; empty when nothing is.
			std::string			fIssueID;

			IssueDetailView*	fDetailView;
			//! The action row and both editors, hidden while nothing is shown.
			BView*				fEditGroup;
			BPopUpMenu*			fResolveMenu;
			BMenuField*			fResolveField;
			BButton*			fReopenButton;
			EditorView*			fNotesView;
			EditorView*			fResolutionView;

			// Whether each of these is shown. Hide() and Show() nest, so each
			// is called only on a real change, tracked here.
			bool				fEditGroupShown;
			bool				fResolveShown;
			bool				fReopenShown;
};

} // namespace ihaveissues

#endif // IHAVEISSUES_ISSUE_DETAIL_PANE_H
