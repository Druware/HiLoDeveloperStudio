/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "BreakpointTableTest.h"

#include <set>
#include <string>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "BreakpointTable.h"


using namespace HiLo;


typedef std::set<int32_t> Lines;


// The layout that showed the bug: an example project inside the directory
// of another project, both with a main.cpp.
static const char* const kRoot = "/boot/home/Sources/repos/HiLo";
static const char* const kHiLoProject
	= "/boot/home/Sources/repos/HiLo/HiLo.hiloproj";
static const char* const kHelloProject
	= "/boot/home/Sources/repos/HiLo/examples/HelloHaiku/"
		"HelloHaiku.hiloproj";
static const char* const kAppMain
	= "/boot/home/Sources/repos/HiLo/src/app/main.cpp";
static const char* const kHelloMain
	= "/boot/home/Sources/repos/HiLo/examples/HelloHaiku/main.cpp";


// One "project|path:line" line per breakpoint, so that a failure shows the
// whole list.
static std::string
Describe(const std::vector<SourceBreakpoint>& breakpoints)
{
	std::string text;
	for (const SourceBreakpoint& breakpoint : breakpoints) {
		text += breakpoint.project + "|" + breakpoint.path + ":"
			+ std::to_string(breakpoint.line) + "\n";
	}
	return text;
}


static SourceBreakpoint
Breakpoint(const std::string& project, const std::string& path,
	int32_t line)
{
	SourceBreakpoint breakpoint;
	breakpoint.project = project;
	breakpoint.path = path;
	breakpoint.line = line;
	return breakpoint;
}


BreakpointTableTest::BreakpointTableTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
BreakpointTableTest::TestToggle()
{
	BreakpointTable table;
	table.SetProject(kHiLoProject);
	CPPUNIT_ASSERT(table.Toggle(kAppMain, 31));
	CPPUNIT_ASSERT(table.Toggle(kAppMain, 8));
	CPPUNIT_ASSERT(Lines({ 8, 31 }) == table.LinesFor(kAppMain));

	CPPUNIT_ASSERT(!table.Toggle(kAppMain, 31));
	CPPUNIT_ASSERT(Lines({ 8 }) == table.LinesFor(kAppMain));
	CPPUNIT_ASSERT(!table.Toggle(kAppMain, 8));
	CPPUNIT_ASSERT(table.LinesFor(kAppMain).empty());
	// Nothing is left behind for an empty file or project.
	CPPUNIT_ASSERT_EQUAL(std::string(), Describe(table.Stored()));
}


// A breakpoint belongs to the project that was open when it was set: a
// session of the other project neither sees nor sends it.
void
BreakpointTableTest::TestKeyedByProject()
{
	BreakpointTable table;
	table.SetProject(kHiLoProject);
	table.Set(kAppMain, 31);
	table.Set(kHelloMain, 2);

	table.SetProject(kHelloProject);
	CPPUNIT_ASSERT_EQUAL(std::string(kHelloProject), table.Project());
	CPPUNIT_ASSERT(table.LinesFor(kAppMain).empty());
	CPPUNIT_ASSERT(table.LinesFor(kHelloMain).empty());
	CPPUNIT_ASSERT_EQUAL(std::string(), Describe(table.All()));
	CPPUNIT_ASSERT(table.Toggle(kHelloMain, 23));
	CPPUNIT_ASSERT_EQUAL(std::string(kHelloProject) + "|" + kHelloMain
		+ ":23\n", Describe(table.All()));

	table.SetProject(kHiLoProject);
	CPPUNIT_ASSERT(Lines({ 2 }) == table.LinesFor(kHelloMain));
	// Sorted by path, then line.
	table.Set(kAppMain, 4);
	CPPUNIT_ASSERT_EQUAL(
		std::string(kHiLoProject) + "|" + kHelloMain + ":2\n"
			+ kHiLoProject + "|" + kAppMain + ":4\n"
			+ kHiLoProject + "|" + kAppMain + ":31\n",
		Describe(table.All()));
}


// Without an open project the table works on its own "" key, which no
// project's session reads.
void
BreakpointTableTest::TestNoProject()
{
	BreakpointTable table;
	CPPUNIT_ASSERT_EQUAL(std::string(), table.Project());
	table.Set(kAppMain, 5);
	CPPUNIT_ASSERT_EQUAL("|" + std::string(kAppMain) + ":5\n",
		Describe(table.All()));

	table.SetProject(kHiLoProject);
	CPPUNIT_ASSERT(table.LinesFor(kAppMain).empty());
	table.Set(kAppMain, 6);

	table.SetProject("");
	CPPUNIT_ASSERT(Lines({ 5 }) == table.LinesFor(kAppMain));
}


