/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ApiKeyStore.h"

#include <Key.h>
#include <KeyStore.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "KeyStoreIdentifiers.h"


static const char* const kEnvironmentVariable = "ANTHROPIC_API_KEY";


static std::string
EndpointId(const char* id)
{
	return id != NULL ? id : "";
}


// The key of the default keyring with exactly these identifiers: the
// secondary identifier is not optional, so that a password another
// application keeps for the same host is never taken.
static status_t
GetStoredKey(BKeyStore& store, const HiLo::KeyIdentifiers& identifiers,
	BPasswordKey& key)
{
	return store.GetKey(B_KEY_TYPE_PASSWORD, identifiers.identifier.c_str(),
		identifiers.secondaryIdentifier.c_str(), false, key);
}


// The key is removed as the key store returned it, with its data.
static status_t
RemoveKey(const HiLo::KeyIdentifiers& identifiers)
{
	BKeyStore store;
	BPasswordKey stored;
	status_t status = GetStoredKey(store, identifiers, stored);
	if (status != B_OK)
		return status;
	return store.RemoveKey(stored);
}


static status_t
StoreKey(const HiLo::KeyIdentifiers& identifiers, const char* key)
{
	if (key == NULL || key[0] == '\0')
		return B_BAD_VALUE;

	// The key store refuses a second key with the same identifiers. When
	// there is none, or the keyring cannot be read, AddKey() says so.
	RemoveKey(identifiers);

	BKeyStore store;
	BPasswordKey newKey(key, B_KEY_PURPOSE_WEB,
		identifiers.identifier.c_str(),
		identifiers.secondaryIdentifier.c_str());
	return store.AddKey(newKey);
}


// The stored key, under the identifiers HiLo uses, else under HaikuCode's,
// which is then stored under HiLo's too and left in place.
static bool
FindKey(const HiLo::KeyIdentifiers& current,
	const HiLo::KeyIdentifiers& legacy, BString& key)
{
	HiLo::StoredKeyFinder find
		= [](const HiLo::KeyIdentifiers& identifiers, std::string& found) {
		BKeyStore store;
		BPasswordKey stored;
		if (GetStoredKey(store, identifiers, stored) != B_OK
			|| stored.Password() == NULL) {
			return false;
		}
		found = stored.Password();
		return true;
	};
	status_t saveStatus = B_OK;
	HiLo::StoredKeySaver save = [&saveStatus](
		const HiLo::KeyIdentifiers& identifiers, const std::string& found) {
		saveStatus = StoreKey(identifiers, found.c_str());
		return saveStatus == B_OK;
	};

	std::string found;
	HiLo::KeyMigration migration;
	const bool exists = HiLo::FindStoredKey(current, legacy, find, save,
		found, migration);
	if (migration == HiLo::KeyMigration::Failed) {
		fprintf(stderr, "HiLo: could not store the key %s under %s: %s\n",
			legacy.identifier.c_str(), current.identifier.c_str(),
			strerror(saveStatus));
	}
	key = found.c_str();
	return exists;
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
LoadKey(const HiLo::KeyIdentifiers& current,
	const HiLo::KeyIdentifiers& legacy, const char* variable, BString& key)
{
	key = "";
	if (FindKey(current, legacy, key))
		return ApiKeySource::KeyStore;

	if (IsSet(variable)) {
		key = getenv(variable);
		return ApiKeySource::Environment;
	}
	return ApiKeySource::None;
}


// Both the key under HiLo's identifiers and the one HaikuCode stored, so
// that a removed key does not come back from HaikuCode's at the next load.
static status_t
RemoveKeys(const HiLo::KeyIdentifiers& current,
	const HiLo::KeyIdentifiers& legacy)
{
	status_t status = RemoveKey(current);
	status_t legacyStatus = RemoveKey(legacy);
	if (status == B_OK || legacyStatus == B_OK)
		return B_OK;
	return status;
}


static bool
HasKey(const HiLo::KeyIdentifiers& current,
	const HiLo::KeyIdentifiers& legacy)
{
	BString key;
	return FindKey(current, legacy, key);
}


/*static*/ ApiKeySource
ApiKeyStore::Load(BString& key)
{
	return LoadKey(HiLo::AnthropicKeyIdentifiers(),
		HiLo::LegacyAnthropicKeyIdentifiers(), kEnvironmentVariable, key);
}


/*static*/ status_t
ApiKeyStore::Store(const char* key)
{
	return StoreKey(HiLo::AnthropicKeyIdentifiers(), key);
}


/*static*/ status_t
ApiKeyStore::Remove()
{
	return RemoveKeys(HiLo::AnthropicKeyIdentifiers(),
		HiLo::LegacyAnthropicKeyIdentifiers());
}


/*static*/ bool
ApiKeyStore::HasStoredKey()
{
	return HasKey(HiLo::AnthropicKeyIdentifiers(),
		HiLo::LegacyAnthropicKeyIdentifiers());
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
	return LoadKey(HiLo::EndpointKeyIdentifiers(EndpointId(id)),
		HiLo::LegacyEndpointKeyIdentifiers(EndpointId(id)), variable, key);
}


/*static*/ status_t
ApiKeyStore::StoreEndpointKey(const char* id, const char* key)
{
	return StoreKey(HiLo::EndpointKeyIdentifiers(EndpointId(id)), key);
}


/*static*/ status_t
ApiKeyStore::RemoveEndpointKey(const char* id)
{
	return RemoveKeys(HiLo::EndpointKeyIdentifiers(EndpointId(id)),
		HiLo::LegacyEndpointKeyIdentifiers(EndpointId(id)));
}


/*static*/ bool
ApiKeyStore::HasStoredEndpointKey(const char* id)
{
	return HasKey(HiLo::EndpointKeyIdentifiers(EndpointId(id)),
		HiLo::LegacyEndpointKeyIdentifiers(EndpointId(id)));
}


/*static*/ bool
ApiKeyStore::HasEnvironmentVariable(const char* variable)
{
	return IsSet(variable);
}


/*static*/ bool
ApiKeyStore::LoadGitPassword(const char* remoteUrl, BString& password)
{
	password = "";
	BKeyStore store;
	BPasswordKey stored;
	if (GetStoredKey(store, HiLo::GitPasswordKeyIdentifiers(
			EndpointId(remoteUrl)), stored) != B_OK
		|| stored.Password() == NULL || stored.Password()[0] == '\0') {
		return false;
	}
	password = stored.Password();
	return true;
}


/*static*/ status_t
ApiKeyStore::StoreGitPassword(const char* remoteUrl, const char* password)
{
	return StoreKey(HiLo::GitPasswordKeyIdentifiers(EndpointId(remoteUrl)),
		password);
}


/*static*/ status_t
ApiKeyStore::RemoveGitPassword(const char* remoteUrl)
{
	return RemoveKey(HiLo::GitPasswordKeyIdentifiers(EndpointId(remoteUrl)));
}
