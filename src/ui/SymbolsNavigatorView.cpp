/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "SymbolsNavigatorView.h"

#include <Catalog.h>
#include <LayoutBuilder.h>
#include <StringView.h>
#include <new>


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "SymbolsNavigatorView"


SymbolsNavigatorView::SymbolsNavigatorView()
	:
	BGroupView("symbolsNavigator", B_VERTICAL, 0)
{
	BStringView* placeholder = new (std::nothrow) BStringView("placeholder",
		B_TRANSLATE("Symbols \xE2\x80\x94 not yet implemented"));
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


SymbolsNavigatorView::~SymbolsNavigatorView()
{
}


void
SymbolsNavigatorView::AttachedToWindow()
{
	BGroupView::AttachedToWindow();
}


void
SymbolsNavigatorView::MessageReceived(BMessage* message)
{
	BGroupView::MessageReceived(message);
}


void
SymbolsNavigatorView::SetProject(const HaikuCode::Project& /*project*/)
{
}


void
SymbolsNavigatorView::Clear()
{
}


void
SymbolsNavigatorView::Refresh()
{
}
