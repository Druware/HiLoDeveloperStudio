/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ProjectItem.h"


ProjectItem::ProjectItem(const char* label, const char* relativePath,
	bool isGroup, const std::vector<std::string>& groupPath)
	:
	IconStringItem(label, NULL),
	fRelativePath(relativePath),
	fIsGroup(isGroup),
	fGroupPath(groupPath)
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


bool
ProjectItem::IsRoot() const
{
	return fIsGroup && fGroupPath.empty();
}


const std::vector<std::string>&
ProjectItem::GroupPath() const
{
	return fGroupPath;
}
