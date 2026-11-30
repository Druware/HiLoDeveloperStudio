/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef PROJECT_EDIT_TEST_H
#define PROJECT_EDIT_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class ProjectEditTest : public CppUnit::TestCase {
public:
								ProjectEditTest(std::string name = "");

			void				TestFileRoles();
			void				TestOpensInEditor();
			void				TestRelativeProjectPath();
			void				TestAddFile();
			void				TestRemoveFile();
			void				TestGroups();
			void				TestTargetMembership();
			void				TestAllFiles();
			void				TestPlaceNewFile();
			void				TestKnownBuildSettings();
			void				TestSetDependencies();

	static	CppUnit::Test*		suite();
};


#endif // PROJECT_EDIT_TEST_H
