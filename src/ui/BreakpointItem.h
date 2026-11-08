/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef BREAKPOINT_ITEM_H
#define BREAKPOINT_ITEM_H


#include <String.h>
#include <StringItem.h>


// An item of the Breakpoints navigator, labelled "src/main.cpp:8": the
// path relative to the project directory, or the full path outside it,
// followed by the condition, if there is one.
class BreakpointItem : public BStringItem {
public:
								BreakpointItem(const char* path, int32 line,
									const char* condition,
									const char* projectDirectory);

			const char*			Path() const;
									// Absolute.
			int32				Line() const;
									// 1-based.

private:
			BString				fPath;
			int32				fLine;
};


#endif	// BREAKPOINT_ITEM_H
