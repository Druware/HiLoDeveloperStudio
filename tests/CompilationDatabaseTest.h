/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef COMPILATION_DATABASE_TEST_H
#define COMPILATION_DATABASE_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class CompilationDatabaseTest : public CppUnit::TestCase {
public:
								CompilationDatabaseTest(std::string name = "");

			void				TestGenerates();
			void				TestMatchesMakefileFlags();
			void				TestEmptyAndUnknownConfiguration();
			void				TestWritesWhenChanged();

	static	CppUnit::Test*		suite();
};


#endif // COMPILATION_DATABASE_TEST_H
