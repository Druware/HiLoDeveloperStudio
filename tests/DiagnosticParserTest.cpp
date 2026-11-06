/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "DiagnosticParserTest.h"

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "Diagnostic.h"
#include "TestPrinters.h"


using namespace HiLo;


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
DiagnosticParserTest::TestParsesLinkerCannotFind()
{
	DiagnosticParser parser;
	Diagnostic diagnostic;
	CPPUNIT_ASSERT(parser.ParseLine(
		"src/main.cpp:12:5: error: 'foo' was not declared", diagnostic));
	CPPUNIT_ASSERT_EQUAL(std::string("src/main.cpp"), diagnostic.file);

	// No file: the previous diagnostic's location must not stay.
	CPPUNIT_ASSERT(parser.ParseLine(
		"/boot/system/develop/tools/x86_64-unknown-haiku/bin/ld: cannot "
		"find -lhelper: No such file or directory", diagnostic));
	CPPUNIT_ASSERT_EQUAL(std::string(""), diagnostic.file);
	CPPUNIT_ASSERT_EQUAL(0, diagnostic.line);
	CPPUNIT_ASSERT_EQUAL(0, diagnostic.column);
	CPPUNIT_ASSERT_EQUAL(Severity::Error, diagnostic.severity);
	CPPUNIT_ASSERT_EQUAL(
		std::string("cannot find -lhelper: No such file or directory"),
		diagnostic.message);

	CPPUNIT_ASSERT(parser.ParseLine(
		"/usr/bin/ld: cannot find -lhelper: No such file or directory",
		diagnostic));
	CPPUNIT_ASSERT_EQUAL(std::string(""), diagnostic.file);
	CPPUNIT_ASSERT_EQUAL(0, diagnostic.line);
	CPPUNIT_ASSERT_EQUAL(0, diagnostic.column);
	CPPUNIT_ASSERT_EQUAL(Severity::Error, diagnostic.severity);
	CPPUNIT_ASSERT_EQUAL(
		std::string("cannot find -lhelper: No such file or directory"),
		diagnostic.message);

	// A missing object or library named by path is not a source location.
	CPPUNIT_ASSERT(parser.ParseLine(
		"/usr/bin/ld: cannot find objects/main.o: No such file or directory",
		diagnostic));
	CPPUNIT_ASSERT_EQUAL(std::string(""), diagnostic.file);
	CPPUNIT_ASSERT_EQUAL(0, diagnostic.line);
	CPPUNIT_ASSERT_EQUAL(0, diagnostic.column);
	CPPUNIT_ASSERT_EQUAL(Severity::Error, diagnostic.severity);
	CPPUNIT_ASSERT_EQUAL(
		std::string("cannot find objects/main.o: No such file or directory"),
		diagnostic.message);

	CPPUNIT_ASSERT(parser.ParseLine(
		"ld: cannot find ../prebuilt/libhelper.a: No such file or directory",
		diagnostic));
	CPPUNIT_ASSERT_EQUAL(std::string(""), diagnostic.file);
	CPPUNIT_ASSERT_EQUAL(0, diagnostic.line);
	CPPUNIT_ASSERT_EQUAL(0, diagnostic.column);
	CPPUNIT_ASSERT_EQUAL(Severity::Error, diagnostic.severity);
	CPPUNIT_ASSERT_EQUAL(std::string("cannot find ../prebuilt/libhelper.a: "
		"No such file or directory"), diagnostic.message);

	// Older GNU ld gives no reason.
	CPPUNIT_ASSERT(parser.ParseLine("/usr/bin/ld: cannot find -lhelper",
		diagnostic));
	CPPUNIT_ASSERT_EQUAL(std::string(""), diagnostic.file);
	CPPUNIT_ASSERT_EQUAL(0, diagnostic.line);
	CPPUNIT_ASSERT_EQUAL(0, diagnostic.column);
	CPPUNIT_ASSERT_EQUAL(Severity::Error, diagnostic.severity);
	CPPUNIT_ASSERT_EQUAL(std::string("cannot find -lhelper"),
		diagnostic.message);
}


