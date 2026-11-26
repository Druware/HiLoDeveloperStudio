/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "KeyStoreIdentifiersTest.h"

#include <map>
#include <string>
#include <utility>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "KeyStoreIdentifiers.h"


using namespace HiLo;


namespace {


// A key store in memory, keyed by both identifiers, that records the keys
// saved to it.
struct FakeKeyStore {
	typedef std::pair<std::string, std::string> Key;

	std::map<Key, std::string>	keys;
	std::vector<Key>			saved;
	bool						saveFails = false;

	StoredKeyFinder Finder()
	{
		return [this](const KeyIdentifiers& identifiers, std::string& key) {
			auto found = keys.find(Key(identifiers.identifier,
				identifiers.secondaryIdentifier));
			if (found == keys.end())
				return false;
			key = found->second;
			return true;
		};
	}

	StoredKeySaver Saver()
	{
		return [this](const KeyIdentifiers& identifiers,
			const std::string& key) {
			if (saveFails)
				return false;
			Key stored(identifiers.identifier,
				identifiers.secondaryIdentifier);
			keys[stored] = key;
			saved.push_back(stored);
			return true;
		};
	}

	void Add(const KeyIdentifiers& identifiers, const std::string& key)
	{
		keys[Key(identifiers.identifier, identifiers.secondaryIdentifier)]
			= key;
	}

	bool Has(const KeyIdentifiers& identifiers) const
	{
		return keys.count(Key(identifiers.identifier,
			identifiers.secondaryIdentifier)) != 0;
	}
};


} // namespace


KeyStoreIdentifiersTest::KeyStoreIdentifiersTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


// The identifiers HiLo stores keys under, and HaikuCode's.
void
KeyStoreIdentifiersTest::TestIdentifiers()
{
	CPPUNIT_ASSERT((KeyIdentifiers{"api.anthropic.com", "HiLo"}
		== AnthropicKeyIdentifiers()));
	CPPUNIT_ASSERT((KeyIdentifiers{"api.anthropic.com", "HaikuCode"}
		== LegacyAnthropicKeyIdentifiers()));
	CPPUNIT_ASSERT((KeyIdentifiers{"hilo-chat-endpoint:local", "HiLo"}
		== EndpointKeyIdentifiers("local")));
	CPPUNIT_ASSERT((KeyIdentifiers{"haikucode-chat-endpoint:local",
		"HaikuCode"} == LegacyEndpointKeyIdentifiers("local")));
	CPPUNIT_ASSERT(!(AnthropicKeyIdentifiers()
		== LegacyAnthropicKeyIdentifiers()));

	// One password per remote; the white space git prints after the URL
	// does not make another one.
	CPPUNIT_ASSERT((KeyIdentifiers{"hilo-git-remote:git@host:me/repo.git",
		"HiLo"} == GitPasswordKeyIdentifiers("git@host:me/repo.git\n")));
	CPPUNIT_ASSERT(!(GitPasswordKeyIdentifiers("git@host:a.git")
		== GitPasswordKeyIdentifiers("git@host:b.git")));
}


void
KeyStoreIdentifiersTest::TestCurrentKeyFirst()
{
	FakeKeyStore store;
	store.Add(AnthropicKeyIdentifiers(), "new-key");
	store.Add(LegacyAnthropicKeyIdentifiers(), "old-key");

	std::string key;
	KeyMigration migration = KeyMigration::Saved;
	CPPUNIT_ASSERT(FindStoredKey(AnthropicKeyIdentifiers(),
		LegacyAnthropicKeyIdentifiers(), store.Finder(), store.Saver(), key,
		migration));
	CPPUNIT_ASSERT_EQUAL(std::string("new-key"), key);
	CPPUNIT_ASSERT(migration == KeyMigration::None);
	CPPUNIT_ASSERT(store.saved.empty());
}


// A key only HaikuCode stored is returned, saved under HiLo's identifiers
// and left where it was.
void
KeyStoreIdentifiersTest::TestLegacyKeyIsSaved()
{
	FakeKeyStore store;
	store.Add(LegacyEndpointKeyIdentifiers("e1"), "old-key");

	std::string key;
	KeyMigration migration = KeyMigration::None;
	CPPUNIT_ASSERT(FindStoredKey(EndpointKeyIdentifiers("e1"),
		LegacyEndpointKeyIdentifiers("e1"), store.Finder(), store.Saver(),
		key, migration));
	CPPUNIT_ASSERT_EQUAL(std::string("old-key"), key);
	CPPUNIT_ASSERT(migration == KeyMigration::Saved);
	CPPUNIT_ASSERT_EQUAL(1u, (unsigned)store.saved.size());
	CPPUNIT_ASSERT(store.Has(EndpointKeyIdentifiers("e1")));
	CPPUNIT_ASSERT(store.Has(LegacyEndpointKeyIdentifiers("e1")));
	CPPUNIT_ASSERT_EQUAL(std::string("old-key"),
		store.keys[FakeKeyStore::Key("hilo-chat-endpoint:e1", "HiLo")]);

	// The next lookup finds it under HiLo's identifiers.
	CPPUNIT_ASSERT(FindStoredKey(EndpointKeyIdentifiers("e1"),
		LegacyEndpointKeyIdentifiers("e1"), store.Finder(), store.Saver(),
		key, migration));
	CPPUNIT_ASSERT(migration == KeyMigration::None);
	CPPUNIT_ASSERT_EQUAL(1u, (unsigned)store.saved.size());
}


