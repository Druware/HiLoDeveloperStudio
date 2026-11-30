// Derived from PatchWork (Druware), tests/RunProcessTest.cpp at commit
// 841cef5, which is MIT; see third_party/patchwork/PROVENANCE.md.
#ifndef RUN_PROCESS_TEST_H
#define RUN_PROCESS_TEST_H


#include <string>

#include <cppunit/TestCase.h>


// PatchWork's RunProcess() (third_party/patchwork): arguments passed
// without a shell, exit codes, both pipes, and patch -N.
class RunProcessTest : public CppUnit::TestCase {
public:
								RunProcessTest(std::string name = "");

			void				TestRunsDiffAndPatch();

	static	CppUnit::Test*		suite();
};


#endif // RUN_PROCESS_TEST_H
