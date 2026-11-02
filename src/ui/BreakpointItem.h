/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef BREAKPOINT_ITEM_H
#define BREAKPOINT_ITEM_H


#include <String.h>
#include <StringItem.h>


// An item of the Breakpoints navigator, labelled "main.cpp:8".
class BreakpointItem : public BStringItem {
public:
								BreakpointItem(const char* path, int32 line);

			const char*			Path() const;
									// Absolute.
			int32				Line() const;
									// 1-based.

private:
			BString				fPath;
			int32				fLine;
};


#endif	// BREAKPOINT_ITEM_H
