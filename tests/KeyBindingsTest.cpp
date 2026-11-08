/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "KeyBindingsTest.h"

#include <set>
#include <string>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "KeyBindings.h"


using namespace HiLo;


static KeyBinding
Binding(const char* text)
{
	KeyBinding binding;
	std::string error;
	CPPUNIT_ASSERT_MESSAGE(std::string(text) + ": " + error,
		ParseKeyBinding(text, binding, error));
	return binding;
}


static std::string
Formatted(const char* text)
{
	return FormatKeyBinding(Binding(text));
}


KeyBindingsTest::KeyBindingsTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


// Modifiers in a fixed order and canonical key names, whatever was typed.
void
KeyBindingsTest::TestParseAndFormat()
{
	CPPUNIT_ASSERT_EQUAL(std::string("Shift+Cmd+S"), Formatted("Cmd+Shift+s"));
	CPPUNIT_ASSERT_EQUAL(std::string("Ctrl+Opt+Shift+Cmd+K"),
		Formatted("command+shift+option+control+k"));
	CPPUNIT_ASSERT_EQUAL(std::string("Opt+Cmd+R"), Formatted("Alt+Cmd+R"));
	CPPUNIT_ASSERT_EQUAL(std::string("Opt+Cmd+Return"),
		Formatted("Opt + Cmd + enter"));
	CPPUNIT_ASSERT_EQUAL(std::string("Shift+F11"), Formatted("shift+f11"));
	CPPUNIT_ASSERT_EQUAL(std::string("Cmd++"), Formatted("Cmd++"));
	CPPUNIT_ASSERT_EQUAL(std::string("Cmd+,"), Formatted("Cmd+,"));
	CPPUNIT_ASSERT_EQUAL(std::string("Cmd+\\"), Formatted("Cmd+\\"));
	CPPUNIT_ASSERT_EQUAL(std::string("Cmd+PageDown"),
		Formatted("Cmd+pagedown"));
	CPPUNIT_ASSERT_EQUAL(std::string("none"), Formatted("none"));
	CPPUNIT_ASSERT(Binding("").IsEmpty());
	CPPUNIT_ASSERT_EQUAL((int32_t)12, Binding("F12").FunctionKeyNumber());
	CPPUNIT_ASSERT_EQUAL((int32_t)0, Binding("Cmd+F").FunctionKeyNumber());
	CPPUNIT_ASSERT(Binding("Cmd+s") == Binding("Command+S"));
	CPPUNIT_ASSERT(Binding("Cmd+S") != Binding("Shift+Cmd+S"));
}


void
KeyBindingsTest::TestParseErrors()
{
	KeyBinding binding;
	std::string error;
	CPPUNIT_ASSERT(!ParseKeyBinding("Hyper+S", binding, error));
	CPPUNIT_ASSERT(error.find("Hyper") != std::string::npos);
	CPPUNIT_ASSERT(!ParseKeyBinding("Cmd+F13", binding, error));
	CPPUNIT_ASSERT(!ParseKeyBinding("Cmd+", binding, error));
	CPPUNIT_ASSERT(!ParseKeyBinding("Cmd+Banana", binding, error));
	CPPUNIT_ASSERT(binding.IsEmpty());
}


// A menu shortcut needs Command; a function key works with any modifiers;
// anything else would take a key from typing.
void
KeyBindingsTest::TestUsable()
{
	CPPUNIT_ASSERT(Binding("Cmd+S").IsMenuShortcut());
	CPPUNIT_ASSERT(Binding("Opt+Cmd+Return").IsMenuShortcut());
	CPPUNIT_ASSERT(!Binding("Cmd+F5").IsMenuShortcut());
	CPPUNIT_ASSERT(Binding("Cmd+F5").IsUsable());
	CPPUNIT_ASSERT(Binding("F5").IsUsable());
	CPPUNIT_ASSERT(Binding("Ctrl+Shift+F9").IsUsable());
	CPPUNIT_ASSERT(!Binding("Shift+A").IsUsable());
	CPPUNIT_ASSERT(!Binding("Ctrl+A").IsUsable());
	CPPUNIT_ASSERT(!Binding("Return").IsUsable());
	// Haiku's Twitcher and Team Monitor keep these.
	CPPUNIT_ASSERT(!Binding("Cmd+Tab").IsUsable());
	CPPUNIT_ASSERT(!Binding("Cmd+Escape").IsUsable());
}


