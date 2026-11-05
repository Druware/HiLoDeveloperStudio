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
static const char* const kEndpointPrefix = "haikucode-chat-endpoint:";


static BString
EndpointIdentifier(const char* id)
{
	BString identifier(kEndpointPrefix);
	identifier << (id != NULL ? id : "");
	return identifier;
}


// The key of the default keyring with exactly these identifiers: the
// secondary identifier is not optional, so that a password another
// application keeps for the same host is never taken.
static status_t
GetStoredKey(BKeyStore& store, const char* identifier, BPasswordKey& key)
{
	return store.GetKey(B_KEY_TYPE_PASSWORD, identifier,
		kSecondaryIdentifier, false, key);
}


static bool
IsSet(const char* variable)
{
	if (variable == NULL || variable[0] == '\0')
		return false;
	const char* value = getenv(variable);
	return value != NULL && value[0] != '\0';
}


static ApiKeySource
LoadKey(const char* identifier, const char* variable, BString& key)
{
	key = "";

	BKeyStore store;
	BPasswordKey stored;
	if (GetStoredKey(store, identifier, stored) == B_OK
		&& stored.Password() != NULL && stored.Password()[0] != '\0') {
		key = stored.Password();
		return ApiKeySource::KeyStore;
	}

	if (IsSet(variable)) {
		key = getenv(variable);
		return ApiKeySource::Environment;
	}
	return ApiKeySource::None;
}


// The key is removed as the key store returned it, with its data.
static status_t
RemoveKey(const char* identifier)
{
	BKeyStore store;
	BPasswordKey stored;
	status_t status = GetStoredKey(store, identifier, stored);
	if (status != B_OK)
		return status;
	return store.RemoveKey(stored);
}


static status_t
StoreKey(const char* identifier, const char* key)
{
	if (key == NULL || key[0] == '\0')
		return B_BAD_VALUE;

	// The key store refuses a second key with the same identifiers. When
	// there is none, or the keyring cannot be read, AddKey() says so.
	RemoveKey(identifier);

	BKeyStore store;
	BPasswordKey newKey(key, B_KEY_PURPOSE_WEB, identifier,
		kSecondaryIdentifier);
	return store.AddKey(newKey);
}


static bool
HasKey(const char* identifier)
{
	BKeyStore store;
	BPasswordKey stored;
	return GetStoredKey(store, identifier, stored) == B_OK;
}


/*static*/ ApiKeySource
ApiKeyStore::Load(BString& key)
{
	return LoadKey(kIdentifier, kEnvironmentVariable, key);
}


/*static*/ status_t
ApiKeyStore::Store(const char* key)
{
	return StoreKey(kIdentifier, key);
}


/*static*/ status_t
ApiKeyStore::Remove()
{
	return RemoveKey(kIdentifier);
}


/*static*/ bool
ApiKeyStore::HasStoredKey()
{
	return HasKey(kIdentifier);
}


/*static*/ bool
ApiKeyStore::HasEnvironmentKey()
{
	return IsSet(kEnvironmentVariable);
}


/*static*/ ApiKeySource
ApiKeyStore::LoadEndpointKey(const char* id, const char* variable,
	BString& key)
{
	return LoadKey(EndpointIdentifier(id).String(), variable, key);
}


/*static*/ status_t
ApiKeyStore::StoreEndpointKey(const char* id, const char* key)
{
	return StoreKey(EndpointIdentifier(id).String(), key);
}


/*static*/ status_t
ApiKeyStore::RemoveEndpointKey(const char* id)
{
	return RemoveKey(EndpointIdentifier(id).String());
}


/*static*/ bool
ApiKeyStore::HasStoredEndpointKey(const char* id)
{
	return HasKey(EndpointIdentifier(id).String());
}


/*static*/ bool
ApiKeyStore::HasEnvironmentVariable(const char* variable)
{
	return IsSet(variable);
}
