/*
 * LinkOpener.cpp
 */
#include "LinkOpener.h"

#include <stdio.h>
#include <string.h>

#include <String.h>
#include <SupportDefs.h>
#include <Url.h>

#include <markedlykit/LinkSafety.h>

namespace markedly {

bool
OpenSafeLink(const std::string& href)
{
	// 1. The kit's rule, on the exact value from the tree.
	if (!markedlykit::isSafeHref(href))
		return false;

	// 2. The platform's own parse. The URL must not be re-encoded: an
	// already percent-encoded mailto: would otherwise change.
	//
	// VERIFY: R1/beta5 has only BUrl(const char*); later trees add
	// BUrl(const char*, bool encode = true) and make the one-argument form a
	// private deprecated overload, so the call has to differ by version.
#if B_HAIKU_VERSION > B_HAIKU_VERSION_1_BETA_5
	BUrl url(href.c_str(), false);
#else
	BUrl url(href.c_str());
#endif
	if (!url.IsValid())
		return false;

	BString protocol = url.Protocol();
	protocol.ToLower();
	bool web = protocol == "http" || protocol == "https";
	if (!web && protocol != "mailto")
		return false;
	if (web && (!url.HasHost() || url.Host().Length() == 0))
		return false;

	// VERIFY: OpenWithPreferredApplication(false) launches the preferred
	// handler for the URL's MIME type (application/x-vnd.Be.URL.<protocol>)
	// without a dialog, and returns an error when there is none.
	status_t status = url.OpenWithPreferredApplication(false);
	if (status != B_OK) {
		fprintf(stderr, "Markedly: could not open %s: %s\n", href.c_str(),
			strerror(status));
		return false;
	}
	return true;
}

} // namespace markedly
