/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "KeyBindingsView.h"

#include <Button.h>
#include <Catalog.h>
#include <ControlLook.h>
#include <Entry.h>
#include <File.h>
#include <FilePanel.h>
#include <LayoutBuilder.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <MessageFilter.h>
#include <NodeInfo.h>
#include <OutlineListView.h>
#include <Path.h>
#include <PopUpMenu.h>
#include <ScrollView.h>
#include <StringItem.h>
#include <StringView.h>
#include <Window.h>
#include <ctype.h>
#include <math.h>
#include <new>
#include <string.h>


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "KeyBindingsView"


enum {
	kMsgPresetChosen		= 'kbPr',
		// int32 "preset"
	kMsgCommandSelected		= 'kbSl',
	kMsgShortcutCaptured	= 'kbCp',
		// string "binding"
	kMsgClearBinding		= 'kbCl',
	kMsgDefaultBinding		= 'kbDf',
	kMsgImportPressed		= 'kbIm',
	kMsgExportPressed		= 'kbEx',
	kMsgImportChosen		= 'kbIr',
		// entry_ref "refs"
	kMsgExportChosen		= 'kbEr'
		// entry_ref "directory", string "name"
};

// A key map file is a few kilobytes.
static const off_t kMaxKeyMapFileSize = 1024 * 1024;


struct NamedKey {
	char			character;
	const char*		name;
};


static const NamedKey kNamedKeys[] = {
	{ B_ENTER, "Return" },
	{ ' ', "Space" },
	{ B_BACKSPACE, "Backspace" },
	{ B_DELETE, "Delete" },
	{ B_ESCAPE, "Escape" },
	{ B_TAB, "Tab" },
	{ B_UP_ARROW, "Up" },
	{ B_DOWN_ARROW, "Down" },
	{ B_LEFT_ARROW, "Left" },
	{ B_RIGHT_ARROW, "Right" },
	{ B_HOME, "Home" },
	{ B_END, "End" },
	{ B_PAGE_UP, "PageUp" },
	{ B_PAGE_DOWN, "PageDown" }
};


char
ShortcutChar(const HiLo::KeyBinding& binding)
{
	if (!binding.IsMenuShortcut())
		return 0;
	if (binding.key.size() == 1)
		return binding.key[0];
	for (const NamedKey& named : kNamedKeys) {
		if (binding.key == named.name)
			return named.character;
	}
	return 0;
}


uint32
HaikuModifiers(uint32 keyModifiers)
{
	uint32 modifiers = 0;
	if ((keyModifiers & HiLo::kShiftModifier) != 0)
		modifiers |= B_SHIFT_KEY;
	if ((keyModifiers & HiLo::kOptionModifier) != 0)
		modifiers |= B_OPTION_KEY;
	if ((keyModifiers & HiLo::kControlModifier) != 0)
		modifiers |= B_CONTROL_KEY;
	if ((keyModifiers & HiLo::kCommandModifier) != 0)
		modifiers |= B_COMMAND_KEY;
	return modifiers;
}


bool
BindingFromKeyMessage(const BMessage* message, HiLo::KeyBinding& binding)
{
	const char* bytes;
	if (message->FindString("bytes", &bytes) != B_OK || bytes[0] == '\0')
		return false;

	HiLo::KeyBinding result;
	const uint32 modifiers = (uint32)message->GetInt32("modifiers", 0);
	if ((modifiers & B_SHIFT_KEY) != 0)
		result.modifiers |= HiLo::kShiftModifier;
	if ((modifiers & B_OPTION_KEY) != 0)
		result.modifiers |= HiLo::kOptionModifier;
	if ((modifiers & B_CONTROL_KEY) != 0)
		result.modifiers |= HiLo::kControlModifier;
	if ((modifiers & B_COMMAND_KEY) != 0)
		result.modifiers |= HiLo::kCommandModifier;

	if (bytes[0] == B_FUNCTION_KEY) {
		const int32 key = message->GetInt32("key", 0);
		if (key < B_F1_KEY || key > B_F12_KEY)
			return false;
		result.key = "F" + std::to_string(key - B_F1_KEY + 1);
		binding = result;
		return true;
	}

	for (const NamedKey& named : kNamedKeys) {
		if (bytes[0] == named.character && bytes[1] == '\0') {
			result.key = named.name;
			binding = result;
			return true;
		}
	}

	// The unshifted character, so that Shift+Cmd+1 is not Shift+Cmd+!.
	int32 raw = message->GetInt32("raw_char", 0);
	if (raw <= ' ' || raw >= 0x7f)
		raw = (unsigned char)bytes[0];
	if (raw <= ' ' || raw >= 0x7f)
		return false;
	result.key = std::string(1, (char)toupper(raw));
	binding = result;
	return true;
}


