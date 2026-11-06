/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "TestOutputTest.h"

#include <string>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "TestOutput.h"
#include "TestPrinters.h"


using namespace HiLo;


// Feeds every line of the text to the parser.
static void
AddLines(TestOutputParser& parser, const std::string& text)
{
	size_t start = 0;
	while (start < text.size()) {
		size_t newline = text.find('\n', start);
		if (newline == std::string::npos)
			newline = text.size();
		parser.AddLine(text.substr(start, newline - start));
		start = newline + 1;
	}
}


TestOutputTest::TestOutputTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
TestOutputTest::TestSplitTestNameWithoutSlash()
{
	std::vector<std::string> path = {"stale"};
	std::string name;
	SplitTestName("Example", path, name);
	CPPUNIT_ASSERT(path.empty());
	CPPUNIT_ASSERT_EQUAL(std::string("Example"), name);
}


void
TestOutputTest::TestSplitTestNameWithOneSlash()
{
	std::vector<std::string> path;
	std::string name;
	SplitTestName("ExampleTest/Example", path, name);
	CPPUNIT_ASSERT(path == std::vector<std::string>({"ExampleTest"}));
	CPPUNIT_ASSERT_EQUAL(std::string("Example"), name);
}


void
TestOutputTest::TestSplitTestNameWithTwoSlashes()
{
	std::vector<std::string> path;
	std::string name;
	SplitTestName("Kit/BLockerTest/Lock", path, name);
	CPPUNIT_ASSERT(path == std::vector<std::string>({"Kit", "BLockerTest"}));
	CPPUNIT_ASSERT_EQUAL(std::string("Lock"), name);
}


void
TestOutputTest::TestParseTestListSkipsBlankAndStrayLines()
{
	std::string output = std::string()
		+ "ExampleTest/Example\n"
		+ "\n"
		+ "Kit/BLockerTest/Lock\r\n"
		+ "No such test: Missing\n"
		+ "  indented noise\n"
		+ "Kit/BLockerTest/Unlock";

	CPPUNIT_ASSERT(ParseTestList(output) == std::vector<std::string>(
		{"ExampleTest/Example", "Kit/BLockerTest/Lock",
			"Kit/BLockerTest/Unlock"}));
	CPPUNIT_ASSERT(ParseTestList("").empty());
}


void
TestOutputTest::TestParserFullRun()
{
	std::string output = std::string()
		+ "Kit/BLockerTest/Lock: OK (120 us)\n"
		+ "some output printed by a test\n"
		+ "Kit/BLockerTest/Unlock: FAILED (3500 us)\n"
		+ "  tests/BLockerTest.cpp:42: assertion failed\n"
		+ "  - Expression: locker.IsLocked()\n"
		+ "[Thread 123 exited]\n"
		+ "Kit/BLockerTest/Count: ERROR (7 us)\n"
		+ "  uncaught exception of type std::bad_alloc\n"
		+ "Ran 3 tests, 1 passed, 1 failed, 1 errors\n";

	TestOutputParser parser;
	AddLines(parser, output);

	const std::vector<TestOutcome>& outcomes = parser.Outcomes();
	CPPUNIT_ASSERT_EQUAL(size_t(3), outcomes.size());

	CPPUNIT_ASSERT_EQUAL(std::string("Kit/BLockerTest/Lock"), outcomes[0].name);
	CPPUNIT_ASSERT_EQUAL(TestStatus::Passed, outcomes[0].status);
	CPPUNIT_ASSERT_EQUAL(int64_t(120), outcomes[0].microseconds);
	CPPUNIT_ASSERT(outcomes[0].failures.empty());

	CPPUNIT_ASSERT_EQUAL(std::string("Kit/BLockerTest/Unlock"),
		outcomes[1].name);
	CPPUNIT_ASSERT_EQUAL(TestStatus::Failed, outcomes[1].status);
	CPPUNIT_ASSERT_EQUAL(int64_t(3500), outcomes[1].microseconds);
	CPPUNIT_ASSERT_EQUAL(size_t(2), outcomes[1].failures.size());
	const TestFailure& located = outcomes[1].failures[0];
	CPPUNIT_ASSERT_EQUAL(std::string("tests/BLockerTest.cpp"), located.file);
	CPPUNIT_ASSERT_EQUAL(42, located.line);
	CPPUNIT_ASSERT_EQUAL(std::string("assertion failed"), located.message);

	const TestFailure& unlocated = outcomes[1].failures[1];
	CPPUNIT_ASSERT_EQUAL(std::string(""), unlocated.file);
	CPPUNIT_ASSERT_EQUAL(0, unlocated.line);
	CPPUNIT_ASSERT_EQUAL(std::string("- Expression: locker.IsLocked()"),
		unlocated.message);

	CPPUNIT_ASSERT_EQUAL(std::string("Kit/BLockerTest/Count"),
		outcomes[2].name);
	CPPUNIT_ASSERT_EQUAL(TestStatus::Error, outcomes[2].status);
	CPPUNIT_ASSERT_EQUAL(int64_t(7), outcomes[2].microseconds);
	CPPUNIT_ASSERT_EQUAL(size_t(1), outcomes[2].failures.size());
	CPPUNIT_ASSERT_EQUAL(std::string(""), outcomes[2].failures[0].file);
	CPPUNIT_ASSERT_EQUAL(
		std::string("uncaught exception of type std::bad_alloc"),
		outcomes[2].failures[0].message);

	const TestSummary& summary = parser.Summary();
	CPPUNIT_ASSERT(summary.seen);
	CPPUNIT_ASSERT_EQUAL(3, summary.ran);
	CPPUNIT_ASSERT_EQUAL(1, summary.passed);
	CPPUNIT_ASSERT_EQUAL(1, summary.failed);
	CPPUNIT_ASSERT_EQUAL(1, summary.errors);
}


