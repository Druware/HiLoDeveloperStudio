/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "KeyStoreIdentifiers.h"


namespace HiLo {


static const char* const kAnthropicIdentifier = "api.anthropic.com";
static const char* const kSecondaryIdentifier = "HiLo";
static const char* const kEndpointPrefix = "hilo-chat-endpoint:";
static const char* const kGitPasswordPrefix = "hilo-git-remote:";
static const char* const kLegacySecondaryIdentifier = "HaikuCode";
static const char* const kLegacyEndpointPrefix = "haikucode-chat-endpoint:";


bool
KeyIdentifiers::operator==(const KeyIdentifiers& other) const
{
	return identifier == other.identifier
		&& secondaryIdentifier == other.secondaryIdentifier;
}


KeyIdentifiers
AnthropicKeyIdentifiers()
{
	return KeyIdentifiers{kAnthropicIdentifier, kSecondaryIdentifier};
}


KeyIdentifiers
EndpointKeyIdentifiers(const std::string& endpointId)
{
	return KeyIdentifiers{kEndpointPrefix + endpointId,
		kSecondaryIdentifier};
}


KeyIdentifiers
GitPasswordKeyIdentifiers(const std::string& remoteUrl)
{
	std::string url = remoteUrl;
	while (!url.empty() && (url.back() == '\n' || url.back() == '\r'
			|| url.back() == ' ' || url.back() == '\t')) {
		url.pop_back();
	}
	return KeyIdentifiers{kGitPasswordPrefix + url, kSecondaryIdentifier};
}


KeyIdentifiers
LegacyAnthropicKeyIdentifiers()
{
	return KeyIdentifiers{kAnthropicIdentifier, kLegacySecondaryIdentifier};
}


KeyIdentifiers
LegacyEndpointKeyIdentifiers(const std::string& endpointId)
{
	return KeyIdentifiers{kLegacyEndpointPrefix + endpointId,
		kLegacySecondaryIdentifier};
}


bool
FindStoredKey(const KeyIdentifiers& current, const KeyIdentifiers& legacy,
	const StoredKeyFinder& find, const StoredKeySaver& save,
	std::string& key, KeyMigration& migration)
{
	migration = KeyMigration::None;
	key.clear();
	if (find(current, key) && !key.empty())
		return true;

	key.clear();
	if (!find(legacy, key) || key.empty()) {
		key.clear();
		return false;
	}
	migration = save(current, key) ? KeyMigration::Saved
		: KeyMigration::Failed;
	return true;
}


} // namespace HiLo
