/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef PROJECT_ITEM_H
#define PROJECT_ITEM_H


#include <String.h>
#include <StringItem.h>


// An item of the Project navigator: a group, or a file with its path
// relative to the project directory.
class ProjectItem : public BStringItem {
public:
								ProjectItem(const char* label,
									const char* relativePath, bool isGroup);

			const char*			RelativePath() const;
			bool				IsGroup() const;

private:
			BString				fRelativePath;
			bool				fIsGroup;
};


#endif	// PROJECT_ITEM_H