void
TestOutputTest::TestParserAddLineReportsUnderstoodLines()
{
	TestOutputParser parser;
	CPPUNIT_ASSERT(!parser.AddLine("program output"));
	CPPUNIT_ASSERT(!parser.AddLine(""));
	CPPUNIT_ASSERT(!parser.AddLine("  detail before any failure"));
	CPPUNIT_ASSERT(!parser.AddLine("Suite/Test: OK (12 ms)"));
	CPPUNIT_ASSERT(!parser.AddLine("Suite/Test: PASSED (12 us)"));
	CPPUNIT_ASSERT(!parser.AddLine("Ran 3 tests"));

	CPPUNIT_ASSERT(parser.AddLine("Suite/Good: OK (12 us)"));
	CPPUNIT_ASSERT(!parser.AddLine("  detail after a passing test"));
	CPPUNIT_ASSERT(parser.AddLine("Suite/Bad: FAILED (40 us)\r"));
	CPPUNIT_ASSERT(parser.AddLine("  Bad.cpp:7: expected 1"));
	CPPUNIT_ASSERT(!parser.AddLine("noise"));
	CPPUNIT_ASSERT(parser.AddLine("  still a detail of Suite/Bad"));
	CPPUNIT_ASSERT(parser.AddLine("Ran 2 tests, 1 passed, 1 failed, 0 errors"));
	CPPUNIT_ASSERT(!parser.AddLine("  detail after the summary"));

	CPPUNIT_ASSERT_EQUAL(size_t(2), parser.Outcomes().size());
	CPPUNIT_ASSERT_EQUAL(size_t(2), parser.Outcomes()[1].failures.size());
}


void
TestOutputTest::TestParserExpectThenResults()
{
	TestOutputParser parser;
	parser.Expect({"ExampleTest/First", "ExampleTest/Second"});

	const std::vector<TestOutcome>& outcomes = parser.Outcomes();
	CPPUNIT_ASSERT_EQUAL(size_t(2), outcomes.size());
	CPPUNIT_ASSERT_EQUAL(std::string("ExampleTest/First"), outcomes[0].name);
	CPPUNIT_ASSERT_EQUAL(TestStatus::Running, outcomes[0].status);
	CPPUNIT_ASSERT_EQUAL(TestStatus::Running, outcomes[1].status);
	CPPUNIT_ASSERT(!parser.Summary().seen);

	CPPUNIT_ASSERT(parser.AddLine("ExampleTest/Second: OK (5 us)"));
	CPPUNIT_ASSERT(parser.AddLine("ExampleTest/First: OK (9 us)"));
	CPPUNIT_ASSERT(parser.AddLine("Other/Unexpected: OK (1 us)"));

	CPPUNIT_ASSERT_EQUAL(size_t(3), outcomes.size());
	CPPUNIT_ASSERT_EQUAL(TestStatus::Passed, outcomes[0].status);
	CPPUNIT_ASSERT_EQUAL(int64_t(9), outcomes[0].microseconds);
	CPPUNIT_ASSERT_EQUAL(TestStatus::Passed, outcomes[1].status);
	CPPUNIT_ASSERT_EQUAL(int64_t(5), outcomes[1].microseconds);
	CPPUNIT_ASSERT_EQUAL(std::string("Other/Unexpected"), outcomes[2].name);
	CPPUNIT_ASSERT_EQUAL(TestStatus::Passed, outcomes[2].status);
}


