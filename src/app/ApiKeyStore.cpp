/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ApiKeyStore.h"

#include <Key.h>
#include <KeyStore.h>
#include <stdlib.h>


static const char* const kIdentifier = "api.anthropic.com";
static const char* const kSecondaryIdentifier = "HaikuCode";
static const char* const kEnvironmentVariable = "ANTHROPIC_API_KEY";


// The key of the default keyring with exactly these identifiers: the
// secondary identifier is not optional, so that a password another
// application keeps for the same host is never taken.
static status_t
GetStoredKey(BKeyStore& store, BPasswordKey& key)
{
	return store.GetKey(B_KEY_TYPE_PASSWORD, kIdentifier,
		kSecondaryIdentifier, false, key);
}


/*static*/ ApiKeySource
ApiKeyStore::Load(BString& key)
{
	key = "";

	BKeyStore store;
	BPasswordKey stored;
	if (GetStoredKey(store, stored) == B_OK && stored.Password() != NULL
		&& stored.Password()[0] != '\0') {
		key = stored.Password();
		return ApiKeySource::KeyStore;
	}

	if (HasEnvironmentKey()) {
		key = getenv(kEnvironmentVariable);
		return ApiKeySource::Environment;
	}
	return ApiKeySource::None;
}


/*static*/ status_t
ApiKeyStore::Store(const char* key)
{
	if (key == NULL || key[0] == '\0')
		return B_BAD_VALUE;

	// The key store refuses a second key with the same identifiers. When
	// there is none, or the keyring cannot be read, AddKey() says so.
	Remove();

	BKeyStore store;
	BPasswordKey newKey(key, B_KEY_PURPOSE_WEB, kIdentifier,
		kSecondaryIdentifier);
	return store.AddKey(newKey);
}


// The key is removed as the key store returned it, with its data.
/*static*/ status_t
ApiKeyStore::Remove()
{
	BKeyStore store;
	BPasswordKey stored;
	status_t status = GetStoredKey(store, stored);
	if (status != B_OK)
		return status;
	return store.RemoveKey(stored);
}


/*static*/ bool
ApiKeyStore::HasStoredKey()
{
	BKeyStore store;
	BPasswordKey stored;
	return GetStoredKey(store, stored) == B_OK;
}


/*static*/ bool
ApiKeyStore::HasEnvironmentKey()
{
	const char* variable = getenv(kEnvironmentVariable);
	return variable != NULL && variable[0] != '\0';
}
