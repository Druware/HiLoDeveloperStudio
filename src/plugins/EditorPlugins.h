/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef EDITOR_PLUGINS_H
#define EDITOR_PLUGINS_H


#include <SupportDefs.h>


struct EditorPlugin;


// The editor plugins built into HiLo, in the order EditorPluginFor() asks
// them; see docs/editor-plugins.md.
extern const EditorPlugin* const kEditorPlugins[];
extern const int32 kEditorPluginCount;


#endif	// EDITOR_PLUGINS_H
