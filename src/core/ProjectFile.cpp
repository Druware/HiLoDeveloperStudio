/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ProjectFile.h"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unistd.h>


namespace HiLo {


static const char* kWhitespace = " \t\r";

// The writer emits the settings the generator knows about in this order,
// followed by any other settings in alphabetical order.
static const char* kSettingOrder[] = {
	"OPTIMIZE", "DEBUG", "DEFINES", "CFLAGS", "CXXFLAGS", "LDFLAGS",
	"LIBPATHS", "CC", "CXX"
};


struct TargetList {
	const char*					key;
	std::vector<std::string>	Target::* list;
};


static const TargetList kTargetLists[] = {
	{ "source", &Target::sources },
	{ "header", &Target::headers },
	{ "resource", &Target::resources },
	{ "library", &Target::libraries },
	{ "dependency", &Target::dependencies },
	{ "include", &Target::includePaths }
};


// The configuration references of a scheme, in writer order. The first is
// required; the others are optional.
struct SchemeConfigurationKey {
	const char*					key;
	std::string					Scheme::* name;
};


static const SchemeConfigurationKey kSchemeConfigurationKeys[] = {
	{ "configuration", &Scheme::configurationName },
	{ "run-configuration", &Scheme::runConfigurationName },
	{ "debug-configuration", &Scheme::debugConfigurationName },
	{ "test-configuration", &Scheme::testConfigurationName }
};


static const size_t kSchemeConfigurationKeyCount
	= sizeof(kSchemeConfigurationKeys) / sizeof(kSchemeConfigurationKeys[0]);


static std::string
Trim(const std::string& text)
{
	size_t start = text.find_first_not_of(kWhitespace);
	if (start == std::string::npos)
		return std::string();

	size_t end = text.find_last_not_of(kWhitespace);
	return text.substr(start, end - start + 1);
}


// Splits text into its first whitespace-delimited word and the trimmed rest.
static void
SplitWord(const std::string& text, std::string& word, std::string& rest)
{
	std::string trimmed = Trim(text);
	size_t end = trimmed.find_first_of(kWhitespace);
	if (end == std::string::npos) {
		word = trimmed;
		rest.clear();
		return;
	}

	word = trimmed.substr(0, end);
	rest = Trim(trimmed.substr(end));
}


static bool
IsBlockKeyword(const std::string& key)
{
	return key == "configuration" || key == "target" || key == "scheme"
		|| key == "group";
}


class ProjectParser {
public:
								ProjectParser(
									std::vector<std::string>* warnings);

			bool				Parse(const std::string& text,
									Project& project, std::string& error);

private:
	enum class Block {
		None,
		Configuration,
		Target,
		Scheme,
		Group
	};

			bool				ParseLine(const std::string& key,
									const std::string& value);
			bool				ParseTopLevelKey(const std::string& key,
									const std::string& value);
			bool				ParseTargetKey(const std::string& key,
									const std::string& value);
			bool				ParseTargetSetting(Target& target,
									const std::string& value);
			bool				ParseSchemeKey(const std::string& key,
									const std::string& value);
			bool				OpenBlock(const std::string& key,
									const std::string& name);
			bool				CloseBlock();
			bool				CheckEndOfFile();

			bool				RequireValue(const std::string& key,
									const std::string& value);
			bool				Fail(int line, const std::string& message);
			void				WarnUnknownKey(const std::string& key);
	static	const char*			BlockName(Block block);

