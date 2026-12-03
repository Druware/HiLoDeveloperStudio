/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef CHAT_SKILLS_H
#define CHAT_SKILLS_H


#include <cstddef>
#include <string>
#include <vector>


namespace HiLo {


// Skills: instructions for particular tasks that the user gives the chat,
// in the form of Agent Skills. A skill is a directory that holds a
// SKILL.md file, Markdown that starts with a front matter between two
// "---" lines:
//
//	---
//	name: haiku-review
//	description: Reviews a change against the Haiku coding guidelines.
//	---
//	# Haiku review
//	...
//
// The system prompt lists every skill's name and description; the model
// calls use_skill with a name to get the instructions, and reads the other
// files of the skill's directory, which the instructions may refer to,
// with read_file. Skills are found in the user's settings directory
// (B_USER_SETTINGS_DIRECTORY/HiLo/Skills) and in the project's .claude/skills
// and .hilo/skills directories; a project's skill takes the place of the
// user's skill of the same name.


// The directory of the user's skills, in the settings directory.
const char* const kSkillsDirectoryName = "Skills";

// The file that makes a directory a skill.
const char* const kSkillFileName = "SKILL.md";

// The most a SKILL.md may hold, and the most files of a skill's directory
// that the use_skill result lists.
static const size_t kMaxSkillFileBytes = 128 * 1024;
static const size_t kMaxSkillFiles = 100;

// The longest name and description a skill may have.
static const size_t kMaxSkillNameLength = 64;
static const size_t kMaxSkillDescriptionLength = 1024;


struct ChatSkill {
	std::string		name;
	std::string		description;
	std::string		instructions;
		// The Markdown after the front matter.
	std::string		directory;
		// The absolute path of the skill's directory.
	std::vector<std::string> files;
		// The other files of the directory, relative to it, sorted; at
		// most kMaxSkillFiles.
};


// A directory whose subdirectories are skills.
struct SkillRoot {
	std::string		directory;
	std::string		label;
		// For the problems, such as "user" or "project".
};


// Whether name is a valid skill name: 1 to kMaxSkillNameLength lowercase
// ASCII letters, digits and hyphens, not starting or ending with a hyphen.
bool			IsValidSkillName(const std::string& name);

// Reads the text of a SKILL.md: the front matter's "name" and
// "description" (other keys, such as "license" or "allowed-tools", are
// ignored) and the instructions after it. A value may be quoted with ' or
// ", or be a block (">" or "|", or empty) of the indented lines that
// follow, which are joined with spaces. A missing name is taken from
// directoryName. False, with the reason in error, for a text without a
// front matter, an invalid name, or a missing, empty or too long
// description. skill.directory and skill.files are not touched.
bool			ParseSkill(const std::string& text,
					const std::string& directoryName, ChatSkill& skill,
					std::string& error);

// The roots of the project in that directory: its .claude/skills and
// .hilo/skills directories, in that order.
std::vector<SkillRoot> ProjectSkillRoots(const std::string& projectDirectory);

// The skills of every subdirectory of the roots that holds a SKILL.md, in
// the order of their names. A root that does not exist is skipped; a
// skill of a later root takes the place of one of the same name before.
// Each skill that cannot be read is left out and gets a line in problems.
std::vector<ChatSkill> LoadSkills(const std::vector<SkillRoot>& roots,
					std::vector<std::string>& problems);

// The skill called name, or nullptr.
const ChatSkill* FindSkill(const std::vector<ChatSkill>& skills,
					const std::string& name);

// The part of the system prompt that lists the skills and tells the model
// to call use_skill; empty when there are none. It begins with a blank
// line, to be appended to the prompt.
std::string		ChatSkillsPrompt(const std::vector<ChatSkill>& skills);

// The use_skill result: the skill's instructions, its directory and the
// files in it.
std::string		UseSkillResult(const ChatSkill& skill);

// The use_skill result for a name that no skill has, listing the names
// there are.
std::string		UnknownSkillResult(const std::string& name,
					const std::vector<ChatSkill>& skills);


} // namespace HiLo


#endif // CHAT_SKILLS_H
