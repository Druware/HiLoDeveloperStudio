/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef PROCESS_RUNNER_TEST_H
#define PROCESS_RUNNER_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class ProcessRunnerTest : public CppUnit::TestCase {
public:
								ProcessRunnerTest(std::string name = "");

			void				TestMergesOutputAndReturnsExitCode();
			void				TestKillTerminatesPromptly();
			void				TestUsesWorkingDirectory();
			void				TestReportsExecFailure();
			void				TestRejectsMissingWorkingDirectory();
			void				TestAppliesEnvironment();
			void				TestLooksUpProgramOnChildPath();
			void				TestRejectsInvalidUse();
			void				TestKillHardStopsChildIgnoringTerm();
			void				TestKillHardWhenIdleDoesNothing();
			void				TestWritesToStdin();
			void				TestStdinIsOptional();
			void				TestInterrupt();
			void				TestInterruptChild();
			void				TestChildResetsIgnoredSignals();
			void				TestSeparatesStderr();
			void				TestRawOutputAndInput();

	static	CppUnit::Test*		suite();
};


#endif // PROCESS_RUNNER_TEST_H
