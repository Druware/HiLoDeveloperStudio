/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef KEY_BINDINGS_VIEW_H
#define KEY_BINDINGS_VIEW_H


#include <GroupView.h>
#include <String.h>

#include <string>
#include <vector>

#include "KeyBindings.h"


struct entry_ref;
class BButton;
class BFilePanel;
class BMessage;
class BListView;
class BMenuField;
class BPopUpMenu;
class BStringView;
class KeyCaptureView;


// A command as the menus show it, for the list: "File" and "Save".
struct KeyCommandLabel {
	std::string		id;
	BString			group;
	BString			label;
};


// The character and modifiers of a menu shortcut for the binding
// (KeyBinding::IsMenuShortcut()); 0 for any other.
char				ShortcutChar(const HiLo::KeyBinding& binding);
uint32				HaikuModifiers(uint32 keyModifiers);
// The binding of a B_KEY_DOWN message: its key, with the raw character for
// a printable one, and its modifiers. False for keys a binding cannot
// name.
bool				BindingFromKeyMessage(const BMessage* message,
						HiLo::KeyBinding& binding);


// The Key Bindings section of View > Settings...: the commands of the menus
// with their bindings, grouped by menu; a preset to start from; a field
// that takes the next key pressed as the selected command's binding, which
// is then taken from any other command; Clear and Default (the preset's
// binding); Import... and Export... of key map files. Nothing changes
// before the Settings window's OK reads Map().
class KeyBindingsView : public BGroupView {
public:
								KeyBindingsView(const HiLo::KeyMap& map,
									const std::vector<KeyCommandLabel>&
										commands);
	virtual						~KeyBindingsView();

	virtual	void				AttachedToWindow();
	virtual	void				MessageReceived(BMessage* message);

			const HiLo::KeyMap&	Map() const;

private:
			void				_FillList();
			void				_UpdateList();
			void				_SelectionChanged();
			std::string			_SelectedCommand() const;
			BString				_LabelFor(const std::string& id) const;
			void				_SetBinding(const HiLo::KeyBinding& binding);
			void				_ChoosePreset(HiLo::KeyMapPreset preset);
			void				_MarkPreset();
			void				_Import(const entry_ref& ref);
			void				_Export(const entry_ref& directory,
									const char* name);
			void				_SetStatus(const char* text, bool warning);

			HiLo::KeyMap		fMap;
			std::vector<KeyCommandLabel> fCommands;
			BPopUpMenu*			fPresetMenu;
			BListView*			fList;
			KeyCaptureView*		fCaptureView;
			BButton*			fClearButton;
			BButton*			fDefaultButton;
			BButton*			fImportButton;
			BButton*			fExportButton;
			BStringView*		fStatusView;
			BFilePanel*			fImportPanel;
			BFilePanel*			fExportPanel;
};


#endif	// KEY_BINDINGS_VIEW_H
