/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef DIAGNOSTIC_H
#define DIAGNOSTIC_H


#include <string>


namespace HaikuCode {


enum class Severity {
	Note,
	Warning,
	Error
};


struct Diagnostic {
	std::string		file;
	int				line = 0;
	int				column = 0;
	Severity		severity = Severity::Error;
	std::string		message;
};


class DiagnosticParser {
public:
	bool			ParseLine(const std::string& line,
						Diagnostic& out) const;
};


} // namespace HaikuCode


#endif // DIAGNOSTIC_H