// The label of a menu item without its ellipsis.
static BString
PlainLabel(const BString& label)
{
	BString plain(label);
	plain.RemoveLast("\xE2\x80\xA6");
	plain.RemoveLast("...");
	return plain;
}


// The menu a group of commands is in, drawn in bold.
class KeyGroupItem : public BStringItem {
public:
								KeyGroupItem(const char* label);

	virtual	void				DrawItem(BView* owner, BRect frame,
									bool complete);
};


KeyGroupItem::KeyGroupItem(const char* label)
	:
	BStringItem(label, 0, true)
{
}


void
KeyGroupItem::DrawItem(BView* owner, BRect frame, bool complete)
{
	BFont font;
	owner->GetFont(&font);
	owner->SetFont(be_bold_font);
	BStringItem::DrawItem(owner, frame, complete);
	owner->SetFont(&font);
}


// A command and its binding, right-aligned; a binding another command has
// too is drawn in the failure colour.
class KeyBindingItem : public BStringItem {
public:
								KeyBindingItem(const KeyCommandLabel& command);

	virtual	void				DrawItem(BView* owner, BRect frame,
									bool complete);

			const std::string&	Command() const;
			void				SetBinding(const char* text, bool conflict);

private:
			std::string			fCommand;
			BString				fBinding;
			bool				fConflict;
};


KeyBindingItem::KeyBindingItem(const KeyCommandLabel& command)
	:
	BStringItem(PlainLabel(command.label).String(), 1),
	fCommand(command.id),
	fConflict(false)
{
}


void
KeyBindingItem::DrawItem(BView* owner, BRect frame, bool complete)
{
	BStringItem::DrawItem(owner, frame, complete);
	if (fBinding.IsEmpty())
		return;

	font_height height;
	owner->GetFontHeight(&height);
	const float width = owner->StringWidth(fBinding.String());
	const float x = frame.right - width
		- be_control_look->DefaultLabelSpacing();
	const float y = frame.top + (frame.Height() - height.ascent
		- height.descent) / 2 + height.ascent;
	rgb_color color = ui_color(IsSelected() ? B_LIST_SELECTED_ITEM_TEXT_COLOR
		: B_LIST_ITEM_TEXT_COLOR);
	if (fConflict)
		color = ui_color(B_FAILURE_COLOR);
	const rgb_color oldColor = owner->HighColor();
	owner->SetHighColor(color);
	owner->SetDrawingMode(B_OP_OVER);
	owner->DrawString(fBinding.String(), BPoint(x, y));
	owner->SetDrawingMode(B_OP_COPY);
	owner->SetHighColor(oldColor);
}


const std::string&
KeyBindingItem::Command() const
{
	return fCommand;
}


void
KeyBindingItem::SetBinding(const char* text, bool conflict)
{
	fBinding = text;
	fConflict = conflict;
}


// Shows the selected command's binding; once focused, the next key pressed
// becomes its binding (kMsgShortcutCaptured to the target). The window's
// filter hands it the keys before the window takes the shortcuts among
// them. Tab, Shift+Tab and Escape still move the focus away.
class KeyCaptureView : public BView {
public:
								KeyCaptureView();

	virtual	void				AttachedToWindow();
	virtual	void				DetachedFromWindow();
	virtual	void				Draw(BRect updateRect);
	virtual	void				MakeFocus(bool focus);
	virtual	void				MouseDown(BPoint where);
	virtual	BSize				MinSize();

			void				SetTarget(BHandler* target);
			void				SetText(const char* text);
			void				SetEnabled(bool enabled);
									// Without a command, it takes no
									// focus.
			bool				HandleKey(BMessage* message);

private:
			class CaptureFilter;

			BHandler*			fTarget;
			BString				fText;
			BMessageFilter*		fFilter;
			bool				fEnabled;
};


class KeyCaptureView::CaptureFilter : public BMessageFilter {
public:
	CaptureFilter(KeyCaptureView* view)
		:
		BMessageFilter(B_KEY_DOWN),
		fView(view)
	{
	}

