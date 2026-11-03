/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef ISSUE_ITEM_H
#define ISSUE_ITEM_H


#include <String.h>
#include <StringItem.h>

#include "Diagnostic.h"


// An item of the Issues navigator: one compiler, linker or make diagnostic,
// labelled like "error: main.cpp:12: message", or "error: message" when it
// names no file.
class IssueItem : public BStringItem {
public:
								IssueItem(const char* path, int32 line,
									int32 column,
									HaikuCode::Severity severity,
									const char* message);

			const char*			Path() const;
									// Absolute, or "" for no file.
			int32				Line() const;
			int32				Column() const;
			HaikuCode::Severity	Severity() const;
			const char*			Message() const;

private:
			BString				fPath;
			int32				fLine;
			int32				fColumn;
			HaikuCode::Severity	fSeverity;
			BString				fMessage;
};


#endif	// ISSUE_ITEM_H
