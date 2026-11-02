/*
 * MarkdownParser.h -- Markdown text to render tree, through md4c 0.6.0.
 *
 * The dialect is CommonMark 0.31.2 plus GFM tables, strikethrough, task lists
 * and autolinks, configured with the explicit md4c flag set of §4.2 (never
 * MD_DIALECT_GITHUB). The adapter closes every gap listed as H1-H10 in §4.3;
 * see MarkdownParser.cpp for where each one is handled.
 */
#ifndef MARKEDLYKIT_MARKDOWN_PARSER_H
#define MARKEDLYKIT_MARKDOWN_PARSER_H

#include <stdexcept>
#include <string>

#include <markedlykit/RenderTree.h>

namespace markedlykit {

//! Thrown by parse() when md4c reports a failure (it returns -1 only when an
//! allocation fails) or the adapter itself runs out of memory.
class ParseError : public std::runtime_error {
public:
	explicit ParseError(const std::string& what) : std::runtime_error(what) {}
};

//! The md4c flags the adapter uses (§4.2), exposed so a test can pin them.
unsigned md4cFlags();

/*!	Parses UTF-8 Markdown \a text (with "\n" line ends, as the codec delivers
	it) into a tree rooted at a `document` node.

	\throws ParseError when md4c fails; never returns a partial tree.
*/
RenderNode parse(const std::string& text);

/*!	Decodes one entity exactly as md4c delivers it (H3): \a entity includes
	its '&' and ';'. Named entities go through md4c's own entity table,
	numeric ones are computed; 0, surrogates and values above U+10FFFF become
	U+FFFD; an unknown name is returned unchanged. Exposed for testing.
*/
std::string decodeEntity(const std::string& entity);

/*!	The GFM trailing-punctuation rule (§4.4) applied to the text of an
	extended autolink. Returns how many trailing bytes are not part of the
	link. Exposed for testing (H4).
*/
size_t autolinkTrailingTrim(const std::string& linkText);

} // namespace markedlykit

#endif // MARKEDLYKIT_MARKDOWN_PARSER_H
