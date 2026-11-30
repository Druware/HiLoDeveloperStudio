// Derived from PatchWork (Druware), tests/DiffModelTest.cpp at commit
// 841cef5, which is MIT; see third_party/patchwork/PROVENANCE.md. Its
// assert() checks became CppUnit assertions and its temporary directory
// one below the test scratch directory; the checks are PatchWork's.


#include "DiffModelTest.h"

#include <fstream>
#include <string>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "DiffModel.h"
#include "TestUtilities.h"


using namespace HiLoTest;


DiffModelTest::DiffModelTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


static bool
Same(const Hunk& hunk, int leftStart, int leftCount, int rightStart,
	int rightCount)
{
	return hunk.leftStart == leftStart && hunk.leftCount == leftCount
		&& hunk.rightStart == rightStart && hunk.rightCount == rightCount
		&& hunk.choice == kChooseRight;
}


void
DiffModelTest::TestParser()
{
	std::vector<Hunk> hunks;

	CPPUNIT_ASSERT(ParseNormalDiff("0a1,2\n> x\n> y\n", hunks));
	CPPUNIT_ASSERT(hunks.size() == 1 && Same(hunks[0], 0, 0, 0, 2));

	CPPUNIT_ASSERT(ParseNormalDiff("2,3d1\n< a\n< b\n", hunks));
	CPPUNIT_ASSERT(hunks.size() == 1 && Same(hunks[0], 1, 2, 1, 0));

	CPPUNIT_ASSERT(ParseNormalDiff("2c2,3\n< b\n---\n> B\n> C\n", hunks));
	CPPUNIT_ASSERT(hunks.size() == 1 && Same(hunks[0], 1, 1, 1, 2));

	// Content that looks like commands or separators is still content.
	CPPUNIT_ASSERT(ParseNormalDiff("1a2,3\n> 1c1\n> ---\n4c5\n< > x\n---\n> < y\n"
		"7d7\n< \n", hunks));
	CPPUNIT_ASSERT(hunks.size() == 3);
	CPPUNIT_ASSERT(Same(hunks[0], 1, 0, 1, 2));
	CPPUNIT_ASSERT(Same(hunks[1], 3, 1, 4, 1));
	CPPUNIT_ASSERT(Same(hunks[2], 6, 1, 7, 0));

	// A bare "<" is an empty line under --suppress-blank-empty.
	CPPUNIT_ASSERT(ParseNormalDiff("1d0\n<\n", hunks));
	CPPUNIT_ASSERT(hunks.size() == 1 && Same(hunks[0], 0, 1, 0, 0));

	CPPUNIT_ASSERT(ParseNormalDiff("2c2\n< b\n\\ No newline at end of file\n---\n> b\n",
		hunks));
	CPPUNIT_ASSERT(hunks.size() == 1 && Same(hunks[0], 1, 1, 1, 1));
	CPPUNIT_ASSERT(ParseNormalDiff("2c2\n< b\n---\n> b\n\\ No newline at end of file\n",
		hunks));
	CPPUNIT_ASSERT(hunks.size() == 1 && Same(hunks[0], 1, 1, 1, 1));

	CPPUNIT_ASSERT(ParseNormalDiff("", hunks) && hunks.empty());

	// Malformed: unknown command, wrong counts, missing "---", stray text.
	CPPUNIT_ASSERT(!ParseNormalDiff("2x3\n< a\n---\n> b\n", hunks));
	CPPUNIT_ASSERT(!ParseNormalDiff("1c1\n< a\n---\n", hunks));
	CPPUNIT_ASSERT(!ParseNormalDiff("1,2c1\n< a\n---\n> b\n", hunks));
	CPPUNIT_ASSERT(!ParseNormalDiff("1c1\n< a\n> b\n", hunks));
	CPPUNIT_ASSERT(!ParseNormalDiff("1a1\n< a\n", hunks));
	CPPUNIT_ASSERT(!ParseNormalDiff("> a\n", hunks));
	CPPUNIT_ASSERT(!ParseNormalDiff("1a2\n> a", hunks));
	CPPUNIT_ASSERT(!ParseNormalDiff("3,2d1\n", hunks));
	CPPUNIT_ASSERT(!ParseNormalDiff("Binary files a and b differ\n", hunks));
}


