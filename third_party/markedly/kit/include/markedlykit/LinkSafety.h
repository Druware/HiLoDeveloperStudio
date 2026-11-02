/*
 * LinkSafety.h -- which links may be clicked (§6.1).
 *
 * A link is clickable only when its href, taken exactly as it is in the tree,
 * begins with the scheme http, https or mailto (ASCII case-insensitive). Every
 * other value -- other schemes, relative paths, fragments, protocol-relative
 * URLs, anything with leading whitespace -- is inert.
 */
#ifndef MARKEDLYKIT_LINK_SAFETY_H
#define MARKEDLYKIT_LINK_SAFETY_H

#include <string>

namespace markedlykit {

bool isSafeHref(const std::string& href);

//! The scheme of \a href, lower-cased, or "" when it does not begin with one
//! (same scheme grammar as isSafeHref).
std::string hrefScheme(const std::string& href);

} // namespace markedlykit

#endif // MARKEDLYKIT_LINK_SAFETY_H
