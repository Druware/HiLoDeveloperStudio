/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "SourceTextView.h"

#include <Font.h>
#include <Input.h>
#include <Message.h>
#include <algorithm>
#include <string>

#include "SyntaxTheme.h"


SourceTextView::SourceTextView(const char* name)
	:
	BTextView(name),
	fModified(false),
	fLoading(false),
	fInInputMethodEvent(false),
	fHighlightPending(false)
{
}


// While an input method composes text, BTextView edits the text with its
// inline input state active, and SetRunArray() would cancel that state under
// its feet. Highlighting waits until the composition is confirmed or stopped.
void
SourceTextView::MessageReceived(BMessage* message)
{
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
SourceTextView::SetLanguage(HaikuCode::SourceLanguage language)
{
	fHighlighter.SetLanguage(language);
	SetStylable(language != HaikuCode::SourceLanguage::None);
}


void
SourceTextView::LoadText(const char* text, int32 length)
{
	// Deleting the old text keeps the style of its first character for new
	// text, so the old text is made plain first.
	rgb_color plain = SyntaxTheme::ColorFor(HaikuCode::TokenKind::Plain);
	SetFontAndColor(0, TextLength(), be_fixed_font, B_FONT_ALL, &plain);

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

	std::vector<HaikuCode::Token> tokens
		= fHighlighter.Highlight(std::string(Text(), TextLength()));
	_ApplyTokens(tokens, 0, TextLength());
}


void
SourceTextView::InsertText(const char* text, int32 length, int32 offset,
	const text_run_array* runs)
{
	fModified = true;

	const bool update = _IsHighlighting() && !fLoading && length > 0;
	int32 firstLine = 0;
	if (update) {
		offset = std::min(std::max(offset, (int32)0), TextLength());
		firstLine = _LineAt(offset);
	}

	BTextView::InsertText(text, length, offset, runs);

	if (update)
		_Update(firstLine, std::count(text, text + length, '\n'));
}


void
SourceTextView::DeleteText(int32 fromOffset, int32 toOffset)
{
	fModified = true;

	fromOffset = std::min(std::max(fromOffset, (int32)0), TextLength());
	toOffset = std::min(std::max(toOffset, (int32)0), TextLength());
	const bool update = _IsHighlighting() && !fLoading
		&& fromOffset < toOffset;
	int32 firstLine = 0;
	int32 removedLines = 0;
	if (update) {
		firstLine = _LineAt(fromOffset);
		removedLines = std::count(Text() + fromOffset, Text() + toOffset,
			'\n');
	}

	BTextView::DeleteText(fromOffset, toOffset);

	if (update)
		_Update(firstLine, -removedLines);
}


bool
SourceTextView::_IsHighlighting() const
{
	return fHighlighter.Language() != HaikuCode::SourceLanguage::None;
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
	std::vector<HaikuCode::Token> tokens = fHighlighter.Update(
		std::string(Text(), TextLength()), firstLine, lineDelta, offset,
		length);
	_ApplyTokens(tokens, offset, offset + length);
}


// Applies the tokens, which cover startOffset to endOffset, as one style run
// per token. SetRunArray() takes run offsets relative to its start offset.
void
SourceTextView::_ApplyTokens(const std::vector<HaikuCode::Token>& tokens,
	int32 startOffset, int32 endOffset)
{
	if (tokens.empty() || startOffset >= endOffset)
		return;

	text_run_array* runs = AllocRunArray((int32)tokens.size());
	if (runs == NULL)
		return;

	for (size_t i = 0; i < tokens.size(); i++) {
		runs->runs[i].offset = tokens[i].offset - startOffset;
		runs->runs[i].font = *be_fixed_font;
		runs->runs[i].color = SyntaxTheme::ColorFor(tokens[i].kind);
	}
	SetRunArray(startOffset, endOffset, runs);
	FreeRunArray(runs);
}