// HiLo's preset is the shortcuts the menus had.
void
KeyBindingsTest::TestHiLoPreset()
{
	const KeyMap map = PresetKeyMap(KeyMapPreset::HiLo);
	CPPUNIT_ASSERT(map.preset == KeyMapPreset::HiLo);
	CPPUNIT_ASSERT_EQUAL(KeyCommands().size(), map.bindings.size());
	CPPUNIT_ASSERT_EQUAL(std::string("Cmd+S"),
		FormatKeyBinding(map.BindingFor("file.save")));
	CPPUNIT_ASSERT_EQUAL(std::string("Opt+Cmd+R"),
		FormatKeyBinding(map.BindingFor("product.debug")));
	CPPUNIT_ASSERT_EQUAL(std::string("Cmd+9"),
		FormatKeyBinding(map.BindingFor("view.chatNavigator")));
	CPPUNIT_ASSERT_EQUAL(std::string("Ctrl+Cmd+."),
		FormatKeyBinding(map.BindingFor("debug.pause")));
	CPPUNIT_ASSERT(map.BindingFor("file.closeProject").IsEmpty());
	CPPUNIT_ASSERT(map.BindingFor("no.such.command").IsEmpty());

	// Every command once, with a name.
	std::set<std::string> ids;
	for (const KeyCommand& command : KeyCommands()) {
		CPPUNIT_ASSERT(ids.insert(command.id).second);
		CPPUNIT_ASSERT(command.name[0] != '\0');
		CPPUNIT_ASSERT(FindKeyCommand(command.id) == &command);
	}
	CPPUNIT_ASSERT(FindKeyCommand("file.nothing") == nullptr);
}


void
KeyBindingsTest::TestPresetsWithoutConflicts()
{
	for (KeyMapPreset preset : KeyMapPresets()) {
		const KeyMap map = PresetKeyMap(preset);
		CPPUNIT_ASSERT_EQUAL(KeyCommands().size(), map.bindings.size());
		for (const auto& [id, binding] : map.bindings) {
			const std::string where = std::string(KeyMapPresetName(preset))
				+ " " + id + " " + FormatKeyBinding(binding);
			CPPUNIT_ASSERT_MESSAGE(where,
				binding.IsEmpty() || binding.IsUsable());
			CPPUNIT_ASSERT_MESSAGE(where, KeyConflicts(map, id).empty());
		}

		KeyMapPreset found;
		CPPUNIT_ASSERT(KeyMapPresetForName(KeyMapPresetName(preset), found));
		CPPUNIT_ASSERT(found == preset);
	}
}


void
KeyBindingsTest::TestOtherPresets()
{
	const KeyMap xcode = PresetKeyMap(KeyMapPreset::Xcode);
	CPPUNIT_ASSERT_EQUAL(std::string("F6"),
		FormatKeyBinding(xcode.BindingFor("debug.stepOver")));
	CPPUNIT_ASSERT_EQUAL(std::string("Cmd+B"),
		FormatKeyBinding(xcode.BindingFor("product.build")));

	// Ctrl+Shift+B, F5, F10 and F9, with Ctrl as Command.
	const KeyMap studio = PresetKeyMap(KeyMapPreset::VisualStudio);
	CPPUNIT_ASSERT_EQUAL(std::string("Shift+Cmd+B"),
		FormatKeyBinding(studio.BindingFor("product.build")));
	CPPUNIT_ASSERT_EQUAL(std::string("F5"),
		FormatKeyBinding(studio.BindingFor("product.debug")));
	CPPUNIT_ASSERT_EQUAL(std::string("F5"),
		FormatKeyBinding(studio.BindingFor("debug.continue")));
	CPPUNIT_ASSERT_EQUAL(std::string("F10"),
		FormatKeyBinding(studio.BindingFor("debug.stepOver")));
	CPPUNIT_ASSERT_EQUAL(std::string("F9"),
		FormatKeyBinding(studio.BindingFor("debug.toggleBreakpoint")));

	const KeyMap intellij = PresetKeyMap(KeyMapPreset::IntelliJ);
	CPPUNIT_ASSERT_EQUAL(std::string("Cmd+F9"),
		FormatKeyBinding(intellij.BindingFor("product.build")));
	CPPUNIT_ASSERT_EQUAL(std::string("Cmd+S"),
		FormatKeyBinding(intellij.BindingFor("file.saveAll")));
	CPPUNIT_ASSERT(intellij.BindingFor("file.save").IsEmpty());
}


void
KeyBindingsTest::TestTextRoundTrip()
{
	KeyMap map = PresetKeyMap(KeyMapPreset::VisualStudio);
	map.bindings["file.closeProject"] = Binding("Shift+Cmd+F4");
	map.bindings["file.save"] = KeyBinding();

	std::vector<std::string> warnings;
	const KeyMap full = KeyMapFromText(KeyMapToText(map, false), warnings);
	CPPUNIT_ASSERT(warnings.empty());
	CPPUNIT_ASSERT(full.preset == KeyMapPreset::VisualStudio);
	CPPUNIT_ASSERT(full.bindings == map.bindings);

	// Only the changes: the preset line and the two lines.
	const std::string changes = KeyMapToText(map, true);
	CPPUNIT_ASSERT_EQUAL(std::string("# HiLo key bindings\n"
		"preset Visual Studio\nfile.closeProject = Shift+Cmd+F4\n"
		"file.save = none\n"), changes);
	const KeyMap read = KeyMapFromText(changes, warnings);
	CPPUNIT_ASSERT(warnings.empty());
	CPPUNIT_ASSERT(read.bindings == map.bindings);

	// An empty text is HiLo's preset.
	CPPUNIT_ASSERT(KeyMapFromText("", warnings).bindings
		== PresetKeyMap(KeyMapPreset::HiLo).bindings);
	CPPUNIT_ASSERT(warnings.empty());
}


