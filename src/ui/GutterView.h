/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef GUTTER_VIEW_H
#define GUTTER_VIEW_H


#include <View.h>


class SourceTextView;


// The line-number gutter on the left of a SourceTextView. It does not scroll
// itself; it draws the lines currently visible in the text view.
class GutterView : public BView {
public:
								GutterView(SourceTextView* textView);

	virtual	void				Draw(BRect updateRect);
	virtual	void				MouseDown(BPoint where);

	virtual	BSize				MinSize();
	virtual	BSize				MaxSize();
	virtual	BSize				PreferredSize();

			void				LinesChanged();
									// Call after the text changed; adapts
									// the width to the number of digits.
			void				EditorFontChanged();
									// Takes SyntaxTheme::EditorFont() and
									// adapts the width to it.

private:
			void				_ShowBreakpointMenu(const char* path,
									int32 line, BPoint where);
			float				_Width() const;

			SourceTextView*		fTextView;
			int32				fDigits;
};


#endif	// GUTTER_VIEW_H
