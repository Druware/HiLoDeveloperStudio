/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef APP_H
#define APP_H


#include <Application.h>
#include <Messenger.h>
#include <String.h>

#include <string>
#include <vector>

#include "Settings.h"


const char* const kApplicationSignature = "application/x-vnd.Druware-HiLo";

// The signature of HaikuCode, as HiLo was named before.
const char* const kLegacyApplicationSignature
	= "application/x-vnd.Druware-HaikuCode";


// One MainWindow per open project. The application decides which window
// opens a file: a project file goes to the window that has it open, else
// to the window that asked for it or another one without a project, else
// to a new window; any other file goes to the window whose project holds
// it, else to the most recently active one. It quits when the last window
// closes.
class App : public BApplication {
public:
								App();

	virtual	void				ReadyToRun();
	virtual	void				ArgvReceived(int32 argc, char** argv);
	virtual	void				RefsReceived(BMessage* message);
	virtual	void				MessageReceived(BMessage* message);
	virtual	void				AboutRequested();
	virtual	bool				QuitRequested();

private:
			struct WindowEntry {
				BMessenger		messenger;
				BString			projectPath;
					// Set as soon as a project file is sent to the window,
					// then as the window reports it.
				BString			projectDirectory;
				BString			title;
				int32			order;
					// Increases with each window opened.
			};

			WindowEntry*		_NewWindow();
			WindowEntry*		_FindWindow(const BMessenger& messenger);
			void				_OpenRefs(const BMessage* message,
									const BMessenger& requester);
			BMessenger			_WindowForProject(const char* path,
									const BMessenger& requester);
			BMessenger			_WindowForFile(const char* path);
			void				_WindowClosed(BMessage* message);
			std::vector<std::string> _OpenProjects() const;
			void				_SendWindowList();

			Settings			fSettings;
			std::vector<WindowEntry> fWindows;
				// The most recently active first.
			int32				fNextWindowOrder;
			bool				fOpenedFiles;
};


#endif	// APP_H
