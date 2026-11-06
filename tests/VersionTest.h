/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef VERSION_TEST_H
#define VERSION_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class VersionTest : public CppUnit::TestCase {
public:
								VersionTest(std::string name = "");

			void				TestParsesEveryVariety();
			void				TestParsesInternalNumbers();
			void				TestIgnoresSurroundingWhitespace();
			void				TestRejectsMalformedVersions();
			void				TestTextRoundTrips();
			void				TestDisplayVersion();
			void				TestPackageVersion();
			void				TestRdefVarietyNames();
			void				TestParsesRealRdef();
			void				TestParsesSyntheticRdef();
			void				TestRejectsBadRdef();
			void				TestRdefBlockMatchesRealRdef();
			void				TestChangelogHasVersion();
			void				TestVersionFromParts();
			void				TestFilesAgree();
			void				TestBumpVersionTool();
			void				TestRecipeNameAgrees();
			void				TestPackageInfoTemplate();
			void				TestMakePackageTool();

	static	CppUnit::Test*		suite();
};


#endif // VERSION_TEST_H
