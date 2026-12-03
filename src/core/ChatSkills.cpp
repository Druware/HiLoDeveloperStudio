/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ChatSkills.h"

#include <algorithm>
#include <cstring>
#include <dirent.h>
#include <fstream>
#include <iterator>
#include <map>
#include <sys/stat.h>


namespace HiLo {


// How deep use_skill lists the files of a skill's directory.
static const int kMaxSkillFileDepth = 4;


static std::string
Trimmed(const std::string& text)
{
	size_t start = text.find_first_not_of(" \t\r\n");
	if (start == std::string::npos)
		return std::string();
	size_t end = text.find_last_not_of(" \t\r\n");
	return text.substr(start, end - start + 1);
}


// The text's lines without their line ends, "\r\n" included.
static std::vector<std::string>
SplitLines(const std::string& text)
{
	std::vector<std::string> lines;
	size_t start = 0;
	while (start < text.size()) {
		size_t newline = text.find('\n', start);
		if (newline == std::string::npos)
			newline = text.size();
		std::string line = text.substr(start, newline - start);
		if (!line.empty() && line.back() == '\r')
			line.pop_back();
		lines.push_back(line);
		start = newline + 1;
	}
	return lines;
}


// A scalar of the front matter without its quotes.
static std::string
Unquoted(const std::string& value)
{
	if (value.size() < 2 || value.front() != value.back()
		|| (value.front() != '"' && value.front() != '\'')) {
		return value;
	}

	const char quote = value.front();
	const std::string inner = value.substr(1, value.size() - 2);
	std::string result;
	for (size_t i = 0; i < inner.size(); i++) {
		if (quote == '\'' && inner[i] == '\'' && i + 1 < inner.size()
			&& inner[i + 1] == '\'') {
			result += '\'';
			i++;
		} else if (quote == '"' && inner[i] == '\\' && i + 1 < inner.size()) {
			char next = inner[++i];
			result += next == 'n' ? ' ' : next == 't' ? ' ' : next;
		} else
			result += inner[i];
	}
	return result;
}


static bool
IsBlockIndicator(const std::string& value)
{
	return value.empty() || value == ">" || value == "|" || value == ">-"
		|| value == "|-" || value == ">+" || value == "|+";
}


bool
IsValidSkillName(const std::string& name)
{
	if (name.empty() || name.size() > kMaxSkillNameLength
		|| name.front() == '-' || name.back() == '-') {
		return false;
	}
	for (char character : name) {
		if ((character < 'a' || character > 'z')
			&& (character < '0' || character > '9') && character != '-')
			return false;
	}
	return true;
}


bool
ParseSkill(const std::string& text, const std::string& directoryName,
	ChatSkill& skill, std::string& error)
{
	std::string body = text;
	if (body.compare(0, 3, "\xEF\xBB\xBF") == 0)
		body.erase(0, 3);

	const std::vector<std::string> lines = SplitLines(body);
	if (lines.empty() || Trimmed(lines[0]) != "---") {
		error = "it does not start with a front matter (a \"---\" line, "
			"\"name:\" and \"description:\" lines and another \"---\" "
			"line)";
		return false;
	}

	size_t end = 1;
	while (end < lines.size() && Trimmed(lines[end]) != "---"
		&& Trimmed(lines[end]) != "...")
		end++;
	if (end == lines.size()) {
		error = "its front matter does not end with a \"---\" line";
		return false;
	}

	std::map<std::string, std::string> values;
	for (size_t i = 1; i < end; i++) {
		const std::string& line = lines[i];
		if (line.empty() || line[0] == ' ' || line[0] == '\t'
			|| line[0] == '#') {
			continue;
		}
		size_t colon = line.find(':');
		if (colon == std::string::npos)
			continue;
		const std::string key = Trimmed(line.substr(0, colon));
		std::string value = Trimmed(line.substr(colon + 1));
		if (IsBlockIndicator(value)) {
			// The indented lines that follow, joined with spaces.
			value.clear();
			while (i + 1 < end && (lines[i + 1].empty()
					|| lines[i + 1][0] == ' ' || lines[i + 1][0] == '\t')) {
				const std::string part = Trimmed(lines[++i]);
				if (part.empty())
					continue;
				if (!value.empty())
					value += " ";
				value += part;
			}
		} else
			value = Unquoted(value);
		values[key] = value;
	}

	std::string name = directoryName;
	if (values.count("name") != 0)
		name = values["name"];
	if (!IsValidSkillName(name)) {
		error = "the name \"" + name + "\" is not valid: use 1 to "
			+ std::to_string(kMaxSkillNameLength) + " lowercase letters, "
			"digits and hyphens";
		return false;
	}

	std::string description = values["description"];
	for (char& character : description) {
		if (character == '\t' || character == '\r' || character == '\n')
			character = ' ';
	}
	if (description.empty()) {
		error = "the front matter has no \"description\"";
		return false;
	}
	if (description.size() > kMaxSkillDescriptionLength) {
		error = "the description is longer than "
			+ std::to_string(kMaxSkillDescriptionLength) + " bytes";
		return false;
	}

	std::string instructions;
	for (size_t i = end + 1; i < lines.size(); i++)
		instructions += lines[i] + "\n";

	skill.name = name;
	skill.description = description;
	skill.instructions = Trimmed(instructions);
	return true;
}


std::vector<SkillRoot>
ProjectSkillRoots(const std::string& projectDirectory)
{
	if (projectDirectory.empty())
		return {};
	return {
		{ projectDirectory + "/.claude/skills", "project" },
		{ projectDirectory + "/.hilo/skills", "project" }
	};
}


// The entries of a directory but "." and "..", sorted; none when it cannot
// be read.
static std::vector<std::string>
DirectoryEntries(const std::string& directory)
{
	std::vector<std::string> names;
	DIR* dir = opendir(directory.c_str());
	if (dir == NULL)
		return names;
	while (struct dirent* entry = readdir(dir)) {
		if (strcmp(entry->d_name, ".") != 0
			&& strcmp(entry->d_name, "..") != 0) {
			names.push_back(entry->d_name);
		}
	}
	closedir(dir);
	std::sort(names.begin(), names.end());
	return names;
}


static bool
IsDirectory(const std::string& path)
{
	struct stat status;
	return stat(path.c_str(), &status) == 0 && S_ISDIR(status.st_mode);
}


static bool
IsRegularFile(const std::string& path, off_t& size)
{
	struct stat status;
	if (stat(path.c_str(), &status) != 0 || !S_ISREG(status.st_mode))
		return false;
	size = status.st_size;
	return true;
}


// Adds the files below directory, as paths that start with prefix, to
// files; hidden entries are left out.
static void
CollectFiles(const std::string& directory, const std::string& prefix,
	int depth, std::vector<std::string>& files)
{
	for (const std::string& name : DirectoryEntries(directory)) {
		if (files.size() >= kMaxSkillFiles)
			return;
		if (name[0] == '.' || (prefix.empty() && name == kSkillFileName))
			continue;
		const std::string path = directory + "/" + name;
		if (IsDirectory(path)) {
			if (depth < kMaxSkillFileDepth)
				CollectFiles(path, prefix + name + "/", depth + 1, files);
			continue;
		}
		off_t size;
		if (IsRegularFile(path, size))
			files.push_back(prefix + name);
	}
}


std::vector<ChatSkill>
LoadSkills(const std::vector<SkillRoot>& roots,
	std::vector<std::string>& problems)
{
	std::map<std::string, ChatSkill> byName;
	for (const SkillRoot& root : roots) {
		if (!IsDirectory(root.directory))
			continue;
		for (const std::string& name : DirectoryEntries(root.directory)) {
			if (name[0] == '.')
				continue;
			const std::string directory = root.directory + "/" + name;
			const std::string file = directory + "/" + kSkillFileName;
			off_t size;
			if (!IsDirectory(directory) || !IsRegularFile(file, size))
				continue;

			const std::string where = "The " + root.label + " skill " + file;
			if ((size_t)size > kMaxSkillFileBytes) {
				problems.push_back(where + " was left out: it is larger than "
					+ std::to_string(kMaxSkillFileBytes / 1024) + " KB.");
				continue;
			}
			std::ifstream stream(file, std::ios::binary);
			if (!stream) {
				problems.push_back(where + " was left out: it cannot be "
					"read.");
				continue;
			}
			const std::string text((std::istreambuf_iterator<char>(stream)),
				std::istreambuf_iterator<char>());

			ChatSkill skill;
			std::string error;
			if (!ParseSkill(text, name, skill, error)) {
				problems.push_back(where + " was left out: " + error + ".");
				continue;
			}
			skill.directory = directory;
			CollectFiles(directory, "", 1, skill.files);
			byName[skill.name] = skill;
		}
	}

	std::vector<ChatSkill> skills;
	for (const auto& entry : byName)
		skills.push_back(entry.second);
	return skills;
}


const ChatSkill*
FindSkill(const std::vector<ChatSkill>& skills, const std::string& name)
{
	for (const ChatSkill& skill : skills) {
		if (skill.name == name)
			return &skill;
	}
	return nullptr;
}


std::string
ChatSkillsPrompt(const std::vector<ChatSkill>& skills)
{
	if (skills.empty())
		return std::string();

	std::string prompt = "\n\nThe user gave you skills, instructions for "
		"particular kinds of tasks. When a request fits a skill's "
		"description, call use_skill with the skill's name before you start "
		"on it, and follow the instructions it returns. The skills:\n";
	for (const ChatSkill& skill : skills)
		prompt += "- " + skill.name + ": " + skill.description + "\n";
	return prompt;
}


std::string
UseSkillResult(const ChatSkill& skill)
{
	std::string result = "The skill \"" + skill.name + "\" ("
		+ skill.directory + "/" + kSkillFileName + "). Follow its "
		"instructions:\n\n";
	if (skill.instructions.empty())
		result += "(The skill has no instructions besides its description.)";
	else
		result += skill.instructions;
	result += "\n\n";

	if (skill.files.empty()) {
		result += "The skill's directory holds no other files.\n";
		return result;
	}
	result += "The skill's directory, " + skill.directory + ", holds these "
		"files, which the instructions may name by relative paths; read "
		"them with read_file by their absolute paths:\n";
	for (const std::string& file : skill.files)
		result += skill.directory + "/" + file + "\n";
	if (skill.files.size() >= kMaxSkillFiles) {
		result += "[... only the first " + std::to_string(kMaxSkillFiles)
			+ " files are listed ...]\n";
	}
	return result;
}


std::string
UnknownSkillResult(const std::string& name,
	const std::vector<ChatSkill>& skills)
{
	std::string result = "There is no skill \"" + name + "\".";
	if (skills.empty())
		return result + " The user has given you no skills.";

	result += " The skills are: ";
	for (size_t i = 0; i < skills.size(); i++)
		result += (i == 0 ? "" : ", ") + skills[i].name;
	return result + ".";
}


} // namespace HiLo
