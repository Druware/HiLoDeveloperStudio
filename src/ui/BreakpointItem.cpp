/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "BreakpointItem.h"

#include "BreakpointTable.h"


static BString
BreakpointLabel(const char* path, int32 line, const char* projectDirectory)
{
	BString label(
		HiLo::BreakpointDisplayPath(path, projectDirectory).c_str());
	label << ":" << line;
	return label;
}


BreakpointItem::BreakpointItem(const char* path, int32 line,
	const char* projectDirectory)
	:
	BStringItem(BreakpointLabel(path, line, projectDirectory).String()),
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
