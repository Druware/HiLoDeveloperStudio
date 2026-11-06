/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef PROJECT_ITEM_H
#define PROJECT_ITEM_H


#include <String.h>

#include <string>
#include <vector>

#include "FileIcons.h"


// An item of the Project navigator: a group, or a file with its path
// relative to the project directory. The group path holds the names from
// the root group down: for a group its own path (empty for the root), for a
// file the path of the group that lists it. The navigator sets its icon.
class ProjectItem : public IconStringItem {
public:
								ProjectItem(const char* label,
									const char* relativePath, bool isGroup,
									const std::vector<std::string>&
										groupPath);

			const char*			RelativePath() const;
			bool				IsGroup() const;
			bool				IsRoot() const;
			const std::vector<std::string>& GroupPath() const;

private:
			BString				fRelativePath;
			bool				fIsGroup;
			std::vector<std::string> fGroupPath;
};


#endif	// PROJECT_ITEM_H
