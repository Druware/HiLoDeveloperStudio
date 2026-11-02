/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef MARKDOWN_PREVIEW_VIEW_H
#define MARKDOWN_PREVIEW_VIEW_H


#include <GroupView.h>


namespace markedly {
	class PreviewView;
}


// The rendered preview of a Markdown document: Markedly's read-only preview
// (third_party/markedly/haiku) in a scroll view, sized so that it can be one
// side of a split. Files dropped on it are opened by the window.
class MarkdownPreviewView : public BGroupView {
public:
								MarkdownPreviewView();

			void				SetMarkdown(const char* text, int32 length);
									// Normalises a leading UTF-8 BOM away
									// and CR and CRLF line ends to LF, then
									// parses and shows the text. On failure
									// the previous preview stays and one
									// line goes to stderr. Above 2 MB only
									// a placeholder line is shown.

private:
			markedly::PreviewView* fPreview;
};


#endif	// MARKDOWN_PREVIEW_VIEW_H
