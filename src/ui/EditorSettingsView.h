/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef EDITOR_SETTINGS_VIEW_H
#define EDITOR_SETTINGS_VIEW_H


#include <Font.h>
#include <GroupView.h>

#include "EditorPreferences.h"


class BCheckBox;
class BMenuField;
class BPopUpMenu;
class BStringView;
class BTextControl;


// The Editor section of View > Settings...: the font (the system's fixed
// font or a fixed-width family, its style and size, with a sample), the
// column marker and the current-line highlight. Nothing changes before the
// Settings window's OK reads Preferences().
class EditorSettingsView : public BGroupView {
public:
								EditorSettingsView(
									const HiLo::EditorPreferences&
										preferences);

	virtual	void				AttachedToWindow();
	virtual	void				MessageReceived(BMessage* message);

			HiLo::EditorPreferences Preferences() const;
									// As the controls show them, sanitized.

private:
			void				_BuildFamilyMenu();
			void				_BuildStyleMenu();
			void				_BuildSizeMenu();
			void				_UpdateControls();
			void				_UpdateSample();

			HiLo::EditorPreferences fPreferences;
									// The font as chosen so far; the rest
									// is read from the controls.
			BPopUpMenu*			fFamilyMenu;
			BMenuField*			fFamilyField;
			BPopUpMenu*			fStyleMenu;
			BMenuField*			fStyleField;
			BPopUpMenu*			fSizeMenu;
			BMenuField*			fSizeField;
			BStringView*		fSampleView;
			BCheckBox*			fColumnMarkerBox;
			BTextControl*		fColumnControl;
			BCheckBox*			fCurrentLineBox;
};


#endif	// EDITOR_SETTINGS_VIEW_H
