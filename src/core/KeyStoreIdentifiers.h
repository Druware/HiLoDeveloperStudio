/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef KEY_STORE_IDENTIFIERS_H
#define KEY_STORE_IDENTIFIERS_H


#include <functional>
#include <string>


namespace HiLo {


// The two identifiers of a password key in Haiku's key store.
struct KeyIdentifiers {
	std::string		identifier;
	std::string		secondaryIdentifier;

	bool			operator==(const KeyIdentifiers& other) const;
};


// The chat's Anthropic API key: "api.anthropic.com" and "HiLo".
KeyIdentifiers	AnthropicKeyIdentifiers();

// The key of the configured endpoint with that id:
// "hilo-chat-endpoint:<id>" and "HiLo".
KeyIdentifiers	EndpointKeyIdentifiers(const std::string& endpointId);

// The SSH password (or key passphrase) that the Source Control navigator
// stores for a remote: "hilo-git-remote:<url>" and "HiLo", the URL as
// git prints it, without trailing white space.
KeyIdentifiers	GitPasswordKeyIdentifiers(const std::string& remoteUrl);

// Where HaikuCode, HiLo's earlier name, stored them: the secondary
// identifier "HaikuCode", and endpoint keys under
// "haikucode-chat-endpoint:<id>".
KeyIdentifiers	LegacyAnthropicKeyIdentifiers();
KeyIdentifiers	LegacyEndpointKeyIdentifiers(const std::string& endpointId);


// Looks a key up in the key store: true and the key when one with exactly
// these identifiers is stored and not empty.
typedef std::function<bool(const KeyIdentifiers& identifiers,
	std::string& key)> StoredKeyFinder;

// Stores the key with these identifiers; true when it was stored.
typedef std::function<bool(const KeyIdentifiers& identifiers,
	const std::string& key)> StoredKeySaver;


enum class KeyMigration {
	None,
		// The key was under current, or none was found.
	Saved,
		// The key was under legacy and is now saved under current too.
	Failed
		// The key was under legacy and could not be saved under current.
};


// The key stored under current, else the one stored under legacy, which is
// then also saved under current; the key under legacy stays, and a failed
// save still returns the key. True when a key was found; false leaves key
// empty.
bool			FindStoredKey(const KeyIdentifiers& current,
					const KeyIdentifiers& legacy,
					const StoredKeyFinder& find, const StoredKeySaver& save,
					std::string& key, KeyMigration& migration);


} // namespace HiLo


#endif // KEY_STORE_IDENTIFIERS_H
