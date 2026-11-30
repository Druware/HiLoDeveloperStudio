/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "EditorPlugin.h"

#include <Entry.h>
#include <Mime.h>
#include <Node.h>
#include <NodeInfo.h>
#include <Window.h>
#include <string.h>
#include <strings.h>

#include "EditorPlugins.h"
#include "Messages.h"


EditorPluginView::EditorPluginView(const char* name)
	:
	BGroupView(name, B_VERTICAL, 0)
{
	// A tab must not cap the plugin: its size comes from the editor area.
	SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));
}


EditorPluginView::~EditorPluginView()
{
}


const char*
EditorPluginView::Path() const
{
	return NULL;
}


bool
EditorPluginView::IsDirty() const
{
	return false;
}


status_t
EditorPluginView::Save()
{
	return B_OK;
}


void
EditorPluginView::DirtyChanged()
{
	if (Window() != NULL)
		Window()->PostMessage(kMsgDocumentModified);
}


// Extensions and MIME types both ignore case.
static bool
Lists(const char* const* list, const char* value)
{
	for (; list != NULL && *list != NULL; list++) {
		if (strcasecmp(*list, value) == 0)
			return true;
	}
	return false;
}


const EditorPlugin*
EditorPluginFor(const entry_ref& ref)
{
	const char* dot = strrchr(ref.name, '.');
	if (dot != NULL) {
		for (int32 i = 0; i < kEditorPluginCount; i++) {
			if (Lists(kEditorPlugins[i]->extensions, dot))
				return kEditorPlugins[i];
		}
	}

	BNode node(&ref);
	BNodeInfo info(&node);
	char type[B_MIME_TYPE_LENGTH];
	if (node.InitCheck() != B_OK || info.GetType(type) != B_OK)
		return NULL;
	for (int32 i = 0; i < kEditorPluginCount; i++) {
		if (Lists(kEditorPlugins[i]->mimeTypes, type))
			return kEditorPlugins[i];
	}
	return NULL;
}
