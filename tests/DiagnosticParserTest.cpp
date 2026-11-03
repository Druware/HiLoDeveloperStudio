/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "DiagnosticParserTest.h"

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "Diagnostic.h"
#include "TestPrinters.h"


using namespace HaikuCode;


DiagnosticParserTest::DiagnosticParserTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
DiagnosticParserTest::TestParsesErrorWithColumn()
{
	Diagnostic diagnostic;
	CPPUNIT_ASSERT(DiagnosticParser().ParseLine(
		"/boot/home/My Project/src/main.cpp:12:5: error: 'foo' was not "
		"declared in this scope", diagnostic));
	CPPUNIT_ASSERT_EQUAL(std::string("/boot/home/My Project/src/main.cpp"),
		diagnostic.file);
	CPPUNIT_ASSERT_EQUAL(12, diagnostic.line);
	CPPUNIT_ASSERT_EQUAL(5, diagnostic.column);
	CPPUNIT_ASSERT_EQUAL(Severity::Error, diagnostic.severity);
	CPPUNIT_ASSERT_EQUAL(std::string("'foo' was not declared in this scope"),
		diagnostic.message);
}


void
DiagnosticParserTest::TestParsesWarningAndNote()
{
	DiagnosticParser parser;
	Diagnostic diagnostic;
	CPPUNIT_ASSERT(parser.ParseLine(
		"src/a.cpp:3:10: warning: unused variable 'x' [-Wunused-variable]",
		diagnostic));
	CPPUNIT_ASSERT_EQUAL(std::string("src/a.cpp"), diagnostic.file);
	CPPUNIT_ASSERT_EQUAL(3, diagnostic.line);
	CPPUNIT_ASSERT_EQUAL(10, diagnostic.column);
	CPPUNIT_ASSERT_EQUAL(Severity::Warning, diagnostic.severity);
	CPPUNIT_ASSERT_EQUAL(std::string("unused variable 'x' [-Wunused-variable]"),
		diagnostic.message);

	CPPUNIT_ASSERT(parser.ParseLine(
		"src/a.h:7:6: note: declared here", diagnostic));
	CPPUNIT_ASSERT_EQUAL(std::string("src/a.h"), diagnostic.file);
	CPPUNIT_ASSERT_EQUAL(7, diagnostic.line);
	CPPUNIT_ASSERT_EQUAL(Severity::Note, diagnostic.severity);
	CPPUNIT_ASSERT_EQUAL(std::string("declared here"), diagnostic.message);
}


void
DiagnosticParserTest::TestParsesFatalError()
{
	Diagnostic diagnostic;
	CPPUNIT_ASSERT(DiagnosticParser().ParseLine(
		"main.cpp:1:10: fatal error: Missing.h: No such file or directory",
		diagnostic));
	CPPUNIT_ASSERT_EQUAL(std::string("main.cpp"), diagnostic.file);
	CPPUNIT_ASSERT_EQUAL(1, diagnostic.line);
	CPPUNIT_ASSERT_EQUAL(10, diagnostic.column);
	CPPUNIT_ASSERT_EQUAL(Severity::Error, diagnostic.severity);
	CPPUNIT_ASSERT_EQUAL(std::string("Missing.h: No such file or directory"),
		diagnostic.message);
}


void
DiagnosticParserTest::TestParsesErrorWithoutColumn()
{
	Diagnostic diagnostic;
	CPPUNIT_ASSERT(DiagnosticParser().ParseLine(
		"main.cpp:42: error: expected ';' before '}' token", diagnostic));
	CPPUNIT_ASSERT_EQUAL(std::string("main.cpp"), diagnostic.file);
	CPPUNIT_ASSERT_EQUAL(42, diagnostic.line);
	CPPUNIT_ASSERT_EQUAL(0, diagnostic.column);
	CPPUNIT_ASSERT_EQUAL(Severity::Error, diagnostic.severity);
	CPPUNIT_ASSERT_EQUAL(std::string("expected ';' before '}' token"),
		diagnostic.message);
}


