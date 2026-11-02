/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include <string>
#include <vector>

#include "TestHarness.h"
#include "TestOutput.h"


using namespace HaikuCode;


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


TEST(SplitTestNameWithoutSlash)
{
	std::vector<std::string> path = {"stale"};
	std::string name;
	SplitTestName("Example", path, name);
	EXPECT_TRUE(path.empty());
	EXPECT_EQ(name, "Example");
}


TEST(SplitTestNameWithOneSlash)
{
	std::vector<std::string> path;
	std::string name;
	SplitTestName("ExampleTest/Example", path, name);
	EXPECT_TRUE(path == std::vector<std::string>({"ExampleTest"}));
	EXPECT_EQ(name, "Example");
}


TEST(SplitTestNameWithTwoSlashes)
{
	std::vector<std::string> path;
	std::string name;
	SplitTestName("Kit/BLockerTest/Lock", path, name);
	EXPECT_TRUE(path == std::vector<std::string>({"Kit", "BLockerTest"}));
	EXPECT_EQ(name, "Lock");
}


TEST(ParseTestListSkipsBlankAndStrayLines)
{
	std::string output = std::string()
		+ "ExampleTest/Example\n"
		+ "\n"
		+ "Kit/BLockerTest/Lock\r\n"
		+ "No such test: Missing\n"
		+ "  indented noise\n"
		+ "Kit/BLockerTest/Unlock";

	EXPECT_TRUE(ParseTestList(output) == std::vector<std::string>(
		{"ExampleTest/Example", "Kit/BLockerTest/Lock",
			"Kit/BLockerTest/Unlock"}));
	EXPECT_TRUE(ParseTestList("").empty());
}


TEST(TestOutputParserFullRun)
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
	EXPECT_EQ(outcomes.size(), 3u);
	if (outcomes.size() != 3)
		return;

	EXPECT_EQ(outcomes[0].name, "Kit/BLockerTest/Lock");
	EXPECT_EQ(outcomes[0].status, TestStatus::Passed);
	EXPECT_EQ(outcomes[0].microseconds, 120);
	EXPECT_TRUE(outcomes[0].failures.empty());

	EXPECT_EQ(outcomes[1].name, "Kit/BLockerTest/Unlock");
	EXPECT_EQ(outcomes[1].status, TestStatus::Failed);
	EXPECT_EQ(outcomes[1].microseconds, 3500);
	EXPECT_EQ(outcomes[1].failures.size(), 2u);
	if (outcomes[1].failures.size() == 2) {
		const TestFailure& located = outcomes[1].failures[0];
		EXPECT_EQ(located.file, "tests/BLockerTest.cpp");
		EXPECT_EQ(located.line, 42);
		EXPECT_EQ(located.message, "assertion failed");

		const TestFailure& unlocated = outcomes[1].failures[1];
		EXPECT_EQ(unlocated.file, "");
		EXPECT_EQ(unlocated.line, 0);
		EXPECT_EQ(unlocated.message, "- Expression: locker.IsLocked()");
	}

	EXPECT_EQ(outcomes[2].name, "Kit/BLockerTest/Count");
	EXPECT_EQ(outcomes[2].status, TestStatus::Error);
	EXPECT_EQ(outcomes[2].microseconds, 7);
	EXPECT_EQ(outcomes[2].failures.size(), 1u);
	if (outcomes[2].failures.size() == 1) {
		EXPECT_EQ(outcomes[2].failures[0].file, "");
		EXPECT_EQ(outcomes[2].failures[0].message,
			"uncaught exception of type std::bad_alloc");
	}

	const TestSummary& summary = parser.Summary();
	EXPECT_TRUE(summary.seen);
	EXPECT_EQ(summary.ran, 3);
	EXPECT_EQ(summary.passed, 1);
	EXPECT_EQ(summary.failed, 1);
	EXPECT_EQ(summary.errors, 1);
}


