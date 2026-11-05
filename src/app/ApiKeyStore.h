/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef API_KEY_STORE_H
#define API_KEY_STORE_H


#include <String.h>
#include <SupportDefs.h>


enum class ApiKeySource {
	None,
	KeyStore,
	Environment
};


// The Anthropic API key of the chat: a password key in the default keyring
// of Haiku's key store (identifier "api.anthropic.com", secondary
// identifier "HaikuCode"), else the environment variable ANTHROPIC_API_KEY.
// The key of a configured endpoint (HaikuCode::ChatEndpoint) is a password
// key with the identifier "haikucode-chat-endpoint:<id>" and the same
// secondary identifier, else the environment variable the endpoint names.
// The key is never logged or shown; callers say only where it came from.
class ApiKeyStore {
public:
	static	ApiKeySource		Load(BString& key);
									// The key store first, then the
									// environment; None leaves key empty.
	static	status_t			Store(const char* key);
									// Replaces the stored key.
	static	status_t			Remove();
	static	bool				HasStoredKey();
	static	bool				HasEnvironmentKey();

	static	ApiKeySource		LoadEndpointKey(const char* id,
									const char* variable, BString& key);
									// variable may be empty for none.
	static	status_t			StoreEndpointKey(const char* id,
									const char* key);
	static	status_t			RemoveEndpointKey(const char* id);
	static	bool				HasStoredEndpointKey(const char* id);
	static	bool				HasEnvironmentVariable(const char* variable);
									// It is set and not empty.
};


#endif	// API_KEY_STORE_H
