/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef MESSAGES_H
#define MESSAGES_H


#include <SupportDefs.h>


enum {
	kMsgNewProject				= 'nPrj',
	kMsgOpenProject				= 'oPrj',
	kMsgOpenRef					= 'oRef',
		// entry_ref "refs" (one or more)
	kMsgCloseProject			= 'cPrj',
	kMsgSave					= 'save',
	kMsgSaveAll					= 'savA',
	kMsgRun						= 'run_',
	kMsgStop					= 'stop',
	kMsgBuild					= 'buld',
	kMsgClean					= 'clen',
	kMsgSelectScheme			= 'schm',
	kMsgToggleNavigator			= 'tNav',
	kMsgToggleInspector			= 'tIns',
	kMsgToggleDebugArea			= 'tDbg',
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
	kMsgNextTab					= 'nTab',
	kMsgPreviousTab				= 'pTab',
	kMsgDocumentSelected		= 'dSel',
	kMsgDocumentModified		= 'dMod',
	kMsgJumpToSymbol			= 'jSym',
		// int32 "line" (0-based)
	kMsgRescanSymbols			= 'rSym',
	kMsgStopTimeout				= 'sTmo'
};


#endif	// MESSAGES_H