void
KeyStoreIdentifiersTest::TestFailedSaveStillReturnsKey()
{
	FakeKeyStore store;
	store.Add(LegacyAnthropicKeyIdentifiers(), "old-key");
	store.saveFails = true;

	std::string key;
	KeyMigration migration = KeyMigration::None;
	CPPUNIT_ASSERT(FindStoredKey(AnthropicKeyIdentifiers(),
		LegacyAnthropicKeyIdentifiers(), store.Finder(), store.Saver(), key,
		migration));
	CPPUNIT_ASSERT_EQUAL(std::string("old-key"), key);
	CPPUNIT_ASSERT(migration == KeyMigration::Failed);
	CPPUNIT_ASSERT(!store.Has(AnthropicKeyIdentifiers()));
	CPPUNIT_ASSERT(store.Has(LegacyAnthropicKeyIdentifiers()));
}


void
KeyStoreIdentifiersTest::TestNoKey()
{
	FakeKeyStore store;
	store.Add(LegacyEndpointKeyIdentifiers("other"), "other-key");

	std::string key = "stale";
	KeyMigration migration = KeyMigration::Saved;
	CPPUNIT_ASSERT(!FindStoredKey(EndpointKeyIdentifiers("e1"),
		LegacyEndpointKeyIdentifiers("e1"), store.Finder(), store.Saver(),
		key, migration));
	CPPUNIT_ASSERT_EQUAL(std::string(""), key);
	CPPUNIT_ASSERT(migration == KeyMigration::None);
	CPPUNIT_ASSERT(store.saved.empty());
}


// An empty key under HiLo's identifiers does not hide HaikuCode's, and an
// empty one under HaikuCode's is not copied.
void
KeyStoreIdentifiersTest::TestEmptyKeysDoNotCount()
{
	FakeKeyStore store;
	store.Add(AnthropicKeyIdentifiers(), "");
	store.Add(LegacyAnthropicKeyIdentifiers(), "old-key");

	std::string key;
	KeyMigration migration = KeyMigration::None;
	CPPUNIT_ASSERT(FindStoredKey(AnthropicKeyIdentifiers(),
		LegacyAnthropicKeyIdentifiers(), store.Finder(), store.Saver(), key,
		migration));
	CPPUNIT_ASSERT_EQUAL(std::string("old-key"), key);
	CPPUNIT_ASSERT(migration == KeyMigration::Saved);

	FakeKeyStore empty;
	empty.Add(LegacyAnthropicKeyIdentifiers(), "");
	CPPUNIT_ASSERT(!FindStoredKey(AnthropicKeyIdentifiers(),
		LegacyAnthropicKeyIdentifiers(), empty.Finder(), empty.Saver(), key,
		migration));
	CPPUNIT_ASSERT(empty.saved.empty());
	CPPUNIT_ASSERT(migration == KeyMigration::None);
}


CppUnit::Test*
KeyStoreIdentifiersTest::suite()
{
	CppUnit::TestSuite* suite
		= new CppUnit::TestSuite("KeyStoreIdentifiersTest");
	suite->addTest(new CppUnit::TestCaller<KeyStoreIdentifiersTest>(
		"Identifiers", &KeyStoreIdentifiersTest::TestIdentifiers));
	suite->addTest(new CppUnit::TestCaller<KeyStoreIdentifiersTest>(
		"CurrentKeyFirst", &KeyStoreIdentifiersTest::TestCurrentKeyFirst));
	suite->addTest(new CppUnit::TestCaller<KeyStoreIdentifiersTest>(
		"LegacyKeyIsSaved", &KeyStoreIdentifiersTest::TestLegacyKeyIsSaved));
	suite->addTest(new CppUnit::TestCaller<KeyStoreIdentifiersTest>(
		"FailedSaveStillReturnsKey",
		&KeyStoreIdentifiersTest::TestFailedSaveStillReturnsKey));
	suite->addTest(new CppUnit::TestCaller<KeyStoreIdentifiersTest>(
		"NoKey", &KeyStoreIdentifiersTest::TestNoKey));
	suite->addTest(new CppUnit::TestCaller<KeyStoreIdentifiersTest>(
		"EmptyKeysDoNotCount",
		&KeyStoreIdentifiersTest::TestEmptyKeysDoNotCount));
	return suite;
}
