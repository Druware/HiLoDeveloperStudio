/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef DEBUG_AREA_VIEW_H
#define DEBUG_AREA_VIEW_H


#include <GroupView.h>


class BButton;
class BTextView;


class DebugAreaView : public BGroupView {
public:
								DebugAreaView();

	virtual	void				AttachedToWindow();
	virtual	void				MessageReceived(BMessage* message);

			void				AppendLine(const char* line);
			void				Clear();

private:
			BButton*			fClearButton;
			BTextView*			fConsoleView;
};


#endif	// DEBUG_AREA_VIEW_H
