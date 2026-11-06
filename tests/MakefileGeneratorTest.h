/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef MAKEFILE_GENERATOR_TEST_H
#define MAKEFILE_GENERATOR_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class MakefileGeneratorTest : public CppUnit::TestCase {
public:
								MakefileGeneratorTest(std::string name = "");

			void				TestFlagsPerConfiguration();
			void				TestDefinesCompilersAndLinkerFlags();
			void				TestIncludeAndLibraryDirectories();
			void				TestProductRulePerTargetType();
			void				TestValidate();
			void				TestDryRunsWithMake();
			void				TestDryRunsImportedSiblingLibrary();
			void				TestDryRunsImportedJamSubdirectories();

	static	CppUnit::Test*		suite();
};


#endif // MAKEFILE_GENERATOR_TEST_H