static Comparison
Make(const std::string& left, const std::string& right, Hunk hunk)
{
	Comparison comparison;
	comparison.left = SplitLines(left);
	comparison.right = SplitLines(right);
	comparison.hunks.push_back(hunk);
	return comparison;
}


static std::string
Merge(Comparison comparison, Choice choice)
{
	for (Hunk& hunk : comparison.hunks)
		hunk.choice = choice;
	return BuildMerge(comparison);
}


void
DiffModelTest::TestMerge()
{
	CPPUNIT_ASSERT(SplitLines("").empty());
	CPPUNIT_ASSERT(SplitLines("a").size() == 1);
	CPPUNIT_ASSERT(SplitLines("a\n\nb").size() == 3);

	Comparison change = Make("a\nb\nc\n", "a\nB\nc\n", { 1, 1, 1, 1,
		kChooseRight });
	CPPUNIT_ASSERT(Merge(change, kChooseLeft) == "a\nb\nc\n");
	CPPUNIT_ASSERT(Merge(change, kChooseRight) == "a\nB\nc\n");
	CPPUNIT_ASSERT(Merge(change, kChooseBothLeftFirst) == "a\nb\nB\nc\n");
	CPPUNIT_ASSERT(Merge(change, kChooseBothRightFirst) == "a\nB\nb\nc\n");
	CPPUNIT_ASSERT(Merge(change, kChooseNeither) == "a\nc\n");

	std::vector<int> lines;
	BuildMerge(change, &lines);
	CPPUNIT_ASSERT(lines.size() == 1 && lines[0] == 1);

	// A line missing its '\n' gets one only when something follows it.
	Comparison tail = Make("a\nb", "a\nc\n", { 1, 1, 1, 1, kChooseRight });
	CPPUNIT_ASSERT(Merge(tail, kChooseLeft) == "a\nb");
	CPPUNIT_ASSERT(Merge(tail, kChooseBothLeftFirst) == "a\nb\nc\n");
	CPPUNIT_ASSERT(Merge(tail, kChooseBothRightFirst) == "a\nc\nb");
	CPPUNIT_ASSERT(Merge(tail, kChooseNeither) == "a\n");

	// Insertion and deletion hunks.
	Comparison add = Make("a\n", "a\nx\ny\n", { 1, 0, 1, 2, kChooseRight });
	CPPUNIT_ASSERT(Merge(add, kChooseLeft) == "a\n");
	CPPUNIT_ASSERT(Merge(add, kChooseBothRightFirst) == "a\nx\ny\n");
	Comparison remove = Make("a\nb\n", "b\n", { 0, 1, 0, 0, kChooseRight });
	CPPUNIT_ASSERT(Merge(remove, kChooseRight) == "b\n");
	CPPUNIT_ASSERT(Merge(remove, kChooseBothLeftFirst) == "a\nb\n");
}


void
DiffModelTest::TestMapLine()
{
	// left: 0 1 [2 3] 4 ; right: 0 1 [2 3 4 5] 6 ; then right inserts at 7.
	std::vector<Hunk> hunks = { { 2, 2, 2, 4, kChooseRight },
		{ 5, 0, 7, 3, kChooseRight } };
	CPPUNIT_ASSERT(MapLine(hunks, 1, true) == 1);
	CPPUNIT_ASSERT(MapLine(hunks, 3, true) == 4);
	CPPUNIT_ASSERT(MapLine(hunks, 4, true) == 6);
	CPPUNIT_ASSERT(MapLine(hunks, 5, true) == 10);
	CPPUNIT_ASSERT(MapLine(hunks, 6, true) == 11);
	CPPUNIT_ASSERT(MapLine(hunks, 6, false) == 4);
	CPPUNIT_ASSERT(MapLine(hunks, 8, false) == 5);
	CPPUNIT_ASSERT(MapLine(hunks, 11, false) == 6);
	CPPUNIT_ASSERT(MapLine({}, 7.5, true) == 7.5);
}


