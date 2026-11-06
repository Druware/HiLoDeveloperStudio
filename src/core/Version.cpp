/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "Version.h"

#include <cstddef>
#include <map>


namespace HiLo {


struct VarietyNames {
	VersionVariety	variety;
	const char*		text;
		// In VERSION; empty for Final, which has no suffix.
	const char*		display;
	const char*		package;
	const char*		rdef;
};


static const VarietyNames kVarietyNames[] = {
	{ VersionVariety::Development, "development", "development",
		"development", "B_APPV_DEVELOPMENT" },
	{ VersionVariety::Alpha, "alpha", "alpha", "alpha", "B_APPV_ALPHA" },
	{ VersionVariety::Beta, "beta", "beta", "beta", "B_APPV_BETA" },
	{ VersionVariety::Gamma, "gamma", "gamma", "gamma", "B_APPV_GAMMA" },
	{ VersionVariety::GoldenMaster, "golden-master", "golden master",
		"goldenmaster", "B_APPV_GOLDEN_MASTER" },
	{ VersionVariety::Final, "", "", "", "B_APPV_FINAL" }
};

static const int kVarietyCount
	= (int)(sizeof(kVarietyNames) / sizeof(kVarietyNames[0]));
static const size_t kMaximumDigits = 9;


static const VarietyNames&
NamesOf(VersionVariety variety)
{
	return kVarietyNames[(int)variety];
}


static bool
IsDigit(char c)
{
	return c >= '0' && c <= '9';
}


static bool
IsSpace(char c)
{
	return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}


static bool
IsIdentifierCharacter(char c)
{
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || IsDigit(c)
		|| c == '_';
}


static std::string
Trimmed(const std::string& text)
{
	size_t start = 0;
	size_t end = text.size();
	while (start < end && IsSpace(text[start]))
		start++;
	while (end > start && IsSpace(text[end - 1]))
		end--;
	return text.substr(start, end - start);
}


// Parses a decimal number without leading zeros and with at most
// kMaximumDigits digits, so that it fits an int.
static bool
ParseNumber(const std::string& text, int& number)
{
	if (text.empty() || text.size() > kMaximumDigits)
		return false;
	if (text.size() > 1 && text[0] == '0')
		return false;

	number = 0;
	for (char c : text) {
		if (!IsDigit(c))
			return false;
		number = number * 10 + (c - '0');
	}
	return true;
}


static bool
ParseNumberField(const std::string& text, const char* name, int& number,
	std::string& error)
{
	if (ParseNumber(text, number))
		return true;

	if (text.empty())
		error = std::string("the ") + name + " number is missing";
	else {
		error = std::string("the ") + name + " number \"" + text
			+ "\" is not a decimal number without leading zeros of at most "
			+ std::to_string(kMaximumDigits) + " digits";
	}
	return false;
}


bool
operator==(const Version& a, const Version& b)
{
	return a.major == b.major && a.middle == b.middle && a.minor == b.minor
		&& a.variety == b.variety && a.internal == b.internal;
}


bool
operator!=(const Version& a, const Version& b)
{
	return !(a == b);
}


bool
ParseVersion(const std::string& text, Version& version, std::string& error)
{
	const std::string trimmed = Trimmed(text);
	if (trimmed.empty()) {
		error = "the version is empty";
		return false;
	}

	const size_t dash = trimmed.find('-');
	const std::string numbers = trimmed.substr(0, dash);
	std::string parts[3];
	size_t start = 0;
	for (int i = 0; i < 3; i++) {
		size_t dot = numbers.find('.', start);
		if (i < 2 && dot == std::string::npos) {
			error = "\"" + numbers
				+ "\" is not MAJOR.MIDDLE.MINOR (three numbers)";
			return false;
		}
		if (i == 2 && dot != std::string::npos) {
			error = "\"" + numbers
				+ "\" has more than three numbers before the variety";
			return false;
		}
		parts[i] = numbers.substr(start,
			dot == std::string::npos ? std::string::npos : dot - start);
		start = dot + 1;
	}

	Version result;
	if (!ParseNumberField(parts[0], "major", result.major, error)
		|| !ParseNumberField(parts[1], "middle", result.middle, error)
		|| !ParseNumberField(parts[2], "minor", result.minor, error))
		return false;

	if (dash != std::string::npos) {
		const std::string suffix = trimmed.substr(dash + 1);
		const size_t dot = suffix.find('.');
		const std::string name = suffix.substr(0, dot);
		int index = 0;
		while (index < kVarietyCount - 1
			&& name != kVarietyNames[index].text)
			index++;
		if (index == kVarietyCount - 1) {
			error = "unknown variety \"" + name + "\" (expected development,"
				" alpha, beta, gamma or golden-master; a final version has"
				" no suffix)";
			return false;
		}
		result.variety = kVarietyNames[index].variety;

		if (dot != std::string::npos
			&& !ParseNumberField(suffix.substr(dot + 1), "internal",
				result.internal, error))
			return false;
	}

	version = result;
	return true;
}


std::string
VersionText(const Version& version)
{
	std::string text = std::to_string(version.major) + "."
		+ std::to_string(version.middle) + "." + std::to_string(version.minor);
	if (version.variety == VersionVariety::Final)
		return text;

	text += std::string("-") + NamesOf(version.variety).text;
	if (version.internal != 0)
		text += "." + std::to_string(version.internal);
	return text;
}


std::string
DisplayVersion(const Version& version)
{
	std::string text = std::to_string(version.major) + "."
		+ std::to_string(version.middle) + "." + std::to_string(version.minor);
	if (version.variety == VersionVariety::Final)
		return text;

	text += std::string(" ") + NamesOf(version.variety).display;
	if (version.internal != 0)
		text += " " + std::to_string(version.internal);
	return text;
}


std::string
PackageVersion(const Version& version)
{
	std::string text = std::to_string(version.major) + "."
		+ std::to_string(version.middle) + "." + std::to_string(version.minor);
	if (version.variety == VersionVariety::Final)
		return text;

	text += std::string("~") + NamesOf(version.variety).package;
	if (version.internal != 0)
		text += std::to_string(version.internal);
	return text;
}


const char*
RdefVarietyName(VersionVariety variety)
{
	return NamesOf(variety).rdef;
}


// Finds the body of "resource app_version { ... }": the text between the
// braces. Returns false when there is no such block.
static bool
FindAppVersionBody(const std::string& text, size_t& bodyStart,
	size_t& bodyEnd)
{
	static const std::string kResource = "resource";
	static const std::string kName = "app_version";

	size_t position = 0;
	while ((position = text.find(kResource, position)) != std::string::npos) {
		size_t at = position + kResource.size();
		position = at;
		if (at >= text.size() || !IsSpace(text[at]))
			continue;
		while (at < text.size() && IsSpace(text[at]))
			at++;
		if (text.compare(at, kName.size(), kName) != 0)
			continue;
		at += kName.size();
		while (at < text.size() && IsSpace(text[at]))
			at++;
		if (at >= text.size() || text[at] != '{')
			continue;

		bodyStart = at + 1;
		bodyEnd = text.find('}', bodyStart);
		return bodyEnd != std::string::npos;
	}
	return false;
}


// Reads the "name = value" fields of a resource body, separated by commas,
// into fields; quoted strings are kept with their quotes. Skips "//"
// comments.
typedef std::map<std::string, std::string> FieldMap;


static bool
ParseFields(const std::string& body, FieldMap& fields, std::string& error)
{
	size_t at = 0;
	const size_t size = body.size();
	while (true) {
		while (at < size) {
			if (IsSpace(body[at]))
				at++;
			else if (body.compare(at, 2, "//") == 0) {
				at = body.find('\n', at);
				if (at == std::string::npos)
					at = size;
			} else
				break;
		}
		if (at >= size)
			return true;

		size_t nameStart = at;
		while (at < size && IsIdentifierCharacter(body[at]))
			at++;
		const std::string name = body.substr(nameStart, at - nameStart);
		while (at < size && IsSpace(body[at]))
			at++;
		if (name.empty() || at >= size || body[at] != '=') {
			error = "app_version: expected \"name = value\" at \""
				+ body.substr(nameStart, 20) + "\"";
			return false;
		}
		at++;
		while (at < size && IsSpace(body[at]))
			at++;

		size_t valueStart = at;
		if (at < size && body[at] == '"') {
			at++;
			while (at < size && body[at] != '"')
				at += body[at] == '\\' ? 2 : 1;
			if (at >= size) {
				error = "app_version: unterminated string for " + name;
				return false;
			}
			at++;
		} else {
			while (at < size && body[at] != ',' && !IsSpace(body[at]))
				at++;
		}
		fields[name] = body.substr(valueStart, at - valueStart);

		while (at < size && IsSpace(body[at]))
			at++;
		if (at < size) {
			if (body[at] != ',') {
				error = "app_version: expected \",\" after " + name;
				return false;
			}
			at++;
		}
	}
}


bool
ParseRdefVersion(const std::string& rdefText, Version& version,
	std::string& error)
{
	size_t bodyStart = 0;
	size_t bodyEnd = 0;
	if (!FindAppVersionBody(rdefText, bodyStart, bodyEnd)) {
		error = "no \"resource app_version { ... }\" block";
		return false;
	}

	FieldMap fields;
	if (!ParseFields(rdefText.substr(bodyStart, bodyEnd - bodyStart), fields,
			error))
		return false;

	Version result;
	struct NumberField {
		const char*	name;
		int*		value;
	};
	const NumberField numbers[] = {
		{ "major", &result.major },
		{ "middle", &result.middle },
		{ "minor", &result.minor },
		{ "internal", &result.internal }
	};
	for (const NumberField& field : numbers) {
		auto found = fields.find(field.name);
		if (found == fields.end()) {
			error = std::string("app_version has no ") + field.name;
			return false;
		}
		if (!ParseNumber(found->second, *field.value)) {
			error = std::string("app_version: ") + field.name + " \""
				+ found->second + "\" is not a decimal number";
			return false;
		}
	}

	auto found = fields.find("variety");
	if (found == fields.end()) {
		error = "app_version has no variety";
		return false;
	}
	int index = 0;
	while (index < kVarietyCount && found->second != kVarietyNames[index].rdef)
		index++;
	if (index == kVarietyCount) {
		error = "app_version: unknown variety \"" + found->second
			+ "\" (expected B_APPV_DEVELOPMENT ... B_APPV_FINAL)";
		return false;
	}
	result.variety = kVarietyNames[index].variety;

	version = result;
	return true;
}


static std::string
QuotedRdefString(const std::string& text)
{
	std::string quoted = "\"";
	for (char c : text) {
		if (c == '"' || c == '\\')
			quoted += '\\';
		quoted += c;
	}
	return quoted + "\"";
}


std::string
RdefVersionBlock(const Version& version, const std::string& shortInfo,
	const std::string& longInfo)
{
	return "resource app_version {\n"
		"\tmajor  = " + std::to_string(version.major) + ",\n"
		"\tmiddle = " + std::to_string(version.middle) + ",\n"
		"\tminor  = " + std::to_string(version.minor) + ",\n"
		"\n"
		"\tvariety = " + RdefVarietyName(version.variety) + ",\n"
		"\tinternal = " + std::to_string(version.internal) + ",\n"
		"\n"
		"\tshort_info = " + QuotedRdefString(shortInfo) + ",\n"
		"\tlong_info = " + QuotedRdefString(longInfo) + "\n"
		"};";
}


static bool
IsVersionHeading(const std::string& line, const std::string& heading)
{
	if (line.compare(0, heading.size(), heading) != 0)
		return false;

	const std::string rest = line.substr(heading.size());
	if (rest.empty())
		return true;
	if (rest.size() > 3 && rest.compare(0, 3, " - ") == 0)
		return true;
	return rest.size() >= 3 && rest.compare(0, 2, " (") == 0
		&& rest.back() == ')';
}


bool
ChangelogHasVersion(const std::string& changelogText, const Version& version)
{
	const std::string heading = "## " + VersionText(version);
	size_t start = 0;
	while (start <= changelogText.size()) {
		size_t end = changelogText.find('\n', start);
		if (end == std::string::npos)
			end = changelogText.size();
		std::string line = changelogText.substr(start, end - start);
		while (!line.empty() && IsSpace(line.back()))
			line.pop_back();
		if (IsVersionHeading(line, heading))
			return true;
		start = end + 1;
	}
	return false;
}


Version
VersionFromParts(int major, int middle, int minor, int varietyIndex,
	int internal)
{
	Version version;
	version.major = major;
	version.middle = middle;
	version.minor = minor;
	version.variety = varietyIndex >= 0 && varietyIndex < kVarietyCount
		? kVarietyNames[varietyIndex].variety : VersionVariety::Development;
	version.internal = internal;
	return version;
}


} // namespace HiLo
