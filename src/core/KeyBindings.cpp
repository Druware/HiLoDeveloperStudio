/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "KeyBindings.h"

#include <cctype>
#include <cstdlib>
#include <sstream>


namespace HiLo {


struct DefaultBinding {
	const char*		id;
	const char*		binding;
};


static const std::vector<KeyCommand> kCommands = {
	{ "file.newProject", "File > New Project" },
	{ "file.open", "File > Open" },
	{ "file.importBuildFile", "File > Import Makefile or Jamfile" },
	{ "file.compareFiles", "File > Compare Files" },
	{ "file.applyPatch", "File > Apply Patch" },
	{ "file.closeProject", "File > Close Project" },
	{ "file.newFile", "File > New File" },
	{ "file.addFiles", "File > Add Files to Project" },
	{ "file.newGroup", "File > New Group" },
	{ "file.newUnitTestTarget", "File > New Unit Test Target" },
	{ "file.removeFromProject", "File > Remove from Project" },
	{ "file.deleteGroup", "File > Delete Group" },
	{ "file.closeFile", "File > Close File" },
	{ "file.closeWindow", "File > Close Window" },
	{ "file.save", "File > Save" },
	{ "file.saveAll", "File > Save All" },
	{ "file.quit", "File > Quit" },
	{ "edit.undo", "Edit > Undo" },
	{ "edit.redo", "Edit > Redo" },
	{ "edit.cut", "Edit > Cut" },
	{ "edit.copy", "Edit > Copy" },
	{ "edit.paste", "Edit > Paste" },
	{ "edit.selectAll", "Edit > Select All" },
	{ "edit.complete", "Edit > Complete" },
	{ "view.projectNavigator", "View > Navigators > Project" },
	{ "view.sourceControlNavigator", "View > Navigators > Source Control" },
	{ "view.symbolsNavigator", "View > Navigators > Symbols" },
	{ "view.findNavigator", "View > Navigators > Find" },
	{ "view.issuesNavigator", "View > Navigators > Issues" },
	{ "view.testsNavigator", "View > Navigators > Tests" },
	{ "view.debugNavigator", "View > Navigators > Debug" },
	{ "view.breakpointsNavigator", "View > Navigators > Breakpoints" },
	{ "view.chatNavigator", "View > Navigators > Chat" },
	{ "view.toggleNavigator", "View > Hide or Show Navigator" },
	{ "view.toggleInspector", "View > Hide or Show Inspector" },
	{ "view.toggleDebugArea", "View > Hide or Show Debug Area" },
	{ "view.editorOnly", "View > Editor Only" },
	{ "view.editorAndPreview", "View > Editor and Preview" },
	{ "view.previewOnly", "View > Preview Only" },
	{ "view.showChanges", "View > Show or Hide Changes" },
	{ "view.projectSettings", "View > Project Settings" },
	{ "view.settings", "View > Settings" },
	{ "find.find", "Find > Find" },
	{ "find.findInProject", "Find > Find in Project" },
	{ "find.findNext", "Find > Find Next" },
	{ "find.findPrevious", "Find > Find Previous" },
	{ "find.useSelection", "Find > Use Selection for Find" },
	{ "find.hideFindBar", "Find > Hide Find Bar" },
	{ "navigate.jumpToDefinition", "Navigate > Jump to Definition" },
	{ "product.run", "Product > Run" },
	{ "product.debug", "Product > Debug" },
	{ "product.test", "Product > Test" },
	{ "product.stop", "Product > Stop" },
	{ "product.build", "Product > Build" },
	{ "product.clean", "Product > Clean" },
	{ "product.deleteAllBreakpoints", "Product > Delete All Breakpoints" },
	{ "debug.continue", "Debug > Continue" },
	{ "debug.pause", "Debug > Pause" },
	{ "debug.stepOver", "Debug > Step Over" },
	{ "debug.stepInto", "Debug > Step Into" },
	{ "debug.stepOut", "Debug > Step Out" },
	{ "debug.toggleBreakpoint", "Debug > Toggle Breakpoint" },
	{ "debug.addWatch", "Debug > Add Selection to Watches" },
	{ "debug.stopDebugging", "Debug > Stop Debugging" },
	{ "window.minimize", "Window > Minimize" },
	{ "window.zoom", "Window > Zoom" },
	{ "window.nextTab", "Window > Next Tab" },
	{ "window.previousTab", "Window > Previous Tab" },
	{ "help.help", "Help > HiLo Help" },
	{ "help.about", "Help > About HiLo" }
};


// HiLo's own bindings, as the menus had them; the other presets are given
// by what they change.
static const std::vector<DefaultBinding> kHiLoBindings = {
	{ "file.newProject", "Shift+Cmd+N" },
	{ "file.open", "Cmd+O" },
	{ "file.closeFile", "Cmd+W" },
	{ "file.closeWindow", "Shift+Cmd+W" },
	{ "file.save", "Cmd+S" },
	{ "file.saveAll", "Shift+Cmd+S" },
	{ "file.quit", "Cmd+Q" },
	{ "edit.undo", "Cmd+Z" },
	{ "edit.redo", "Shift+Cmd+Z" },
	{ "edit.cut", "Cmd+X" },
	{ "edit.copy", "Cmd+C" },
	{ "edit.paste", "Cmd+V" },
	{ "edit.selectAll", "Cmd+A" },
	{ "edit.complete", "Ctrl+Cmd+Space" },
	{ "view.projectNavigator", "Cmd+1" },
	{ "view.sourceControlNavigator", "Cmd+2" },
	{ "view.symbolsNavigator", "Cmd+3" },
	{ "view.findNavigator", "Cmd+4" },
	{ "view.issuesNavigator", "Cmd+5" },
	{ "view.testsNavigator", "Cmd+6" },
	{ "view.debugNavigator", "Cmd+7" },
	{ "view.breakpointsNavigator", "Cmd+8" },
	{ "view.chatNavigator", "Cmd+9" },
	{ "view.toggleNavigator", "Cmd+0" },
	{ "view.toggleInspector", "Opt+Cmd+0" },
	{ "view.toggleDebugArea", "Shift+Cmd+Y" },
	{ "view.editorAndPreview", "Shift+Cmd+P" },
	{ "view.previewOnly", "Opt+Shift+Cmd+P" },
	{ "view.showChanges", "Opt+Cmd+Return" },
	{ "view.settings", "Cmd+," },
	{ "find.find", "Cmd+F" },
	{ "find.findInProject", "Shift+Cmd+F" },
	{ "find.findNext", "Cmd+G" },
	{ "find.findPrevious", "Shift+Cmd+G" },
	{ "find.useSelection", "Cmd+E" },
	{ "navigate.jumpToDefinition", "Ctrl+Cmd+J" },
	{ "product.run", "Cmd+R" },
	{ "product.debug", "Opt+Cmd+R" },
	{ "product.test", "Cmd+U" },
	{ "product.stop", "Cmd+." },
	{ "product.build", "Cmd+B" },
	{ "product.clean", "Shift+Cmd+K" },
	{ "debug.continue", "Ctrl+Cmd+Y" },
	{ "debug.pause", "Ctrl+Cmd+." },
	{ "debug.stepOver", "Shift+Cmd+O" },
	{ "debug.stepInto", "Shift+Cmd+I" },
	{ "debug.stepOut", "Shift+Cmd+T" },
	{ "debug.toggleBreakpoint", "Cmd+\\" },
	{ "window.minimize", "Cmd+M" },
	{ "window.nextTab", "Shift+Cmd+]" },
	{ "window.previousTab", "Shift+Cmd+[" }
};

// Xcode's debugger keys; the rest of HiLo's bindings are Xcode's already.
static const std::vector<DefaultBinding> kXcodeChanges = {
	{ "debug.stepOver", "F6" },
	{ "debug.stepInto", "F7" },
	{ "debug.stepOut", "F8" }
};

// Visual Studio's defaults with Ctrl as Command, the key Haiku's menu
// shortcuts use.
static const std::vector<DefaultBinding> kVisualStudioChanges = {
	{ "file.closeFile", "Cmd+F4" },
	{ "edit.redo", "Cmd+Y" },
	{ "find.findNext", "F3" },
	{ "find.findPrevious", "Shift+F3" },
	{ "find.useSelection", "Cmd+F3" },
	{ "product.run", "Cmd+F5" },
	{ "product.debug", "F5" },
	{ "product.build", "Shift+Cmd+B" },
	{ "product.deleteAllBreakpoints", "Shift+Cmd+F9" },
	{ "debug.continue", "F5" },
	{ "debug.stepOver", "F10" },
	{ "debug.stepInto", "F11" },
	{ "debug.stepOut", "Shift+F11" },
	{ "debug.toggleBreakpoint", "F9" },
	{ "debug.stopDebugging", "Shift+F5" },
	{ "window.nextTab", "Cmd+F6" },
	{ "window.previousTab", "Shift+Cmd+F6" }
};

// IntelliJ IDEA's default keymap for Windows and Linux, with Ctrl as
// Command; Product > Stop also stops a debug session.
static const std::vector<DefaultBinding> kIntelliJChanges = {
	{ "file.closeFile", "Cmd+F4" },
	{ "file.save", "none" },
	{ "file.saveAll", "Cmd+S" },
	{ "view.settings", "Opt+Cmd+S" },
	{ "find.findNext", "F3" },
	{ "find.findPrevious", "Shift+F3" },
	{ "find.useSelection", "Cmd+F3" },
	{ "product.run", "Shift+F10" },
	{ "product.debug", "Shift+F9" },
	{ "product.test", "Shift+Cmd+F10" },
	{ "product.stop", "Cmd+F2" },
	{ "product.build", "Cmd+F9" },
	{ "debug.continue", "F9" },
	{ "debug.stepOver", "F8" },
	{ "debug.stepInto", "F7" },
	{ "debug.stepOut", "Shift+F8" },
	{ "debug.toggleBreakpoint", "Cmd+F8" }
};

// The commands that may share a binding: only one is enabled at a time.
static const std::vector<std::pair<std::string, std::string>> kSharedPairs
	= {
	{ "product.debug", "debug.continue" }
};

static const char* const kNamedKeys[] = {
	"Return", "Space", "Backspace", "Delete", "Escape", "Tab", "Up",
	"Down", "Left", "Right", "Home", "End", "PageUp", "PageDown"
};


static std::string
Lower(const std::string& text)
{
	std::string lower = text;
	for (char& c : lower)
		c = (char)tolower((unsigned char)c);
	return lower;
}


static std::string
Trimmed(const std::string& text)
{
	const size_t first = text.find_first_not_of(" \t\r");
	if (first == std::string::npos)
		return std::string();
	const size_t last = text.find_last_not_of(" \t\r");
	return text.substr(first, last - first + 1);
}


// The key's canonical form, or empty when it is no key.
static std::string
CanonicalKey(const std::string& key)
{
	if (key.size() == 1) {
		const unsigned char c = (unsigned char)key[0];
		if (c > ' ' && c < 0x7f)
			return std::string(1, (char)toupper(c));
		return std::string();
	}

	const std::string lower = Lower(key);
	if (lower == "enter")
		return "Return";
	for (const char* name : kNamedKeys) {
		if (lower == Lower(name))
			return name;
	}
	if (lower.size() >= 2 && lower.size() <= 3 && lower[0] == 'f'
		&& isdigit((unsigned char)lower[1])
		&& (lower.size() == 2 || isdigit((unsigned char)lower[2]))) {
		const int number = atoi(lower.c_str() + 1);
		if (number >= 1 && number <= 12)
			return "F" + std::to_string(number);
	}
	return std::string();
}


static KeyBinding
BindingFromText(const char* text)
{
	KeyBinding binding;
	std::string error;
	ParseKeyBinding(text, binding, error);
	return binding;
}


static void
ApplyChanges(KeyMap& map, const std::vector<DefaultBinding>& changes)
{
	for (const DefaultBinding& change : changes)
		map.bindings[change.id] = BindingFromText(change.binding);
}


bool
KeyBinding::IsEmpty() const
{
	return key.empty();
}


bool
KeyBinding::IsFunctionKey() const
{
	return FunctionKeyNumber() != 0;
}


int32_t
KeyBinding::FunctionKeyNumber() const
{
	if (key.size() < 2 || key[0] != 'F' || !isdigit((unsigned char)key[1]))
		return 0;
	const int number = atoi(key.c_str() + 1);
	return number >= 1 && number <= 12 ? number : 0;
}


bool
KeyBinding::IsMenuShortcut() const
{
	return !IsEmpty() && (modifiers & kCommandModifier) != 0
		&& !IsFunctionKey() && key != "Tab" && key != "Escape";
}


bool
KeyBinding::IsUsable() const
{
	return IsMenuShortcut() || IsFunctionKey();
}


bool
KeyBinding::operator==(const KeyBinding& other) const
{
	return key == other.key && (key.empty() || modifiers == other.modifiers);
}


bool
KeyBinding::operator!=(const KeyBinding& other) const
{
	return !(*this == other);
}


const std::vector<KeyCommand>&
KeyCommands()
{
	return kCommands;
}


const KeyCommand*
FindKeyCommand(const std::string& id)
{
	for (const KeyCommand& command : kCommands) {
		if (id == command.id)
			return &command;
	}
	return nullptr;
}


const std::vector<KeyMapPreset>&
KeyMapPresets()
{
	static const std::vector<KeyMapPreset> presets = {
		KeyMapPreset::HiLo, KeyMapPreset::Xcode, KeyMapPreset::VisualStudio,
		KeyMapPreset::IntelliJ
	};
	return presets;
}


const char*
KeyMapPresetName(KeyMapPreset preset)
{
	switch (preset) {
		case KeyMapPreset::Xcode:
			return "Xcode";
		case KeyMapPreset::VisualStudio:
			return "Visual Studio";
		case KeyMapPreset::IntelliJ:
			return "IntelliJ IDEA";
		case KeyMapPreset::HiLo:
			break;
	}
	return "HiLo";
}


bool
KeyMapPresetForName(const std::string& name, KeyMapPreset& preset)
{
	for (KeyMapPreset candidate : KeyMapPresets()) {
		if (Lower(name) == Lower(KeyMapPresetName(candidate))) {
			preset = candidate;
			return true;
		}
	}
	return false;
}


KeyBinding
KeyMap::BindingFor(const std::string& id) const
{
	auto found = bindings.find(id);
	return found != bindings.end() ? found->second : KeyBinding();
}


KeyMap
PresetKeyMap(KeyMapPreset preset)
{
	KeyMap map;
	map.preset = preset;
	for (const KeyCommand& command : kCommands)
		map.bindings[command.id] = KeyBinding();
	ApplyChanges(map, kHiLoBindings);
	switch (preset) {
		case KeyMapPreset::Xcode:
			ApplyChanges(map, kXcodeChanges);
			break;
		case KeyMapPreset::VisualStudio:
			ApplyChanges(map, kVisualStudioChanges);
			break;
		case KeyMapPreset::IntelliJ:
			ApplyChanges(map, kIntelliJChanges);
			break;
		case KeyMapPreset::HiLo:
			break;
	}
	return map;
}


std::string
FormatKeyBinding(const KeyBinding& binding)
{
	if (binding.IsEmpty())
		return "none";

	std::string text;
	if ((binding.modifiers & kControlModifier) != 0)
		text += "Ctrl+";
	if ((binding.modifiers & kOptionModifier) != 0)
		text += "Opt+";
	if ((binding.modifiers & kShiftModifier) != 0)
		text += "Shift+";
	if ((binding.modifiers & kCommandModifier) != 0)
		text += "Cmd+";
	return text + binding.key;
}


// The last part is the key, so that "Cmd++" binds the plus key.
bool
ParseKeyBinding(const std::string& text, KeyBinding& binding,
	std::string& error)
{
	binding = KeyBinding();
	const std::string trimmed = Trimmed(text);
	if (trimmed.empty() || Lower(trimmed) == "none")
		return true;

	std::vector<std::string> parts;
	size_t start = 0;
	while (start <= trimmed.size()) {
		size_t plus = trimmed.find('+', start);
		if (plus == trimmed.size() - 1 && plus == start) {
			// The key itself is '+'.
			parts.push_back("+");
			break;
		}
		if (plus == std::string::npos)
			plus = trimmed.size();
		parts.push_back(Trimmed(trimmed.substr(start, plus - start)));
		start = plus + 1;
	}

	KeyBinding parsed;
	for (size_t i = 0; i + 1 < parts.size(); i++) {
		const std::string modifier = Lower(parts[i]);
		if (modifier == "ctrl" || modifier == "control")
			parsed.modifiers |= kControlModifier;
		else if (modifier == "opt" || modifier == "option"
			|| modifier == "alt")
			parsed.modifiers |= kOptionModifier;
		else if (modifier == "shift")
			parsed.modifiers |= kShiftModifier;
		else if (modifier == "cmd" || modifier == "command")
			parsed.modifiers |= kCommandModifier;
		else {
			error = "unknown modifier \"" + parts[i] + "\"";
			return false;
		}
	}
	parsed.key = CanonicalKey(parts.back());
	if (parsed.key.empty()) {
		error = "unknown key \"" + parts.back() + "\"";
		return false;
	}
	binding = parsed;
	return true;
}


std::string
KeyMapToText(const KeyMap& map, bool onlyChanges)
{
	const KeyMap preset = PresetKeyMap(map.preset);
	std::ostringstream text;
	text << "# HiLo key bindings\n";
	text << "preset " << KeyMapPresetName(map.preset) << "\n";
	for (const KeyCommand& command : kCommands) {
		const KeyBinding binding = map.BindingFor(command.id);
		if (onlyChanges && binding == preset.BindingFor(command.id))
			continue;
		text << command.id << " = " << FormatKeyBinding(binding) << "\n";
	}
	return text.str();
}


KeyMap
KeyMapFromText(const std::string& text, std::vector<std::string>& warnings)
{
	KeyMap map = PresetKeyMap(KeyMapPreset::HiLo);
	std::istringstream lines(text);
	std::string line;
	int number = 0;
	while (std::getline(lines, line)) {
		number++;
		const std::string trimmed = Trimmed(line);
		if (trimmed.empty() || trimmed[0] == '#')
			continue;
		const std::string where = "line " + std::to_string(number) + ": ";

		if (trimmed.compare(0, 7, "preset ") == 0) {
			KeyMapPreset preset;
			const std::string name = Trimmed(trimmed.substr(7));
			if (!KeyMapPresetForName(name, preset)) {
				warnings.push_back(where + "unknown preset \"" + name + "\"");
				continue;
			}
			// The bindings before it are replaced by the preset's.
			map = PresetKeyMap(preset);
			continue;
		}

		const size_t equals = trimmed.find('=');
		if (equals == std::string::npos) {
			warnings.push_back(where + "expected \"command = binding\"");
			continue;
		}
		const std::string id = Trimmed(trimmed.substr(0, equals));
		if (FindKeyCommand(id) == nullptr) {
			warnings.push_back(where + "unknown command \"" + id + "\"");
			continue;
		}
		KeyBinding binding;
		std::string error;
		if (!ParseKeyBinding(trimmed.substr(equals + 1), binding, error)) {
			warnings.push_back(where + error);
			continue;
		}
		if (!binding.IsEmpty() && !binding.IsUsable()) {
			warnings.push_back(where + FormatKeyBinding(binding)
				+ " needs Command, or a function key");
			continue;
		}
		map.bindings[id] = binding;
	}
	return map;
}


std::vector<std::string>
KeyConflicts(const KeyMap& map, const std::string& id)
{
	std::vector<std::string> conflicts;
	const KeyBinding binding = map.BindingFor(id);
	if (binding.IsEmpty())
		return conflicts;

	for (const KeyCommand& command : kCommands) {
		if (id == command.id || map.BindingFor(command.id) != binding)
			continue;
		bool shared = false;
		for (const auto& pair : kSharedPairs) {
			if ((pair.first == id && pair.second == command.id)
				|| (pair.second == id && pair.first == command.id))
				shared = true;
		}
		if (!shared)
			conflicts.push_back(command.id);
	}
	return conflicts;
}


} // namespace HiLo
