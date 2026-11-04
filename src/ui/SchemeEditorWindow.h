/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef SCHEME_EDITOR_WINDOW_H
#define SCHEME_EDITOR_WINDOW_H


#include <Messenger.h>
#include <String.h>
#include <Window.h>

#include "Project.h"


class BCardLayout;
class BListView;
class BPopUpMenu;
class BTextControl;
class BTextView;


// Product > Scheme > Edit Scheme... and New Scheme...: the scheme's name and
// target at the top, the actions Build, Run, Debug and Test on the left and
// the selected action's fields on the right, as in Xcode. OK checks the
// scheme with ValidateScheme() and sends it to the main window as
// kMsgSaveScheme, which stores it; an error shows in an alert and the
// window stays open. Cancel discards the changes.
class SchemeEditorWindow : public BWindow {
public:
								SchemeEditorWindow(BMessenger mainWindow,
									BRect mainFrame,
									const HaikuCode::Project& project,
									const HaikuCode::Scheme& scheme,
									const char* originalName, bool stored);
									// originalName: the name the scheme
									// has in the selector, empty for a new
									// one; stored: it is in the project
									// file (false for a default scheme).

	virtual	void				MessageReceived(BMessage* message);

	// The scheme's fields in a message, and back.
	static	void				AddScheme(BMessage& message,
									const HaikuCode::Scheme& scheme);
	static	void				FindScheme(const BMessage& message,
									HaikuCode::Scheme& scheme);

private:
			BView*				_ConfigurationField(const char* name,
									int32 action, bool sameAsBuild,
									const std::string& selected);
			void				_MarkConfiguration(int32 action,
									const char* name);
			void				_MarkTarget(const char* name);
			void				_Save();

	static	const int32			kActionCount = 4;

			BMessenger			fMainWindow;
			HaikuCode::Project	fProject;
			BString				fOriginalName;
			BTextControl*		fNameControl;
			BPopUpMenu*			fTargetMenu;
			BListView*			fActionList;
			BCardLayout*		fCards;
			BPopUpMenu*			fConfigurationMenus[kActionCount];
				// By SchemeAction: Build, Run, Debug, Test.
			BTextView*			fArgumentsView;
			BTextView*			fEnvironmentView;
			BTextControl*		fWorkingDirectoryControl;
};


#endif	// SCHEME_EDITOR_WINDOW_H
