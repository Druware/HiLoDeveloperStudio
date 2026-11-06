/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef TEST_OUTPUT_H
#define TEST_OUTPUT_H


#include <cstdint>
#include <string>
#include <vector>

#include "BuildPlanner.h"


namespace HiLo {


// Parsing and commands for the generated CppUnit test runner of a
// unit-test target. A test's full name is its ancestor suites below the
// root and its own name joined with "/", e.g. "Kit/BLockerTest/Lock".
// "<product> --list" prints one full name per line; "<product> NAME..."
// runs the tests named NAME or below NAME/ and prints, per test,
// "<name>: OK|FAILED|ERROR (<n> us)", detail lines "  <file>:<line>: <msg>"
// or "  <msg>" after FAILED and ERROR, and finally
// "Ran <N> tests, <P> passed, <F> failed, <E> errors".


enum class TestStatus {
	NotRun,
	Running,
	Passed,
	Failed,
	Error
};


struct TestFailure {
	std::string		file;
		// As printed; empty when unknown.
	int32_t			line = 0;
		// 0 when unknown.
	std::string		message;
};


struct TestOutcome {
	std::string		name;
		// The full name.
	TestStatus		status = TestStatus::NotRun;
	int64_t			microseconds = 0;
	std::vector<TestFailure> failures;
};


struct TestSummary {
	int32_t			ran = 0;
	int32_t			passed = 0;
	int32_t			failed = 0;
	int32_t			errors = 0;
	bool			seen = false;
};


// Splits a full name into its suite path and the test's own name
// ("A/B/C" -> {"A", "B"}, "C"); a name without "/" has an empty path.
void			SplitTestName(const std::string& fullName,
					std::vector<std::string>& suitePath,
					std::string& testName);

// Parses "--list" output: one full name per line; blank lines and lines
// that are not plausible names (starting with a space, or
// "No such test:") are skipped.
std::vector<std::string> ParseTestList(const std::string& output);


// Incremental parser of a run, fed lines as they arrive. A result line
// creates or updates the outcome of that name; detail lines attach to the
// outcome of the latest result line when that was FAILED or ERROR; the
// summary line fills Summary(). Other lines are ignored.
class TestOutputParser {
public:
								TestOutputParser();

			// True when the line was understood.
			bool				AddLine(const std::string& line);

			const std::vector<TestOutcome>& Outcomes() const;
			const TestSummary&	Summary() const;

			// Forgets the outcomes and the summary, for a new run.
			void				Reset();

			// Marks the given names as Running before output arrives,
			// adding outcomes for names not seen yet.
			void				Expect(const std::vector<std::string>& names);

			// Ends the run once its process has exited; the tests still
			// Running were never reported. Unless the run was stopped,
			// a process without a summary line died while it ran the
			// first of them (the runner runs them in list order): that
			// one becomes Error and Summary() gets the counts of the
			// outcomes. The others become NotRun. Returns the index of
			// the outcome that became Error, or -1.
			int32_t				ProcessEnded(bool stopped);

private:
			// The index of the outcome of that name, added when missing.
			int32_t				_OutcomeIndex(const std::string& name);

			std::vector<TestOutcome> fOutcomes;
			TestSummary			fSummary;
			int32_t				fDetailTarget;
				// The index of the outcome detail lines attach to, or -1.
};


// {projectDirectory, {product, "--list"}}
Command			TestListCommand(const std::string& projectDirectory,
					const std::string& productPath);

// {projectDirectory, {product, names...}}; an empty list runs everything.
Command			TestRunCommand(const std::string& projectDirectory,
					const std::string& productPath,
					const std::vector<std::string>& names);


} // namespace HiLo


#endif // TEST_OUTPUT_H
