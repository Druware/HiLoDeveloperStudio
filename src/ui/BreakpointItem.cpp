/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "BreakpointItem.h"

#include <Catalog.h>

#include "BreakpointTable.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "BreakpointItem"


static BString
BreakpointLabel(const char* path, int32 line, const char* condition,
	const char* projectDirectory)
{
	BString location(
		HiLo::BreakpointDisplayPath(path, projectDirectory).c_str());
	location << ":" << line;
	if (condition == NULL || condition[0] == '\0')
		return location;

	BString label(B_TRANSLATE_COMMENT("%location% when %condition%",
		"A conditional breakpoint: \"src/main.cpp:8 when count > 3\""));
	label.ReplaceFirst("%location%", location.String());
	label.ReplaceFirst("%condition%", condition);
	return label;
}


BreakpointItem::BreakpointItem(const char* path, int32 line,
	const char* condition, const char* projectDirectory)
	:
	BStringItem(BreakpointLabel(path, line, condition,
		projectDirectory).String()),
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
