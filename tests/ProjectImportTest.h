/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef PROJECT_IMPORT_TEST_H
#define PROJECT_IMPORT_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class ProjectImportTest : public CppUnit::TestCase {
public:
								ProjectImportTest(std::string name = "");

			void				TestKindForFileName();
			void				TestEngineTemplate();
			void				TestMakefileVariables();
			void				TestMakefileWarnings();
			void				TestMakefileSiblingLibrary();
			void				TestMakefileFunctions();
			void				TestMakefileShellFind();
			void				TestMakefileWithoutSrcs();
			void				TestHiLoMakefile();
			void				TestJamfileNetworkStatus();
			void				TestJamfileTelnet();
			void				TestJamfileInspector();
			void				TestJamfileSeveralTargets();
			void				TestJamfileConditional();
			void				TestJamfileNothingUsable();
			void				TestJamfileSourcePaths();
			void				TestJamfileSearchSource();
			void				TestJamfileNetworkPreferences();
			void				TestJamfileSubInclude();
			void				TestJamfileSubIncludeLimits();
			void				TestJamfileKernelAddon();
			void				TestRoundTrip();
			void				TestImportBuildFile();
			void				TestProjectFromDirectory();

	static	CppUnit::Test*		suite();
};


#endif // PROJECT_IMPORT_TEST_H
