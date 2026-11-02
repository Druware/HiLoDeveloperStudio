/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ProjectItem.h"


ProjectItem::ProjectItem(const char* label, const char* relativePath,
	bool isGroup)
	:
	BStringItem(label),
	fRelativePath(relativePath),
	fIsGroup(isGroup)
{
}


const char*
ProjectItem::RelativePath() const
{
	return fRelativePath.String();
}


bool
ProjectItem::IsGroup() const
{
	return fIsGroup;
}
