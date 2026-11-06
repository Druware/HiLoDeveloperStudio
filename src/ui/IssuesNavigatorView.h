/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef ISSUES_NAVIGATOR_VIEW_H
#define ISSUES_NAVIGATOR_VIEW_H


#include <GroupView.h>


class BListView;
class IssueItem;


class IssuesNavigatorView : public BGroupView {
public:
								IssuesNavigatorView();

	virtual	void				AttachedToWindow();

			void				Clear();
			status_t			AddIssue(IssueItem* item);
									// Takes ownership of the item.
			IssueItem*			IssueAt(int32 index) const;
			int32				CountIssues() const;

private:
			BListView*			fListView;
};


#endif	// ISSUES_NAVIGATOR_VIEW_H
