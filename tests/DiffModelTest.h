// Derived from PatchWork (Druware), tests/DiffModelTest.cpp at commit
// 841cef5, which is MIT; see third_party/patchwork/PROVENANCE.md.
#ifndef DIFF_MODEL_TEST_H
#define DIFF_MODEL_TEST_H


#include <string>

#include <cppunit/TestCase.h>


// PatchWork's diff model (third_party/patchwork), which the comparison
// editor plugin shows: the parser of diff's normal output, the merge for
// every choice, the line mapping, and round trips through the real diff.
class DiffModelTest : public CppUnit::TestCase {
public:
								DiffModelTest(std::string name = "");

			void				TestParser();
			void				TestMerge();
			void				TestMapLine();
			void				TestRoundTrips();

	static	CppUnit::Test*		suite();
};


#endif // DIFF_MODEL_TEST_H
