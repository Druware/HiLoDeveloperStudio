/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ProjectEditorView.h"

#include <Catalog.h>
#include <Font.h>
#include <GridView.h>
#include <LayoutBuilder.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <ScrollBar.h>
#include <ScrollView.h>
#include <StringView.h>
#include <TextControl.h>
#include <Window.h>
#include <algorithm>
#include <new>
#include <string.h>

#include "Messages.h"
#include "ProjectEdit.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "ProjectEditorView"


enum {
	kMsgEditorFieldInvoked	= 'peFd',
	kMsgEditorTypeChosen	= 'peTy',
		// string "type"
	kMsgEditorTargetChosen	= 'peTg'
		// string "name"
};

static const HiLo::TargetType kTargetTypes[] = {
	HiLo::TargetType::Application,
	HiLo::TargetType::CommandLineTool,
	HiLo::TargetType::SharedLibrary,
	HiLo::TargetType::StaticLibrary,
	HiLo::TargetType::UnitTest
};

static const float kFieldMinWidth = 60;


// The description of a build setting in the user's language, or the
// English one of KnownBuildSettings() for a setting not listed here.
static const char*
SettingDescription(const HiLo::BuildSettingInfo& info)
{
	if (strcmp(info.name, "OPTIMIZE") == 0)
		return B_TRANSLATE("Optimization level, passed as -O<value>.");
	if (strcmp(info.name, "DEBUG") == 0)
		return B_TRANSLATE("When not 0, adds -g for debugging information.");
	if (strcmp(info.name, "DEFINES") == 0)
		return B_TRANSLATE("Preprocessor macros, each word passed as "
			"-D<word>.");
	if (strcmp(info.name, "CFLAGS") == 0)
		return B_TRANSLATE("Additional flags for the C compiler.");
	if (strcmp(info.name, "CXXFLAGS") == 0)
		return B_TRANSLATE("Additional flags for the C++ compiler.");
	if (strcmp(info.name, "LDFLAGS") == 0)
		return B_TRANSLATE("Additional flags for the linker.");
	if (strcmp(info.name, "LIBPATHS") == 0)
		return B_TRANSLATE("Library directories, each word passed as "
			"-L<word>, relative to the project directory unless absolute.");
	if (strcmp(info.name, "CC") == 0)
		return B_TRANSLATE("The C compiler.");
	if (strcmp(info.name, "CXX") == 0)
		return B_TRANSLATE("The C++ compiler.");
	return info.description;
}


// The scroll view lays its target out to its own size, so the editor
// scrolls a plain view that holds the laid-out content at its preferred
// height and keeps the vertical scroll bar's range in step.
class ProjectEditorViewport : public BView {
public:
								ProjectEditorViewport();

	virtual	void				FrameResized(float width, float height);
	virtual	BSize				MinSize();
	virtual	BSize				MaxSize();
	virtual	BSize				PreferredSize();

			void				SetContent(BView* content);
									// Deletes the previous content.
			void				FitContent();

private:
			BView*				fContent;
};


ProjectEditorViewport::ProjectEditorViewport()
	:
	BView("viewport", B_FRAME_EVENTS),
	fContent(NULL)
{
	SetViewUIColor(B_PANEL_BACKGROUND_COLOR);
}


void
ProjectEditorViewport::FrameResized(float width, float height)
{
	BView::FrameResized(width, height);
	FitContent();
}


BSize
ProjectEditorViewport::MinSize()
{
	float width = fContent != NULL ? fContent->MinSize().width : 0;
	return BSize(width, 50);
}


BSize
ProjectEditorViewport::MaxSize()
{
	return BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED);
}


BSize
ProjectEditorViewport::PreferredSize()
{
	return MinSize();
}


void
ProjectEditorViewport::SetContent(BView* content)
{
	if (fContent != NULL) {
		fContent->RemoveSelf();
		delete fContent;
	}
	fContent = content;
	if (fContent != NULL)
		AddChild(fContent);
	ScrollTo(0, 0);
	InvalidateLayout();
	FitContent();
}


