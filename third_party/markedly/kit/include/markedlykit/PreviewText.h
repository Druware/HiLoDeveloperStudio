/*
 * PreviewText.h -- UI-free helpers for a text-based preview (§7, Haiku notes).
 *
 * The Haiku preview is a styled BTextView, so tables become aligned monospace
 * text, list markers are characters, and images are placeholder text. The
 * arithmetic for that -- what text a node displays, how wide it is in code
 * points, how a column is padded, which marker a list item gets -- is here so
 * it is tested on macOS; the Be API view only turns it into styled runs.
 */
#ifndef MARKEDLYKIT_PREVIEW_TEXT_H
#define MARKEDLYKIT_PREVIEW_TEXT_H

#include <cstddef>
#include <string>
#include <vector>

#include <markedlykit/RenderTree.h>

namespace markedlykit {

//! Number of Unicode code points in UTF-8 \a text (bytes that are not
//! continuation bytes).
size_t codePointCount(const std::string& text);

//! "[Image: alt]", or "[Image]" when \a alt is empty (§6.2).
std::string imagePlaceholder(const std::string& alt);

/*!	The plain text an inline node (or a container of inlines) displays in the
	preview: text and code literals, inline HTML verbatim, a break as one
	space, an image as its placeholder, a link with no children as its href.
*/
std::string displayText(const RenderNode& node);


//! The characters the preview draws that a font may lack, with the §7
//! fallbacks: ☐ ☑ ◦ ▪ │ ─ ┼ become [ ] [x] - - | - +.
struct PreviewGlyphs {
	std::string			unchecked = "\xE2\x98\x90";		// ☐
	std::string			checked = "\xE2\x98\x91";		// ☑
	std::string			bullet0 = "\xE2\x80\xA2";		// •
	std::string			bullet1 = "\xE2\x97\xA6";		// ◦
	std::string			bullet2 = "\xE2\x96\xAA";		// ▪
	std::string			columnSeparator = "\xE2\x94\x82";	// │
	std::string			horizontal = "\xE2\x94\x80";	// ─
	std::string			cross = "\xE2\x94\xBC";			// ┼

	//! The ASCII set of the specification's fallback list.
	static PreviewGlyphs Fallback();
};

//! The bullet for an unordered item at nesting \a depth (0, 1, 2, then
//! repeating).
const std::string& bulletForDepth(const PreviewGlyphs& glyphs, int depth);

//! "N." for ordered items, left-padded with \a padding to the width of the
//! widest number in a list of \a count items starting at \a start.
std::string orderedMarker(long start, size_t index, size_t count,
	const std::string& padding);


enum class ColumnAlign {
	kNone,
	kLeft,
	kCenter,
	kRight
};

//! Parses a `columns=` value ("left,center,right,none").
std::vector<ColumnAlign> parseColumns(const std::string& value);


struct TableLayout {
	std::vector<ColumnAlign>	aligns;
	//! Width of each column in code points: the widest displayText of its
	//! cells.
	std::vector<size_t>			widths;
};

//! Measures a normalised `table` node (§5.4 N5: every row has exactly one
//! cell per column).
TableLayout layoutTable(const RenderNode& table);

//! Spaces to put before and after a cell of \a contentWidth in a column of
//! \a columnWidth: none and left pad on the right, right on the left, center
//! on both (the odd space on the right).
void cellPadding(size_t columnWidth, size_t contentWidth, ColumnAlign align,
	size_t& outLeft, size_t& outRight);

//! " │ " between two cells.
std::string columnSeparator(const PreviewGlyphs& glyphs);

//! The rule under the header: each column's width in horizontal glyphs,
//! joined by horizontal + cross + horizontal so it lines up with " │ ".
std::string tableRule(const TableLayout& layout, const PreviewGlyphs& glyphs);

//! \a count copies of \a piece.
std::string repeatString(const std::string& piece, size_t count);

} // namespace markedlykit

#endif // MARKEDLYKIT_PREVIEW_TEXT_H