	virtual filter_result Filter(BMessage* message, BHandler** target)
	{
		if (!fView->IsFocus() || !fView->HandleKey(message))
			return B_DISPATCH_MESSAGE;
		return B_SKIP_MESSAGE;
	}

private:
	KeyCaptureView*		fView;
};


KeyCaptureView::KeyCaptureView()
	:
	BView("shortcut", B_WILL_DRAW | B_NAVIGABLE),
	fTarget(NULL),
	fFilter(NULL),
	fEnabled(true)
{
	SetViewUIColor(B_DOCUMENT_BACKGROUND_COLOR);
}


void
KeyCaptureView::AttachedToWindow()
{
	BView::AttachedToWindow();
	fFilter = new (std::nothrow) CaptureFilter(this);
	if (fFilter != NULL)
		Window()->AddCommonFilter(fFilter);
}


void
KeyCaptureView::DetachedFromWindow()
{
	if (fFilter != NULL) {
		Window()->RemoveCommonFilter(fFilter);
		delete fFilter;
		fFilter = NULL;
	}
	BView::DetachedFromWindow();
}


void
KeyCaptureView::Draw(BRect updateRect)
{
	BRect bounds = Bounds();
	rgb_color base = ui_color(B_PANEL_BACKGROUND_COLOR);
	uint32 flags = IsFocus() && Window()->IsActive()
		? BControlLook::B_FOCUSED : 0;
	if (!fEnabled)
		flags |= BControlLook::B_DISABLED;
	be_control_look->DrawTextControlBorder(this, bounds, updateRect, base,
		flags);

	const bool prompt = IsFocus();
	const char* text = prompt ? B_TRANSLATE("Type a shortcut…")
		: fText.String();
	font_height height;
	GetFontHeight(&height);
	rgb_color color = ui_color(B_DOCUMENT_TEXT_COLOR);
	if (prompt || !fEnabled)
		color = tint_color(color, B_LIGHTEN_1_TINT);
	SetHighColor(color);
	SetLowColor(ViewColor());
	DrawString(text, BPoint(
		bounds.left + be_control_look->DefaultLabelSpacing(),
		bounds.top + (bounds.Height() - height.ascent - height.descent) / 2
			+ height.ascent));
}


void
KeyCaptureView::MakeFocus(bool focus)
{
	BView::MakeFocus(focus);
	Invalidate();
}


void
KeyCaptureView::MouseDown(BPoint where)
{
	if (fEnabled)
		MakeFocus(true);
}


BSize
KeyCaptureView::MinSize()
{
	font_height height;
	GetFontHeight(&height);
	return BSize(StringWidth("Ctrl+Opt+Shift+Cmd+PageDown") + 20,
		ceilf(height.ascent + height.descent) + 10);
}


void
KeyCaptureView::SetTarget(BHandler* target)
{
	fTarget = target;
}


void
KeyCaptureView::SetText(const char* text)
{
	fText = text;
	Invalidate();
}


void
KeyCaptureView::SetEnabled(bool enabled)
{
	fEnabled = enabled;
	SetFlags(enabled ? Flags() | B_NAVIGABLE : Flags() & ~B_NAVIGABLE);
	if (!enabled && IsFocus())
		MakeFocus(false);
	Invalidate();
}


// True when the key was taken.
bool
KeyCaptureView::HandleKey(BMessage* message)
{
	const char* bytes;
	if (message->FindString("bytes", &bytes) != B_OK)
		return false;
	const uint32 modifiers = (uint32)message->GetInt32("modifiers", 0);
	const bool chord = (modifiers
		& (B_COMMAND_KEY | B_CONTROL_KEY | B_OPTION_KEY)) != 0;
	if ((bytes[0] == B_TAB || bytes[0] == B_ESCAPE) && !chord)
		return false;

	HiLo::KeyBinding binding;
	if (!BindingFromKeyMessage(message, binding) || fTarget == NULL)
		return true;
	BMessage captured(kMsgShortcutCaptured);
	captured.AddString("binding", HiLo::FormatKeyBinding(binding).c_str());
	Window()->PostMessage(&captured, fTarget);
	return true;
}


