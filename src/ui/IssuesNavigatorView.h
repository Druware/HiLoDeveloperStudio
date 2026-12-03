/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef ISSUES_NAVIGATOR_VIEW_H
#define ISSUES_NAVIGATOR_VIEW_H


#include <GroupView.h>


class BListView;
class IssueItem;


// The Issues navigator: the errors, warnings and notes of the last build.
class IssuesNavigatorView : public BGroupView {
public:
								IssuesNavigatorView();

	virtual	void				AttachedToWindow();

			void				Clear();
									// Removes and deletes every issue.
			void				RemoveIssues(bool fromLanguageServer,
									const char* path = NULL);
									// Only the build's or only the
									// language servers' issues, of every
									// file or of the one at path.
			status_t			AddIssue(IssueItem* item);
									// Takes ownership of the item.
			IssueItem*			IssueAt(int32 index) const;
									// NULL for an index out of range.
			int32				CountIssues() const;

private:
			BListView*			fListView;
};


#endif	// ISSUES_NAVIGATOR_VIEW_H
