/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef KEY_BINDINGS_H
#define KEY_BINDINGS_H


#include <cstdint>
#include <map>
#include <string>
#include <vector>


namespace HiLo {


// The modifiers of a binding, in Haiku's terms: Command is the key menu
// shortcuts use (Alt on most PC keyboards, unless the keymap swaps it with
// Control).
enum KeyModifier : uint32_t {
	kShiftModifier		= 1 << 0,
	kOptionModifier		= 1 << 1,
	kControlModifier	= 1 << 2,
	kCommandModifier	= 1 << 3
};


// A key and its modifiers. The key is one printable ASCII character, a
// letter in upper case, or one of the names Return, Space, Backspace,
// Delete, Escape, Tab, Up, Down, Left, Right, Home, End, PageUp, PageDown
// and F1 to F12. An empty key is no binding.
struct KeyBinding {
	std::string		key;
	uint32_t		modifiers = 0;

	bool			IsEmpty() const;
	bool			IsFunctionKey() const;
		// F1 to F12.
	int32_t			FunctionKeyNumber() const;
		// 1 to 12, or 0.
	bool			IsMenuShortcut() const;
		// With Command and a key a menu item can show: not a function key,
		// Tab or Escape.
	bool			IsUsable() const;
		// A menu shortcut or a function key, with any modifiers; anything
		// else would take keys from typing.
	bool			operator==(const KeyBinding& other) const;
	bool			operator!=(const KeyBinding& other) const;
};


// A command that can have a binding, by its id, such as "file.save".
struct KeyCommand {
	const char*		id;
	const char*		name;
		// In English, as in the menus; for key map files.
};


// Every command, in the order of the menus.
const std::vector<KeyCommand>& KeyCommands();
const KeyCommand* FindKeyCommand(const std::string& id);


enum class KeyMapPreset {
	HiLo,
	Xcode,
	VisualStudio,
	IntelliJ
};


const std::vector<KeyMapPreset>& KeyMapPresets();
const char*		KeyMapPresetName(KeyMapPreset preset);
	// "HiLo", "Xcode", "Visual Studio", "IntelliJ IDEA".
bool			KeyMapPresetForName(const std::string& name,
					KeyMapPreset& preset);


// The binding of every command (an empty one for none), and the preset it
// started from.
struct KeyMap {
	KeyMapPreset	preset = KeyMapPreset::HiLo;
	std::map<std::string, KeyBinding> bindings;

	KeyBinding		BindingFor(const std::string& id) const;
};


KeyMap			PresetKeyMap(KeyMapPreset preset);
	// A binding for every command, empty where the preset has none.


// "Shift+Cmd+S", "F5", "Ctrl+F9": Ctrl, Opt, Shift, Cmd, then the key;
// "none" for an empty binding.
std::string		FormatKeyBinding(const KeyBinding& binding);
// The same form; the modifier names are not case-sensitive, and Command,
// Control, Option, Alt (for Option) and Enter (for Return) are accepted,
// as is a lower-case letter. "none" or "" is an empty binding.
bool			ParseKeyBinding(const std::string& text, KeyBinding& binding,
					std::string& error);


// A key map file:
//
//   # HiLo key bindings
//   preset Xcode
//   file.save = Cmd+S
//   debug.stepOver = F6
//   file.closeProject = none
//
// The preset line names the bindings the others change; without one they
// change HiLo's. With onlyChanges, the bindings the preset has anyway are
// left out, as the settings keep them, so that new commands get their
// preset binding.
std::string		KeyMapToText(const KeyMap& map, bool onlyChanges);
// Lines that cannot be used are skipped, each with a warning that names
// its line; an unusable or unknown binding or command is one.
KeyMap			KeyMapFromText(const std::string& text,
					std::vector<std::string>& warnings);


// The other commands with the same binding as id. Product > Debug and
// Debug > Continue may share one, as Visual Studio's F5 does: only one of
// them is enabled at a time.
std::vector<std::string> KeyConflicts(const KeyMap& map,
					const std::string& id);


} // namespace HiLo


#endif // KEY_BINDINGS_H