KeyBindingsView::KeyBindingsView(const HiLo::KeyMap& map,
	const std::vector<KeyCommandLabel>& commands)
	:
	BGroupView("keyBindings", B_VERTICAL),
	fMap(map),
	fCommands(commands),
	fImportPanel(NULL),
	fExportPanel(NULL)
{
	fPresetMenu = new (std::nothrow) BPopUpMenu("preset");
	for (HiLo::KeyMapPreset preset : HiLo::KeyMapPresets()) {
		BMessage* message = new (std::nothrow) BMessage(kMsgPresetChosen);
		message->AddInt32("preset", (int32)preset);
		// Product names, not translated.
		fPresetMenu->AddItem(new (std::nothrow) BMenuItem(
			HiLo::KeyMapPresetName(preset), message));
	}
	BMenuField* presetField = new (std::nothrow) BMenuField("preset",
		B_TRANSLATE("Preset:"), fPresetMenu);
	presetField->SetToolTip(B_TRANSLATE("Choosing one replaces all the "
		"bindings by its own"));

	BOutlineListView* list = new (std::nothrow) BOutlineListView("commands");
	fList = list;
	fList->SetSelectionMessage(
		new (std::nothrow) BMessage(kMsgCommandSelected));
	BScrollView* scroll = new (std::nothrow) BScrollView("commandsScroll",
		fList, 0, false, true);
	scroll->SetExplicitMinSize(BSize(380, 240));

	BStringView* shortcutLabel = new (std::nothrow) BStringView(
		"shortcutLabel", B_TRANSLATE("Shortcut:"));
	fCaptureView = new (std::nothrow) KeyCaptureView();
	fCaptureView->SetToolTip(B_TRANSLATE("Click, then press the keys: "
		"Command with a key, or a function key with any modifiers"));
	fClearButton = new (std::nothrow) BButton("clear",
		B_TRANSLATE_COMMENT("Clear", "Key Bindings: remove the binding"),
		new (std::nothrow) BMessage(kMsgClearBinding));
	fDefaultButton = new (std::nothrow) BButton("default",
		B_TRANSLATE_COMMENT("Default", "Key Bindings: the preset's binding"),
		new (std::nothrow) BMessage(kMsgDefaultBinding));
	fStatusView = new (std::nothrow) BStringView("status", "");
	fStatusView->SetExplicitMinSize(BSize(380, B_SIZE_UNSET));
	fStatusView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	fImportButton = new (std::nothrow) BButton("import",
		B_TRANSLATE("Import" B_UTF8_ELLIPSIS),
		new (std::nothrow) BMessage(kMsgImportPressed));
	fExportButton = new (std::nothrow) BButton("export",
		B_TRANSLATE("Export" B_UTF8_ELLIPSIS),
		new (std::nothrow) BMessage(kMsgExportPressed));

	BLayoutBuilder::Group<>(this)
		.AddGroup(B_HORIZONTAL)
			.Add(presetField)
			.AddGlue()
		.End()
		.Add(scroll, 1.0f)
		.AddGroup(B_HORIZONTAL)
			.Add(shortcutLabel)
			.Add(fCaptureView, 1.0f)
			.Add(fClearButton)
			.Add(fDefaultButton)
		.End()
		.Add(fStatusView)
		.AddGroup(B_HORIZONTAL)
			.Add(fImportButton)
			.Add(fExportButton)
			.AddGlue()
		.End();

	_FillList();
	_UpdateList();
	_MarkPreset();
	_SelectionChanged();
}


KeyBindingsView::~KeyBindingsView()
{
	delete fImportPanel;
	delete fExportPanel;
}


// The controls would target the window otherwise.
void
KeyBindingsView::AttachedToWindow()
{
	BGroupView::AttachedToWindow();
	fPresetMenu->SetTargetForItems(this);
	fList->SetTarget(this);
	fCaptureView->SetTarget(this);
	fClearButton->SetTarget(this);
	fDefaultButton->SetTarget(this);
	fImportButton->SetTarget(this);
	fExportButton->SetTarget(this);
}


