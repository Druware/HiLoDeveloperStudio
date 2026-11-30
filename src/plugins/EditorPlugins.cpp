/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "EditorPlugins.h"

#include "EditorPlugin.h"
#include "IssuesEditorView.h"


// A new plugin is added here, and its sources to the Makefile and the
// project file.
const EditorPlugin* const kEditorPlugins[] = {
	&kIssuesEditorPlugin
};

const int32 kEditorPluginCount
	= sizeof(kEditorPlugins) / sizeof(kEditorPlugins[0]);
