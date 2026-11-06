/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include <Application.h>
#include <LayoutBuilder.h>
#include <StringView.h>
#include <Window.h>


static const char* kSignature = "application/x-vnd.HiLo-HelloHaiku";


int
main()
{
	BApplication application(kSignature);

	BWindow* window = new BWindow(BRect(100, 100, 400, 200), "HelloHaiku",
		B_TITLED_WINDOW, B_QUIT_ON_WINDOW_CLOSE | B_AUTO_UPDATE_SIZE_LIMITS);
	BStringView* label = new BStringView("label", "Hello, Haiku!");
	BLayoutBuilder::Group<>(window, B_VERTICAL)
		.SetInsets(B_USE_WINDOW_SPACING)
		.Add(label);
	window->Show();

	application.Run();
	return 0;
}
