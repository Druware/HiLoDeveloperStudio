/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef MARKDOWN_PREVIEW_VIEW_H
#define MARKDOWN_PREVIEW_VIEW_H


#include <GroupView.h>
#include <InterfaceDefs.h>

#include <string>
#include <vector>

#include "PreviewSync.h"


namespace markedly {
	class PreviewView;
}


// The rendered preview of a Markdown document: Markedly's read-only preview
// (third_party/markedly/haiku) in a scroll view, sized so that it can be one
// side of a split. Files dropped on it are opened by the window.
class MarkdownPreviewView : public BGroupView {
public:
								MarkdownPreviewView(
									border_style border = B_NO_BORDER);
									// The scroll view's border: none
									// beside an editor, B_FANCY_BORDER in
									// a panel such as the chat.

			void				SetMarkdown(const char* text, int32 length);
									// Normalises a leading UTF-8 BOM away
									// and CR and CRLF line ends to LF, then
									// parses and shows the text. On failure
									// the previous preview stays and one
									// line goes to stderr. Above 2 MB only
									// a placeholder line is shown. The
									// scroll position is kept, or set again
									// from the last SyncToEditorLine().

			void				SyncToEditorLine(int32 line, int32 lineCount,
									const std::vector<std::string>&
										headingTexts,
									const std::vector<int32>& headingLines);
									// Scrolls the preview so that the place
									// matching the editor line (0-based, of
									// lineCount) is at the top: at a
									// heading's line its heading, between
									// headings interpolated by line. The
									// headings are the editor's, in
									// document order, named as the jump bar
									// names them. The request is kept and
									// applied again after each re-render.

			bool				IsScrolledToBottom() const;
									// Within a line of the end, or nothing
									// to scroll.
			void				ScrollToBottom();

private:
			void				_ScrollToSyncedLine();

			markedly::PreviewView* fPreview;

			bool				fSyncRequested;
			int32				fSyncLine;
			int32				fSyncLineCount;
			std::vector<std::string> fSyncHeadingTexts;
			std::vector<int32_t> fSyncHeadingLines;
			std::vector<HiLo::PreviewAnchor> fSyncAnchors;
			bool				fSyncAnchorsValid;
									// The anchors for the shown text and
									// the kept headings.
};


#endif	// MARKDOWN_PREVIEW_VIEW_H
