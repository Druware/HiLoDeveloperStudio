/*
 * LinkOpener.h -- the click-time gate of specification §6.1.
 *
 * Every link the app opens -- a safe link in the preview, a safe image
 * placeholder, the Send Feedback mailto: URI -- goes through OpenSafeLink().
 * Nothing else in the app hands a string to BUrl or the roster.
 */
#ifndef MARKEDLY_LINK_OPENER_H
#define MARKEDLY_LINK_OPENER_H

#include <string>

namespace markedly {

/*!	Opens \a href with the user's preferred application, but only if it
	passes every check at the moment of the click: markedlykit::isSafeHref(),
	a valid BUrl whose protocol is still http, https or mailto, and for http and
	https a non-empty host. Returns false, doing nothing, when any check fails
	or the roster cannot open it.
*/
bool OpenSafeLink(const std::string& href);

} // namespace markedly

#endif // MARKEDLY_LINK_OPENER_H
