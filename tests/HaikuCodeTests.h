/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef HAIKU_CODE_TESTS_H
#define HAIKU_CODE_TESTS_H


#include <cppunit/Test.h>


// The root suite of HaikuCode's core unit tests, with one suite per test
// class. TestRunner.cpp runs it.
CppUnit::Test* addonTestFunc();


#endif // HAIKU_CODE_TESTS_H