TEST(TestOutputParserAddLineReportsUnderstoodLines)
{
	TestOutputParser parser;
	EXPECT_FALSE(parser.AddLine("program output"));
	EXPECT_FALSE(parser.AddLine(""));
	EXPECT_FALSE(parser.AddLine("  detail before any failure"));
	EXPECT_FALSE(parser.AddLine("Suite/Test: OK (12 ms)"));
	EXPECT_FALSE(parser.AddLine("Suite/Test: PASSED (12 us)"));
	EXPECT_FALSE(parser.AddLine("Ran 3 tests"));

	EXPECT_TRUE(parser.AddLine("Suite/Good: OK (12 us)"));
	EXPECT_FALSE(parser.AddLine("  detail after a passing test"));
	EXPECT_TRUE(parser.AddLine("Suite/Bad: FAILED (40 us)\r"));
	EXPECT_TRUE(parser.AddLine("  Bad.cpp:7: expected 1"));
	EXPECT_FALSE(parser.AddLine("noise"));
	EXPECT_TRUE(parser.AddLine("  still a detail of Suite/Bad"));
	EXPECT_TRUE(parser.AddLine("Ran 2 tests, 1 passed, 1 failed, 0 errors"));
	EXPECT_FALSE(parser.AddLine("  detail after the summary"));

	EXPECT_EQ(parser.Outcomes().size(), 2u);
	if (parser.Outcomes().size() == 2)
		EXPECT_EQ(parser.Outcomes()[1].failures.size(), 2u);
}


TEST(TestOutputParserExpectThenResults)
{
	TestOutputParser parser;
	parser.Expect({"ExampleTest/First", "ExampleTest/Second"});

	const std::vector<TestOutcome>& outcomes = parser.Outcomes();
	EXPECT_EQ(outcomes.size(), 2u);
	if (outcomes.size() != 2)
		return;
	EXPECT_EQ(outcomes[0].name, "ExampleTest/First");
	EXPECT_EQ(outcomes[0].status, TestStatus::Running);
	EXPECT_EQ(outcomes[1].status, TestStatus::Running);
	EXPECT_FALSE(parser.Summary().seen);

	EXPECT_TRUE(parser.AddLine("ExampleTest/Second: OK (5 us)"));
	EXPECT_TRUE(parser.AddLine("ExampleTest/First: OK (9 us)"));
	EXPECT_TRUE(parser.AddLine("Other/Unexpected: OK (1 us)"));

	EXPECT_EQ(outcomes.size(), 3u);
	if (outcomes.size() != 3)
		return;
	EXPECT_EQ(outcomes[0].status, TestStatus::Passed);
	EXPECT_EQ(outcomes[0].microseconds, 9);
	EXPECT_EQ(outcomes[1].status, TestStatus::Passed);
	EXPECT_EQ(outcomes[1].microseconds, 5);
	EXPECT_EQ(outcomes[2].name, "Other/Unexpected");
	EXPECT_EQ(outcomes[2].status, TestStatus::Passed);
}


TEST(TestOutputParserReset)
{
	TestOutputParser parser;
	EXPECT_TRUE(parser.AddLine("Suite/Bad: FAILED (40 us)"));
	EXPECT_TRUE(parser.AddLine("Ran 1 tests, 0 passed, 1 failed, 0 errors"));
	EXPECT_EQ(parser.Outcomes().size(), 1u);
	EXPECT_TRUE(parser.Summary().seen);

	parser.Reset();
	EXPECT_TRUE(parser.Outcomes().empty());
	EXPECT_FALSE(parser.Summary().seen);
	EXPECT_EQ(parser.Summary().ran, 0);
	EXPECT_EQ(parser.Summary().failed, 0);
	EXPECT_FALSE(parser.AddLine("  no outcome to attach to"));
}


TEST(TestOutputCommands)
{
	Command list = TestListCommand("/boot/home/project",
		"objects.x86_64-cc13-debug/TestRunner");
	EXPECT_EQ(list.workingDirectory, "/boot/home/project");
	EXPECT_TRUE(list.arguments == std::vector<std::string>(
		{"objects.x86_64-cc13-debug/TestRunner", "--list"}));

	Command all = TestRunCommand("/boot/home/project", "/tmp/TestRunner",
		{});
	EXPECT_EQ(all.workingDirectory, "/boot/home/project");
	EXPECT_TRUE(all.arguments == std::vector<std::string>(
		{"/tmp/TestRunner"}));

	Command some = TestRunCommand("/boot/home/project", "/tmp/TestRunner",
		{"Kit/BLockerTest", "ExampleTest/Example"});
	EXPECT_TRUE(some.arguments == std::vector<std::string>(
		{"/tmp/TestRunner", "Kit/BLockerTest", "ExampleTest/Example"}));
}
