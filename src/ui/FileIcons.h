/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef FILE_ICONS_H
#define FILE_ICONS_H


#include <StringItem.h>


class BBitmap;


// A list item that draws an icon before its label. Items without an icon
// leave its space blank, so that the labels of a list line up.
class IconStringItem : public BStringItem {
public:
								IconStringItem(const char* label,
									const BBitmap* icon);

			void				SetIcon(const BBitmap* icon);
									// Not owned: the icons are shared from
									// FileIcons.

	virtual	void				DrawItem(BView* owner, BRect frame,
									bool complete = false);
	virtual	void				Update(BView* owner, const BFont* font);

private:
			const BBitmap*		fIcon;
			float				fTextBaseline;
};


// The icons Tracker shows for files, by MIME type, so a project of hundreds
// of source files holds one bitmap per type. The cache lives for the
// process: its bitmaps are never deleted, which also keeps them from being
// deleted after the application is gone. Used from the window thread only.
// Every method may return NULL when there is no icon.
class FileIcons {
public:
	static	float				IconSize();
									// The side of an icon in pixels: 16 at
									// the default 12 point font.

	static	const BBitmap*		ForPath(const char* absolutePath);
	static	const BBitmap*		Folder();
	static	const BBitmap*		GenericFile();
};


#endif	// FILE_ICONS_H
