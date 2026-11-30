/*
 * AppMessages.h -- every BMessage `what` constant the app defines.
 *
 * Four-character codes, Be API convention. Kept in one header so a collision is
 * visible at a glance.
 */
#ifndef IHAVEISSUES_APP_MESSAGES_H
#define IHAVEISSUES_APP_MESSAGES_H

#include <SupportDefs.h>

// The application signature. Must match IHaveIssues.rdef and the Makefile.
#define kApplicationSignature "application/x-vnd.Druware-IHaveIssues"

// The MIME type of a .issues document.
#define kIssuesMimeType "application/x-vnd.Druware-issues"

// The product name, as the About window, the Help window and feedback mail
// show it. Matches short_info in IHaveIssues.rdef.
#define kApplicationName "I Have Issues"

enum {
	// File menu
	kMsgNewDocument				= 'nwdc',
	kMsgOpenDocument			= 'opdc',
	kMsgSaveDocument			= 'save',
	kMsgSaveDocumentAs			= 'svas',
	kMsgExportMarkdown			= 'expm',
	kMsgImportMarkdown			= 'impm',
	kMsgReloadDocument			= 'rldc',

	// File panel replies. B_SAVE_REQUESTED carries a "purpose" int32 naming
	// which panel replied, because one window owns three save panels.
	//
	// The Open Recent items send kMsgOpenPanelDone too, so a recent document is
	// opened exactly the way one picked in the Open panel is.
	kMsgSavePanelDone			= 'svpd',
	kMsgOpenPanelDone			= 'oppd',

	//! The node monitor has been quiet for the settle delay: look at the file.
	kMsgFileSettled				= 'fset',

	// Save-panel purposes, sent as "purpose" in kMsgSavePanelDone.
	kPurposeSaveDocument		= 'pssd',
	kPurposeExportMarkdown		= 'psem',

	// Open-panel purposes, sent as "purpose" in kMsgOpenPanelDone.
	kPurposeOpenDocument		= 'poop',
	kPurposeImportMarkdown		= 'poim',

	// Issue actions
	kMsgAddIssue				= 'adis',
	kMsgEditIssue				= 'edis',
	kMsgDeleteIssue				= 'dlis',
	kMsgIssueSelected			= 'isse',
	kMsgIssueInvoked			= 'issi',
	//! From IssueEditWindow. Carries "issue" (a string of JSON).
	kMsgIssueEdited				= 'issd',

	// Detail pane edits, from IssueDetailPane to the document window. Each
	// carries the issue's "uuid" (a string); the window owns the model and
	// applies the change. The two text edits also carry the editor's whole
	// "text" (a string), Resolve As carries the ResolutionKind index as "kind"
	// (an int32). The pane's own controls send it kMsgResolveAs and kMsgReopen
	// without a uuid; the pane adds it before passing them on.
	kMsgNotesEdited				= 'nted',
	kMsgResolutionEdited		= 'rned',
	kMsgResolveAs				= 'rsas',
	kMsgReopen					= 'ropn',

	// Project menu
	kMsgShowProjectSettings		= 'prst',
	//! From ProjectSettingsWindow. Carries "name" and "summary" (strings).
	kMsgProjectSettingsSaved	= 'prsv',

	// Dialog buttons. The destructive confirmations (delete an issue, replace a
	// document with an import) use BAlert::Go() synchronously instead, so they
	// need no message of their own.
	kMsgCancel					= 'canc',
	kMsgSave					= 'sved',

	//! From IssueEditWindow and ProjectSettingsWindow, once each, as they are
	//! destroyed: the document window defers automatic reloads while any of
	//! them is open.
	kMsgDialogClosed			= 'dgcl',

	// Help menu. Help goes to the application, which owns the one Help
	// window; Send Feedback goes to the document window, which the feedback
	// window is modal to. About is the system's B_ABOUT_REQUESTED.
	kMsgShowHelp				= 'shlp',
	kMsgShowFeedback			= 'sfbk',

	// Send Feedback window: Summary or Details changed, and Open in Mail.
	kMsgFeedbackChanged			= 'fbch',
	kMsgFeedbackSend			= 'fbsd',

	//! A document window telling the app it is going away.
	kMsgWindowClosed			= 'wncl'
};

#endif // IHAVEISSUES_APP_MESSAGES_H