void
DiagnosticParserTest::TestParsesLinkerErrors()
{
	DiagnosticParser parser;
	Diagnostic diagnostic;
	CPPUNIT_ASSERT(parser.ParseLine(
		"main.cpp:(.text+0x1a): undefined reference to 'foo'", diagnostic));
	CPPUNIT_ASSERT_EQUAL(std::string("main.cpp"), diagnostic.file);
	CPPUNIT_ASSERT_EQUAL(0, diagnostic.line);
	CPPUNIT_ASSERT_EQUAL(0, diagnostic.column);
	CPPUNIT_ASSERT_EQUAL(Severity::Error, diagnostic.severity);
	CPPUNIT_ASSERT_EQUAL(std::string("undefined reference to 'foo'"),
		diagnostic.message);

	CPPUNIT_ASSERT(parser.ParseLine(
		"/boot/system/develop/tools/bin/ld: /boot/home/x/main.cpp:17: "
		"undefined reference to `Bar::Baz()'", diagnostic));
	CPPUNIT_ASSERT_EQUAL(std::string("/boot/home/x/main.cpp"), diagnostic.file);
	CPPUNIT_ASSERT_EQUAL(17, diagnostic.line);
	CPPUNIT_ASSERT_EQUAL(Severity::Error, diagnostic.severity);
	CPPUNIT_ASSERT_EQUAL(std::string("undefined reference to `Bar::Baz()'"),
		diagnostic.message);

	CPPUNIT_ASSERT(parser.ParseLine(
		"/usr/bin/ld: objects/main.o:(.text+0x9): undefined reference to "
		"`foo()'", diagnostic));
	CPPUNIT_ASSERT_EQUAL(std::string("objects/main.o"), diagnostic.file);
	CPPUNIT_ASSERT_EQUAL(0, diagnostic.line);
	CPPUNIT_ASSERT_EQUAL(std::string("undefined reference to `foo()'"),
		diagnostic.message);
}


void
DiagnosticParserTest::TestStripsCarriageReturn()
{
	Diagnostic diagnostic;
	CPPUNIT_ASSERT(DiagnosticParser().ParseLine("a.c:1:2: error: bad\r",
		diagnostic));
	CPPUNIT_ASSERT_EQUAL(std::string("bad"), diagnostic.message);
}


void
DiagnosticParserTest::TestRejectsNonDiagnostics()
{
	DiagnosticParser parser;
	Diagnostic diagnostic;
	CPPUNIT_ASSERT(!parser.ParseLine("make: *** [all] Error 1", diagnostic));
	CPPUNIT_ASSERT(!parser.ParseLine("make: *** [Makefile:12: all] Error 1",
		diagnostic));
	CPPUNIT_ASSERT(!parser.ParseLine("In file included from src/a.cpp:3:",
		diagnostic));
	CPPUNIT_ASSERT(!parser.ParseLine("                 from src/b.cpp:1:",
		diagnostic));
	CPPUNIT_ASSERT(!parser.ParseLine("", diagnostic));
	CPPUNIT_ASSERT(
		!parser.ParseLine("g++ -std=c++17 -O0 -g -Werror -MMD -MP -c "
			"-o objects/main.o /boot/home/x/src/main.cpp", diagnostic));
	CPPUNIT_ASSERT(!parser.ParseLine("src/main.cpp: In function 'int main()':",
		diagnostic));
	CPPUNIT_ASSERT(!parser.ParseLine("collect2: error: ld returned 1 exit "
		"status", diagnostic));
}


CppUnit::Test*
DiagnosticParserTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("DiagnosticParserTest");
	suite->addTest(new CppUnit::TestCaller<DiagnosticParserTest>(
		"ParsesErrorWithColumn",
		&DiagnosticParserTest::TestParsesErrorWithColumn));
	suite->addTest(new CppUnit::TestCaller<DiagnosticParserTest>(
		"ParsesWarningAndNote",
		&DiagnosticParserTest::TestParsesWarningAndNote));
	suite->addTest(new CppUnit::TestCaller<DiagnosticParserTest>(
		"ParsesFatalError", &DiagnosticParserTest::TestParsesFatalError));
	suite->addTest(new CppUnit::TestCaller<DiagnosticParserTest>(
		"ParsesErrorWithoutColumn",
		&DiagnosticParserTest::TestParsesErrorWithoutColumn));
	suite->addTest(new CppUnit::TestCaller<DiagnosticParserTest>(
		"ParsesLinkerErrors", &DiagnosticParserTest::TestParsesLinkerErrors));
	suite->addTest(new CppUnit::TestCaller<DiagnosticParserTest>(
		"StripsCarriageReturn",
		&DiagnosticParserTest::TestStripsCarriageReturn));
	suite->addTest(new CppUnit::TestCaller<DiagnosticParserTest>(
		"RejectsNonDiagnostics",
		&DiagnosticParserTest::TestRejectsNonDiagnostics));
	return suite;
}
