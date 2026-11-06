/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "Diagnostic.h"

#include <cctype>
#include <cstdlib>
#include <cstring>


namespace HiLo {


struct SeverityMarker {
	const char*	text;
	Severity	severity;
};


static const SeverityMarker kSeverityMarkers[] = {
	{ ": fatal error: ", Severity::Error },
	{ ": error: ", Severity::Error },
	{ ": warning: ", Severity::Warning },
	{ ": note: ", Severity::Note }
};

static const char* kUndefinedReference = ": undefined reference to ";

static const char* kCannotFind = "cannot find ";

static const char* kMakeMarker = ": *** ";

static const char* kJamUnknownTarget = "don't know how to make ";

// What make prints after "*** " to follow up on an error that was reported
// before it: a failed recipe ("[Makefile:12: all] Error 1"), and the lines
// that -j and an interrupted or failed target add.
static const char* const kMakeFollowUps[] = {
	"[",
	"Waiting for unfinished jobs",
	"Deleting file "
};


// Splits "text:NUMBER" into "text" and NUMBER.
static bool
SplitTrailingNumber(const std::string& text, std::string& rest, int& number)
{
	size_t colon = text.rfind(':');
	if (colon == std::string::npos || colon + 1 == text.size())
		return false;

	for (size_t i = colon + 1; i < text.size(); i++) {
		if (!isdigit((unsigned char)text[i]))
			return false;
	}

	number = atoi(text.c_str() + colon + 1);
	rest = text.substr(0, colon);
	return true;
}


// The name the linker gives itself in its messages: "ld", a cross linker's
// "x86_64-unknown-haiku-ld" or "ld.lld", with or without a directory.
static bool
IsLinkerProgram(const std::string& name)
{
	std::string program = name;
	size_t slash = program.rfind('/');
	if (slash != std::string::npos)
		program = program.substr(slash + 1);

	return program == "ld"
		|| (program.size() > 3
			&& program.compare(program.size() - 3, 3, "-ld") == 0)
		|| program.compare(0, 3, "ld.") == 0;
}


// Removes a leading "/path/to/ld: " (or "x86_64-unknown-haiku-ld: ").
static std::string
StripLinkerPrefix(const std::string& location)
{
	size_t separator = location.find(": ");
	if (separator == std::string::npos)
		return location;

	if (!IsLinkerProgram(location.substr(0, separator)))
		return location;

	return location.substr(separator + 2);
}


static bool
ParseCompilerLine(const std::string& line, Diagnostic& out)
{
	size_t markerStart = std::string::npos;
	const SeverityMarker* marker = nullptr;
	for (const SeverityMarker& candidate : kSeverityMarkers) {
		size_t position = line.find(candidate.text);
		if (position < markerStart) {
			markerStart = position;
			marker = &candidate;
		}
	}
	if (marker == nullptr)
		return false;

	std::string location = line.substr(0, markerStart);
	std::string rest;
	int last;
	if (!SplitTrailingNumber(location, rest, last))
		return false;

	std::string file;
	int lineNumber = 0;
	int column = 0;
	if (SplitTrailingNumber(rest, file, lineNumber)) {
		column = last;
	} else {
		file = rest;
		lineNumber = last;
	}
	if (file.empty())
		return false;

	out.file = file;
	out.line = lineNumber;
	out.column = column;
	out.severity = marker->severity;
	out.message = line.substr(markerStart + strlen(marker->text));
	return true;
}


static bool
ParseLinkerLine(const std::string& line, Diagnostic& out)
{
	size_t referenceStart = line.find(kUndefinedReference);
	if (referenceStart == std::string::npos)
		return false;

	std::string location = StripLinkerPrefix(line.substr(0, referenceStart));
	std::string file;
	int lineNumber = 0;
	size_t section = location.find(":(");
	if (section != std::string::npos && location.back() == ')')
		file = location.substr(0, section);
	else if (!SplitTrailingNumber(location, file, lineNumber))
		file = location;
	if (file.empty())
		return false;

	out.file = file;
	out.line = lineNumber;
	out.column = 0;
	out.severity = Severity::Error;
	out.message = line.substr(referenceStart + 2);
	return true;
}


// The linker's error for a library or file it cannot open, which names no
// source location: "/path/to/ld: cannot find -lhelper: No such file or
// directory" (older GNU ld prints only "ld: cannot find -lhelper").
static bool
ParseLinkerCannotFindLine(const std::string& line, Diagnostic& out)
{
	size_t separator = line.find(": ");
	if (separator == std::string::npos
		|| !IsLinkerProgram(line.substr(0, separator)))
		return false;

	std::string message = line.substr(separator + 2);
	if (message.compare(0, strlen(kCannotFind), kCannotFind) != 0)
		return false;

	out.file.clear();
	out.line = 0;
	out.column = 0;
	out.severity = Severity::Error;
	out.message = message;
	return true;
}


// The name make gives itself in its messages: "make", or "make[1]" in a
// sub-make; "gmake" and a path to either are taken too.
static bool
IsMakeProgram(const std::string& name)
{
	std::string program = name;
	size_t bracket = program.find('[');
	if (bracket != std::string::npos) {
		if (program.back() != ']' || bracket + 2 >= program.size())
			return false;
		for (size_t i = bracket + 1; i < program.size() - 1; i++) {
			if (!isdigit((unsigned char)program[i]))
				return false;
		}
		program = program.substr(0, bracket);
	}

	return program.size() >= 4
		&& program.compare(program.size() - 4, 4, "make") == 0
		&& program.find(' ') == std::string::npos;
}


// make's own errors, which no compiler reports: "make: *** No rule to make
// target 'x'.  Stop." ("make[1]: *** ..." in a sub-make), and "Makefile:12:
// *** missing separator.  Stop.", which names the makefile and the line.
static bool
ParseMakeLine(const std::string& line, Diagnostic& out)
{
	size_t markerStart = line.find(kMakeMarker);
	if (markerStart == std::string::npos)
		return false;

	std::string message = line.substr(markerStart + strlen(kMakeMarker));
	for (const char* followUp : kMakeFollowUps) {
		if (message.compare(0, strlen(followUp), followUp) == 0)
			return false;
	}

	std::string location = line.substr(0, markerStart);
	std::string file;
	int lineNumber = 0;
	if (SplitTrailingNumber(location, file, lineNumber)) {
		if (file.empty())
			return false;
	} else if (!IsMakeProgram(location))
		return false;

	out.file = file;
	out.line = lineNumber;
	out.column = 0;
	out.severity = Severity::Error;
	out.message = message;
	return true;
}


// jam's error for a target that no Jamfile it read defines, such as one
// in a directory that no SubInclude reaches: "don't know how to make
// mediatekwifi", at the start of the line.
static bool
ParseJamLine(const std::string& line, Diagnostic& out)
{
	if (line.compare(0, strlen(kJamUnknownTarget), kJamUnknownTarget) != 0
		|| line.size() == strlen(kJamUnknownTarget))
		return false;

	out.file.clear();
	out.line = 0;
	out.column = 0;
	out.severity = Severity::Error;
	out.message = line;
	return true;
}


bool
DiagnosticParser::ParseLine(const std::string& line, Diagnostic& out) const
{
	std::string text = line;
	while (!text.empty() && (text.back() == '\r' || text.back() == '\n'))
		text.pop_back();

	return ParseCompilerLine(text, out) || ParseLinkerLine(text, out)
		|| ParseLinkerCannotFindLine(text, out) || ParseMakeLine(text, out)
		|| ParseJamLine(text, out);
}


} // namespace HiLo
