/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef NAME_PROMPT_WINDOW_H
#define NAME_PROMPT_WINDOW_H


#include <Messenger.h>
#include <Window.h>


class BCheckBox;
class BTextControl;


// Asks for a name, or another line of text. OK (or Enter) sends a copy of
// the given message with the string "name" added to the target; Cancel (or
// Escape) just closes. OK does nothing with the field empty unless
// allowEmpty is set. With secret set the field shows no typed text, for a
// password. With an optionLabel the window has a check box, off at first,
// and the reply carries its state as the bool "option".
class NamePromptWindow : public BWindow {
public:
								NamePromptWindow(const char* title,
									const char* label,
									const BMessage& message,
									BMessenger target,
									const char* text = "",
									bool allowEmpty = false,
									bool secret = false,
									const char* optionLabel = NULL);

	virtual	void				MessageReceived(BMessage* message);

private:
			BTextControl*		fNameControl;
			BCheckBox*			fOptionControl;
			BMessage			fMessage;
			BMessenger			fTarget;
			bool				fAllowEmpty;
};


#endif	// NAME_PROMPT_WINDOW_H
