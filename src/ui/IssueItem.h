/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef ISSUE_ITEM_H
#define ISSUE_ITEM_H


#include <String.h>
#include <StringItem.h>

#include "Diagnostic.h"


// An item of the Issues navigator: one compiler, linker or make diagnostic,
// or one of a language server about an open file, labelled like
// "error: main.cpp:12: message", or "error: message" when it names no file.
class IssueItem : public BStringItem {
public:
								IssueItem(const char* path, int32 line,
									int32 column,
									HiLo::Severity severity,
									const char* message,
									bool fromLanguageServer = false);

			const char*			Path() const;
									// Absolute, or "" for no file.
			int32				Line() const;
			int32				Column() const;
			HiLo::Severity		Severity() const;
			const char*			Message() const;
			bool				IsFromLanguageServer() const;

private:
			BString				fPath;
			int32				fLine;
			int32				fColumn;
			HiLo::Severity		fSeverity;
			BString				fMessage;
			bool				fFromLanguageServer;
};


#endif	// ISSUE_ITEM_H