void
TestOutputTest::TestParserReset()
{
	TestOutputParser parser;
	CPPUNIT_ASSERT(parser.AddLine("Suite/Bad: FAILED (40 us)"));
	CPPUNIT_ASSERT(parser.AddLine("Ran 1 tests, 0 passed, 1 failed, 0 errors"));
	CPPUNIT_ASSERT_EQUAL(size_t(1), parser.Outcomes().size());
	CPPUNIT_ASSERT(parser.Summary().seen);

	parser.Reset();
	CPPUNIT_ASSERT(parser.Outcomes().empty());
	CPPUNIT_ASSERT(!parser.Summary().seen);
	CPPUNIT_ASSERT_EQUAL(0, parser.Summary().ran);
	CPPUNIT_ASSERT_EQUAL(0, parser.Summary().failed);
	CPPUNIT_ASSERT(!parser.AddLine("  no outcome to attach to"));
}


void
TestOutputTest::TestParserProcessEnded()
{
	// A process that died at Crashes: no result for it, no summary.
	TestOutputParser crashed;
	crashed.Expect({"Demo/Passes", "Demo/Fails", "Demo/Crashes",
		"Demo/PassesToo"});
	AddLines(crashed, "Demo/Passes: OK (3 us)\n"
		"Demo/Fails: FAILED (4 us)\n"
		"  Demo.cpp:57: equality assertion failed\n");
	CPPUNIT_ASSERT_EQUAL(int32_t(2), crashed.ProcessEnded(false));
	const std::vector<TestOutcome>& outcomes = crashed.Outcomes();
	CPPUNIT_ASSERT_EQUAL(TestStatus::Passed, outcomes[0].status);
	CPPUNIT_ASSERT_EQUAL(TestStatus::Failed, outcomes[1].status);
	CPPUNIT_ASSERT_EQUAL(size_t(1), outcomes[1].failures.size());
	CPPUNIT_ASSERT_EQUAL(TestStatus::Error, outcomes[2].status);
	CPPUNIT_ASSERT(outcomes[2].failures.empty());
	CPPUNIT_ASSERT_EQUAL(TestStatus::NotRun, outcomes[3].status);
	CPPUNIT_ASSERT(crashed.Summary().seen);
	CPPUNIT_ASSERT_EQUAL(3, crashed.Summary().ran);
	CPPUNIT_ASSERT_EQUAL(1, crashed.Summary().passed);
	CPPUNIT_ASSERT_EQUAL(1, crashed.Summary().failed);
	CPPUNIT_ASSERT_EQUAL(1, crashed.Summary().errors);
	CPPUNIT_ASSERT(!crashed.AddLine("  no outcome to attach to"));

	// Stopped: what was not reported was not run.
	TestOutputParser stopped;
	stopped.Expect({"Hang/Passes", "Hang/HangsForever"});
	CPPUNIT_ASSERT(stopped.AddLine("Hang/Passes: OK (2 us)"));
	CPPUNIT_ASSERT_EQUAL(int32_t(-1), stopped.ProcessEnded(true));
	CPPUNIT_ASSERT_EQUAL(TestStatus::Passed, stopped.Outcomes()[0].status);
	CPPUNIT_ASSERT_EQUAL(TestStatus::NotRun, stopped.Outcomes()[1].status);
	CPPUNIT_ASSERT(!stopped.Summary().seen);

	// A complete run: nothing is left Running and the summary stays.
	TestOutputParser complete;
	complete.Expect({"Suite/A", "Suite/B"});
	AddLines(complete, "Suite/A: OK (1 us)\n"
		"Suite/B: FAILED (1 us)\n"
		"Ran 2 tests, 1 passed, 1 failed, 0 errors\n");
	CPPUNIT_ASSERT_EQUAL(int32_t(-1), complete.ProcessEnded(false));
	CPPUNIT_ASSERT_EQUAL(TestStatus::Passed, complete.Outcomes()[0].status);
	CPPUNIT_ASSERT_EQUAL(TestStatus::Failed, complete.Outcomes()[1].status);
	CPPUNIT_ASSERT_EQUAL(2, complete.Summary().ran);
	CPPUNIT_ASSERT_EQUAL(0, complete.Summary().errors);

	// A summary without every expected result (a name that is gone):
	// the rest were not run, nobody is blamed.
	TestOutputParser partial;
	partial.Expect({"Suite/A", "Suite/Gone"});
	AddLines(partial, "Suite/A: OK (1 us)\n"
		"Ran 1 tests, 1 passed, 0 failed, 0 errors\n");
	CPPUNIT_ASSERT_EQUAL(int32_t(-1), partial.ProcessEnded(false));
	CPPUNIT_ASSERT_EQUAL(TestStatus::NotRun, partial.Outcomes()[1].status);
	CPPUNIT_ASSERT_EQUAL(1, partial.Summary().ran);
}


