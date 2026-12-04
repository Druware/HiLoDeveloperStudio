/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "SourceTextView.h"

#include <ControlLook.h>
#include <Font.h>
#include <Input.h>
#include <Message.h>
#include <Region.h>
#include <Window.h>
#include <algorithm>
#include <math.h>
#include <string.h>
#include <string>

#include "BreakpointTable.h"
#include "DocumentView.h"
#include "GutterView.h"
#include "LspSemanticTokens.h"
#include "ProjectSearch.h"
#include "SyntaxTheme.h"


static const int32 kTabColumns = 4;


// B_SCROLL_VIEW_AWARE: BTextView sets its scroll bars' ranges itself, while
// a BScrollView, on a resize, sets them from the text view's preferred size,
// which can be that of the lines before they were rewrapped; that range
// clamped the scroll position and lost the caret line.
SourceTextView::SourceTextView(const char* name)
	:
	BTextView(name, B_WILL_DRAW | B_PULSE_NEEDED | B_SCROLL_VIEW_AWARE),
	fGutter(NULL),
	fDocument(NULL),
	fModified(false),
	fLoading(false),
	fInInputMethodEvent(false),
	fHighlightPending(false),
	fExecutionLine(0),
	fCharacterWidth(0)
{
}


// While an input method composes text, BTextView edits the text with its
// inline input state active, and SetRunArray() would cancel that state under
// its feet. Highlighting waits until the composition is confirmed or stopped.
void
SourceTextView::MessageReceived(BMessage* message)
{
	// Dropped files are opened by the window, not inserted as text.
	if (message->what == B_SIMPLE_DATA && message->HasRef("refs")
		&& Window() != NULL) {
		Window()->PostMessage(message);
		return;
	}

	if (message->what != B_INPUT_METHOD_EVENT) {
		BTextView::MessageReceived(message);
		return;
	}

	fInInputMethodEvent = true;
	BTextView::MessageReceived(message);
	fInInputMethodEvent = false;

	int32 opcode = message->GetInt32("be:opcode", -1);
	bool confirmed = message->GetBool("be:confirmed", false);
	if (fHighlightPending && (opcode == B_INPUT_METHOD_STOPPED
			|| (opcode == B_INPUT_METHOD_CHANGED && confirmed))) {
		fHighlightPending = false;
		HighlightAll();
	}
}


// BTextView::Draw() is the only caller of its line drawing (edits only
// invalidate), so the column marker and the current-line tint drawn here
// always land on top of freshly drawn text. The caret and the selection are
// inverted on top of them.
void
SourceTextView::Draw(BRect updateRect)
{
	BTextView::Draw(updateRect);

	const HiLo::EditorPreferences preferences
		= SyntaxTheme::EditorPreferences();
	// Wrapped lines have no fixed columns.
	if (preferences.showColumnMarker && !DoesWordWrap())
		_DrawColumnMarker(preferences.columnMarker, updateRect);

	// BTextView draws no selection without the focus, and the focus stays in
	// the find bar while a match is found.
	int32 selectionStart;
	int32 selectionEnd;
	GetSelection(&selectionStart, &selectionEnd);
	if (selectionStart != selectionEnd && !IsFocus()) {
		BRegion region;
		GetTextRegion(selectionStart, selectionEnd, &region);
		rgb_color color = ui_color(B_CONTROL_HIGHLIGHT_COLOR);
		color.alpha = 170;
		PushState();
		SetDrawingMode(B_OP_ALPHA);
		SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
		SetHighColor(color);
		FillRegion(&region);
		PopState();
	}

	if (!IsEditable())
		return;

	BRect lineFrame = LineFrame(CurrentLine()) & updateRect;
	if (preferences.highlightCurrentLine && lineFrame.IsValid()) {
		PushState();
		SetDrawingMode(B_OP_ALPHA);
		SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
		SetHighColor(SyntaxTheme::CurrentLineColor());
		FillRect(lineFrame);
		PopState();
	}

	if (fExecutionLine > 0) {
		BRect executionFrame = LineFrame(fExecutionLine - 1) & updateRect;
		if (executionFrame.IsValid()) {
			PushState();
			SetDrawingMode(B_OP_ALPHA);
			SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
			SetHighColor(SyntaxTheme::ExecutionLineColor());
			FillRect(executionFrame);
			PopState();
		}
	}

	const int32 firstLine = LineAt(BPoint(0, updateRect.top));
	const int32 lastLine = LineAt(BPoint(0, updateRect.bottom));
	for (const Annotation& annotation : fAnnotations) {
		if (annotation.line > lastLine)
			break;
		if (annotation.line >= firstLine
			&& AnnotationAt(annotation.line) == &annotation) {
			_DrawAnnotation(annotation, updateRect);
		}
	}
}


