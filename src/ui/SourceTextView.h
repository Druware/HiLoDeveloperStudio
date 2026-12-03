/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef SOURCE_TEXT_VIEW_H
#define SOURCE_TEXT_VIEW_H


#include <String.h>
#include <TextView.h>

#include <set>
#include <vector>

#include "Diagnostic.h"
#include "LineDiff.h"
#include "SyntaxHighlighter.h"


class DocumentView;
class GutterView;


// The source editor's text view: it remembers whether its text changed
// since the last SetModified(false), highlights C and C++ syntax and the
// current line, shows issue annotations, finds text, and keeps its
// line-number gutter up to date.
class SourceTextView : public BTextView {
public:
	struct Annotation {
		int32				line;
								// 0-based, like LineAt().
		HiLo::Severity		severity;
		BString				message;
	};

								SourceTextView(const char* name);

	virtual	void				MessageReceived(BMessage* message);
	virtual	void				Draw(BRect updateRect);
	virtual	void				FrameResized(float newWidth, float newHeight);
	virtual	void				Select(int32 startOffset, int32 endOffset);

			using				BTextView::ScrollTo;
	virtual	void				ScrollTo(BPoint where);

			void				SetGutter(GutterView* gutter);
									// Redrawn when the lines, annotations
									// or markers change; not owned.
			void				SetDocument(DocumentView* document);
									// Told about edits, caret moves and
									// vertical scrolling.
			int32				CurrentLine() const;
									// The visual line of the selection end.
			int32				NumberedLineCount() const;
									// Includes the empty line after a
									// final newline. Lines end at
									// newlines; only without word wrap is
									// this the number of visual lines,
									// which the gutter relies on.
			BRect				LineFrame(int32 line) const;
									// Of a visual line, like OffsetAt();
									// full width, in view coordinates.
			int32				OffsetOfLine(int32 line) const;
									// The start of the 1-based line ended
									// by newlines, wrapped or not; the
									// text length beyond the end. Without
									// word wrap it is OffsetAt(line - 1).
			int32				LogicalLineAt(int32 offset) const;
									// The 0-based line ended by newlines:
									// the newlines before offset.

			bool				IsModified() const;
			void				SetModified(bool modified);
									// false after a load or a save.

			void				SetLanguage(
									HiLo::SourceLanguage language);
									// None makes the text plain, without
									// styles.
			void				LoadText(const char* text, int32 length);
									// Replaces the text and highlights it
									// once.
			void				HighlightAll();
									// Rescans the whole text, with the
									// semantic tokens laid over it.
			void				SetSemanticTokens(
									const std::vector<HiLo::Token>&
										tokens);
									// A language server's tokens of the
									// text as it is now, laid over the
									// built-in colours
									// (HiLo::OverlayTokens()) until the
									// next edit or load. Ignored while an
									// input method composes.
			void				ApplyEditorFont();
									// SyntaxTheme::EditorFont() for the
									// whole text, tabs of four of its
									// spaces, and the gutter's width; then
									// redraws with the other editor
									// preferences.

			void				SetAnnotations(
									const std::vector<Annotation>&
										annotations);
									// Replaces them, sorted by line; they
									// follow edits.
			void				ClearAnnotations();
			const Annotation*	AnnotationAt(int32 line) const;
									// The first one on that line, or NULL.

			void				SetBreakpointLines(
									const std::set<int32>& lines);
			const std::set<int32>& BreakpointLines() const;
									// 1-based; they follow edits like
									// annotations do.
			void				SetExecutionLine(int32 line);
									// 1-based; 0 for none.
			int32				ExecutionLine() const;
									// Where the debugger stopped; 0 for
									// none.
			void				SetLineChanges(
									const std::vector<
										HiLo::LineChange>& changes);
			const std::vector<HiLo::LineChange>& LineChanges() const;
									// 1-based and sorted, for the gutter's
									// change bars; they follow edits like
									// breakpoints do.
			DocumentView*		Document() const;
									// As SetDocument() set it, or NULL.

			bool				Find(const char* needle, bool forward,
									bool matchCase, bool wrap,
									int32* matchIndex, int32* matchCount);
									// Selects the match; the index is
									// 1-based.
			int32				ReplaceAll(const char* needle,
									const char* replacement, bool matchCase,
									bool regex = false);
									// Returns the number of replacements;
									// the caret goes after the last one.
									// A regular expression matches as in
									// ProjectSearch, line by line, and
									// the replacement may name its groups.

protected:
	virtual	void				InsertText(const char* text, int32 length,
									int32 offset, const text_run_array* runs);
	virtual	void				DeleteText(int32 fromOffset, int32 toOffset);
	virtual	void				DoLayout();
									// Keeps the caret, or the top row, in
									// place when wrapped lines rewrap.

private:
			bool				_IsHighlighting() const;
			int32				_LineAt(int32 offset) const;
			void				_Update(int32 firstLine, int32 lineDelta);
			void				_ShiftAnnotations(int32 firstLine,
									int32 lineDelta);
			void				_ShiftBreakpoints(int32 firstLine,
									int32 lineDelta);
			void				_ShiftLineChanges(int32 firstLine,
									int32 lineDelta);
			void				_InvalidateLine(int32 line);
			void				_DrawColumnMarker(int32 column,
									BRect updateRect);
			void				_DrawAnnotation(const Annotation& annotation,
									BRect updateRect);
			void				_ApplyTokens(
									const std::vector<HiLo::Token>&
										tokens,
									int32 startOffset, int32 endOffset);

			GutterView*			fGutter;
			DocumentView*		fDocument;
			bool				fModified;
			HiLo::SyntaxHighlighter fHighlighter;
			std::vector<HiLo::Token> fSemanticTokens;
			bool				fLoading;
			bool				fInInputMethodEvent;
			bool				fHighlightPending;
			std::vector<Annotation> fAnnotations;
			std::set<int32>		fBreakpointLines;
			std::vector<HiLo::LineChange> fLineChanges;
			int32				fExecutionLine;
			float				fCharacterWidth;
									// Of the editor font's space; 0 before
									// ApplyEditorFont().
};


#endif	// SOURCE_TEXT_VIEW_H
