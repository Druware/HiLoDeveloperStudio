/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef VARIABLE_TREE_TEST_H
#define VARIABLE_TREE_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class VariableTreeTest : public CppUnit::TestCase {
public:
								VariableTreeTest(std::string name = "");

			void				TestParseReplies();
			void				TestClassMembersAndBaseClasses();
			void				TestArraysAndPointers();
			void				TestUpdatesKeepExpansion();
			void				TestLocalsComeAndGo();
			void				TestFramesRememberExpansion();
			void				TestScopeAndTypeChanges();
			void				TestFailures();
			void				TestRetryFailed();
			void				TestPagedChildren();

	static	CppUnit::Test*		suite();
};


#endif // VARIABLE_TREE_TEST_H