			Project				fProject;
			std::vector<std::string>* fWarnings;
			std::string			fError;
			int					fLine;
			Block				fBlock;
			int					fBlockLine;
			std::vector<Group>	fOpenGroups;
			std::vector<int>	fOpenGroupLines;
			int					fSchemeTargetLine;
			// The line of each dependency, by target and dependency index.
			std::vector<std::vector<int> > fDependencyLines;
			// By index in kSchemeConfigurationKeys.
			int					fSchemeConfigurationLines[
									kSchemeConfigurationKeyCount];
};


ProjectParser::ProjectParser(std::vector<std::string>* warnings)
	:
	fWarnings(warnings),
	fLine(0),
	fBlock(Block::None),
	fBlockLine(0),
	fSchemeTargetLine(0),
	fSchemeConfigurationLines()
{
}


bool
ProjectParser::Parse(const std::string& text, Project& project,
	std::string& error)
{
	size_t start = 0;
	while (start <= text.size()) {
		size_t end = text.find('\n', start);
		if (end == std::string::npos)
			end = text.size();

		fLine++;
		std::string line = Trim(text.substr(start, end - start));
		start = end + 1;
		if (line.empty() || line[0] == '#')
			continue;

		std::string key;
		std::string value;
		SplitWord(line, key, value);
		if (!ParseLine(key, value)) {
			error = fError;
			return false;
		}
	}

	if (!CheckEndOfFile()) {
		error = fError;
		return false;
	}

	// A dependency may name a target declared later in the file.
	size_t targetIndex = 0;
	size_t dependencyIndex = 0;
	std::string dependencyError = DependencyError(fProject, &targetIndex,
		&dependencyIndex);
	if (!dependencyError.empty()) {
		Fail(fDependencyLines[targetIndex][dependencyIndex], dependencyError);
		error = fError;
		return false;
	}

	// The declared version only had to be one this build reads.
	fProject.formatVersion = RequiredFormatVersion(fProject);
	project = fProject;
	return true;
}


bool
ProjectParser::ParseLine(const std::string& key, const std::string& value)
{
	if (key == "end")
		return CloseBlock();

	// Inside a scheme, "target" and "configuration" are references.
	bool isSchemeReference = fBlock == Block::Scheme
		&& (key == "target" || key == "configuration");
	if (IsBlockKeyword(key) && !isSchemeReference) {
		if (fBlock == Block::None || (fBlock == Block::Group && key == "group"))
			return OpenBlock(key, value);
		return Fail(fLine, "'" + key + "' block cannot be nested in a "
			+ BlockName(fBlock) + " block");
	}

	switch (fBlock) {
		case Block::None:
			return ParseTopLevelKey(key, value);

		case Block::Configuration:
			if (key == "setting") {
				std::string name;
				std::string settingValue;
				SplitWord(value, name, settingValue);
				if (!RequireValue(key, name))
					return false;
				fProject.configurations.back().settings[name] = settingValue;
				return true;
			}
			break;

		case Block::Target:
			return ParseTargetKey(key, value);

		case Block::Scheme:
			return ParseSchemeKey(key, value);

		case Block::Group:
			if (key == "file") {
				if (!RequireValue(key, value))
					return false;
				fOpenGroups.back().files.push_back(value);
				return true;
			}
			break;
	}

	WarnUnknownKey(key);
	return true;
}


bool
ProjectParser::ParseTopLevelKey(const std::string& key,
	const std::string& value)
{
	if (key == "project") {
		if (!RequireValue(key, value))
			return false;
		fProject.name = value;
		return true;
	}

	if (key == "format") {
		char* end;
		long version = strtol(value.c_str(), &end, 10);
		if (value.empty() || *end != '\0' || version < 1)
			return Fail(fLine, "invalid format version '" + value + "'");
		if (version > kNewestFormatVersion) {
			return Fail(fLine, "unsupported format version " + value
				+ " (newest supported is "
				+ std::to_string(kNewestFormatVersion) + ")");
		}
		return true;
	}

	if (key == "file") {
		if (!RequireValue(key, value))
			return false;
		fProject.rootGroup.files.push_back(value);
		return true;
	}

	return Fail(fLine, "unknown block keyword '" + key + "'");
}


bool
ProjectParser::ParseTargetKey(const std::string& key,
	const std::string& value)
{
	Target& target = fProject.targets.back();

	if (key == "type") {
		if (!TargetTypeFromName(value, target.type))
			return Fail(fLine, "unknown target type '" + value + "'");
		return true;
	}

	if (key == "signature") {
		if (!RequireValue(key, value))
			return false;
		target.signature = value;
		return true;
	}

	if (key == "jam-target") {
		if (!RequireValue(key, value))
			return false;
		target.jamTarget = value;
		return true;
	}

	if (key == "setting")
		return ParseTargetSetting(target, value);

	if (key == "dependency") {
		if (!RequireValue(key, value))
			return false;
		if (std::find(target.dependencies.begin(), target.dependencies.end(),
				value) != target.dependencies.end()) {
			if (fWarnings != nullptr) {
				fWarnings->push_back("line " + std::to_string(fLine)
					+ ": duplicate dependency '" + value + "' dropped");
			}
			return true;
		}
		target.dependencies.push_back(value);
		fDependencyLines.back().push_back(fLine);
		return true;
	}

	for (const TargetList& entry : kTargetLists) {
		if (key == entry.key) {
			if (!RequireValue(key, value))
				return false;
			(target.*entry.list).push_back(value);
			return true;
		}
	}

	WarnUnknownKey(key);
	return true;
}


// "setting NAME value..." applies to all configurations,
// "setting <Configuration> NAME value..." to a single one.
bool
ProjectParser::ParseTargetSetting(Target& target, const std::string& value)
{
	std::string first;
	std::string rest;
	SplitWord(value, first, rest);
	if (!RequireValue("setting", first))
		return false;

	if (fProject.FindConfiguration(first) == nullptr) {
		target.settings[first] = rest;
		return true;
	}

	std::string name;
	std::string settingValue;
	SplitWord(rest, name, settingValue);
	if (name.empty()) {
		return Fail(fLine, "'setting " + first
			+ "' requires a setting name");
	}
	target.configurationSettings[first][name] = settingValue;
	return true;
}


bool
ProjectParser::ParseSchemeKey(const std::string& key,
	const std::string& value)
{
	Scheme& scheme = fProject.schemes.back();

	if (key == "target") {
		if (!RequireValue(key, value))
			return false;
		scheme.targetName = value;
		fSchemeTargetLine = fLine;
		return true;
	}

	for (size_t i = 0; i < kSchemeConfigurationKeyCount; i++) {
		if (key == kSchemeConfigurationKeys[i].key) {
			if (!RequireValue(key, value))
				return false;
			scheme.*kSchemeConfigurationKeys[i].name = value;
			fSchemeConfigurationLines[i] = fLine;
			return true;
		}
	}

	if (key == "argument") {
		if (!RequireValue(key, value))
			return false;
		scheme.arguments.push_back(value);
		return true;
	}

	if (key == "environment") {
		if (!RequireValue(key, value))
			return false;
		EnvironmentVariable variable;
		if (!ParseEnvironmentVariable(value, variable)) {
			return Fail(fLine, "invalid environment variable '" + value
				+ "' (expected NAME=value, NAME made of letters, digits "
				"and '_', not starting with a digit)");
		}
		scheme.environment.push_back(variable);
		return true;
	}

	if (key == "working-directory") {
		if (!RequireValue(key, value))
			return false;
		scheme.workingDirectory = value;
		return true;
	}

	WarnUnknownKey(key);
	return true;
}


bool
ProjectParser::OpenBlock(const std::string& key, const std::string& name)
{
	if (name.empty())
		return Fail(fLine, "'" + key + "' requires a name");

	if (key == "group") {
		Group group;
		group.name = name;
		fOpenGroups.push_back(group);
		fOpenGroupLines.push_back(fLine);
		fBlock = Block::Group;
		return true;
	}

	if (key == "configuration") {
		if (fProject.FindConfiguration(name) != nullptr)
			return Fail(fLine, "duplicate configuration '" + name + "'");
		Configuration configuration;
		configuration.name = name;
		fProject.configurations.push_back(configuration);
		fBlock = Block::Configuration;
	} else if (key == "target") {
		if (fProject.FindTarget(name) != nullptr)
			return Fail(fLine, "duplicate target '" + name + "'");
		Target target;
		target.name = name;
		fProject.targets.push_back(target);
		fDependencyLines.push_back(std::vector<int>());
		fBlock = Block::Target;
	} else {
		if (fProject.FindScheme(name) != nullptr)
			return Fail(fLine, "duplicate scheme '" + name + "'");
		Scheme scheme;
		scheme.name = name;
		fProject.schemes.push_back(scheme);
		fSchemeTargetLine = fLine;
		for (int& line : fSchemeConfigurationLines)
			line = fLine;
		fBlock = Block::Scheme;
	}

	fBlockLine = fLine;
	return true;
}


bool
ProjectParser::CloseBlock()
{
	switch (fBlock) {
		case Block::None:
			return Fail(fLine, "'end' without an open block");

		case Block::Scheme:
		{
			// Schemes must follow the targets and configurations they use.
			const Scheme& scheme = fProject.schemes.back();
			if (fProject.FindTarget(scheme.targetName) == nullptr) {
				return Fail(fSchemeTargetLine, "scheme '" + scheme.name
					+ "' references unknown target '" + scheme.targetName
					+ "'");
			}
			// Build's configuration is required, the others are optional.
			for (size_t i = 0; i < kSchemeConfigurationKeyCount; i++) {
				const std::string& name
					= scheme.*kSchemeConfigurationKeys[i].name;
				if ((i == 0 || !name.empty())
					&& fProject.FindConfiguration(name) == nullptr) {
					return Fail(fSchemeConfigurationLines[i], "scheme '"
						+ scheme.name + "' references unknown configuration '"
						+ name + "'");
				}
			}
			break;
		}

		case Block::Group:
		{
			Group group = fOpenGroups.back();
			fOpenGroups.pop_back();
			fOpenGroupLines.pop_back();
			if (!fOpenGroups.empty()) {
				fOpenGroups.back().groups.push_back(group);
				return true;
			}
			fProject.rootGroup.groups.push_back(group);
			break;
		}

		case Block::Configuration:
		case Block::Target:
			break;
	}

	fBlock = Block::None;
	return true;
}


bool
ProjectParser::CheckEndOfFile()
{
	std::string name;
	int line = fBlockLine;
	switch (fBlock) {
		case Block::None:
			return true;
		case Block::Configuration:
			name = fProject.configurations.back().name;
			break;
		case Block::Target:
			name = fProject.targets.back().name;
			break;
		case Block::Scheme:
			name = fProject.schemes.back().name;
			break;
		case Block::Group:
			name = fOpenGroups.back().name;
			line = fOpenGroupLines.back();
			break;
	}

	return Fail(line, std::string("missing 'end' for ") + BlockName(fBlock)
		+ " '" + name + "'");
}


bool
ProjectParser::RequireValue(const std::string& key, const std::string& value)
{
	if (!value.empty())
		return true;
	return Fail(fLine, "'" + key + "' requires a value");
}


bool
ProjectParser::Fail(int line, const std::string& message)
{
	fError = "line " + std::to_string(line) + ": " + message;
	return false;
}


void
ProjectParser::WarnUnknownKey(const std::string& key)
{
	if (fWarnings == nullptr)
		return;

	fWarnings->push_back("line " + std::to_string(fLine) + ": unknown key '"
		+ key + "' in " + BlockName(fBlock) + " block");
}


const char*
ProjectParser::BlockName(Block block)
{
	switch (block) {
		case Block::Configuration:
			return "configuration";
		case Block::Target:
			return "target";
		case Block::Scheme:
			return "scheme";
		case Block::Group:
			return "group";
		case Block::None:
			break;
	}
	return "top-level";
}


static void
AppendSetting(std::string& out, const std::string& selector,
	const std::string& name, const std::string& value)
{
	out += "\tsetting ";
	if (!selector.empty())
		out += selector + " ";
	out += name;
	if (!value.empty())
		out += " " + value;
	out += "\n";
}


static void
AppendSettings(std::string& out, const std::string& selector,
	const Settings& settings)
{
	for (const char* name : kSettingOrder) {
		Settings::const_iterator setting = settings.find(name);
		if (setting != settings.end())
			AppendSetting(out, selector, setting->first, setting->second);
	}

	for (const auto& [name, value] : settings) {
		bool alreadyWritten = false;
		for (const char* orderedName : kSettingOrder) {
			if (name == orderedName)
				alreadyWritten = true;
		}
		if (!alreadyWritten)
			AppendSetting(out, selector, name, value);
	}
}


static void
AppendGroup(std::string& out, const Group& group, int depth)
{
	std::string indent(depth, '\t');
	out += indent + "group " + group.name + "\n";
	for (const std::string& file : group.files)
		out += indent + "\tfile " + file + "\n";
	for (const Group& child : group.groups)
		AppendGroup(out, child, depth + 1);
	out += indent + "end\n";
}


static bool
ReadFile(const std::string& path, std::string& text, std::string& error)
{
	FILE* file = fopen(path.c_str(), "rb");
	if (file == nullptr) {
		error = "cannot open '" + path + "': " + strerror(errno);
		return false;
	}

	text.clear();
	char buffer[4096];
	size_t bytesRead;
	while ((bytesRead = fread(buffer, 1, sizeof(buffer), file)) > 0)
		text.append(buffer, bytesRead);

	bool failed = ferror(file) != 0;
	fclose(file);
	if (failed) {
		error = "cannot read '" + path + "'";
		return false;
	}
	return true;
}


int
RequiredFormatVersion(const Project& project)
{
	for (const Target& target : project.targets) {
		if (!target.dependencies.empty())
			return 4;
	}
	for (const Target& target : project.targets) {
		if (!target.jamTarget.empty())
			return 3;
	}
	for (const Scheme& scheme : project.schemes) {
		if (!scheme.runConfigurationName.empty()
			|| !scheme.debugConfigurationName.empty()
			|| !scheme.testConfigurationName.empty()
			|| !scheme.environment.empty()
			|| !scheme.workingDirectory.empty()) {
			return 2;
		}
	}
	return 1;
}


static bool
HasExtension(const std::string& path, const char* extension)
{
	const std::string suffix = std::string(".") + extension;
	return path.size() > suffix.size()
		&& path.compare(path.size() - suffix.size(), suffix.size(), suffix)
			== 0;
}


bool
IsProjectFileName(const std::string& path)
{
	return HasExtension(path, kProjectFileExtension)
		|| HasExtension(path, kLegacyProjectFileExtension);
}


std::string
ProjectFileSavePath(const std::string& path)
{
	if (!HasExtension(path, kLegacyProjectFileExtension))
		return path;
	return path.substr(0, path.size()
			- std::strlen(kLegacyProjectFileExtension))
		+ kProjectFileExtension;
}


bool
ProjectFile::Parse(const std::string& text, Project& project,
	std::string& error, std::vector<std::string>* warnings)
{
	ProjectParser parser(warnings);
	return parser.Parse(text, project, error);
}


bool
ProjectFile::ShouldSetType(const std::string& currentType)
{
	return currentType.empty() || currentType == "text/plain"
		|| currentType == "application/octet-stream"
		|| currentType == kLegacyProjectFileMimeType;
}


std::string
ProjectFile::Serialize(const Project& project)
{
	std::string out = std::string(kProjectFileHeader) + "\n";
	if (!project.name.empty())
		out += "project " + project.name + "\n";
	out += "format " + std::to_string(RequiredFormatVersion(project)) + "\n";

	for (const Configuration& configuration : project.configurations) {
		out += "\nconfiguration " + configuration.name + "\n";
		AppendSettings(out, "", configuration.settings);
		out += "end\n";
	}

	for (const Target& target : project.targets) {
		out += "\ntarget " + target.name + "\n";
		out += std::string("\ttype ") + TargetTypeName(target.type) + "\n";
		if (!target.signature.empty())
			out += "\tsignature " + target.signature + "\n";
		if (!target.jamTarget.empty())
			out += "\tjam-target " + target.jamTarget + "\n";
		for (const TargetList& entry : kTargetLists) {
			for (const std::string& item : target.*entry.list)
				out += std::string("\t") + entry.key + " " + item + "\n";
		}
		AppendSettings(out, "", target.settings);
		for (const auto& [configuration, settings]
				: target.configurationSettings) {
			AppendSettings(out, configuration, settings);
		}
		out += "end\n";
	}

	for (const Scheme& scheme : project.schemes) {
		out += "\nscheme " + scheme.name + "\n";
		if (!scheme.targetName.empty())
			out += "\ttarget " + scheme.targetName + "\n";
		for (const SchemeConfigurationKey& entry : kSchemeConfigurationKeys) {
			const std::string& name = scheme.*entry.name;
			if (!name.empty())
				out += std::string("\t") + entry.key + " " + name + "\n";
		}
		for (const std::string& argument : scheme.arguments)
			out += "\targument " + argument + "\n";
		for (const EnvironmentVariable& variable : scheme.environment) {
			out += "\tenvironment " + variable.name + "=" + variable.value
				+ "\n";
		}
		if (!scheme.workingDirectory.empty())
			out += "\tworking-directory " + scheme.workingDirectory + "\n";
		out += "end\n";
	}

	if (!project.rootGroup.files.empty()) {
		out += "\n";
		for (const std::string& file : project.rootGroup.files)
			out += "file " + file + "\n";
	}

	for (const Group& group : project.rootGroup.groups) {
		out += "\n";
		AppendGroup(out, group, 0);
	}

	return out;
}


bool
ProjectFile::Load(const std::string& path, Project& project,
	std::string& error)
{
	std::string text;
	if (!ReadFile(path, text, error))
		return false;

	char* resolved = realpath(path.c_str(), nullptr);
	if (resolved == nullptr) {
		error = "cannot resolve '" + path + "': " + strerror(errno);
		return false;
	}
	std::string absolutePath = resolved;
	free(resolved);

	Project loaded;
	std::string parseError;
	if (!Parse(text, loaded, parseError)) {
		error = path + ": " + parseError;
		return false;
	}

	size_t slash = absolutePath.rfind('/');
	loaded.directory = slash == 0 ? "/" : absolutePath.substr(0, slash);
	project = loaded;
	return true;
}


bool
ProjectFile::Save(const Project& project, const std::string& path,
	std::string& error)
{
	std::string text = Serialize(project);
	std::string temporaryPath = path + ".tmp";

	FILE* file = fopen(temporaryPath.c_str(), "wb");
	if (file == nullptr) {
		error = "cannot create '" + temporaryPath + "': " + strerror(errno);
		return false;
	}

	bool written = fwrite(text.data(), 1, text.size(), file) == text.size();
	int writeError = errno;
	if (fclose(file) != 0 && written) {
		written = false;
		writeError = errno;
	}
	if (!written) {
		unlink(temporaryPath.c_str());
		error = "cannot write '" + temporaryPath + "': "
			+ strerror(writeError);
		return false;
	}

	if (rename(temporaryPath.c_str(), path.c_str()) != 0) {
		int renameError = errno;
		unlink(temporaryPath.c_str());
		error = "cannot replace '" + path + "': " + strerror(renameError);
		return false;
	}
	return true;
}


} // namespace HiLo