void
BreakpointTableTest::TestSetLinesAndRemove()
{
	BreakpointTable table;
	table.SetProject(kHelloProject);
	table.SetLines(kHelloMain, Lines({ 3, 9 }));
	CPPUNIT_ASSERT(Lines({ 3, 9 }) == table.LinesFor(kHelloMain));
	table.SetLines(kHelloMain, Lines({ 4, 10 }));
	CPPUNIT_ASSERT(Lines({ 4, 10 }) == table.LinesFor(kHelloMain));

	table.Remove(kHelloMain, 7);
	table.Remove(kAppMain, 4);
	CPPUNIT_ASSERT(Lines({ 4, 10 }) == table.LinesFor(kHelloMain));
	table.Remove(kHelloMain, 4);
	CPPUNIT_ASSERT(Lines({ 10 }) == table.LinesFor(kHelloMain));

	table.SetLines(kHelloMain, Lines());
	CPPUNIT_ASSERT(table.LinesFor(kHelloMain).empty());
	CPPUNIT_ASSERT_EQUAL(std::string(), Describe(table.Stored()));

	// Empty lines for a project that has none change nothing.
	table.SetProject(kHiLoProject);
	table.SetLines(kAppMain, Lines());
	CPPUNIT_ASSERT_EQUAL(std::string(), Describe(table.Stored()));
}


void
BreakpointTableTest::TestClearOnlyOpenProject()
{
	BreakpointTable table;
	table.SetProject(kHiLoProject);
	table.Set(kAppMain, 31);
	table.SetProject(kHelloProject);
	table.Set(kHelloMain, 23);

	table.Clear();
	CPPUNIT_ASSERT_EQUAL(std::string(), Describe(table.All()));
	CPPUNIT_ASSERT_EQUAL(std::string(kHiLoProject) + "|" + kAppMain
		+ ":31\n", Describe(table.Stored()));
}


// Loading adds to each breakpoint's own project; saving reads them all.
void
BreakpointTableTest::TestAddAndStored()
{
	BreakpointTable table;
	table.SetProject(kHelloProject);
	table.Add(Breakpoint(kHelloProject, kHelloMain, 23));
	table.Add(Breakpoint(kHiLoProject, kAppMain, 31));
	table.Add(Breakpoint("", kAppMain, 12));
	table.Add(Breakpoint(kHiLoProject, kAppMain, 0));
	table.Add(Breakpoint(kHiLoProject, kAppMain, -3));

	CPPUNIT_ASSERT(Lines({ 23 }) == table.LinesFor(kHelloMain));
	CPPUNIT_ASSERT(table.LinesFor(kAppMain).empty());
	CPPUNIT_ASSERT_EQUAL(
		"|" + std::string(kAppMain) + ":12\n"
			+ kHiLoProject + "|" + kAppMain + ":31\n"
			+ kHelloProject + "|" + kHelloMain + ":23\n",
		Describe(table.Stored()));
}


void
BreakpointTableTest::TestDisplayPathInside()
{
	CPPUNIT_ASSERT_EQUAL(std::string("src/app/main.cpp"),
		BreakpointDisplayPath(kAppMain, kRoot));
	// A file of a nested project keeps the part below the open project.
	CPPUNIT_ASSERT_EQUAL(std::string("examples/HelloHaiku/main.cpp"),
		BreakpointDisplayPath(kHelloMain, kRoot));
	CPPUNIT_ASSERT_EQUAL(std::string("main.cpp"),
		BreakpointDisplayPath(kHelloMain,
			"/boot/home/Sources/repos/HiLo/examples/HelloHaiku"));
}


void
BreakpointTableTest::TestDisplayPathOutside()
{
	CPPUNIT_ASSERT_EQUAL(std::string("/boot/home/Desktop/App.cpp"),
		BreakpointDisplayPath("/boot/home/Desktop/App.cpp", kRoot));
	// Only a whole directory name counts as inside.
	CPPUNIT_ASSERT_EQUAL(std::string("/boot/home/Sources/repos/HiLo2/"
			"App.cpp"),
		BreakpointDisplayPath("/boot/home/Sources/repos/HiLo2/App.cpp",
			kRoot));
	// The directory itself is no file inside it.
	CPPUNIT_ASSERT_EQUAL(std::string(kRoot) + "/",
		BreakpointDisplayPath(std::string(kRoot) + "/", kRoot));
	CPPUNIT_ASSERT_EQUAL(std::string(kRoot),
		BreakpointDisplayPath(kRoot, kRoot));
}


