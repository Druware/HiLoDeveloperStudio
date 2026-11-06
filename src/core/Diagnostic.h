/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef DIAGNOSTIC_H
#define DIAGNOSTIC_H


#include <string>


namespace HiLo {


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


} // namespace HiLo


#endif // DIAGNOSTIC_H
