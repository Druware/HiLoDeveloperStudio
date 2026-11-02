/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef EDITOR_AREA_VIEW_H
#define EDITOR_AREA_VIEW_H


#include <Entry.h>
#include <GroupView.h>
#include <Path.h>


class BCardView;
class BStringView;
class SourceTextView;


class EditorAreaView : public BGroupView {
public:
								EditorAreaView();

			status_t			OpenFile(const entry_ref& ref);
			status_t			Save();
			bool				IsModified() const;
			const char*			CurrentPath() const;
									// NULL when no file is open.
			void				GoToLine(int32 line);
									// Lines are numbered from 1.

private:
			BStringView*		fJumpBar;
			BCardView*			fCardView;
			SourceTextView*		fTextView;
			entry_ref			fRef;
			BPath				fPath;
};


#endif	// EDITOR_AREA_VIEW_H
