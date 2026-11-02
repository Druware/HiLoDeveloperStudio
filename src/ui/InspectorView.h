/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef INSPECTOR_VIEW_H
#define INSPECTOR_VIEW_H


#include <GroupView.h>
#include <String.h>

#include <vector>

#include "Project.h"


struct entry_ref;
class BCheckBox;
class BStringView;


class InspectorView : public BGroupView {
public:
								InspectorView();

	virtual	void				MessageReceived(BMessage* message);

			void				SetFile(const entry_ref& ref);
			void				SetProjectFile(
									const HaikuCode::Project* project,
									const char* relativePath);
									// One check box per target under
									// Target Membership; NULL removes them.
			void				Clear();

private:
			BStringView*		fNameView;
			BStringView*		fTypeView;
			BStringView*		fPathView;
			BGroupView*			fMembershipGroup;
			std::vector<BCheckBox*> fMembershipBoxes;
			BString				fRelativePath;
};


#endif	// INSPECTOR_VIEW_H