void
ProjectEditorViewport::FitContent()
{
	if (fContent == NULL)
		return;

	const BRect bounds = Bounds();
	const float height = std::max(bounds.Height(),
		fContent->PreferredSize().height);
	fContent->MoveTo(0, 0);
	fContent->ResizeTo(bounds.Width(), height);

	BScrollBar* scrollBar = ScrollBar(B_VERTICAL);
	if (scrollBar == NULL)
		return;

	const float range = std::max(0.0f, height - bounds.Height());
	scrollBar->SetRange(0, range);
	scrollBar->SetProportion(range > 0 ? bounds.Height() / height : 1.0f);
	scrollBar->SetSteps(20, std::max(20.0f, bounds.Height() - 20));
}


static BStringView*
HeadingView(const char* text)
{
	BStringView* view = new (std::nothrow) BStringView(NULL, text);
	view->SetFont(be_bold_font);
	return view;
}


static BString
JoinWords(const std::vector<std::string>& words)
{
	BString text;
	for (const std::string& word : words) {
		if (!text.IsEmpty())
			text << " ";
		text << word.c_str();
	}
	return text;
}


static BString
SettingValue(const HiLo::Settings& settings, const char* name)
{
	HiLo::Settings::const_iterator found = settings.find(name);
	return found != settings.end() ? found->second.c_str() : "";
}


ProjectEditorView::ProjectEditorView()
	:
	BGroupView("projectEditor", B_VERTICAL, 0),
	fTargetMenu(NULL),
	fTypeMenu(NULL),
	fSignatureControl(NULL)
{
	// A tab must not cap the editor area.
	SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));

	fViewport = new (std::nothrow) ProjectEditorViewport();
	BScrollView* scrollView = new (std::nothrow) BScrollView("editorScroll",
		fViewport, 0, false, true, B_NO_BORDER);

	BLayoutBuilder::Group<>(this)
		.Add(scrollView);
}


void
ProjectEditorView::AllAttached()
{
	BGroupView::AllAttached();
	_Retarget();
}


void
ProjectEditorView::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgEditorFieldInvoked:
		{
			BTextControl* control = NULL;
			message->FindPointer("source", (void**)&control);
			for (const Field& field : fFields) {
				if (field.control != control || Window() == NULL)
					continue;

				BMessage change(kMsgBuildSettingChanged);
				change.AddString("target", fTargetName);
				change.AddString("scope", field.scope);
				change.AddString("setting", field.setting);
				change.AddString("value", control->Text());
				Window()->PostMessage(&change);
				break;
			}
			break;
		}

		case kMsgEditorTypeChosen:
		{
			const char* type;
			if (message->FindString("type", &type) != B_OK
				|| Window() == NULL) {
				break;
			}
			BMessage change(kMsgBuildSettingChanged);
			change.AddString("target", fTargetName);
			change.AddString("scope", "target");
			change.AddString("setting", "type");
			change.AddString("value", type);
			Window()->PostMessage(&change);
			break;
		}

		case kMsgEditorTargetChosen:
		{
			const char* name;
			if (message->FindString("name", &name) == B_OK) {
				fTargetName = name;
				_UpdateValues();
			}
			break;
		}

		default:
			BGroupView::MessageReceived(message);
			break;
	}
}


void
ProjectEditorView::SetProject(const HiLo::Project& project)
{
	fProject = project;

	std::vector<std::string> structure;
	for (const HiLo::Target& target : fProject.targets)
		structure.push_back("target:" + target.name);
	for (const HiLo::Configuration& configuration
			: fProject.configurations) {
		structure.push_back("configuration:" + configuration.name);
	}

	if (_Target() == NULL) {
		fTargetName = fProject.targets.empty()
			? "" : fProject.targets.front().name.c_str();
	}

	if (structure != fStructure || fFields.empty()) {
		fStructure = structure;
		_Rebuild();
	}
	_UpdateValues();
}


const HiLo::Target*
ProjectEditorView::_Target() const
{
	return fProject.FindTarget(fTargetName.String());
}