void
SourceTextView::FrameResized(float newWidth, float newHeight)
{
	BTextView::FrameResized(newWidth, newHeight);
	if (fGutter != NULL)
		fGutter->Invalidate();
}


// A wrapping view rewraps its lines here when the layout changes its width,
// but keeps its scroll position in pixels, so the text moved under the view:
// a file just opened at a line, or a Markdown layout change, lost sight of
// the caret. The caret now stays where it was on the screen if it was
// visible, else the first visible row does.
void
SourceTextView::DoLayout()
{
	if (!DoesWordWrap() || TextLength() == 0) {
		BTextView::DoLayout();
		return;
	}

	// The bounds are already the new ones, the line breaks still the old.
	const BRect bounds = Bounds();
	int32 start;
	int32 end;
	GetSelection(&start, &end);
	float caretHeight;
	const float caretTop = PointAt(start, &caretHeight).y;
	const int32 anchor = caretTop + caretHeight > bounds.top
			&& caretTop < bounds.bottom
		? start : OffsetAt(BPoint(bounds.left, bounds.top));
	const float anchorOffset = PointAt(anchor).y - bounds.top;

	BTextView::DoLayout();

	float lastHeight;
	const float textBottom = PointAt(TextLength(), &lastHeight).y
		+ lastHeight - 1;
	const float maxTop = std::max(0.0f, textBottom - Bounds().Height());
	const float top = std::min(maxTop,
		std::max(0.0f, PointAt(anchor).y - anchorOffset));
	if (top != Bounds().top)
		ScrollTo(BPoint(Bounds().left, top));
}


// BTextView inverts selection changes directly on screen; inverting tinted
// pixels does not give the tinted pixels back, so the current line is also
// redrawn whenever a selection range was or is involved.
void
SourceTextView::Select(int32 startOffset, int32 endOffset)
{
	int32 oldStart;
	int32 oldEnd;
	GetSelection(&oldStart, &oldEnd);
	const int32 oldLine = CurrentLine();

	BTextView::Select(startOffset, endOffset);
	if (fDocument != NULL)
		fDocument->CaretMoved();

	int32 newStart;
	int32 newEnd;
	GetSelection(&newStart, &newEnd);
	const int32 newLine = CurrentLine();
	const bool rangeInvolved = oldStart != oldEnd || newStart != newEnd;
	if (newLine == oldLine && !rangeInvolved)
		return;

	Invalidate(LineFrame(oldLine));
	Invalidate(LineFrame(newLine));
	if (fGutter != NULL)
		fGutter->Invalidate();
}


void
SourceTextView::ScrollTo(BPoint where)
{
	const float oldLeft = Bounds().left;
	const float oldTop = Bounds().top;
	BTextView::ScrollTo(where);

	// The badges are anchored to the right edge of the bounds, so scrolled
	// copies of them would land in the wrong place.
	if (Bounds().left != oldLeft && !fAnnotations.empty())
		Invalidate();
	if (fGutter != NULL)
		fGutter->Invalidate();
	if (Bounds().top != oldTop && fDocument != NULL)
		fDocument->EditorScrolled();
}


void
SourceTextView::SetGutter(GutterView* gutter)
{
	fGutter = gutter;
}


void
SourceTextView::SetDocument(DocumentView* document)
{
	fDocument = document;
}


int32
SourceTextView::CurrentLine() const
{
	int32 start;
	int32 end;
	GetSelection(&start, &end);
	return LineAt(end);
}


// Counted in the text rather than taken from CountLines(): inside
// InsertText() and DeleteText() BTextView has not recalculated its line
// breaks yet. Lines end only at newlines, which matches the visual lines
// of the documents that have a gutter: they do not wrap.
int32
SourceTextView::NumberedLineCount() const
{
	return std::count(Text(), Text() + TextLength(), '\n') + 1;
}


BRect
SourceTextView::LineFrame(int32 line) const
{
	float height;
	BPoint top = PointAt(OffsetAt(line), &height);
	BRect bounds = Bounds();
	return BRect(bounds.left, top.y, bounds.right, top.y + height - 1);
}


