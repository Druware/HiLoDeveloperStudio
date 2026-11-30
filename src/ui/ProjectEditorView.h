/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef PROJECT_EDITOR_VIEW_H
#define PROJECT_EDITOR_VIEW_H


#include <GroupView.h>
#include <String.h>

#include <string>
#include <vector>

#include "Project.h"


class BPopUpMenu;
class BTextControl;
class ProjectEditorViewport;


// The project editor tab: a target's type, signature, libraries, the
// targets it depends on, include paths and build settings, and the
// configurations' default settings.
// Committed fields are sent to the window as kMsgBuildSettingChanged.
class ProjectEditorView : public BGroupView {
public:
								ProjectEditorView();

	virtual	void				AllAttached();
	virtual	void				MessageReceived(BMessage* message);

			void				SetProject(const HiLo::Project& project);
									// Rebuilds the fields when targets or
									// configurations changed, otherwise
									// only updates their values.

private:
			struct Field {
				BTextControl*	control;
				BString			scope;
				BString			setting;
			};

			const HiLo::Target* _Target() const;
			void				_Rebuild();
			void				_UpdateValues();
			void				_Retarget();
			BTextControl*		_AddField(const char* scope,
									const char* setting);

			HiLo::Project		fProject;
			std::vector<std::string> fStructure;
			BString				fTargetName;
			ProjectEditorViewport* fViewport;
			BPopUpMenu*			fTargetMenu;
			BPopUpMenu*			fTypeMenu;
			BTextControl*		fSignatureControl;
			std::vector<Field>	fFields;
};


#endif	// PROJECT_EDITOR_VIEW_H
