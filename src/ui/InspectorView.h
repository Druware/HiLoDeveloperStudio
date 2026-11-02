/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef INSPECTOR_VIEW_H
#define INSPECTOR_VIEW_H


#include <GroupView.h>


struct entry_ref;
class BStringView;


class InspectorView : public BGroupView {
public:
								InspectorView();

			void				SetFile(const entry_ref& ref);
			void				Clear();

private:
			BStringView*		fNameView;
			BStringView*		fTypeView;
			BStringView*		fPathView;
};


#endif	// INSPECTOR_VIEW_H
