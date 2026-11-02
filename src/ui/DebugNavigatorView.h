/*
 * Copyright 2026, HaikuCode contributors.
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
									HaikuCode::StackFrame>& frames);
			void				Clear();
			const HaikuCode::StackFrame* FrameAt(int32 index) const;

private:
			BListView*			fListView;
			std::vector<HaikuCode::StackFrame> fFrames;
};


#endif	// DEBUG_NAVIGATOR_VIEW_H
