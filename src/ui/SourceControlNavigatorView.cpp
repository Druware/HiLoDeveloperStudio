/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "SourceControlNavigatorView.h"

#include <Catalog.h>
#include <LayoutBuilder.h>
#include <StringView.h>
#include <new>


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "SourceControlNavigatorView"


SourceControlNavigatorView::SourceControlNavigatorView()
	:
	BGroupView("sourceControlNavigator", B_VERTICAL, 0)
{
	BStringView* placeholder = new (std::nothrow) BStringView("placeholder",
		B_TRANSLATE("Source Control \xE2\x80\x94 not yet implemented"));
	placeholder->SetAlignment(B_ALIGN_CENTER);
	// Neither the text width nor its maximum may size the navigator pane.
	placeholder->SetTruncation(B_TRUNCATE_END);
	placeholder->SetExplicitMinSize(BSize(50, B_SIZE_UNSET));
	placeholder->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));

	BLayoutBuilder::Group<>(this)
		.SetInsets(B_USE_DEFAULT_SPACING)
		.AddGlue()
		.Add(placeholder)
		.AddGlue();
}


SourceControlNavigatorView::~SourceControlNavigatorView()
{
}


void
SourceControlNavigatorView::AttachedToWindow()
{
	BGroupView::AttachedToWindow();
}


void
SourceControlNavigatorView::MessageReceived(BMessage* message)
{
	BGroupView::MessageReceived(message);
}


void
SourceControlNavigatorView::SetProject(const HaikuCode::Project& /*project*/)
{
}


void
SourceControlNavigatorView::Clear()
{
}


void
SourceControlNavigatorView::Refresh()
{
}