// Counted in the text: with word wrap, OffsetAt() counts visual lines.
int32
SourceTextView::OffsetOfLine(int32 line) const
{
	const char* text = Text();
	const int32 length = TextLength();
	int32 offset = 0;
	for (int32 i = 1; i < line; i++) {
		const char* newline = static_cast<const char*>(
			memchr(text + offset, '\n', length - offset));
		if (newline == NULL)
			return length;
		offset = newline - text + 1;
	}
	return offset;
}


int32
SourceTextView::LogicalLineAt(int32 offset) const
{
	offset = std::min(std::max(offset, (int32)0), TextLength());
	return std::count(Text(), Text() + offset, '\n');
}


bool
SourceTextView::IsModified() const
{
	return fModified;
}


void
SourceTextView::SetModified(bool modified)
{
	fModified = modified;
}


void
SourceTextView::SetLanguage(HiLo::SourceLanguage language)
{
	fHighlighter.SetLanguage(language);
	SetStylable(language != HiLo::SourceLanguage::None);
}


void
SourceTextView::LoadText(const char* text, int32 length)
{
	// Deleting the old text keeps the style of its first character for new
	// text, so the old text is made plain first.
	rgb_color plain = SyntaxTheme::ColorFor(HiLo::TokenKind::Plain);
	const BFont font(SyntaxTheme::EditorFont());
	SetFontAndColor(0, TextLength(), &font, B_FONT_ALL, &plain);

	fAnnotations.clear();
	fSemanticTokens.clear();
	fLoading = true;
	SetText(text, length);
	fLoading = false;
	fHighlightPending = false;

	HighlightAll();
}


void
SourceTextView::HighlightAll()
{
	if (!_IsHighlighting())
		return;

	std::vector<HiLo::Token> tokens
		= fHighlighter.Highlight(std::string(Text(), TextLength()));
	if (!fSemanticTokens.empty())
		tokens = HiLo::OverlayTokens(tokens, fSemanticTokens, TextLength());
	_ApplyTokens(tokens, 0, TextLength());
}


// SetRunArray() would cancel an input method's inline state, as for
// _Update().
void
SourceTextView::SetSemanticTokens(const std::vector<HiLo::Token>& tokens)
{
	if (!_IsHighlighting() || fInInputMethodEvent || fHighlightPending)
		return;
	fSemanticTokens = tokens;
	HighlightAll();
}


// The colours stay; the styles are applied again so that every run has the
// new font.
void
SourceTextView::ApplyEditorFont()
{
	const BFont font(SyntaxTheme::EditorFont());
	SetFontAndColor(0, TextLength(), &font,
		B_FONT_FAMILY_AND_STYLE | B_FONT_SIZE);
	fCharacterWidth = font.StringWidth(" ");
	SetTabWidth(fCharacterWidth * kTabColumns);
	HighlightAll();
	if (fGutter != NULL)
		fGutter->EditorFontChanged();
	Invalidate();
}


void
SourceTextView::SetAnnotations(const std::vector<Annotation>& annotations)
{
	fAnnotations = annotations;
	std::stable_sort(fAnnotations.begin(), fAnnotations.end(),
		[](const Annotation& a, const Annotation& b) {
			return a.line < b.line;
		});
	Invalidate();
	if (fGutter != NULL)
		fGutter->Invalidate();
}


void
SourceTextView::ClearAnnotations()
{
	if (fAnnotations.empty())
		return;

	fAnnotations.clear();
	Invalidate();
	if (fGutter != NULL)
		fGutter->Invalidate();
}


void
SourceTextView::SetBreakpointLines(const std::set<int32>& lines)
{
	if (lines == fBreakpointLines)
		return;

	fBreakpointLines = lines;
	if (fGutter != NULL)
		fGutter->Invalidate();
}


const std::set<int32>&
SourceTextView::BreakpointLines() const
{
	return fBreakpointLines;
}


void
SourceTextView::SetExecutionLine(int32 line)
{
	if (line == fExecutionLine)
		return;

	_InvalidateLine(fExecutionLine);
	fExecutionLine = line;
	_InvalidateLine(fExecutionLine);
	if (fGutter != NULL)
		fGutter->Invalidate();
}


int32
SourceTextView::ExecutionLine() const
{
	return fExecutionLine;
}


void
SourceTextView::SetLineChanges(
	const std::vector<HiLo::LineChange>& changes)
{
	if (changes.size() == fLineChanges.size()
		&& std::equal(changes.begin(), changes.end(), fLineChanges.begin(),
			[](const HiLo::LineChange& a,
				const HiLo::LineChange& b) {
				return a.line == b.line && a.kind == b.kind;
			})) {
		return;
	}

	fLineChanges = changes;
	if (fGutter != NULL)
		fGutter->Invalidate();
}


