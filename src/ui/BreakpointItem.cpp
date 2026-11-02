/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "BreakpointItem.h"

#include <string.h>


static BString
BreakpointLabel(const char* path, int32 line)
{
	const char* baseName = strrchr(path, '/');
	BString label(baseName != NULL ? baseName + 1 : path);
	label << ":" << line;
	return label;
}


BreakpointItem::BreakpointItem(const char* path, int32 line)
	:
	BStringItem(BreakpointLabel(path, line).String()),
	fPath(path),
	fLine(line)
{
}


const char*
BreakpointItem::Path() const
{
	return fPath.String();
}


int32
BreakpointItem::Line() const
{
	return fLine;
}
