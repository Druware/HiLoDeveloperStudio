/*
 * PreviewView.cpp
 */
#include "PreviewView.h"

#include <math.h>
#include <stdio.h>

#include <exception>
#include <new>

#include <AppDefs.h>
#include <InterfaceDefs.h>
#include <Message.h>
#include <Region.h>
#include <ScrollBar.h>
#include <Window.h>

#include "LinkOpener.h"
#include "TextMargins.h"

namespace markedly {

namespace {

//! The §7 block-quote bar.
const float kQuoteBarWidth = 3.0f;

} // unnamed namespace


PreviewView::PreviewView(const char* name)
	:
	BTextView(name, B_WILL_DRAW | B_FRAME_EVENTS | B_NAVIGABLE),
	fTree(markedlykit::NodeKind::kDocument),
	fTheme(PreviewTheme::FromSystem()),
	fRenderedWidth(0),
	fMarginMode(markedlykit::kDefaultMarginMode),
	fPressedLink(-1),
	fHoverLink(-1),
	fLinkCursor(B_CURSOR_ID_FOLLOW_LINK)
{
	MakeEditable(false);
	MakeSelectable(true);
	SetStylable(true);
	SetWordWrap(true);
	// The side margins are set again once the view has a width.
	ApplyTextMargins(this, fMarginMode, fTheme.bodyFont);
	_ApplyColors();
}


PreviewView::~PreviewView()
{
}


void
PreviewView::SetTree(const markedlykit::RenderNode& tree)
{
	fTree = tree;
	_Render();
}


void
PreviewView::SetMarginMode(markedlykit::MarginMode mode)
{
	fMarginMode = mode;
	ApplyTextMargins(this, fMarginMode, fTheme.bodyFont);
	// A one-off change, so any difference re-renders the thematic breaks
	// (widths and margins are whole units).
	_RenderIfWidthChanged(1.0f);
}


void
PreviewView::_ApplyColors()
{
	SetViewUIColor(B_DOCUMENT_BACKGROUND_COLOR);
	SetLowUIColor(B_DOCUMENT_BACKGROUND_COLOR);
	SetHighUIColor(B_DOCUMENT_TEXT_COLOR);
}


float
PreviewView::_AvailableWidth() const
{
	float left = 0;
	float right = 0;
	GetInsets(&left, NULL, &right, NULL);
	float width = Bounds().Width() - left - right;
	return width > 0 ? width : 0;
}


void
PreviewView::_Render()
{
	PreviewRenderer renderer(fTheme, _AvailableWidth());
	PreviewContent content = renderer.Render(fTree);

	text_run_array* runs = NULL;
	if (!content.runs.empty()) {
		runs = BTextView::AllocRunArray((int32)content.runs.size());
		if (runs == NULL)
			throw std::bad_alloc();
		for (size_t i = 0; i < content.runs.size(); i++) {
			runs->runs[i].offset = content.runs[i].offset;
			runs->runs[i].font = content.runs[i].font;
			runs->runs[i].color = content.runs[i].color;
		}
	}

	// Re-rendering keeps the reader where they were. VERIFY: SetText()
	// resets the scroll position, so it is restored afterwards and clamped by
	// the scroll bar's new range.
	BPoint scroll = Bounds().LeftTop();
	SetText(content.text.c_str(), (int32)content.text.size(), runs);
	BTextView::FreeRunArray(runs);

	fContent = content;
	fRenderedWidth = _AvailableWidth();
	fPressedLink = -1;
	_SetHoverLink(-1);

	ScrollTo(BPoint(0, scroll.y));
	BScrollBar* bar = ScrollBar(B_VERTICAL);
	if (bar != NULL) {
		float min = 0;
		float max = 0;
		bar->GetRange(&min, &max);
		if (scroll.y > max)
			ScrollTo(BPoint(0, max));
	}
	Invalidate();
}


void
PreviewView::Draw(BRect updateRect)
{
	BTextView::Draw(updateRect);

	// Block-quote bars, in the secondary colour, over the quote's lines. The
	// prefix the renderer put before each line leaves room for them.
	if (fContent.quotes.empty())
		return;
	BRect textRect = TextRect();
	SetHighColor(fTheme.secondary);
	for (size_t i = 0; i < fContent.quotes.size(); i++) {
		const PreviewQuote& quote = fContent.quotes[i];
		BRegion region;
		GetTextRegion(quote.start, quote.end, &region);
		BRect frame = region.Frame();
		if (!frame.IsValid())
			continue;
		float x = textRect.left + quote.x;
		BRect bar(x, frame.top, x + kQuoteBarWidth - 1, frame.bottom);
		if (bar.Intersects(updateRect))
			FillRect(bar);
	}
	SetHighUIColor(B_DOCUMENT_TEXT_COLOR);
}


int32
PreviewView::_LinkIndexAt(BPoint where) const
{
	if (fContent.links.empty())
		return -1;
	int32 offset = OffsetAt(where);
	for (size_t i = 0; i < fContent.links.size(); i++) {
		const PreviewLink& link = fContent.links[i];
		if (offset < link.start || offset > link.end)
			continue;
		// OffsetAt() snaps to the nearest character, so a click past the end
		// of a line would "hit" a link that ends it. Require the point to be
		// inside the link's own text.
		BRegion region;
		GetTextRegion(link.start, link.end, &region);
		if (region.Contains(where))
			return (int32)i;
	}
	return -1;
}


void
PreviewView::_SetHoverLink(int32 index)
{
	if (index == fHoverLink)
		return;
	fHoverLink = index;
	// VERIFY: BView::SetToolTip(const char*) replaces the view's tooltip and
	// NULL removes it; the tip appears after the usual hover delay.
	if (index >= 0 && !fContent.links[index].toolTip.empty())
		SetToolTip(fContent.links[index].toolTip.c_str());
	else
		SetToolTip((const char*)NULL);
}


void
PreviewView::MouseDown(BPoint where)
{
	fPressedLink = -1;

	int32 buttons = 0;
	int32 modifiers = 0;
	BMessage* message = Window() != NULL ? Window()->CurrentMessage() : NULL;
	if (message != NULL) {
		message->FindInt32("buttons", &buttons);
		message->FindInt32("modifiers", &modifiers);
	}

	// A plain primary click on a safe link is remembered; whether it opens
	// is decided on MouseUp, so dragging across a link still selects text.
	if (buttons == B_PRIMARY_MOUSE_BUTTON
		&& (modifiers & (B_SHIFT_KEY | B_COMMAND_KEY)) == 0) {
		int32 index = _LinkIndexAt(where);
		if (index >= 0 && fContent.links[index].safe)
			fPressedLink = index;
	}

	BTextView::MouseDown(where);
}


void
PreviewView::MouseUp(BPoint where)
{
	BTextView::MouseUp(where);

	int32 pressed = fPressedLink;
	fPressedLink = -1;
	if (pressed < 0 || pressed >= (int32)fContent.links.size())
		return;

	int32 start = 0;
	int32 end = 0;
	GetSelection(&start, &end);
	if (start != end)
		return;		// the user selected text rather than clicking
	if (_LinkIndexAt(where) != pressed)
		return;		// released somewhere else

	// Copied: opening may take a moment, and a re-render could replace
	// fContent meanwhile.
	PreviewLink link = fContent.links[pressed];
	if (link.safe)
		OpenSafeLink(link.href);
}


void
PreviewView::MouseMoved(BPoint where, uint32 code, const BMessage* dragMessage)
{
	BTextView::MouseMoved(where, code, dragMessage);

	if (code == B_EXITED_VIEW) {
		_SetHoverLink(-1);
		return;
	}

	int32 buttons = 0;
	BMessage* message = Window() != NULL ? Window()->CurrentMessage() : NULL;
	if (message != NULL)
		message->FindInt32("buttons", &buttons);
	if (buttons != 0 || dragMessage != NULL)
		return;

	int32 index = _LinkIndexAt(where);
	_SetHoverLink(index);
	// Only safe links change the cursor; an inert link gives no hint that it
	// could be followed. VERIFY: this runs after BTextView has set its I-beam
	// for the same event, so the link cursor wins.
	if (index >= 0 && fContent.links[index].safe)
		SetViewCursor(&fLinkCursor);
}


void
PreviewView::FrameResized(float newWidth, float newHeight)
{
	// The margins first, so BTextView re-wraps once, with them.
	// VERIFY: Bounds() already has the new size when FrameResized() runs
	// (B_VIEW_RESIZED is posted after BView::_ResizeBy updates it), and the
	// first layout of the window delivers one.
	ApplyTextMargins(this, fMarginMode, fTheme.bodyFont);
	BTextView::FrameResized(newWidth, newHeight);

	_RenderIfWidthChanged(8.0f);
}


void
PreviewView::_RenderIfWidthChanged(float tolerance)
{
	// Thematic breaks are sized to the text width; nothing else depends on
	// it. That width is the frame less the margins, which move with the frame
	// too, so it is what is compared, not the frame.
	if (!fContent.widthDependent
		|| fabsf(_AvailableWidth() - fRenderedWidth) < tolerance) {
		return;
	}
	try {
		_Render();
	} catch (const std::exception& exception) {
		fprintf(stderr, "Markedly: preview re-render failed: %s\n",
			exception.what());
	}
}


BSize
PreviewView::MinSize()
{
	return MinSizeWithoutMargins(this, BTextView::MinSize());
}


void
PreviewView::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case B_COLORS_UPDATED:
		case B_FONTS_UPDATED:
		{
			// The runs carry literal colours and fonts taken from the theme,
			// so a theme change needs a fresh render.
			// VERIFY: ui_color() already returns the new colours when this
			// message is dispatched.
			BTextView::MessageReceived(message);
			fTheme = PreviewTheme::FromSystem();
			_ApplyColors();
			// A column is measured in the body font.
			ApplyTextMargins(this, fMarginMode, fTheme.bodyFont);
			try {
				_Render();
			} catch (const std::exception& exception) {
				fprintf(stderr, "Markedly: preview re-render failed: %s\n",
					exception.what());
			}
			break;
		}

		default:
			BTextView::MessageReceived(message);
			break;
	}
}

} // namespace markedly
