/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef PROJECT_FILE_TEST_H
#define PROJECT_FILE_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class ProjectFileTest : public CppUnit::TestCase {
public:
								ProjectFileTest(std::string name = "");

			void				TestLoadsFixture();
			void				TestSerializeMatchesFixtureByteForByte();
			void				TestRoundTripsFixture();
			void				TestRoundTripsEveryFeature();
			void				TestRoundTripsUnitTestTarget();
			void				TestIgnoresCommentsAndIndentation();
			void				TestTargetSettingSelector();
			void				TestUnknownKeyIsWarning();
			void				TestErrorsReportLineNumbers();
			void				TestReadsSchemeActionKeys();
			void				TestRoundTripsSchemeActionKeys();
			void				TestWritesLowestFormatVersion();
			void				TestFormatVersionFollowsContent();
			void				TestSchemeActionKeyErrors();
			void				TestParseFailureLeavesProjectUntouched();
			void				TestSavesAndLoads();
			void				TestLoadAndSaveReportErrors();
			void				TestTargetProductNamesAndEffectiveSettings();
			void				TestFileType();
			void				TestProjectFileNames();
			void				TestLegacyProjectFile();
			void				TestRoundTripsDependencies();
			void				TestDependencyErrors();
			void				TestOlderFormatUnchanged();

	static	CppUnit::Test*		suite();
};


#endif // PROJECT_FILE_TEST_H
