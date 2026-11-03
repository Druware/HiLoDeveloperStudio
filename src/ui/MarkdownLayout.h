/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef MARKDOWN_LAYOUT_H
#define MARKDOWN_LAYOUT_H


// What a Markdown document's tab shows. The values are stored in the
// settings, so they must not change.
enum MarkdownLayout {
	kEditorOnly = 0,
	kEditorAndPreview = 1,
	kPreviewOnly = 2
};


#endif	// MARKDOWN_LAYOUT_H
