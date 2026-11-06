/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "TestOutput.h"

#include <cstring>


namespace HiLo {


struct ResultMarker {
	const char*	text;
	TestStatus	status;
};


static const ResultMarker kResultMarkers[] = {
	{ ": OK", TestStatus::Passed },
	{ ": FAILED", TestStatus::Failed },
	{ ": ERROR", TestStatus::Error }
};

static const char* kTimeSuffix = " us)";
static const char* kNoSuchTest = "No such test:";


static bool
IsDigit(char c)
{
	return c >= '0' && c <= '9';
}


static bool
HasSuffix(const std::string& text, const char* suffix)
{
	size_t length = strlen(suffix);
	return text.size() >= length
		&& text.compare(text.size() - length, length, suffix) == 0;
}


static void
StripLineEnd(std::string& line)
{
	while (!line.empty() && (line.back() == '\r' || line.back() == '\n'))
		line.pop_back();
}


// Parses text[start, end) as a decimal number; fails when the range is
// empty, holds anything but digits or more than maxDigits of them.
static bool
ParseDigits(const std::string& text, size_t start, size_t end,
	size_t maxDigits, int64_t& value)
{
	if (start >= end || end > text.size() || end - start > maxDigits)
		return false;

	value = 0;
	for (size_t i = start; i < end; i++) {
		if (!IsDigit(text[i]))
			return false;
		value = value * 10 + (text[i] - '0');
	}
	return true;
}


// "<name>: OK|FAILED|ERROR (<n> us)"
static bool
ParseResultLine(const std::string& line, std::string& name,
	TestStatus& status, int64_t& microseconds)
{
	if (line.empty() || line[0] == ' ' || line[0] == '\t'
		|| !HasSuffix(line, kTimeSuffix)) {
		return false;
	}

	size_t open = line.rfind(" (");
	size_t numberEnd = line.size() - strlen(kTimeSuffix);
	if (open == std::string::npos || open + 2 > numberEnd
		|| !ParseDigits(line, open + 2, numberEnd, 18, microseconds)) {
		return false;
	}

	std::string head = line.substr(0, open);
	for (const ResultMarker& marker : kResultMarkers) {
		size_t length = strlen(marker.text);
		if (head.size() > length && HasSuffix(head, marker.text)) {
			name = head.substr(0, head.size() - length);
			status = marker.status;
			return true;
		}
	}
	return false;
}


// Matches the literal text at position and moves past it.
static bool
SkipText(const std::string& line, size_t& position, const char* text)
{
	size_t length = strlen(text);
	if (line.compare(position, length, text) != 0)
		return false;
	position += length;
	return true;
}


// Scans the digits at position into value and moves past them.
static bool
ScanCount(const std::string& line, size_t& position, int32_t& value)
{
	size_t end = position;
	while (end < line.size() && IsDigit(line[end]))
		end++;

	int64_t number;
	if (!ParseDigits(line, position, end, 9, number))
		return false;
	value = static_cast<int32_t>(number);
	position = end;
	return true;
}


// "Ran <N> tests, <P> passed, <F> failed, <E> errors"
static bool
ParseSummaryLine(const std::string& line, TestSummary& summary)
{
	TestSummary parsed;
	size_t position = 0;
	if (!SkipText(line, position, "Ran ")
		|| !ScanCount(line, position, parsed.ran)
		|| !SkipText(line, position, " tests, ")
		|| !ScanCount(line, position, parsed.passed)
		|| !SkipText(line, position, " passed, ")
		|| !ScanCount(line, position, parsed.failed)
		|| !SkipText(line, position, " failed, ")
		|| !ScanCount(line, position, parsed.errors)
		|| !SkipText(line, position, " errors")
		|| position != line.size()) {
		return false;
	}

	parsed.seen = true;
	summary = parsed;
	return true;
}


// A file name as CppUnit prints it: not empty, not starting with white
// space and without the ": " that separates message parts.
static bool
IsPlausiblePath(const std::string& path)
{
	return !path.empty() && path[0] != ' ' && path[0] != '\t'
		&& path.find(": ") == std::string::npos;
}


// "<file>:<line>: <message>" or "<message>", without the indentation.
static TestFailure
ParseDetail(const std::string& text)
{
	TestFailure failure;
	failure.message = text;

	for (size_t colon = text.find(':'); colon != std::string::npos;
			colon = text.find(':', colon + 1)) {
		size_t end = colon + 1;
		while (end < text.size() && IsDigit(text[end]))
			end++;
		if (end == colon + 1 || end == text.size() || text[end] != ':')
			continue;

		// The first ":<digits>:" decides.
		std::string file = text.substr(0, colon);
		int64_t line;
		if (!IsPlausiblePath(file)
			|| !ParseDigits(text, colon + 1, end, 9, line)) {
			break;
		}

		size_t messageStart = end + 1;
		if (messageStart < text.size() && text[messageStart] == ' ')
			messageStart++;
		failure.file = file;
		failure.line = static_cast<int32_t>(line);
		failure.message = text.substr(messageStart);
		break;
	}
	return failure;
}


void
SplitTestName(const std::string& fullName,
	std::vector<std::string>& suitePath, std::string& testName)
{
	suitePath.clear();
	size_t start = 0;
	for (size_t slash = fullName.find('/'); slash != std::string::npos;
			slash = fullName.find('/', start)) {
		suitePath.push_back(fullName.substr(start, slash - start));
		start = slash + 1;
	}
	testName = fullName.substr(start);
}


std::vector<std::string>
ParseTestList(const std::string& output)
{
	std::vector<std::string> names;
	size_t start = 0;
	while (start < output.size()) {
		size_t newline = output.find('\n', start);
		if (newline == std::string::npos)
			newline = output.size();
		std::string line = output.substr(start, newline - start);
		start = newline + 1;

		StripLineEnd(line);
		if (line.empty() || line[0] == ' ' || line[0] == '\t'
			|| line.compare(0, strlen(kNoSuchTest), kNoSuchTest) == 0) {
			continue;
		}
		names.push_back(line);
	}
	return names;
}


TestOutputParser::TestOutputParser()
	:
	fDetailTarget(-1)
{
}


bool
TestOutputParser::AddLine(const std::string& line)
{
	std::string text = line;
	StripLineEnd(text);

	std::string name;
	TestStatus status;
	int64_t microseconds;
	if (ParseResultLine(text, name, status, microseconds)) {
		int32_t index = _OutcomeIndex(name);
		TestOutcome& outcome = fOutcomes[index];
		outcome.status = status;
		outcome.microseconds = microseconds;
		outcome.failures.clear();
		fDetailTarget = status == TestStatus::Passed ? -1 : index;
		return true;
	}

	if (ParseSummaryLine(text, fSummary)) {
		fDetailTarget = -1;
		return true;
	}

	if (fDetailTarget >= 0 && text.size() > 2 && text[0] == ' '
		&& text[1] == ' ') {
		fOutcomes[fDetailTarget].failures.push_back(
			ParseDetail(text.substr(2)));
		return true;
	}
	return false;
}


const std::vector<TestOutcome>&
TestOutputParser::Outcomes() const
{
	return fOutcomes;
}


const TestSummary&
TestOutputParser::Summary() const
{
	return fSummary;
}


void
TestOutputParser::Reset()
{
	fOutcomes.clear();
	fSummary = TestSummary();
	fDetailTarget = -1;
}


void
TestOutputParser::Expect(const std::vector<std::string>& names)
{
	for (const std::string& name : names) {
		TestOutcome& outcome = fOutcomes[_OutcomeIndex(name)];
		outcome.status = TestStatus::Running;
		outcome.microseconds = 0;
		outcome.failures.clear();
	}
	fDetailTarget = -1;
}


int32_t
TestOutputParser::ProcessEnded(bool stopped)
{
	const bool died = !stopped && !fSummary.seen;
	int32_t errorIndex = -1;
	for (size_t i = 0; i < fOutcomes.size(); i++) {
		TestOutcome& outcome = fOutcomes[i];
		if (outcome.status != TestStatus::Running)
			continue;
		if (died && errorIndex < 0) {
			outcome.status = TestStatus::Error;
			errorIndex = static_cast<int32_t>(i);
		} else
			outcome.status = TestStatus::NotRun;
	}
	fDetailTarget = -1;

	if (errorIndex >= 0) {
		TestSummary counts;
		for (const TestOutcome& outcome : fOutcomes) {
			if (outcome.status == TestStatus::Passed)
				counts.passed++;
			else if (outcome.status == TestStatus::Failed)
				counts.failed++;
			else if (outcome.status == TestStatus::Error)
				counts.errors++;
		}
		counts.ran = counts.passed + counts.failed + counts.errors;
		counts.seen = true;
		fSummary = counts;
	}
	return errorIndex;
}


int32_t
TestOutputParser::_OutcomeIndex(const std::string& name)
{
	for (size_t i = 0; i < fOutcomes.size(); i++) {
		if (fOutcomes[i].name == name)
			return static_cast<int32_t>(i);
	}

	TestOutcome outcome;
	outcome.name = name;
	fOutcomes.push_back(outcome);
	return static_cast<int32_t>(fOutcomes.size() - 1);
}


Command
TestListCommand(const std::string& projectDirectory,
	const std::string& productPath)
{
	return Command{projectDirectory, {productPath, "--list"}};
}


Command
TestRunCommand(const std::string& projectDirectory,
	const std::string& productPath, const std::vector<std::string>& names)
{
	Command command{projectDirectory, {productPath}};
	command.arguments.insert(command.arguments.end(), names.begin(),
		names.end());
	return command;
}


} // namespace HiLo