void
DiagnosticParserTest::TestParsesMakeErrors()
{
	DiagnosticParser parser;
	Diagnostic diagnostic;
	CPPUNIT_ASSERT(parser.ParseLine(
		"/boot/home/My Project/build/App-Debug/Makefile:12: *** missing "
		"separator.  Stop.", diagnostic));
	CPPUNIT_ASSERT_EQUAL(
		std::string("/boot/home/My Project/build/App-Debug/Makefile"),
		diagnostic.file);
	CPPUNIT_ASSERT_EQUAL(12, diagnostic.line);
	CPPUNIT_ASSERT_EQUAL(0, diagnostic.column);
	CPPUNIT_ASSERT_EQUAL(Severity::Error, diagnostic.severity);
	CPPUNIT_ASSERT_EQUAL(std::string("missing separator.  Stop."),
		diagnostic.message);

	// No file: the previous diagnostic's location must not stay.
	CPPUNIT_ASSERT(parser.ParseLine(
		"make: *** No rule to make target 'src/main.cpp', needed by "
		"'objects/main.o'.  Stop.", diagnostic));
	CPPUNIT_ASSERT_EQUAL(std::string(""), diagnostic.file);
	CPPUNIT_ASSERT_EQUAL(0, diagnostic.line);
	CPPUNIT_ASSERT_EQUAL(0, diagnostic.column);
	CPPUNIT_ASSERT_EQUAL(Severity::Error, diagnostic.severity);
	CPPUNIT_ASSERT_EQUAL(std::string("No rule to make target 'src/main.cpp', "
		"needed by 'objects/main.o'.  Stop."), diagnostic.message);

	CPPUNIT_ASSERT(parser.ParseLine(
		"make[1]: *** No targets specified and no makefile found.  Stop.",
		diagnostic));
	CPPUNIT_ASSERT_EQUAL(std::string(""), diagnostic.file);
	CPPUNIT_ASSERT_EQUAL(Severity::Error, diagnostic.severity);
	CPPUNIT_ASSERT_EQUAL(
		std::string("No targets specified and no makefile found.  Stop."),
		diagnostic.message);

	CPPUNIT_ASSERT(parser.ParseLine("Makefile:3: *** recipe commences "
		"before first target.  Stop.\r", diagnostic));
	CPPUNIT_ASSERT_EQUAL(std::string("Makefile"), diagnostic.file);
	CPPUNIT_ASSERT_EQUAL(3, diagnostic.line);
	CPPUNIT_ASSERT_EQUAL(
		std::string("recipe commences before first target.  Stop."),
		diagnostic.message);

	CPPUNIT_ASSERT(parser.ParseLine("gmake: *** No targets.  Stop.",
		diagnostic));
	CPPUNIT_ASSERT_EQUAL(std::string("No targets.  Stop."),
		diagnostic.message);

	// jam, for a target that no Jamfile it read defines.
	CPPUNIT_ASSERT(parser.ParseLine("don't know how to make mediatekwifi",
		diagnostic));
	CPPUNIT_ASSERT_EQUAL(std::string(""), diagnostic.file);
	CPPUNIT_ASSERT_EQUAL(0, diagnostic.line);
	CPPUNIT_ASSERT_EQUAL(Severity::Error, diagnostic.severity);
	CPPUNIT_ASSERT_EQUAL(std::string("don't know how to make mediatekwifi"),
		diagnostic.message);
	CPPUNIT_ASSERT(!parser.ParseLine("don't know how to make ", diagnostic));
	CPPUNIT_ASSERT(!parser.ParseLine("...can't find 1 target(s)...",
		diagnostic));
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
	// make's follow-ups to an error reported before them.
	CPPUNIT_ASSERT(!parser.ParseLine(
		"make[1]: *** [Makefile:20: objects/main.o] Error 1", diagnostic));
	CPPUNIT_ASSERT(!parser.ParseLine(
		"make: *** Waiting for unfinished jobs....", diagnostic));
	CPPUNIT_ASSERT(!parser.ParseLine(
		"make: *** Deleting file 'objects/main.o'", diagnostic));
	CPPUNIT_ASSERT(!parser.ParseLine(
		"make: *** [Makefile:20: objects/main.o] Interrupt", diagnostic));
	CPPUNIT_ASSERT(!parser.ParseLine("make[2]: Entering directory '/x'",
		diagnostic));
	CPPUNIT_ASSERT(!parser.ParseLine("make: Nothing to be done for 'all'.",
		diagnostic));
	// Not make.
	CPPUNIT_ASSERT(!parser.ParseLine("rc: *** bad resource", diagnostic));
	CPPUNIT_ASSERT(!parser.ParseLine("make[x]: *** No targets.  Stop.",
		diagnostic));
	CPPUNIT_ASSERT(!parser.ParseLine(":12: *** missing separator.  Stop.",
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
	// A warning of the linker, and a "cannot find" that is not the linker's.
	CPPUNIT_ASSERT(!parser.ParseLine("/usr/bin/ld: warning: cannot find "
		"entry symbol _start; defaulting to 0000000000401000", diagnostic));
	CPPUNIT_ASSERT(!parser.ParseLine("rc: cannot find foo.rdef", diagnostic));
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
		"ParsesLinkerCannotFind",
		&DiagnosticParserTest::TestParsesLinkerCannotFind));
	suite->addTest(new CppUnit::TestCaller<DiagnosticParserTest>(
		"ParsesMakeErrors", &DiagnosticParserTest::TestParsesMakeErrors));
	suite->addTest(new CppUnit::TestCaller<DiagnosticParserTest>(
		"StripsCarriageReturn",
		&DiagnosticParserTest::TestStripsCarriageReturn));
	suite->addTest(new CppUnit::TestCaller<DiagnosticParserTest>(
		"RejectsNonDiagnostics",
		&DiagnosticParserTest::TestRejectsNonDiagnostics));
	return suite;
}