static void
WriteFile(const std::string& path, const std::string& text)
{
	std::ofstream(path, std::ios::binary) << text;
}


void
DiffModelTest::TestRoundTrips()
{
	const std::string dir = FreshDirectory("DiffModelTest");
	CPPUNIT_ASSERT(!dir.empty());
	const char* cases[][2] = {
		{ "", "one\ntwo\n" },
		{ "one\ntwo\n", "" },
		{ "a\nb", "a\nb\n" },
		{ "a\nb\n", "a\nb" },
		{ "a\nb", "a\nc" },
		{ "x\r\ny\r\nz\r\n", "x\r\nY\r\nz\r\nw\r\n" },
		{ "< a\n> b\n---\n1c1\n\\ x\n", "> a\n< b\n---\n---\n2d1\n" },
		{ "1\n2\n3\n4\n5\n6\n7\n8\n9\n", "0\n1\n2\nthree\n4\n6\n7\n8\n9\nten" },
		{ "\n\n\n", "\n\nx\n\n" },
	};
	std::string left = dir + "/-left file.txt";	// "--" keeps "-" an operand
	std::string right = dir + "/right's file.txt";
	for (const auto& texts : cases) {
		WriteFile(left, texts[0]);
		WriteFile(right, texts[1]);
		Comparison comparison;
		std::string error;
		int status = CompareFiles(left.c_str(), right.c_str(), comparison,
			error);
		CPPUNIT_ASSERT_EQUAL_MESSAGE(error, 1, status);
		CPPUNIT_ASSERT(!comparison.hunks.empty());
		CPPUNIT_ASSERT(Merge(comparison, kChooseLeft) == texts[0]);
		CPPUNIT_ASSERT(Merge(comparison, kChooseRight) == texts[1]);
	}

	Comparison comparison;
	std::string error;
	WriteFile(left, "same\n");
	WriteFile(right, "same\n");
	CPPUNIT_ASSERT(CompareFiles(left.c_str(), right.c_str(), comparison, error) == 0);

	WriteFile(left, std::string("bin\0ary\n", 8));
	WriteFile(right, std::string("bin\0ARY\n", 8));
	error.clear();
	CPPUNIT_ASSERT(CompareFiles(left.c_str(), right.c_str(), comparison, error) == 2);
	CPPUNIT_ASSERT(error.find("differ") != std::string::npos);

	error.clear();
	CPPUNIT_ASSERT(CompareFiles((dir + "/missing").c_str(), right.c_str(), comparison,
		error) == 2);
	CPPUNIT_ASSERT(error.find("missing") != std::string::npos);
	error.clear();
	CPPUNIT_ASSERT(CompareFiles(dir.c_str(), right.c_str(), comparison, error) == 2);
	CPPUNIT_ASSERT(error.find("not a regular file") != std::string::npos);
}


CppUnit::Test*
DiffModelTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("DiffModelTest");
	suite->addTest(new CppUnit::TestCaller<DiffModelTest>("Parser",
		&DiffModelTest::TestParser));
	suite->addTest(new CppUnit::TestCaller<DiffModelTest>("Merge",
		&DiffModelTest::TestMerge));
	suite->addTest(new CppUnit::TestCaller<DiffModelTest>("MapLine",
		&DiffModelTest::TestMapLine));
	suite->addTest(new CppUnit::TestCaller<DiffModelTest>("RoundTrips",
		&DiffModelTest::TestRoundTrips));
	return suite;
}