void
BreakpointTableTest::TestConditions()
{
	BreakpointTable table;
	table.SetProject(kHiLoProject);
	// Only a breakpoint can have a condition.
	CPPUNIT_ASSERT(!table.SetCondition(kAppMain, 8, "argc > 1"));
	CPPUNIT_ASSERT(table.LinesFor(kAppMain).empty());

	table.Set(kAppMain, 8);
	CPPUNIT_ASSERT(table.ConditionFor(kAppMain, 8).empty());
	CPPUNIT_ASSERT(table.SetCondition(kAppMain, 8, "  argc > 1\n"));
	CPPUNIT_ASSERT_EQUAL(std::string("argc > 1"),
		table.ConditionFor(kAppMain, 8));
	// Setting the breakpoint again keeps its condition.
	table.Set(kAppMain, 8);
	CPPUNIT_ASSERT_EQUAL(std::string("argc > 1"),
		table.ConditionFor(kAppMain, 8));

	const std::vector<SourceBreakpoint> all = table.All();
	CPPUNIT_ASSERT_EQUAL(size_t(1), all.size());
	CPPUNIT_ASSERT_EQUAL(std::string("argc > 1"), all[0].condition);

	// Stored and added back, as the settings do.
	BreakpointTable copy;
	for (const SourceBreakpoint& breakpoint : table.Stored())
		copy.Add(breakpoint);
	copy.SetProject(kHiLoProject);
	CPPUNIT_ASSERT_EQUAL(std::string("argc > 1"),
		copy.ConditionFor(kAppMain, 8));

	// An empty condition stops always again; removing forgets it.
	CPPUNIT_ASSERT(table.SetCondition(kAppMain, 8, ""));
	CPPUNIT_ASSERT(table.ConditionFor(kAppMain, 8).empty());
	table.SetCondition(kAppMain, 8, "argc > 1");
	table.Remove(kAppMain, 8);
	table.Set(kAppMain, 8);
	CPPUNIT_ASSERT(table.ConditionFor(kAppMain, 8).empty());
}


// Edits move conditions with their lines; SetLines() keeps those of the
// lines that stay.
void
BreakpointTableTest::TestConditionsFollowLines()
{
	BreakpointTable table;
	table.SetProject(kHiLoProject);
	table.SetLines(kAppMain, Lines({ 3, 10, 20 }));
	table.SetCondition(kAppMain, 10, "i == 4");
	table.SetCondition(kAppMain, 20, "done");

	// Two lines inserted in line 5 (0-based 4).
	table.MoveLines(kAppMain, 4, 2);
	CPPUNIT_ASSERT(Lines({ 3, 12, 22 }) == table.LinesFor(kAppMain));
	CPPUNIT_ASSERT_EQUAL(std::string("i == 4"),
		table.ConditionFor(kAppMain, 12));
	CPPUNIT_ASSERT(table.ConditionFor(kAppMain, 10).empty());

	// Lines 11 to 13 (0-based 10 to 12) joined to line 11: 12 is gone.
	table.MoveLines(kAppMain, 10, -2);
	CPPUNIT_ASSERT(Lines({ 3, 20 }) == table.LinesFor(kAppMain));
	CPPUNIT_ASSERT_EQUAL(std::string("done"),
		table.ConditionFor(kAppMain, 20));

	table.SetLines(kAppMain, Lines({ 20, 30 }));
	CPPUNIT_ASSERT_EQUAL(std::string("done"),
		table.ConditionFor(kAppMain, 20));
	CPPUNIT_ASSERT(table.ConditionFor(kAppMain, 30).empty());

	// Another file and no breakpoints at all are left alone.
	table.MoveLines(kHelloMain, 0, 5);
	CPPUNIT_ASSERT(table.LinesFor(kHelloMain).empty());
	CPPUNIT_ASSERT(Lines({ 20, 30 }) == table.LinesFor(kAppMain));
}