const std::vector<HiLo::LineChange>&
SourceTextView::LineChanges() const
{
	return fLineChanges;
}


DocumentView*
SourceTextView::Document() const
{
	return fDocument;
}


const SourceTextView::Annotation*
SourceTextView::AnnotationAt(int32 line) const
{
	std::vector<Annotation>::const_iterator found = std::lower_bound(
		fAnnotations.begin(), fAnnotations.end(), line,
		[](const Annotation& annotation, int32 value) {
			return annotation.line < value;
		});
	if (found == fAnnotations.end() || found->line != line)
		return NULL;
	return &*found;
}


// Matches do not overlap. Forward searches start at the selection end,
// backward searches take the last match that starts before the selection
// start.
bool
SourceTextView::Find(const char* needle, bool forward, bool matchCase,
	bool wrap, int32* matchIndex, int32* matchCount)
{
	*matchIndex = 0;
	*matchCount = 0;
	const int32 needleLength = needle != NULL ? strlen(needle) : 0;
	if (needleLength == 0)
		return false;

	const BString text(Text(), TextLength());
	std::vector<int32> matches;
	int32 position = matchCase
		? text.FindFirst(needle, 0) : text.IFindFirst(needle, 0);
	while (position >= 0) {
		matches.push_back(position);
		position = matchCase
			? text.FindFirst(needle, position + needleLength)
			: text.IFindFirst(needle, position + needleLength);
	}
	*matchCount = matches.size();
	if (matches.empty())
		return false;

	int32 start;
	int32 end;
	GetSelection(&start, &end);

	int32 index = -1;
	if (forward) {
		std::vector<int32>::const_iterator next
			= std::lower_bound(matches.begin(), matches.end(), end);
		if (next != matches.end())
			index = next - matches.begin();
		else if (wrap)
			index = 0;
	} else {
		std::vector<int32>::const_iterator next
			= std::lower_bound(matches.begin(), matches.end(), start);
		if (next != matches.begin())
			index = next - matches.begin() - 1;
		else if (wrap)
			index = matches.size() - 1;
	}
	if (index < 0)
		return false;

	Select(matches[index], matches[index] + needleLength);
	ScrollToSelection();
	*matchIndex = index + 1;
	return true;
}


// Matches like Find() and continues after each inserted replacement, so
// that a replacement is never matched again. The edits go through Delete()
// and Insert(), whose hooks keep the highlighting, the annotations and the
// modified flag up to date.
int32
SourceTextView::ReplaceAll(const char* needle, const char* replacement,
	bool matchCase, bool regex)
{
	const int32 needleLength = needle != NULL ? strlen(needle) : 0;
	if (needleLength == 0)
		return 0;

	if (regex) {
		const std::vector<HiLo::SearchReplacement> edits
			= HiLo::ReplacementEdits(std::string(Text(), TextLength()),
				needle, replacement != NULL ? replacement : "", matchCase,
				true);
		if (edits.empty())
			return 0;

		int32 shift = 0;
		int32 caret = 0;
		for (const HiLo::SearchReplacement& edit : edits) {
			const int32 start = edit.start + shift;
			const int32 length = edit.replacement.size();
			Delete(start, start + edit.length);
			if (length > 0)
				Insert(start, edit.replacement.c_str(), length);
			shift += length - (int32)edit.length;
			caret = start + length;
		}
		Select(caret, caret);
		return edits.size();
	}
	const int32 replacementLength
		= replacement != NULL ? strlen(replacement) : 0;

	// The matches of the unchanged text; the edits before a match shift it
	// by the difference in length of each replacement.
	const BString text(Text(), TextLength());
	std::vector<int32> matches;
	int32 position = matchCase
		? text.FindFirst(needle, 0) : text.IFindFirst(needle, 0);
	while (position >= 0) {
		matches.push_back(position);
		position = matchCase
			? text.FindFirst(needle, position + needleLength)
			: text.IFindFirst(needle, position + needleLength);
	}
	if (matches.empty())
		return 0;

	int32 shift = 0;
	int32 caret = 0;
	for (int32 match : matches) {
		const int32 start = match + shift;
		Delete(start, start + needleLength);
		if (replacementLength > 0)
			Insert(start, replacement, replacementLength);
		shift += replacementLength - needleLength;
		caret = start + replacementLength;
	}
	Select(caret, caret);
	return matches.size();
}


