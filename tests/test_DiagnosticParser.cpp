/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "Diagnostic.h"
#include "TestHarness.h"


using namespace HaikuCode;


TEST(DiagnosticParsesErrorWithColumn)
{
	Diagnostic diagnostic;
	EXPECT_TRUE(DiagnosticParser().ParseLine(
		"/boot/home/My Project/src/main.cpp:12:5: error: 'foo' was not "
		"declared in this scope", diagnostic));
	EXPECT_EQ(diagnostic.file, "/boot/home/My Project/src/main.cpp");
	EXPECT_EQ(diagnostic.line, 12);
	EXPECT_EQ(diagnostic.column, 5);
	EXPECT_TRUE(diagnostic.severity == Severity::Error);
	EXPECT_EQ(diagnostic.message, "'foo' was not declared in this scope");
}


TEST(DiagnosticParsesWarningAndNote)
{
	DiagnosticParser parser;
	Diagnostic diagnostic;
	EXPECT_TRUE(parser.ParseLine(
		"src/a.cpp:3:10: warning: unused variable 'x' [-Wunused-variable]",
		diagnostic));
	EXPECT_EQ(diagnostic.file, "src/a.cpp");
	EXPECT_EQ(diagnostic.line, 3);
	EXPECT_EQ(diagnostic.column, 10);
	EXPECT_TRUE(diagnostic.severity == Severity::Warning);
	EXPECT_EQ(diagnostic.message, "unused variable 'x' [-Wunused-variable]");

	EXPECT_TRUE(parser.ParseLine(
		"src/a.h:7:6: note: declared here", diagnostic));
	EXPECT_EQ(diagnostic.file, "src/a.h");
	EXPECT_EQ(diagnostic.line, 7);
	EXPECT_TRUE(diagnostic.severity == Severity::Note);
	EXPECT_EQ(diagnostic.message, "declared here");
}


TEST(DiagnosticParsesFatalError)
{
	Diagnostic diagnostic;
	EXPECT_TRUE(DiagnosticParser().ParseLine(
		"main.cpp:1:10: fatal error: Missing.h: No such file or directory",
		diagnostic));
	EXPECT_EQ(diagnostic.file, "main.cpp");
	EXPECT_EQ(diagnostic.line, 1);
	EXPECT_EQ(diagnostic.column, 10);
	EXPECT_TRUE(diagnostic.severity == Severity::Error);
	EXPECT_EQ(diagnostic.message, "Missing.h: No such file or directory");
}


TEST(DiagnosticParsesErrorWithoutColumn)
{
	Diagnostic diagnostic;
	EXPECT_TRUE(DiagnosticParser().ParseLine(
		"main.cpp:42: error: expected ';' before '}' token", diagnostic));
	EXPECT_EQ(diagnostic.file, "main.cpp");
	EXPECT_EQ(diagnostic.line, 42);
	EXPECT_EQ(diagnostic.column, 0);
	EXPECT_TRUE(diagnostic.severity == Severity::Error);
	EXPECT_EQ(diagnostic.message, "expected ';' before '}' token");
}


TEST(DiagnosticParsesLinkerErrors)
{
	DiagnosticParser parser;
	Diagnostic diagnostic;
	EXPECT_TRUE(parser.ParseLine(
		"main.cpp:(.text+0x1a): undefined reference to 'foo'", diagnostic));
	EXPECT_EQ(diagnostic.file, "main.cpp");
	EXPECT_EQ(diagnostic.line, 0);
	EXPECT_EQ(diagnostic.column, 0);
	EXPECT_TRUE(diagnostic.severity == Severity::Error);
	EXPECT_EQ(diagnostic.message, "undefined reference to 'foo'");

	EXPECT_TRUE(parser.ParseLine(
		"/boot/system/develop/tools/bin/ld: /boot/home/x/main.cpp:17: "
		"undefined reference to `Bar::Baz()'", diagnostic));
	EXPECT_EQ(diagnostic.file, "/boot/home/x/main.cpp");
	EXPECT_EQ(diagnostic.line, 17);
	EXPECT_TRUE(diagnostic.severity == Severity::Error);
	EXPECT_EQ(diagnostic.message, "undefined reference to `Bar::Baz()'");

	EXPECT_TRUE(parser.ParseLine(
		"/usr/bin/ld: objects/main.o:(.text+0x9): undefined reference to "
		"`foo()'", diagnostic));
	EXPECT_EQ(diagnostic.file, "objects/main.o");
	EXPECT_EQ(diagnostic.line, 0);
	EXPECT_EQ(diagnostic.message, "undefined reference to `foo()'");
}


TEST(DiagnosticStripsCarriageReturn)
{
	Diagnostic diagnostic;
	EXPECT_TRUE(DiagnosticParser().ParseLine("a.c:1:2: error: bad\r",
		diagnostic));
	EXPECT_EQ(diagnostic.message, "bad");
}


TEST(DiagnosticRejectsNonDiagnostics)
{
	DiagnosticParser parser;
	Diagnostic diagnostic;
	EXPECT_FALSE(parser.ParseLine("make: *** [all] Error 1", diagnostic));
	EXPECT_FALSE(parser.ParseLine("make: *** [Makefile:12: all] Error 1",
		diagnostic));
	EXPECT_FALSE(parser.ParseLine("In file included from src/a.cpp:3:",
		diagnostic));
	EXPECT_FALSE(parser.ParseLine("                 from src/b.cpp:1:",
		diagnostic));
	EXPECT_FALSE(parser.ParseLine("", diagnostic));
	EXPECT_FALSE(parser.ParseLine("g++ -std=c++17 -O0 -g -Werror -MMD -MP -c "
		"-o objects/main.o /boot/home/x/src/main.cpp", diagnostic));
	EXPECT_FALSE(parser.ParseLine("src/main.cpp: In function 'int main()':",
		diagnostic));
	EXPECT_FALSE(parser.ParseLine("collect2: error: ld returned 1 exit "
		"status", diagnostic));
}