void
KeyBindingsTest::TestTextWarnings()
{
	std::vector<std::string> warnings;
	const KeyMap map = KeyMapFromText(
		"# A comment\n"
		"file.save = Shift+Cmd+F2\n"
		"preset Xcode\n"
		"no.command = Cmd+J\n"
		"file.open = Cmd+Banana\n"
		"file.quit = Shift+Q\n"
		"just words\n"
		"preset Emacs\n"
		"  product.build = shift+cmd+b  \n",
		warnings);
	CPPUNIT_ASSERT_EQUAL(size_t(5), warnings.size());
	CPPUNIT_ASSERT(warnings[0].find("line 4") == 0);
	CPPUNIT_ASSERT(warnings[1].find("line 5") == 0);
	CPPUNIT_ASSERT(warnings[2].find("needs Command") != std::string::npos);
	CPPUNIT_ASSERT(warnings[3].find("line 7") == 0);
	CPPUNIT_ASSERT(warnings[4].find("Emacs") != std::string::npos);

	// The preset line replaced what came before it; the rest stays.
	CPPUNIT_ASSERT(map.preset == KeyMapPreset::Xcode);
	CPPUNIT_ASSERT_EQUAL(std::string("Cmd+S"),
		FormatKeyBinding(map.BindingFor("file.save")));
	CPPUNIT_ASSERT_EQUAL(std::string("Cmd+O"),
		FormatKeyBinding(map.BindingFor("file.open")));
	CPPUNIT_ASSERT_EQUAL(std::string("Shift+Cmd+B"),
		FormatKeyBinding(map.BindingFor("product.build")));
}


void
KeyBindingsTest::TestConflicts()
{
	KeyMap map = PresetKeyMap(KeyMapPreset::HiLo);
	map.bindings["file.closeProject"] = Binding("Cmd+S");
	CPPUNIT_ASSERT(KeyConflicts(map, "file.closeProject")
		== std::vector<std::string>({ "file.save" }));
	CPPUNIT_ASSERT(KeyConflicts(map, "file.save")
		== std::vector<std::string>({ "file.closeProject" }));
	// No binding conflicts with nothing.
	CPPUNIT_ASSERT(KeyConflicts(map, "file.newGroup").empty());

	// Product > Debug and Debug > Continue may share a key, others not.
	map.bindings["product.debug"] = Binding("F5");
	map.bindings["debug.continue"] = Binding("F5");
	CPPUNIT_ASSERT(KeyConflicts(map, "debug.continue").empty());
	map.bindings["debug.stepOver"] = Binding("F5");
	CPPUNIT_ASSERT(KeyConflicts(map, "debug.continue")
		== std::vector<std::string>({ "debug.stepOver" }));
}


CppUnit::Test*
KeyBindingsTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("KeyBindingsTest");
	suite->addTest(new CppUnit::TestCaller<KeyBindingsTest>(
		"ParseAndFormat", &KeyBindingsTest::TestParseAndFormat));
	suite->addTest(new CppUnit::TestCaller<KeyBindingsTest>(
		"ParseErrors", &KeyBindingsTest::TestParseErrors));
	suite->addTest(new CppUnit::TestCaller<KeyBindingsTest>("Usable",
		&KeyBindingsTest::TestUsable));
	suite->addTest(new CppUnit::TestCaller<KeyBindingsTest>("HiLoPreset",
		&KeyBindingsTest::TestHiLoPreset));
	suite->addTest(new CppUnit::TestCaller<KeyBindingsTest>(
		"PresetsWithoutConflicts",
		&KeyBindingsTest::TestPresetsWithoutConflicts));
	suite->addTest(new CppUnit::TestCaller<KeyBindingsTest>(
		"OtherPresets", &KeyBindingsTest::TestOtherPresets));
	suite->addTest(new CppUnit::TestCaller<KeyBindingsTest>(
		"TextRoundTrip", &KeyBindingsTest::TestTextRoundTrip));
	suite->addTest(new CppUnit::TestCaller<KeyBindingsTest>(
		"TextWarnings", &KeyBindingsTest::TestTextWarnings));
	suite->addTest(new CppUnit::TestCaller<KeyBindingsTest>("Conflicts",
		&KeyBindingsTest::TestConflicts));
	return suite;
}
