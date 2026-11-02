/*
 * PreviewView.h -- the read-only, styled preview (§7, Haiku).
 *
 * A BTextView filled with the runs PreviewRenderer produces. BTextView knows
 * nothing of links or tooltips, so this view keeps the renderer's table of
 * link ranges and:
 *   - hit-tests clicks against it, opening a safe link (through the
 *     click-time gate in LinkOpener) on a click that did not select text;
 *   - shows the "follow link" cursor over safe links only;
 *   - shows an unsafe link's destination, or an image's title, as the view's
 *     tooltip while the pointer is over it.
 * It also draws the block-quote bars, re-renders when the system colours
 * change, and keeps the scroll position across re-renders. Its margins follow
 * its width (see TextMargins.h).
 *
 * It never parses Markdown. It is given a render tree.
 */
#ifndef MARKEDLY_PREVIEW_VIEW_H
#define MARKEDLY_PREVIEW_VIEW_H

#include <Cursor.h>
#include <TextView.h>

#include <markedlykit/Margins.h>
#include <markedlykit/RenderTree.h>

#include "PreviewRenderer.h"

namespace markedly {

class PreviewView : public BTextView {
public:
								PreviewView(const char* name);
	virtual						~PreviewView();

	//! Shows \a tree. The view keeps a copy, for re-rendering on resize and
	//! on colour changes.
			void				SetTree(const markedlykit::RenderNode& tree);
	//! The app-wide View > Margins mode; applied at once.
			void				SetMarginMode(markedlykit::MarginMode mode);

	virtual	void				Draw(BRect updateRect);
	virtual	void				MouseDown(BPoint where);
	virtual	void				MouseUp(BPoint where);
	virtual	void				MouseMoved(BPoint where, uint32 code,
									const BMessage* dragMessage);
	virtual	void				FrameResized(float newWidth, float newHeight);
	virtual	void				MessageReceived(BMessage* message);
	virtual	BSize				MinSize();

private:
			void				_Render();
			void				_RenderIfWidthChanged(float tolerance);
			float				_AvailableWidth() const;
			int32				_LinkIndexAt(BPoint where) const;
			void				_SetHoverLink(int32 index);
			void				_ApplyColors();

			markedlykit::RenderNode fTree;
			PreviewTheme		fTheme;
			PreviewContent		fContent;
			//! _AvailableWidth() when fContent was rendered.
			float				fRenderedWidth;
			markedlykit::MarginMode fMarginMode;

			//! The safe link under the primary button at MouseDown, or -1.
			int32				fPressedLink;
			//! The link range under the pointer (for the tooltip), or -1.
			int32				fHoverLink;
			BCursor				fLinkCursor;
};

} // namespace markedly

#endif // MARKEDLY_PREVIEW_VIEW_H
