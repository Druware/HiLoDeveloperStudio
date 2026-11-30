// Derived from PatchWork (Druware), tests/RunProcessTest.cpp at commit
// 841cef5, which is MIT; see third_party/patchwork/PROVENANCE.md. Its
// CPPUNIT_ASSERT() checks became CppUnit assertions and its temporary directory
// one below the test scratch directory; the checks are PatchWork's.


#include "RunProcessTest.h"

#include <fstream>
#include <sstream>
#include <string>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "RunProcess.h"
#include "TestUtilities.h"


using namespace HiLoTest;


static void
WriteFile(const std::string& path, const std::string& text)
{
	std::ofstream(path) << text;
}


static std::string
ReadFile(const std::string& path)
{
	std::stringstream stream;
	stream << std::ifstream(path).rdbuf();
	return stream.str();
}


RunProcessTest::RunProcessTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
RunProcessTest::TestRunsDiffAndPatch()
{
	const std::string dir = FreshDirectory("RunProcessTest");
	CPPUNIT_ASSERT(!dir.empty());
	// Spaces, quotes and a "$" would break a shell; execvp passes them as-is.
	std::string original = dir + "/it's \"original\" $HOME.txt";
	std::string modified = dir + "/modified copy.txt";
	std::string patch = dir + "/change.patch";
	WriteFile(original, "one\ntwo\nthree\n");
	WriteFile(modified, "one\n2\nthree\nfour\n");

	std::string out, err;
	const char* same[] = { "diff", "-u", original.c_str(), original.c_str(),
		NULL };
	CPPUNIT_ASSERT(RunProcess(same, out, err) == 0);
	CPPUNIT_ASSERT(out.empty());

	const char* differ[] = { "diff", "-u", original.c_str(), modified.c_str(),
		NULL };
	CPPUNIT_ASSERT(RunProcess(differ, out, err) == 1);
	CPPUNIT_ASSERT(out.find("-two\n+2\n") != std::string::npos);
	CPPUNIT_ASSERT(out.find("+four\n") != std::string::npos);
	CPPUNIT_ASSERT(err.empty());
	WriteFile(patch, out);

	std::string missing = dir + "/missing.txt";
	out.clear();
	const char* broken[] = { "diff", "-u", missing.c_str(), modified.c_str(),
		NULL };
	CPPUNIT_ASSERT(RunProcess(broken, out, err) == 2);
	CPPUNIT_ASSERT(err.find("missing.txt") != std::string::npos);

	err.clear();
	const char* nosuch[] = { "patchwork-no-such-tool", NULL };
	CPPUNIT_ASSERT(RunProcess(nosuch, out, err) == 127);
	CPPUNIT_ASSERT(err.find("patchwork-no-such-tool") != std::string::npos);

	out.clear();
	err.clear();
	const char* apply[] = { "patch", "-N", original.c_str(), patch.c_str(),
		NULL };
	int status = RunProcess(apply, out, err);
	CPPUNIT_ASSERT(status == 0);
	CPPUNIT_ASSERT(ReadFile(original) == ReadFile(modified));

	// Applying it again must fail, neither hanging on the "reversed patch?"
	// prompt nor silently reverting the file (BSD patch's default answer).
	out.clear();
	err.clear();
	CPPUNIT_ASSERT(RunProcess(apply, out, err) != 0);
	CPPUNIT_ASSERT(ReadFile(original) == ReadFile(modified));

	// Large output on both pipes at once must not deadlock.
	out.clear();
	err.clear();
	const char* flood[] = { "sh", "-c",
		"i=0; while [ $i -lt 20000 ]; do echo out$i; echo err$i >&2;"
		" i=$((i+1)); done", NULL };
	CPPUNIT_ASSERT(RunProcess(flood, out, err) == 0);
	CPPUNIT_ASSERT(out.find("out19999\n") != std::string::npos);
	CPPUNIT_ASSERT(err.find("err19999\n") != std::string::npos);
}


CppUnit::Test*
RunProcessTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("RunProcessTest");
	suite->addTest(new CppUnit::TestCaller<RunProcessTest>("RunsDiffAndPatch",
		&RunProcessTest::TestRunsDiffAndPatch));
	return suite;
}
