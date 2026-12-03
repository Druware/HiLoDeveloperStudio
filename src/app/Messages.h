/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef MESSAGES_H
#define MESSAGES_H


#include <SupportDefs.h>


enum {
	kMsgNewProject				= 'nPrj',
	kMsgOpenProject				= 'oPrj',
	kMsgOpenRef					= 'oRef',
		// entry_ref "refs" (one or more), optional bool "routed": sent by
		// the application, which chose this window for them; a project
		// file without it is passed on to the application
	kMsgWindowProjectChanged	= 'wPrj',
		// To the application: messenger "window", string "path" (the
		// window's project file, empty without one), string "directory"
		// (its project directory) and string "title" (the window's)
	kMsgWindowListChanged		= 'wLst',
		// To every project window, from the application: repeated
		// messenger "window" and string "title", the windows in the order
		// they were opened, for the Window menu
	kMsgActivateWindow			= 'wFrt',
		// To a project window from the Window menu of any of them: comes
		// to the front
	kMsgWindowActivated			= 'wAct',
		// To the application: messenger "window"
	kMsgWindowClosed			= 'wCls',
		// To the application: messenger "window", string "path" (its
		// project file, empty without one)
	kMsgChatSettingsApplied		= 'chSA',
		// To the application, which passes it on to the other windows:
		// messenger "window", the window that changed the chat settings
		// or keys; the others drop the keys they cached
	kMsgKeyBindingsApplied		= 'kbSA',
		// To the application, which passes it on to the other windows:
		// messenger "window", the window that changed the key bindings;
		// the others apply the settings' bindings to their menus
	kMsgEditorSettingsApplied	= 'edSA',
		// To the application, which passes it on to the other windows:
		// messenger "window", the window that changed the editor settings;
		// the others apply SyntaxTheme::EditorPreferences() to their
		// editors
	kMsgLanguageServerSettingsApplied = 'lsSA',
		// To the application, which passes it on to the other windows:
		// messenger "window", the window that changed the language
		// servers' commands; the others restart their servers with them
	kMsgImportBuildFile			= 'impB',
	kMsgImportRefs				= 'impR',
		// entry_ref "refs" (one Makefile or Jamfile)
	kMsgCompareFiles			= 'cmpF',
		// File > Compare Files: asks for the left file, then the right
	kMsgCompareLeftRefs			= 'cmpL',
	kMsgCompareRightRefs		= 'cmpR',
		// entry_ref "refs": the file chosen for that side
	kMsgCompareWithHead			= 'cmpH',
		// From the Source Control navigator: strings "root" (the
		// repository's) and "path" (relative to it); compares the file's
		// text in HEAD with the file
	kMsgApplyPatch				= 'aPch',
		// File > Apply Patch: asks for the patch, then the file to patch
	kMsgApplyPatchRefs			= 'aPcP',
	kMsgApplyPatchTargetRefs	= 'aPcT',
		// entry_ref "refs": the patch, the file to patch
	kMsgCloseProject			= 'cPrj',
	kMsgSave					= 'save',
	kMsgSaveAll					= 'savA',
	kMsgRun						= 'run_',
	kMsgStop					= 'stop',
	kMsgBuild					= 'buld',
	kMsgClean					= 'clen',
	kMsgSelectScheme			= 'schm',
		// string "name", an available scheme
	kMsgEditScheme				= 'scmE',
		// Opens the scheme editor on the active scheme.
	kMsgNewScheme				= 'scmN',
		// Opens the scheme editor on a new scheme for the active target.
	kMsgDeleteScheme			= 'scmD',
		// Asks before deleting the active scheme, a stored one.
	kMsgDeleteSchemeConfirmed	= 'scmX',
		// string "name", int32 "which" (the alert's button; 1 is Delete)
	kMsgSaveScheme				= 'scmS',
		// From the scheme editor: string "original" (empty for a new
		// scheme) and the scheme's fields (SchemeEditorWindow::AddScheme())
	kMsgToggleNavigator			= 'tNav',
	kMsgToggleInspector			= 'tIns',
	kMsgToggleDebugArea			= 'tDbg',
	kMsgPanesChanged			= 'pnCh',
		// A pane split view's splitter was released; panes may have
		// collapsed or expanded.
	kMsgToggleMarkdownPreview	= 'tMdP',
		// For the current tab's preview, Markdown or JSON: Editor and
		// Preview, or Editor Only when the tab shows Editor and Preview.
	kMsgSetMarkdownLayout		= 'sMdL',
		// int32 "layout" (a MarkdownLayout), for the current tab's
		// preview, Markdown or JSON
	kMsgToggleChanges			= 'tChg',
		// The current tab shows its Changes view, or its editor again.
	kMsgShowHelp				= 'sHlp',
	kMsgShowNavigator			= 'sNav',
		// int32 "index"
	kMsgNavigatorItemInvoked	= 'nInv',
	kMsgIssueSelected			= 'iSel',
	kMsgBuildOutput				= 'bOut',
		// string "line"
	kMsgBuildFinished			= 'bFin',
		// int32 "exit_code"
	kMsgRunFinished				= 'rFin',
	kMsgClearConsole			= 'cCon',
	kMsgShowFindBar				= 'sFnd',
	kMsgHideFindBar				= 'hFnd',
	kMsgFindNext				= 'fNxt',
	kMsgFindPrevious			= 'fPrv',
	kMsgFindTextChanged			= 'fTxt',
	kMsgUseSelectionForFind		= 'fSel',
	kMsgCloseFile				= 'clFl',
	kMsgCloseTab				= 'clTb',
		// int32 "index"
	kMsgNextTab					= 'nTab',
	kMsgPreviousTab				= 'pTab',
	kMsgDocumentSelected		= 'dSel',
	kMsgDocumentModified		= 'dMod',
	kMsgCheckDiskChanges		= 'dChk',
		// To the editor area; optional bool "all": every open document,
		// not only the current one
	kMsgDocumentCaretMoved		= 'dCrt',
		// From a document to the window, when its caret moved
	kMsgDocumentLoaded			= 'dLod',
	kMsgDocumentEdited			= 'dEdt',
	kMsgDocumentSaved			= 'dSav',
	kMsgDocumentClosed			= 'dCls',
		// From a document, or for Closed from the editor area, to the
		// window: string "path". Loaded after a load or reload, Edited once
		// typing pauses, for the language servers
	kMsgLanguageServerState		= 'lsSt',
		// From a language server's thread: string "server", int32 "state"
		// (an HiLo::LspSession::State), string "reason" (for Failed)
	kMsgLanguageServerDiagnostics = 'lsDg',
		// From a language server's thread: strings "server" and "path",
		// int64 "version" (-1 for none), and per diagnostic int32 "line"
		// and "character" (0-based, in the server's position encoding),
		// int32 "severity" (an HiLo::LspSeverity) and string "message"
	kMsgLanguageServerTokens	= 'lsTk',
		// From a language server's thread: strings "server" and "path",
		// int64 "version" (of the document they are for) and data "data"
		// (the semantic tokens' uint32 numbers); a failed request posts
		// nothing
	kMsgLanguageServerHover		= 'lsHv',
	kMsgLanguageServerDefinition = 'lsDf',
	kMsgLanguageServerCompletion = 'lsCm',
		// From a language server's thread, the answer to
		// LanguageServers::Ask(), also when the request failed: string
		// "path", int64 "version" and int32 "offset" of the question,
		// int32 "encoding" (an HiLo::LspPositionEncoding); Hover string
		// "markdown"; Definition per place string "file" and int32 "line"
		// and "character"; Completion per item strings "label", "detail"
		// and "text", bool "has_range" and int32 "start_line",
		// "start_character", "end_line" and "end_character"
	kMsgJumpToDefinition		= 'jDef',
	kMsgComplete				= 'cmpl',
	kMsgInsertCompletion		= 'cmIn',
		// From the completion menu: string "path", int32 "start" and
		// "end" (byte offsets of the text replaced), string "text"
	kMsgUpdateQuickReference	= 'qRUp',
		// The window's one-shot timer after the caret stopped moving
	kMsgQuickReferenceShown		= 'qRSh',
		// From the Inspector to the window, when its Quick Reference tab
		// is selected
	kMsgCheckProjectFile		= 'pChk',
		// To the main window: reload the project file when it changed on
		// disk
	kMsgJumpToSymbol			= 'jSym',
		// int32 "line" (0-based)
	kMsgRescanSymbols			= 'rSym',
	kMsgSyncPreview				= 'pSyn',
		// To a Markdown document: scroll its preview to the caret line
	kMsgJsonRowSelected			= 'jRow',
		// The JSON preview's selection changed (to its document)
	kMsgUpdateJsonPreview		= 'jUpd',
		// To a JSON document: parse the text, refresh the preview and the
		// parse annotation
	kMsgStopTimeout				= 'sTmo',
	kMsgNavigatorSelectionChanged = 'nSel',
	kMsgNewFile					= 'nFil',
	kMsgNewFileNamed			= 'nFiN',
		// string "name", strings "group" (path from the root)
	kMsgAddFiles				= 'aFil',
	kMsgAddFilesChosen			= 'aFiC',
		// entry_ref "refs", strings "group"
	kMsgNewGroup				= 'nGrp',
	kMsgNewGroupNamed			= 'nGrN',
		// string "name", strings "group"
	kMsgOpenAsText				= 'oTxt',
		// string "path", relative to the project directory: opens the
		// file in the editor whatever its type
	kMsgRemoveFromProject		= 'rFil',
	kMsgDeleteGroup				= 'dGrp',
	kMsgToggleTargetMembership	= 'tMbr',
		// strings "path" and "target", bool "member"
	kMsgShowProjectEditor		= 'sPrE',
	kMsgBuildSettingChanged		= 'bSet',
		// strings "target", "scope" ("target", "configuration:<name>" or
		// "base:<name>"), "setting" and "value"
	kMsgToggleBreakpoint		= 'tBrk',
		// string "path", int32 "line" (1-based)
	kMsgDeleteBreakpoint		= 'dBrk',
		// string "path", int32 "line" (1-based)
	kMsgDeleteAllBreakpoints	= 'dABk',
	kMsgBreakpointsMoved		= 'mBrk',
		// string "path", int32 "line" (1-based, repeated), int32
		// "first_line" and "delta" (the edit, as for
		// HiLo::MovedBreakpointLine(), so that conditions move along)
	kMsgToggleBreakpointAtCaret	= 'tBkC',
		// Debug > Toggle Breakpoint: on the current editor's caret line
	kMsgEditBreakpointCondition	= 'eBkC',
		// string "path", int32 "line" (1-based), optional bool "add" (set
		// the breakpoint with the condition if there is none): asks for
		// the condition
	kMsgSetBreakpointCondition	= 'sBkC',
		// string "path", int32 "line", string "name" (the condition, empty
		// for none), optional bool "add"
	kMsgBreakpointSelected		= 'sBrk',
		// int32 "index"
	kMsgConsoleInput			= 'cInp',
		// string "text"
	kMsgDebug					= 'dbg_',
	kMsgDebugOutput				= 'dOut',
		// string "line"
	kMsgDebugFinished			= 'dFin',
		// int32 "exit_code"
	kMsgDebugContinue			= 'dCnt',
	kMsgDebugPause				= 'dPau',
	kMsgDebugStepOver			= 'dSOv',
	kMsgDebugStepInto			= 'dSIn',
	kMsgDebugStepOut			= 'dSOu',
	kMsgDebugStop				= 'dStp',
	kMsgDebugThreadSelected		= 'dThr',
		// From the debug area's Threads tab: int32 "index" (the list's
		// selection, DebugAreaView::ThreadAt())
	kMsgDebugReadMemory			= 'dMem',
		// From the debug area's Memory tab: string "expression", the
		// address
	kMsgDebugFrameSelected		= 'dFrm',
		// int32 "index"
	kMsgDebugExpandVariable		= 'dVar',
		// string "object" (gdb variable object), bool "expanded"
	kMsgDebugShowMore			= 'dMor',
		// string "object": the next children of a large object, from the
		// row after those shown
	kMsgAddWatch				= 'aWch',
		// string "expression"; without it, from Debug > Add Selection to
		// Watches, the current editor's selection
	kMsgRemoveWatch				= 'rWch',
		// int32 "index", of the watch expression
	kMsgDebugStopTimeout		= 'dTmo',
	kMsgOpenFileAtLine			= 'oFaL',
		// string "path" (absolute), int32 "line" (1-based), optional int32
		// "column" (0-based byte offset in the line) and int32 "length"
		// (bytes to select), optional bool "changes" (open the file in its
		// Changes view)
	kMsgLogLine					= 'logL',
		// string "line", appended to the console
	kMsgSourceControlRefreshed	= 'scRf',
		// The Source Control navigator read the repository status again.
	kMsgFindInProject			= 'fPrj',
	kMsgReplaceAll				= 'rAll',
		// strings "query" and "replacement", bool "matchCase", string
		// "path" (repeated, absolute)
	kMsgTest					= 'test',
		// optional strings "target" and "name" (a test's full name or a
		// suite path, with "target" only); none for every unit-test target
	kMsgTestsFinished			= 'tsFn',
		// string "target", int32 "exit_code", int32 "passed", "failed" and
		// "errors" (-1 when no summary was seen)
	kMsgNewUnitTestTarget		= 'nUTT',
	kMsgNewUnitTestTargetNamed	= 'nUTN',
		// string "name"
	kMsgShowSettings			= 'sCht',
	kMsgEditorSettingsChanged	= 'edSC',
		// From the Settings window: the editor preferences
		// (Settings::AddEditorPreferences())
	kMsgKeyBindingsChanged		= 'kbSC',
		// From the Settings window: string "bindings", the key map as
		// HiLo::KeyMapToText() writes it
	kMsgLanguageServerSettingsChanged = 'lsSC',
		// From the Settings window: string "commands", the chosen server
		// commands as HiLo::LanguageServerCommandsText() writes them
	kMsgChatSettingsChanged		= 'chSC',
		// string "model" and string "endpoint" (its endpoint's id, empty
		// for the Anthropic API), string "endpoints" (the configured
		// endpoints as JSON, HiLo::ChatEndpointsToJson()), optional
		// string "key" (an Anthropic API key for the key store), and
		// repeated strings "endpoint_key_id" and "endpoint_key" (the key
		// of an endpoint for the key store)
	kMsgChatRemoveKey			= 'chRK',
		// Removes the Anthropic API key from the key store, or with string
		// "endpoint" (and string "variable", its key's environment
		// variable) the key of that endpoint, answered with a reply
	kMsgChatKeyStatus			= 'chKS'
		// To the Settings window, after a key was removed or stored:
		// bool "stored" (the key store has a key) and bool "environment"
		// (ANTHROPIC_API_KEY is set); as the reply about an endpoint's key
		// with string "endpoint" and "environment" for its variable
};


#endif	// MESSAGES_H