void
ProjectEditorView::_Rebuild()
{
	fFields.clear();
	fTargetMenu = NULL;
	fTypeMenu = NULL;
	fSignatureControl = NULL;

	BGroupView* content = new (std::nothrow) BGroupView("content",
		B_VERTICAL, B_USE_DEFAULT_SPACING);
	if (content == NULL)
		return;
	BLayoutBuilder::Group<> layout(content);
	layout.SetInsets(B_USE_WINDOW_INSETS);

	BGridView* general = new (std::nothrow) BGridView(
		B_USE_HALF_ITEM_SPACING, B_USE_HALF_ITEM_SPACING);
	BLayoutBuilder::Grid<> generalGrid(general);
	int32 row = 0;
	if (fProject.targets.size() > 1) {
		fTargetMenu = new (std::nothrow) BPopUpMenu(B_TRANSLATE("Target"));
		for (const HiLo::Target& target : fProject.targets) {
			BMessage* message
				= new (std::nothrow) BMessage(kMsgEditorTargetChosen);
			if (message != NULL)
				message->AddString("name", target.name.c_str());
			fTargetMenu->AddItem(new (std::nothrow) BMenuItem(
				target.name.c_str(), message));
		}
		generalGrid.AddMenuField(new (std::nothrow) BMenuField("target",
			B_TRANSLATE("Target:"), fTargetMenu), 0, row++);
	} else {
		generalGrid.Add(new (std::nothrow) BStringView(NULL,
			B_TRANSLATE("Target:")), 0, row);
		generalGrid.Add(new (std::nothrow) BStringView(NULL,
			fTargetName.IsEmpty()
				? B_TRANSLATE("This project has no targets.")
				: fTargetName.String()), 1, row++);
	}

	if (!fProject.targets.empty()) {
		fTypeMenu = new (std::nothrow) BPopUpMenu(B_TRANSLATE("Type"));
		for (HiLo::TargetType type : kTargetTypes) {
			BMessage* message
				= new (std::nothrow) BMessage(kMsgEditorTypeChosen);
			if (message != NULL)
				message->AddString("type", HiLo::TargetTypeName(type));
			fTypeMenu->AddItem(new (std::nothrow) BMenuItem(
				HiLo::TargetTypeName(type), message));
		}
		generalGrid.AddMenuField(new (std::nothrow) BMenuField("type",
			B_TRANSLATE("Type:"), fTypeMenu), 0, row++);

		const struct {
			const char*	setting;
			const char*	label;
		} kGeneralFields[] = {
			{ "signature", B_TRANSLATE("Signature:") },
			{ "libraries", B_TRANSLATE("Libraries:") },
			{ "dependencies", B_TRANSLATE("Depends on:") },
			{ "includes", B_TRANSLATE("Include paths:") }
		};
		for (const auto& entry : kGeneralFields) {
			BTextControl* control = _AddField("target", entry.setting);
			if (control == NULL)
				continue;
			control->SetLabel(entry.label);
			generalGrid.AddTextControl(control, 0, row++);
			if (strcmp(entry.setting, "signature") == 0)
				fSignatureControl = control;
		}
	}
	generalGrid.SetColumnWeight(1, 1.0f);
	layout.Add(general);

	const std::vector<HiLo::BuildSettingInfo>& settings
		= HiLo::KnownBuildSettings();

	if (!fProject.targets.empty()) {
		layout.Add(HeadingView(B_TRANSLATE("Build Settings")));
		BGridView* targetSettings = new (std::nothrow) BGridView(
			B_USE_HALF_ITEM_SPACING, B_USE_HALF_ITEM_SPACING);
		BLayoutBuilder::Grid<> grid(targetSettings);
		grid.Add(HeadingView(B_TRANSLATE("Setting")), 0, 0);
		grid.Add(HeadingView(B_TRANSLATE("All configurations")), 1, 0);
		int32 column = 2;
		for (const HiLo::Configuration& configuration
				: fProject.configurations) {
			grid.Add(HeadingView(configuration.name.c_str()), column++, 0);
		}

		row = 1;
		for (const HiLo::BuildSettingInfo& info : settings) {
			BString toolTip(SettingDescription(info));
			toolTip << " " << B_TRANSLATE("Default:") << " "
				<< info.defaultValue;
			BStringView* label = new (std::nothrow) BStringView(NULL,
				info.name);
			label->SetAlignment(B_ALIGN_RIGHT);
			label->SetToolTip(toolTip.String());
			grid.Add(label, 0, row);
			grid.Add(_AddField("target", info.name), 1, row);
			column = 2;
			for (const HiLo::Configuration& configuration
					: fProject.configurations) {
				BString scope("configuration:");
				scope << configuration.name.c_str();
				grid.Add(_AddField(scope.String(), info.name), column++,
					row);
			}
			row++;
		}
		layout.Add(targetSettings);
	}

	if (!fProject.configurations.empty()) {
		layout.Add(HeadingView(B_TRANSLATE("Configuration Defaults")));
		BGridView* defaults = new (std::nothrow) BGridView(
			B_USE_HALF_ITEM_SPACING, B_USE_HALF_ITEM_SPACING);
		BLayoutBuilder::Grid<> grid(defaults);
		grid.Add(HeadingView(B_TRANSLATE("Setting")), 0, 0);
		int32 column = 1;
		for (const HiLo::Configuration& configuration
				: fProject.configurations) {
			grid.Add(HeadingView(configuration.name.c_str()), column++, 0);
		}

		row = 1;
		for (const HiLo::BuildSettingInfo& info : settings) {
			BStringView* label = new (std::nothrow) BStringView(NULL,
				info.name);
			label->SetAlignment(B_ALIGN_RIGHT);
			label->SetToolTip(SettingDescription(info));
			grid.Add(label, 0, row);
			column = 1;
			for (const HiLo::Configuration& configuration
					: fProject.configurations) {
				BString scope("base:");
				scope << configuration.name.c_str();
				grid.Add(_AddField(scope.String(), info.name), column++,
					row);
			}
			row++;
		}
		layout.Add(defaults);
	}
	layout.AddGlue();

	fViewport->SetContent(content);
	_Retarget();
}


