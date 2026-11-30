/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef BUILD_PLANNER_TEST_H
#define BUILD_PLANNER_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class BuildPlannerTest : public CppUnit::TestCase {
public:
								BuildPlannerTest(std::string name = "");

			void				TestPaths();
			void				TestPrepareWritesMakefileOnlyWhenChanged();
			void				TestPrepareReportsErrors();
			void				TestPrepareBuildsActionConfiguration();
			void				TestCommands();
			void				TestActionCommands();
			void				TestJamTarget();
			void				TestPlanWithoutDependencies();
			void				TestPlanChain();
			void				TestPlanDiamond();
			void				TestPlanCycle();

	static	CppUnit::Test*		suite();
};


#endif // BUILD_PLANNER_TEST_H
