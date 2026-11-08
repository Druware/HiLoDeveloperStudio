/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef DEBUG_SESSION_TEST_H
#define DEBUG_SESSION_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class DebugSessionTest : public CppUnit::TestCase {
public:
								DebugSessionTest(std::string name = "");

			void				TestRecordedTranscript();
			void				TestStatesFramesAndVariables();
			void				TestExitsAndErrors();
			void				TestBreakpointNotifications();
			void				TestBreakpointConditions();
			void				TestCommands();
			void				TestLaunchesSchemeProgram();
			void				TestInferiorPid();
			void				TestVariableObjects();
			void				TestWatches();
			void				TestPagedChildren();
			void				TestThreads();
			void				TestRegisters();
			void				TestMemory();

	static	CppUnit::Test*		suite();
};


#endif // DEBUG_SESSION_TEST_H
