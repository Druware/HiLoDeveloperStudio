/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef DIAGNOSTIC_PARSER_TEST_H
#define DIAGNOSTIC_PARSER_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class DiagnosticParserTest : public CppUnit::TestCase {
public:
								DiagnosticParserTest(std::string name = "");

			void				TestParsesErrorWithColumn();
			void				TestParsesWarningAndNote();
			void				TestParsesFatalError();
			void				TestParsesErrorWithoutColumn();
			void				TestParsesLinkerErrors();
			void				TestParsesLinkerCannotFind();
			void				TestParsesMakeErrors();
			void				TestStripsCarriageReturn();
			void				TestRejectsNonDiagnostics();

	static	CppUnit::Test*		suite();
};


#endif // DIAGNOSTIC_PARSER_TEST_H
