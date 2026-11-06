/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef FIND_BAR_H
#define FIND_BAR_H


#include <GroupView.h>


class BCheckBox;
class BStringView;
class BTextControl;


// The editor's find bar. Its controls post kMsgFindNext, kMsgFindPrevious,
// kMsgFindTextChanged and kMsgHideFindBar to the window; Enter in the field
// finds next and Escape hides the bar.
class FindBar : public BGroupView {
public:
								FindBar();

			const char*			Text() const;
			void				SetText(const char* text);
									// The text to find.
			bool				MatchCase() const;
									// The Match Case box is checked.
			void				SetStatus(const char* status);
									// The text beside the field, such as
									// "2 of 5" or "Not found".
			void				FocusField();
									// Focuses the field and selects its
									// text.

private:
			BTextControl*		fTextControl;
			BCheckBox*			fMatchCaseBox;
			BStringView*		fStatusView;
};


#endif	// FIND_BAR_H
