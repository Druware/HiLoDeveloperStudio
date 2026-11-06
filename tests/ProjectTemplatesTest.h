/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef PROJECT_TEMPLATES_TEST_H
#define PROJECT_TEMPLATES_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class ProjectTemplatesTest : public CppUnit::TestCase {
public:
								ProjectTemplatesTest(std::string name = "");

			void				TestKindNames();
			void				TestApplication();
			void				TestCustomSignature();
			void				TestCommandLineToolBuildsAndRuns();
			void				TestLibraries();
			void				TestRejectsBadInput();
			void				TestUnitTestTarget();

	static	CppUnit::Test*		suite();
};


#endif // PROJECT_TEMPLATES_TEST_H
