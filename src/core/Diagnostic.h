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


// One error, warning or note of a build's output.
struct Diagnostic {
	std::string		file;
		// As the tool printed it; empty for an error that names no file.
	int				line = 0;
	int				column = 0;
		// 1-based; 0 when not given.
	Severity		severity = Severity::Error;
	std::string		message;
};


class DiagnosticParser {
public:
	// Reads one line of build output, a trailing '\r' or '\n' ignored:
	// a compiler's "file:line[:column]: error|warning|note: message"
	// ("fatal error" counts as an error), the linker's undefined
	// references and "cannot find" errors, make's "*** " errors and
	// jam's "don't know how to make". False, with out unchanged, for any
	// other line.
	bool			ParseLine(const std::string& line,
						Diagnostic& out) const;
};


} // namespace HiLo


#endif // DIAGNOSTIC_H