// The rule SourceTextView moves its marks by.
void
BreakpointTableTest::TestMovedLineRule()
{
	int32_t moved;
	// At or before the edited line nothing moves.
	CPPUNIT_ASSERT(MovedBreakpointLine(5, 4, 3, moved));
	CPPUNIT_ASSERT_EQUAL((int32_t)5, moved);
	CPPUNIT_ASSERT(MovedBreakpointLine(5, 4, -3, moved));
	CPPUNIT_ASSERT_EQUAL((int32_t)5, moved);
	// After it, lines move by the delta.
	CPPUNIT_ASSERT(MovedBreakpointLine(6, 4, 3, moved));
	CPPUNIT_ASSERT_EQUAL((int32_t)9, moved);
	// Removed lines take their breakpoints along.
	CPPUNIT_ASSERT(!MovedBreakpointLine(6, 4, -2, moved));
	CPPUNIT_ASSERT(!MovedBreakpointLine(7, 4, -2, moved));
	CPPUNIT_ASSERT(MovedBreakpointLine(8, 4, -2, moved));
	CPPUNIT_ASSERT_EQUAL((int32_t)6, moved);
}


void
BreakpointTableTest::TestTidyCondition()
{
	CPPUNIT_ASSERT_EQUAL(std::string("a > 1 && b"),
		TidyBreakpointCondition("\t a > 1\n&& b \r\n"));
	CPPUNIT_ASSERT_EQUAL(std::string(), TidyBreakpointCondition(" \n\t"));
	CPPUNIT_ASSERT_EQUAL(std::string("s == \"x  y\""),
		TidyBreakpointCondition("s == \"x  y\""));
}


void
BreakpointTableTest::TestDisplayPathDirectoryForms()
{
	CPPUNIT_ASSERT_EQUAL(std::string("src/app/main.cpp"),
		BreakpointDisplayPath(kAppMain, std::string(kRoot) + "/"));
	CPPUNIT_ASSERT_EQUAL(std::string("boot/home/x.cpp"),
		BreakpointDisplayPath("/boot/home/x.cpp", "/"));
	CPPUNIT_ASSERT_EQUAL(std::string(kAppMain),
		BreakpointDisplayPath(kAppMain, ""));
}


CppUnit::Test*
BreakpointTableTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("BreakpointTableTest");
	suite->addTest(new CppUnit::TestCaller<BreakpointTableTest>("Toggle",
		&BreakpointTableTest::TestToggle));
	suite->addTest(new CppUnit::TestCaller<BreakpointTableTest>(
		"KeyedByProject", &BreakpointTableTest::TestKeyedByProject));
	suite->addTest(new CppUnit::TestCaller<BreakpointTableTest>("NoProject",
		&BreakpointTableTest::TestNoProject));
	suite->addTest(new CppUnit::TestCaller<BreakpointTableTest>(
		"SetLinesAndRemove", &BreakpointTableTest::TestSetLinesAndRemove));
	suite->addTest(new CppUnit::TestCaller<BreakpointTableTest>(
		"ClearOnlyOpenProject",
		&BreakpointTableTest::TestClearOnlyOpenProject));
	suite->addTest(new CppUnit::TestCaller<BreakpointTableTest>(
		"AddAndStored", &BreakpointTableTest::TestAddAndStored));
	suite->addTest(new CppUnit::TestCaller<BreakpointTableTest>(
		"Conditions", &BreakpointTableTest::TestConditions));
	suite->addTest(new CppUnit::TestCaller<BreakpointTableTest>(
		"ConditionsFollowLines",
		&BreakpointTableTest::TestConditionsFollowLines));
	suite->addTest(new CppUnit::TestCaller<BreakpointTableTest>(
		"MovedLineRule", &BreakpointTableTest::TestMovedLineRule));
	suite->addTest(new CppUnit::TestCaller<BreakpointTableTest>(
		"TidyCondition", &BreakpointTableTest::TestTidyCondition));
	suite->addTest(new CppUnit::TestCaller<BreakpointTableTest>(
		"DisplayPathInside", &BreakpointTableTest::TestDisplayPathInside));
	suite->addTest(new CppUnit::TestCaller<BreakpointTableTest>(
		"DisplayPathOutside", &BreakpointTableTest::TestDisplayPathOutside));
	suite->addTest(new CppUnit::TestCaller<BreakpointTableTest>(
		"DisplayPathDirectoryForms",
		&BreakpointTableTest::TestDisplayPathDirectoryForms));
	return suite;
}
