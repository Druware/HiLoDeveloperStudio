/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef SOURCE_TEXT_VIEW_H
#define SOURCE_TEXT_VIEW_H


#include <TextView.h>

#include <vector>

#include "SyntaxHighlighter.h"


// The source editor's text view: it remembers whether its text changed
// since the last SetModified(false), and highlights C and C++ syntax.
class SourceTextView : public BTextView {
public:
								SourceTextView(const char* name);

	virtual	void				MessageReceived(BMessage* message);

			bool				IsModified() const;
			void				SetModified(bool modified);

			void				SetLanguage(
									HaikuCode::SourceLanguage language);
			void				LoadText(const char* text, int32 length);
									// Replaces the text and highlights it
									// once.
			void				HighlightAll();

protected:
	virtual	void				InsertText(const char* text, int32 length,
									int32 offset, const text_run_array* runs);
	virtual	void				DeleteText(int32 fromOffset, int32 toOffset);

private:
			bool				_IsHighlighting() const;
			int32				_LineAt(int32 offset) const;
			void				_Update(int32 firstLine, int32 lineDelta);
			void				_ApplyTokens(
									const std::vector<HaikuCode::Token>&
										tokens,
									int32 startOffset, int32 endOffset);

			bool				fModified;
			HaikuCode::SyntaxHighlighter fHighlighter;
			bool				fLoading;
			bool				fInInputMethodEvent;
			bool				fHighlightPending;
};


#endif	// SOURCE_TEXT_VIEW_H