void
TestOutputTest::TestCommands()
{
	Command list = TestListCommand("/boot/home/project",
		"objects.x86_64-cc13-debug/TestRunner");
	CPPUNIT_ASSERT_EQUAL(std::string("/boot/home/project"),
		list.workingDirectory);
	CPPUNIT_ASSERT(list.arguments == std::vector<std::string>(
		{"objects.x86_64-cc13-debug/TestRunner", "--list"}));

	Command all = TestRunCommand("/boot/home/project", "/tmp/TestRunner",
		{});
	CPPUNIT_ASSERT_EQUAL(std::string("/boot/home/project"),
		all.workingDirectory);
	CPPUNIT_ASSERT(all.arguments == std::vector<std::string>(
		{"/tmp/TestRunner"}));

	Command some = TestRunCommand("/boot/home/project", "/tmp/TestRunner",
		{"Kit/BLockerTest", "ExampleTest/Example"});
	CPPUNIT_ASSERT(some.arguments == std::vector<std::string>(
		{"/tmp/TestRunner", "Kit/BLockerTest", "ExampleTest/Example"}));
}


CppUnit::Test*
TestOutputTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("TestOutputTest");
	suite->addTest(new CppUnit::TestCaller<TestOutputTest>(
		"SplitTestNameWithoutSlash",
		&TestOutputTest::TestSplitTestNameWithoutSlash));
	suite->addTest(new CppUnit::TestCaller<TestOutputTest>(
		"SplitTestNameWithOneSlash",
		&TestOutputTest::TestSplitTestNameWithOneSlash));
	suite->addTest(new CppUnit::TestCaller<TestOutputTest>(
		"SplitTestNameWithTwoSlashes",
		&TestOutputTest::TestSplitTestNameWithTwoSlashes));
	suite->addTest(new CppUnit::TestCaller<TestOutputTest>(
		"ParseTestListSkipsBlankAndStrayLines",
		&TestOutputTest::TestParseTestListSkipsBlankAndStrayLines));
	suite->addTest(new CppUnit::TestCaller<TestOutputTest>("ParserFullRun",
		&TestOutputTest::TestParserFullRun));
	suite->addTest(new CppUnit::TestCaller<TestOutputTest>(
		"ParserAddLineReportsUnderstoodLines",
		&TestOutputTest::TestParserAddLineReportsUnderstoodLines));
	suite->addTest(new CppUnit::TestCaller<TestOutputTest>(
		"ParserExpectThenResults",
		&TestOutputTest::TestParserExpectThenResults));
	suite->addTest(new CppUnit::TestCaller<TestOutputTest>("ParserReset",
		&TestOutputTest::TestParserReset));
	suite->addTest(new CppUnit::TestCaller<TestOutputTest>(
		"ParserProcessEnded", &TestOutputTest::TestParserProcessEnded));
	suite->addTest(new CppUnit::TestCaller<TestOutputTest>("Commands",
		&TestOutputTest::TestCommands));
	return suite;
}
