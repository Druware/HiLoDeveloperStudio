/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef NEW_PROJECT_WINDOW_H
#define NEW_PROJECT_WINDOW_H


#include <Messenger.h>
#include <String.h>
#include <Window.h>


class BButton;
class BFilePanel;
class BListView;
class BTextControl;


// The New Project assistant: a template, a name, a signature and a location.
// Create makes the project and asks the main window to open it.
class NewProjectWindow : public BWindow {
public:
								NewProjectWindow(BMessenger mainWindow);
	virtual						~NewProjectWindow();

	virtual	void				MessageReceived(BMessage* message);

private:
			void				_TemplateChanged();
			void				_NameChanged();
			void				_UpdateCreateButton();
			void				_ChooseLocation();
			void				_Create();

			BMessenger			fMainWindow;
			BListView*			fTemplateList;
			BTextControl*		fNameControl;
			BTextControl*		fSignatureControl;
			BTextControl*		fLocationControl;
			BButton*			fCreateButton;
			BFilePanel*			fLocationPanel;
			BString				fAutomaticSignature;
};


#endif	// NEW_PROJECT_WINDOW_H
