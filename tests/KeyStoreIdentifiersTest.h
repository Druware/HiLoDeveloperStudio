/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef KEY_STORE_IDENTIFIERS_TEST_H
#define KEY_STORE_IDENTIFIERS_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class KeyStoreIdentifiersTest : public CppUnit::TestCase {
public:
								KeyStoreIdentifiersTest(
									std::string name = "");

			void				TestIdentifiers();
			void				TestCurrentKeyFirst();
			void				TestLegacyKeyIsSaved();
			void				TestFailedSaveStillReturnsKey();
			void				TestNoKey();
			void				TestEmptyKeysDoNotCount();

	static	CppUnit::Test*		suite();
};


#endif // KEY_STORE_IDENTIFIERS_TEST_H
