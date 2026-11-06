/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef DEBUGGER_INTEGRATION_TEST_H
#define DEBUGGER_INTEGRATION_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class DebuggerIntegrationTest : public CppUnit::TestCase {
public:
								DebuggerIntegrationTest(std::string name = "");

			void				TestWithGdb();
			void				TestProgramSeesSchemeSettings();

	static	CppUnit::Test*		suite();
};


#endif // DEBUGGER_INTEGRATION_TEST_H
