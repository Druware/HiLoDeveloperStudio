/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef COMPARE_COMMANDS_TEST_H
#define COMPARE_COMMANDS_TEST_H


#include <string>

#include <cppunit/TestCase.h>


// The commands of the PatchWork comparison and of Apply Patch
// (CompareCommands.h): the diff and patch argument vectors, the patch's
// git labels, and the text in HEAD written to a temporary file.
class CompareCommandsTest : public CppUnit::TestCase {
public:
								CompareCommandsTest(std::string name = "");

			void				TestPatchArguments();
			void				TestLabelledPatchNamesTheFile();
			void				TestWritesHeadFileByteForByte();
			void				TestHeadFileOfUntrackedPathFails();

	static	CppUnit::Test*		suite();
};


#endif // COMPARE_COMMANDS_TEST_H
