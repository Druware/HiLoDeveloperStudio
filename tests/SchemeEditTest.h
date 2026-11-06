/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef SCHEME_EDIT_TEST_H
#define SCHEME_EDIT_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class SchemeEditTest : public CppUnit::TestCase {
public:
								SchemeEditTest(std::string name = "");

			void				TestAvailableSchemes();
			void				TestDefaultSchemeNamesAreUnique();
			void				TestDefaultConfiguration();
			void				TestNoConfigurationsNoDefaults();
			void				TestFindAvailableScheme();
			void				TestUniqueNameAndNewScheme();
			void				TestValidateScheme();
			void				TestSaveReplacesInPlace();
			void				TestSaveDefaultAndNewScheme();
			void				TestSaveNormalizesAndKeepsFileStable();
			void				TestRemoveScheme();
			void				TestArgumentsText();
			void				TestEnvironmentText();
			void				TestDogfoodProjectOffersCoreTests();

	static	CppUnit::Test*		suite();
};


#endif // SCHEME_EDIT_TEST_H
