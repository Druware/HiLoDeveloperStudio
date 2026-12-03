/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef LANGUAGE_SERVER_CATALOG_TEST_H
#define LANGUAGE_SERVER_CATALOG_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class LanguageServerCatalogTest : public CppUnit::TestCase {
public:
								LanguageServerCatalogTest(std::string name = "");

			void				TestLanguageIds();
			void				TestKnownServers();
			void				TestFindsProgramOnPath();
			void				TestFindsServerByPreference();
			void				TestCommandAndHint();
			void				TestChosenCommands();

	static	CppUnit::Test*		suite();
};


#endif // LANGUAGE_SERVER_CATALOG_TEST_H