void
SourceTextView::InsertText(const char* text, int32 length, int32 offset,
	const text_run_array* runs)
{
	fModified = true;
	// Their offsets are those of the old text; the colours they gave stay
	// where the edit leaves them until the server sends new ones.
	fSemanticTokens.clear();

	const bool track = !fLoading && length > 0
		&& (_IsHighlighting() || !fAnnotations.empty()
			|| !fBreakpointLines.empty() || !fLineChanges.empty());
	int32 firstLine = 0;
	int32 addedLines = 0;
	if (track) {
		offset = std::min(std::max(offset, (int32)0), TextLength());
		firstLine = _LineAt(offset);
		addedLines = std::count(text, text + length, '\n');
	}

	BTextView::InsertText(text, length, offset, runs);

	if (track) {
		_ShiftAnnotations(firstLine, addedLines);
		_ShiftBreakpoints(firstLine, addedLines);
		_ShiftLineChanges(firstLine, addedLines);
		if (_IsHighlighting())
			_Update(firstLine, addedLines);
	}
	if (fGutter != NULL)
		fGutter->LinesChanged();
	if (fDocument != NULL)
		fDocument->TextChanged();
}


void
SourceTextView::DeleteText(int32 fromOffset, int32 toOffset)
{
	fModified = true;
	fSemanticTokens.clear();

	fromOffset = std::min(std::max(fromOffset, (int32)0), TextLength());
	toOffset = std::min(std::max(toOffset, (int32)0), TextLength());
	const bool track = !fLoading && fromOffset < toOffset
		&& (_IsHighlighting() || !fAnnotations.empty()
			|| !fBreakpointLines.empty() || !fLineChanges.empty());
	int32 firstLine = 0;
	int32 removedLines = 0;
	if (track) {
		firstLine = _LineAt(fromOffset);
		removedLines = std::count(Text() + fromOffset, Text() + toOffset,
			'\n');
	}

	BTextView::DeleteText(fromOffset, toOffset);

	if (track) {
		_ShiftAnnotations(firstLine, -removedLines);
		_ShiftBreakpoints(firstLine, -removedLines);
		_ShiftLineChanges(firstLine, -removedLines);
		if (_IsHighlighting())
			_Update(firstLine, -removedLines);
	}
	if (fGutter != NULL)
		fGutter->LinesChanged();
	if (fDocument != NULL)
		fDocument->TextChanged();
}


bool
SourceTextView::_IsHighlighting() const
{
	return fHighlighter.Language() != HiLo::SourceLanguage::None;
}


// The highlighter's line number: the number of newlines before offset.
int32
SourceTextView::_LineAt(int32 offset) const
{
	return std::count(Text(), Text() + offset, '\n');
}


void
SourceTextView::_Update(int32 firstLine, int32 lineDelta)
{
	if (fInInputMethodEvent) {
		fHighlightPending = true;
		return;
	}
	if (fHighlightPending) {
		// The line states missed the input method's edits.
		fHighlightPending = false;
		HighlightAll();
		return;
	}

	int32 offset = 0;
	int32 length = 0;
	std::vector<HiLo::Token> tokens = fHighlighter.Update(
		std::string(Text(), TextLength()), firstLine, lineDelta, offset,
		length);
	_ApplyTokens(tokens, offset, offset + length);
}


// Keeps annotations on their lines: those after the edited line move by
// lineDelta, and those on lines a deletion removed are dropped.
void
SourceTextView::_ShiftAnnotations(int32 firstLine, int32 lineDelta)
{
	if (lineDelta == 0 || fAnnotations.empty())
		return;

	std::vector<Annotation> shifted;
	for (Annotation annotation : fAnnotations) {
		if (annotation.line > firstLine) {
			if (lineDelta < 0 && annotation.line <= firstLine - lineDelta)
				continue;
			annotation.line += lineDelta;
		}
		shifted.push_back(annotation);
	}
	fAnnotations.swap(shifted);
	if (fGutter != NULL)
		fGutter->Invalidate();
}


// Same rule as for annotations; lines are 1-based here, firstLine is
// 0-based. The document tells the window when anything moved.
void
SourceTextView::_ShiftBreakpoints(int32 firstLine, int32 lineDelta)
{
	if (lineDelta == 0 || fBreakpointLines.empty())
		return;

	std::set<int32> shifted;
	for (int32 line : fBreakpointLines) {
		int32_t moved;
		if (HiLo::MovedBreakpointLine(line, firstLine, lineDelta, moved))
			shifted.insert(moved);
	}
	if (shifted == fBreakpointLines)
		return;

	fBreakpointLines.swap(shifted);
	if (fGutter != NULL)
		fGutter->Invalidate();
	if (fDocument != NULL)
		fDocument->BreakpointsMoved(firstLine, lineDelta);
}