void
KeyBindingsView::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgPresetChosen:
			_ChoosePreset((HiLo::KeyMapPreset)message->GetInt32("preset", 0));
			break;

		case kMsgCommandSelected:
			_SelectionChanged();
			break;

		case kMsgShortcutCaptured:
		{
			HiLo::KeyBinding binding;
			std::string error;
			if (HiLo::ParseKeyBinding(message->GetString("binding", ""),
					binding, error)) {
				_SetBinding(binding);
			}
			break;
		}

		case kMsgClearBinding:
			_SetBinding(HiLo::KeyBinding());
			break;

		case kMsgDefaultBinding:
		{
			const std::string id = _SelectedCommand();
			if (!id.empty())
				_SetBinding(HiLo::PresetKeyMap(fMap.preset).BindingFor(id));
			break;
		}

		case kMsgImportPressed:
			if (fImportPanel == NULL) {
				BMessenger messenger(this);
				fImportPanel = new (std::nothrow) BFilePanel(B_OPEN_PANEL,
					&messenger, NULL, B_FILE_NODE, false,
					new (std::nothrow) BMessage(kMsgImportChosen));
				if (fImportPanel != NULL && fImportPanel->Window() != NULL) {
					fImportPanel->Window()->SetTitle(
						B_TRANSLATE("Import Key Bindings"));
				}
			}
			if (fImportPanel != NULL)
				fImportPanel->Show();
			break;

		case kMsgExportPressed:
			if (fExportPanel == NULL) {
				BMessenger messenger(this);
				fExportPanel = new (std::nothrow) BFilePanel(B_SAVE_PANEL,
					&messenger, NULL, B_FILE_NODE, false,
					new (std::nothrow) BMessage(kMsgExportChosen));
				if (fExportPanel != NULL && fExportPanel->Window() != NULL) {
					fExportPanel->Window()->SetTitle(
						B_TRANSLATE("Export Key Bindings"));
				}
			}
			if (fExportPanel != NULL) {
				BString name(HiLo::KeyMapPresetName(fMap.preset));
				name.RemoveAll(" ");
				name << ".keys";
				fExportPanel->SetSaveText(name.String());
				fExportPanel->Show();
			}
			break;

		case kMsgImportChosen:
		{
			entry_ref ref;
			if (message->FindRef("refs", &ref) == B_OK)
				_Import(ref);
			break;
		}

		case kMsgExportChosen:
		{
			entry_ref directory;
			const char* name;
			if (message->FindRef("directory", &directory) == B_OK
				&& message->FindString("name", &name) == B_OK) {
				_Export(directory, name);
			}
			break;
		}

		default:
			BGroupView::MessageReceived(message);
			break;
	}
}


const HiLo::KeyMap&
KeyBindingsView::Map() const
{
	return fMap;
}


// A group row for each menu, the commands of the menu under it.
void
KeyBindingsView::_FillList()
{
	BOutlineListView* list = static_cast<BOutlineListView*>(fList);
	BString group;
	for (const KeyCommandLabel& command : fCommands) {
		if (list->FullListCountItems() == 0 || command.group != group) {
			group = command.group;
			list->AddItem(new (std::nothrow) KeyGroupItem(group.String()));
		}
		list->AddItem(new (std::nothrow) KeyBindingItem(command));
	}
}


void
KeyBindingsView::_UpdateList()
{
	BOutlineListView* list = static_cast<BOutlineListView*>(fList);
	for (int32 i = 0; i < list->FullListCountItems(); i++) {
		KeyBindingItem* item
			= dynamic_cast<KeyBindingItem*>(list->FullListItemAt(i));
		if (item == NULL)
			continue;
		const HiLo::KeyBinding binding = fMap.BindingFor(item->Command());
		item->SetBinding(binding.IsEmpty() ? ""
				: HiLo::FormatKeyBinding(binding).c_str(),
			!HiLo::KeyConflicts(fMap, item->Command()).empty());
	}
	list->Invalidate();

	const std::string id = _SelectedCommand();
	const HiLo::KeyBinding binding = fMap.BindingFor(id);
	fCaptureView->SetText(id.empty() || binding.IsEmpty() ? ""
		: HiLo::FormatKeyBinding(binding).c_str());
}


void
KeyBindingsView::_SelectionChanged()
{
	const bool selected = !_SelectedCommand().empty();
	fCaptureView->SetEnabled(selected);
	fClearButton->SetEnabled(selected);
	fDefaultButton->SetEnabled(selected);
	_UpdateList();
	_SetStatus(selected ? ""
		: B_TRANSLATE("Select a command to change its binding."), false);
}


std::string
KeyBindingsView::_SelectedCommand() const
{
	KeyBindingItem* item = dynamic_cast<KeyBindingItem*>(
		fList->ItemAt(fList->CurrentSelection()));
	return item != NULL ? item->Command() : std::string();
}


BString
KeyBindingsView::_LabelFor(const std::string& id) const
{
	for (const KeyCommandLabel& command : fCommands) {
		if (command.id == id) {
			BString label(command.group);
			label << " > " << PlainLabel(command.label);
			return label;
		}
	}
	return BString(id.c_str());
}


