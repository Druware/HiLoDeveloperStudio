/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef APP_H
#define APP_H


#include <Application.h>
#include <Messenger.h>

#include "Settings.h"


const char* const kApplicationSignature = "application/x-vnd.Druware-HiLo";

// The signature of HaikuCode, as HiLo was named before.
const char* const kLegacyApplicationSignature
	= "application/x-vnd.Druware-HaikuCode";


class App : public BApplication {
public:
								App();

	virtual	void				ReadyToRun();
	virtual	void				ArgvReceived(int32 argc, char** argv);
	virtual	void				RefsReceived(BMessage* message);
	virtual	void				AboutRequested();
	virtual	bool				QuitRequested();

private:
			status_t			_ShowWindow();
			status_t			_PostToWindow(BMessage* message);

			Settings			fSettings;
			BMessenger			fWindowMessenger;
			bool				fWindowCreated;
			bool				fOpenedFiles;
};


#endif	// APP_H