// Same rule as for breakpoints, so that the bars stay on their lines until
// the document diffs the text again once typing pauses.
void
SourceTextView::_ShiftLineChanges(int32 firstLine, int32 lineDelta)
{
	if (lineDelta == 0 || fLineChanges.empty())
		return;

	std::vector<HiLo::LineChange> shifted;
	for (HiLo::LineChange change : fLineChanges) {
		const int32 index = change.line - 1;
		if (index > firstLine) {
			if (lineDelta < 0 && index <= firstLine - lineDelta)
				continue;
			change.line += lineDelta;
		}
		shifted.push_back(change);
	}
	fLineChanges.swap(shifted);
	if (fGutter != NULL)
		fGutter->Invalidate();
}


void
SourceTextView::_InvalidateLine(int32 line)
{
	if (line > 0 && Window() != NULL)
		Invalidate(LineFrame(line - 1));
}


// A thin line after that many columns of the fixed-width editor font, the
// whole height of the view.
void
SourceTextView::_DrawColumnMarker(int32 column, BRect updateRect)
{
	if (fCharacterWidth <= 0)
		return;

	const float x = floorf(TextRect().left + column * fCharacterWidth);
	if (x < updateRect.left || x > updateRect.right)
		return;

	PushState();
	SetDrawingMode(B_OP_ALPHA);
	SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
	SetHighColor(SyntaxTheme::ColumnMarkerColor());
	StrokeLine(BPoint(x, updateRect.top), BPoint(x, updateRect.bottom));
	PopState();
}


// Draws a badge from the end of the line's text to the right edge.
void
SourceTextView::_DrawAnnotation(const Annotation& annotation,
	BRect updateRect)
{
	const int32 line = annotation.line;
	const int32 lineEnd = line + 1 < NumberedLineCount()
		? OffsetAt(line + 1) - 1 : TextLength();
	const BRect bounds = Bounds();
	const BRect lineFrame = LineFrame(line);
	const float spacing = be_control_look->DefaultLabelSpacing();

	BRect badge(std::max(PointAt(lineEnd).x + spacing * 2, bounds.left),
		lineFrame.top + 1, bounds.right - 4, lineFrame.bottom - 1);
	if (!badge.IsValid() || !badge.Intersects(updateRect))
		return;

	BFont font(be_plain_font);
	font_height fontHeight;
	font.GetHeight(&fontHeight);
	float textHeight = fontHeight.ascent + fontHeight.descent;
	if (textHeight > badge.Height() && textHeight > 0) {
		font.SetSize(font.Size() * badge.Height() / textHeight);
		font.GetHeight(&fontHeight);
		textHeight = fontHeight.ascent + fontHeight.descent;
	}

	const rgb_color color = SyntaxTheme::AnnotationColor(annotation.severity);
	BString message(annotation.message);
	font.TruncateString(&message, B_TRUNCATE_END,
		badge.Width() - spacing * 2);

	PushState();
	SetDrawingMode(B_OP_COPY);
	SetHighColor(color);
	FillRoundRect(badge, 3, 3);
	SetFont(&font);
	SetHighColor(255, 255, 255);
	SetLowColor(color);
	SetDrawingMode(B_OP_OVER);
	DrawString(message.String(), BPoint(badge.left + spacing,
		badge.top + (badge.Height() - textHeight) / 2 + fontHeight.ascent));
	PopState();
}


// Applies the tokens, which cover startOffset to endOffset, as one style run
// per token. SetRunArray() takes run offsets relative to its start offset.
void
SourceTextView::_ApplyTokens(const std::vector<HiLo::Token>& tokens,
	int32 startOffset, int32 endOffset)
{
	if (tokens.empty() || startOffset >= endOffset)
		return;

	text_run_array* runs = AllocRunArray((int32)tokens.size());
	if (runs == NULL)
		return;

	const BFont font(SyntaxTheme::EditorFont());
	for (size_t i = 0; i < tokens.size(); i++) {
		runs->runs[i].offset = tokens[i].offset - startOffset;
		runs->runs[i].font = font;
		runs->runs[i].color = SyntaxTheme::ColorFor(tokens[i].kind);
	}
	SetRunArray(startOffset, endOffset, runs);
	FreeRunArray(runs);
}