// The binding is taken from the commands that had it: one key, one command
// (except the pairs KeyConflicts() allows).
void
KeyBindingsView::_SetBinding(const HiLo::KeyBinding& binding)
{
	const std::string id = _SelectedCommand();
	if (id.empty())
		return;
	if (!binding.IsEmpty() && !binding.IsUsable()) {
		_SetStatus(B_TRANSLATE("Use Command with a key, or a function key."),
			true);
		return;
	}

	fMap.bindings[id] = binding;
	BString taken;
	for (const std::string& other : HiLo::KeyConflicts(fMap, id)) {
		fMap.bindings[other] = HiLo::KeyBinding();
		if (!taken.IsEmpty())
			taken << ", ";
		taken << _LabelFor(other);
	}
	_UpdateList();
	if (taken.IsEmpty())
		_SetStatus("", false);
	else {
		BString status(B_TRANSLATE("Taken from %commands%."));
		status.ReplaceFirst("%commands%", taken.String());
		_SetStatus(status.String(), true);
	}
}


void
KeyBindingsView::_ChoosePreset(HiLo::KeyMapPreset preset)
{
	fMap = HiLo::PresetKeyMap(preset);
	_UpdateList();
	_MarkPreset();
	BString status(B_TRANSLATE("The bindings of %preset%."));
	status.ReplaceFirst("%preset%", HiLo::KeyMapPresetName(preset));
	_SetStatus(status.String(), false);
}


void
KeyBindingsView::_MarkPreset()
{
	BMenuItem* item = fPresetMenu->ItemAt((int32)fMap.preset);
	if (item != NULL)
		item->SetMarked(true);
}


// A file that cannot be read leaves the bindings as they were; lines that
// cannot be used are skipped, and the status names the first.
void
KeyBindingsView::_Import(const entry_ref& ref)
{
	BFile file(&ref, B_READ_ONLY);
	off_t size = 0;
	status_t status = file.InitCheck();
	if (status == B_OK)
		status = file.GetSize(&size);
	if (status == B_OK && size > kMaxKeyMapFileSize)
		status = B_FILE_TOO_LARGE;
	std::string text;
	if (status == B_OK) {
		text.resize((size_t)size);
		const ssize_t read = file.Read(&text[0], (size_t)size);
		if (read < 0)
			status = (status_t)read;
		else
			text.resize((size_t)read);
	}
	if (status != B_OK) {
		BString line(B_TRANSLATE("Could not read %name%: %error%"));
		line.ReplaceFirst("%name%", ref.name);
		line.ReplaceFirst("%error%", strerror(status));
		_SetStatus(line.String(), true);
		return;
	}

	std::vector<std::string> warnings;
	fMap = HiLo::KeyMapFromText(text, warnings);
	_UpdateList();
	_MarkPreset();
	BString line;
	if (warnings.empty())
		line = B_TRANSLATE("Imported %name%.");
	else {
		line = B_TRANSLATE("Imported %name%; skipped what could not be "
			"used, such as %warning%.");
		line.ReplaceFirst("%warning%", warnings.front().c_str());
	}
	line.ReplaceFirst("%name%", ref.name);
	_SetStatus(line.String(), !warnings.empty());
}


void
KeyBindingsView::_Export(const entry_ref& directory, const char* name)
{
	BPath path(&directory);
	status_t status = path.InitCheck();
	if (status == B_OK)
		status = path.Append(name);
	BFile file;
	if (status == B_OK) {
		status = file.SetTo(path.Path(),
			B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	}
	const std::string text = HiLo::KeyMapToText(fMap, false);
	if (status == B_OK) {
		const ssize_t written = file.Write(text.data(), text.size());
		if (written < 0)
			status = (status_t)written;
		else if ((size_t)written != text.size())
			status = B_IO_ERROR;
	}
	BString line;
	if (status == B_OK) {
		BNodeInfo(&file).SetType("text/plain");
		line = B_TRANSLATE("Exported %name%.");
	} else {
		line = B_TRANSLATE("Could not write %name%: %error%");
		line.ReplaceFirst("%error%", strerror(status));
	}
	line.ReplaceFirst("%name%", name);
	_SetStatus(line.String(), status != B_OK);
}


void
KeyBindingsView::_SetStatus(const char* text, bool warning)
{
	fStatusView->SetText(text);
	fStatusView->SetHighUIColor(warning ? B_FAILURE_COLOR
		: B_PANEL_TEXT_COLOR);
}
