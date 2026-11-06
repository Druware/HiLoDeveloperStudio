/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef DEBUG_NAVIGATOR_VIEW_H
#define DEBUG_NAVIGATOR_VIEW_H


#include <GroupView.h>

#include <vector>

#include "DebugSession.h"


class BListView;


// The Debug navigator: the stack frames of the stopped program. Selecting
// one posts kMsgDebugFrameSelected with int32 "index" to the window.
class DebugNavigatorView : public BGroupView {
public:
								DebugNavigatorView();

	virtual	void				AttachedToWindow();

			void				SetFrames(const std::vector<
									HiLo::StackFrame>& frames);
									// Replaces the list, innermost first.
			void				Clear();
			const HiLo::StackFrame* FrameAt(int32 index) const;
									// The frame of a row, or NULL.

private:
			BListView*			fListView;
			std::vector<HiLo::StackFrame> fFrames;
};


#endif	// DEBUG_NAVIGATOR_VIEW_H