// Shows the model's values; fields whose text already matches are left
// alone so that editing in progress is not disturbed.
void
ProjectEditorView::_UpdateValues()
{
	const HiLo::Target* target = _Target();

	for (const Field& field : fFields) {
		BString value;
		if (field.scope == "target") {
			if (target == NULL)
				continue;
			if (field.setting == "signature")
				value = target->signature.c_str();
			else if (field.setting == "libraries")
				value = JoinWords(target->libraries);
			else if (field.setting == "includes")
				value = JoinWords(target->includePaths);
			else if (field.setting == "dependencies")
				value = JoinWords(target->dependencies);
			else
				value = SettingValue(target->settings, field.setting);
		} else if (field.scope.StartsWith("configuration:")) {
			if (target == NULL)
				continue;
			BString name;
			field.scope.CopyInto(name, strlen("configuration:"),
				field.scope.Length());
			std::map<std::string, HiLo::Settings>::const_iterator found
				= target->configurationSettings.find(name.String());
			if (found != target->configurationSettings.end())
				value = SettingValue(found->second, field.setting);
		} else if (field.scope.StartsWith("base:")) {
			BString name;
			field.scope.CopyInto(name, strlen("base:"), field.scope.Length());
			const HiLo::Configuration* configuration
				= fProject.FindConfiguration(name.String());
			if (configuration != NULL)
				value = SettingValue(configuration->settings, field.setting);
		}

		if (value != field.control->Text())
			field.control->SetText(value.String());
	}

	if (fTargetMenu != NULL) {
		BMenuItem* item = fTargetMenu->FindItem(fTargetName.String());
		if (item != NULL)
			item->SetMarked(true);
	}
	if (fTypeMenu != NULL && target != NULL) {
		BMenuItem* item
			= fTypeMenu->FindItem(HiLo::TargetTypeName(target->type));
		if (item != NULL)
			item->SetMarked(true);
	}
	if (fSignatureControl != NULL) {
		fSignatureControl->SetEnabled(target != NULL
			&& target->type == HiLo::TargetType::Application);
	}
}


// Fields and menus report to this view, which adds the context the window
// needs. Targets need a looper, so this runs once attached.
void
ProjectEditorView::_Retarget()
{
	if (Window() == NULL)
		return;

	for (const Field& field : fFields)
		field.control->SetTarget(this);
	if (fTargetMenu != NULL)
		fTargetMenu->SetTargetForItems(this);
	if (fTypeMenu != NULL)
		fTypeMenu->SetTargetForItems(this);
}


BTextControl*
ProjectEditorView::_AddField(const char* scope, const char* setting)
{
	BTextControl* control = new (std::nothrow) BTextControl(setting, NULL,
		"", new (std::nothrow) BMessage(kMsgEditorFieldInvoked));
	if (control == NULL)
		return NULL;

	control->SetExplicitMinSize(BSize(kFieldMinWidth, B_SIZE_UNSET));
	Field field;
	field.control = control;
	field.scope = scope;
	field.setting = setting;
	fFields.push_back(field);
	return control;
}
