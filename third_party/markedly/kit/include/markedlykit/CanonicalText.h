/*
 * CanonicalText.h -- the canonical text form of a render tree (§5.3).
 *
 * Byte for byte what the .tree fixtures hold: one node per line, two spaces of
 * indent per depth, attributes in §5.2 order, quoted values and literals with
 * exactly four escapes (\\ \" \n \t), every line ending in "\n".
 */
#ifndef MARKEDLYKIT_CANONICAL_TEXT_H
#define MARKEDLYKIT_CANONICAL_TEXT_H

#include <string>

#include <markedlykit/RenderTree.h>

namespace markedlykit {

//! Serialises \a root and everything below it.
std::string canonicalText(const RenderNode& root);

//! A value or literal in double quotes with the §5.3 rule 5 escapes.
std::string quoteCanonical(const std::string& value);

//! Whether an attribute of this name is written quoted (info, href, src, alt,
//! title). Every other attribute is written bare.
bool attributeIsQuoted(const std::string& name);

} // namespace markedlykit

#endif // MARKEDLYKIT_CANONICAL_TEXT_H
