/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ProjectImport.h"

#include <algorithm>
#include <cctype>
#include <dirent.h>
#include <map>
#include <sys/stat.h>
#include <utility>

#include "MakefileGenerator.h"
#include "ProjectEdit.h"
#include "ProjectFile.h"


namespace HiLo {


static const char* kWhitespace = " \t\r\n";
static const int kMaxExpansionDepth = 32;
// Haiku's own tree nests SubInclude 7 levels below src; a Jamfile that
// reaches itself again through a symbolic link under a new path would
// otherwise recurse until the stack overflows.
static const int kMaxIncludeDepth = 32;
// How deep $(shell find ...) descends and how many entries it visits
// before it gives up, against loops of links and a find of a whole disk.
static const int kMaxFindDepth = 32;
static const size_t kMaxFindEntries = 20000;
static const size_t kMaxQuotedLength = 60;
static const char* kCxxLibraryNote = "HiLo links C++ targets with g++, "
	"which adds the C++ standard library";


// A path or name from the build file and the line it is on; file is the
// Jamfile it is in when SubInclude named that one, else empty.
struct ImportItem {
	std::string		text;
	int				line;
	std::string		file;
};


// A target as an importer reads it, before BuildProject() checks its files.
struct ImportedTarget {
	std::string		name;
	int				line = 0;
	std::string		file;
	TargetType		type = TargetType::Application;
	std::string		signature;
	std::vector<ImportItem> sources;
	std::vector<ImportItem> resources;
	std::vector<std::string> libraries;
	std::vector<ImportItem> includePaths;
	Settings		settings;
	// The jam target that builds it, for a target only jam can build.
	std::string		jamTarget;
};


static std::string
Trim(const std::string& text)
{
	size_t start = text.find_first_not_of(kWhitespace);
	if (start == std::string::npos)
		return std::string();

	size_t end = text.find_last_not_of(kWhitespace);
	return text.substr(start, end - start + 1);
}


static std::vector<std::string>
SplitWords(const std::string& text)
{
	std::vector<std::string> words;
	size_t position = 0;
	while (true) {
		size_t start = text.find_first_not_of(kWhitespace, position);
		if (start == std::string::npos)
			break;
		size_t end = text.find_first_of(kWhitespace, start);
		if (end == std::string::npos)
			end = text.size();
		words.push_back(text.substr(start, end - start));
		position = end;
	}
	return words;
}


static std::string
Join(const std::vector<std::string>& words, const std::string& separator)
{
	std::string text;
	for (size_t i = 0; i < words.size(); i++)
		text += (i > 0 ? separator : "") + words[i];
	return text;
}


static std::string
JoinFlags(const std::string& a, const std::string& b)
{
	if (a.empty())
		return b;
	if (b.empty())
		return a;
	return a + " " + b;
}


static bool
StartsWith(const std::string& text, const std::string& prefix)
{
	return text.compare(0, prefix.size(), prefix) == 0;
}


static bool
EndsWith(const std::string& text, const std::string& suffix)
{
	return text.size() >= suffix.size()
		&& text.compare(text.size() - suffix.size(), suffix.size(), suffix)
			== 0;
}


static bool
Contains(const std::vector<std::string>& list, const std::string& item)
{
	return std::find(list.begin(), list.end(), item) != list.end();
}


static void
AddUnique(std::vector<std::string>& list, const std::string& item)
{
	if (!Contains(list, item))
		list.push_back(item);
}


// Shortens text from the build file for a warning.
static std::string
Quoted(const std::string& text)
{
	if (text.size() <= kMaxQuotedLength)
		return "'" + text + "'";
	return "'" + text.substr(0, kMaxQuotedLength - 3) + "...'";
}


// Adds "line <line>: <message>" (just the message for line 0) unless the
// same warning is already there.
static void
AddWarning(std::vector<std::string>& warnings, int line,
	const std::string& message)
{
	std::string text = line > 0
		? "line " + std::to_string(line) + ": " + message : message;
	AddUnique(warnings, text);
}


// AddWarning() for a line of file, a Jamfile that SubInclude named; just
// AddWarning() when file is empty.
static void
AddFileWarning(std::vector<std::string>& warnings, const std::string& file,
	int line, const std::string& message)
{
	if (file.empty()) {
		AddWarning(warnings, line, message);
		return;
	}
	std::string text = file + ": ";
	if (line > 0)
		text += "line " + std::to_string(line) + ": ";
	AddUnique(warnings, text + message);
}


static std::vector<std::string>
PathComponents(const std::string& path)
{
	std::vector<std::string> components;
	size_t start = 0;
	while (start <= path.size()) {
		size_t end = path.find('/', start);
		if (end == std::string::npos)
			end = path.size();
		std::string component = path.substr(start, end - start);
		if (!component.empty() && component != ".")
			components.push_back(component);
		start = end + 1;
	}
	return components;
}


// Removes "." components, empty components and "<dir>/.." pairs; "." for a
// relative path that becomes empty.
static std::string
NormalizePath(const std::string& path)
{
	bool absolute = !path.empty() && path[0] == '/';
	std::vector<std::string> result;
	for (const std::string& component : PathComponents(path)) {
		if (component == ".." && !result.empty() && result.back() != "..")
			result.pop_back();
		else if (component != ".." || !absolute || !result.empty())
			result.push_back(component);
	}

	std::string text = Join(result, "/");
	if (absolute)
		return "/" + text;
	return text.empty() ? "." : text;
}


// The groups a file goes into: its directories without "." and "..".
static std::vector<std::string>
GroupPathFor(const std::string& path)
{
	std::vector<std::string> components = PathComponents(path);
	if (!components.empty())
		components.pop_back();

	std::vector<std::string> groupPath;
	for (const std::string& component : components) {
		if (component != "..")
			groupPath.push_back(component);
	}
	return groupPath;
}


static void
EnsureGroups(Project& project, const std::vector<std::string>& groupPath)
{
	Group* group = &project.rootGroup;
	for (const std::string& name : groupPath) {
		Group* child = nullptr;
		for (Group& candidate : group->groups) {
			if (candidate.name == name) {
				child = &candidate;
				break;
			}
		}
		if (child == nullptr) {
			Group created;
			created.name = name;
			group->groups.push_back(created);
			child = &group->groups.back();
		}
		group = child;
	}
}


// Adds the file to the groups mirroring its directory and, by its role, to
// the target, as ProjectEdit's AddFile() does for a file added in the IDE.
static bool
AddImportedFile(Project& project, const std::string& path,
	const std::string& targetName, std::string& error)
{
	std::vector<std::string> groupPath = GroupPathFor(path);
	EnsureGroups(project, groupPath);
	return AddFile(project, path, targetName, groupPath, error);
}


static std::string
HeaderFor(const std::string& source)
{
	size_t slash = source.rfind('/');
	size_t dot = source.rfind('.');
	if (dot == std::string::npos
		|| (slash != std::string::npos && dot < slash))
		return source + ".h";
	return source.substr(0, dot) + ".h";
}


// Normalizes a path from the build file; false, with a warning, for an
// absolute path, which the project file cannot hold.
static bool
RelativePath(const ImportItem& item, const std::string& what,
	std::vector<std::string>& warnings, std::string& path)
{
	path = NormalizePath(item.text);
	if (!path.empty() && path[0] == '/') {
		AddFileWarning(warnings, item.file, item.line, what + " "
			+ Quoted(item.text) + " is an absolute path; dropped (the project "
			"file stores paths relative to the project directory)");
		return false;
	}
	return true;
}


static std::vector<Configuration>
DefaultConfigurations()
{
	Configuration debug;
	debug.name = "Debug";
	debug.settings["OPTIMIZE"] = "0";
	debug.settings["DEBUG"] = "1";
	Configuration release;
	release.name = "Release";
	release.settings["OPTIMIZE"] = "2";
	release.settings["DEBUG"] = "0";
	return { debug, release };
}


// Checks the files of the imported targets and builds the project from
// them; fileKind ("Makefile" or "Jamfile") is for the error message.
static bool
BuildProject(const std::vector<ImportedTarget>& imported,
	const std::string& projectName, const std::string& fileKind,
	const ImportFileExists& fileExists, Project& project,
	std::vector<std::string>& warnings, std::string& error)
{
	Project result;
	result.name = projectName;
	result.configurations = DefaultConfigurations();

	for (const ImportedTarget& source : imported) {
		if (result.FindTarget(source.name) != nullptr) {
			AddFileWarning(warnings, source.file, source.line, "a second "
				"target named " + Quoted(source.name) + " was not imported");
			continue;
		}

		Target target;
		target.name = source.name;
		target.type = source.type;
		target.signature = source.signature;
		target.libraries = source.libraries;
		target.settings = source.settings;
		target.jamTarget = source.jamTarget;

		std::vector<std::string> sources;
		for (const ImportItem& item : source.sources) {
			std::string path;
			if (!RelativePath(item, "source", warnings, path))
				continue;
			if (FileRoleForPath(path) != FileRole::Source) {
				AddFileWarning(warnings, item.file, item.line, Quoted(item.text)
					+ " is not a C or C++ source (.c, .cpp, .cc, .cxx); "
					"dropped");
				continue;
			}
			if (Contains(target.sources, path)) {
				AddFileWarning(warnings, item.file, item.line, Quoted(item.text)
					+ " is listed twice; the second entry was dropped");
				continue;
			}

			target.sources.push_back(path);
			// Jam names objects after their directory; only the generated
			// Makefile puts them all in one.
			std::string validationError;
			if (target.jamTarget.empty()
				&& !MakefileGenerator::Validate(target, validationError)) {
				target.sources.pop_back();
				AddFileWarning(warnings, item.file, item.line, Quoted(item.text)
					+ " was dropped: " + validationError);
			}
		}
		if (target.sources.empty()) {
			AddFileWarning(warnings, source.file, source.line, "target "
				+ Quoted(source.name) + " has no C or C++ sources; not "
				"imported");
			continue;
		}
		sources.swap(target.sources);

		std::vector<std::string> resources;
		for (const ImportItem& item : source.resources) {
			std::string path;
			if (!RelativePath(item, "resource", warnings, path))
				continue;
			if (Contains(resources, path)) {
				AddFileWarning(warnings, item.file, item.line, Quoted(item.text)
					+ " is listed twice; the second entry was dropped");
				continue;
			}
			if (FileRoleForPath(path) != FileRole::Resource) {
				AddFileWarning(warnings, item.file, item.line, Quoted(item.text)
					+ " is not a resource definition (.rdef); HiLo "
					"compiles resources with rc, which reads .rdef files");
			}
			resources.push_back(path);
		}

		// The generator passes an absolute include directory as it is.
		for (const ImportItem& item : source.includePaths)
			AddUnique(target.includePaths, NormalizePath(item.text));

		result.targets.push_back(target);
		for (const std::string& path : sources) {
			if (!AddImportedFile(result, path, target.name, error))
				return false;
			std::string header = HeaderFor(path);
			if (fileExists && fileExists(header)
				&& !AddImportedFile(result, header, target.name, error))
				return false;
		}
		for (const std::string& path : resources) {
			if (!AddImportedFile(result, path, target.name, error))
				return false;
			// AddFile() lists only .rdef files as resources.
			AddUnique(result.targets.back().resources, path);
		}

		if (target.type != TargetType::UnitTest) {
			Scheme scheme;
			scheme.name = target.name;
			scheme.targetName = target.name;
			scheme.configurationName = "Debug";
			result.schemes.push_back(scheme);
		}
	}

	if (result.targets.empty()) {
		error = "no target with C or C++ sources was found in the "
			+ fileKind;
		return false;
	}
	for (const Target& target : result.targets) {
		if (target.jamTarget.empty()
			&& !MakefileGenerator::Validate(target, error))
			return false;
	}

	project = result;
	return true;
}


static std::string
ApplicationSignature(const std::string& signature)
{
	if (signature.empty() || signature.find('/') != std::string::npos)
		return signature;
	return "application/" + signature;
}


// Returns the index of the bracket that closes the one at text[open], which
// is '(' or '{'; both kinds nest. npos when it is not closed.
static size_t
MatchingBracket(const std::string& text, size_t open)
{
	int depth = 0;
	for (size_t i = open; i < text.size(); i++) {
		if (text[i] == '(' || text[i] == '{')
			depth++;
		else if (text[i] == ')' || text[i] == '}') {
			depth--;
			if (depth == 0)
				return i;
		}
	}
	return std::string::npos;
}


// #pragma mark - Makefile


struct MakeVariable {
	std::string		value;
	// Simply expanded (:=), so value is already expanded.
	bool			simple = false;
	int				line = 0;
};


// A logical line: physical lines joined at backslash-newline.
struct MakeLine {
	std::string		text;
	int				line;
	bool			startsWithTab;
};


enum class MakeOperator {
	None,
	Assignment,
	Rule
};


static bool
EndsWithContinuation(const std::string& text)
{
	size_t backslashes = 0;
	for (size_t i = text.size(); i > 0 && text[i - 1] == '\\'; i--)
		backslashes++;
	return backslashes % 2 == 1;
}


static std::vector<MakeLine>
SplitMakeLines(const std::string& text)
{
	std::vector<std::string> physical;
	size_t start = 0;
	while (start < text.size()) {
		size_t end = text.find('\n', start);
		if (end == std::string::npos)
			end = text.size();
		std::string line = text.substr(start, end - start);
		if (!line.empty() && line.back() == '\r')
			line.pop_back();
		physical.push_back(line);
		start = end + 1;
	}

	std::vector<MakeLine> lines;
	for (size_t i = 0; i < physical.size(); i++) {
		MakeLine line;
		line.line = (int)i + 1;
		line.startsWithTab = !physical[i].empty() && physical[i][0] == '\t';
		std::string current = physical[i];
		while (EndsWithContinuation(current)) {
			current.pop_back();
			size_t end = current.find_last_not_of(" \t");
			current.erase(end == std::string::npos ? 0 : end + 1);
			if (i + 1 >= physical.size())
				break;
			std::string next = physical[++i];
			size_t first = next.find_first_not_of(" \t");
			current += " " + (first == std::string::npos
				? std::string() : next.substr(first));
		}
		line.text = current;
		lines.push_back(line);
	}
	return lines;
}


// Removes a '#' comment; "\#" is a literal '#'.
static std::string
StripMakeComment(const std::string& text)
{
	std::string result;
	for (size_t i = 0; i < text.size(); i++) {
		if (text[i] == '\\' && i + 1 < text.size() && text[i + 1] == '#') {
			result += '#';
			i++;
			continue;
		}
		if (text[i] == '#')
			break;
		result += text[i];
	}
	return result;
}


static bool
IsMakeConditional(const std::string& word)
{
	return word == "ifeq" || word == "ifneq" || word == "ifdef"
		|| word == "ifndef";
}


static std::string
FirstWord(const std::string& text, std::string& rest)
{
	size_t end = text.find_first_of(kWhitespace);
	if (end == std::string::npos) {
		rest.clear();
		return text;
	}
	rest = Trim(text.substr(end));
	return text.substr(0, end);
}


// Finds the assignment operator (=, :=, ::=, +=, ?=, !=) or rule colon of a
// line outside variable references; position and length locate it.
static MakeOperator
FindMakeOperator(const std::string& text, size_t& position, size_t& length)
{
	int depth = 0;
	for (size_t i = 0; i < text.size(); i++) {
		char c = text[i];
		if (c == '$' && i + 1 < text.size()
			&& (text[i + 1] == '(' || text[i + 1] == '{')) {
			depth++;
			i++;
			continue;
		}
		if ((c == ')' || c == '}') && depth > 0) {
			depth--;
			continue;
		}
		if (depth > 0)
			continue;

		if (c == '=') {
			bool compound = i > 0 && (text[i - 1] == '+' || text[i - 1] == '?'
				|| text[i - 1] == '!');
			position = compound ? i - 1 : i;
			length = compound ? 2 : 1;
			return MakeOperator::Assignment;
		}
		if (c == ':') {
			position = i;
			if (text.compare(i, 3, "::=") == 0) {
				length = 3;
				return MakeOperator::Assignment;
			}
			if (text.compare(i, 2, ":=") == 0) {
				length = 2;
				return MakeOperator::Assignment;
			}
			length = 1;
			return MakeOperator::Rule;
		}
	}
	return MakeOperator::None;
}


// Splits the arguments of a make function at the commas outside variable
// references into at most maxCount arguments, the last of which keeps any
// further commas, as make does; the first loses its leading whitespace.
static std::vector<std::string>
SplitFunctionArguments(const std::string& text, size_t maxCount)
{
	std::vector<std::string> arguments;
	size_t start = text.find_first_not_of(" \t");
	if (start == std::string::npos)
		start = text.size();

	int depth = 0;
	for (size_t i = start; i < text.size(); i++) {
		if (text[i] == '(' || text[i] == '{')
			depth++;
		else if (text[i] == ')' || text[i] == '}')
			depth--;
		else if (text[i] == ',' && depth == 0
			&& arguments.size() + 1 < maxCount) {
			arguments.push_back(text.substr(start, i - start));
			start = i + 1;
		}
	}
	arguments.push_back(text.substr(start));
	return arguments;
}


// Whether word matches a $(filter ...) pattern, in which the first '%'
// matches any text and every other character itself.
static bool
FilterMatches(const std::string& pattern, const std::string& word)
{
	size_t percent = pattern.find('%');
	if (percent == std::string::npos)
		return pattern == word;

	std::string prefix = pattern.substr(0, percent);
	std::string suffix = pattern.substr(percent + 1);
	return word.size() >= prefix.size() + suffix.size()
		&& StartsWith(word, prefix) && EndsWith(word, suffix);
}


// Matches c against the bracket expression at pattern[open] ('['); returns
// the index of the ']' that closes it, or npos when it is not closed.
static size_t
MatchBracket(const std::string& pattern, size_t open, unsigned char c,
	bool& matched)
{
	size_t i = open + 1;
	bool negated = i < pattern.size()
		&& (pattern[i] == '!' || pattern[i] == '^');
	if (negated)
		i++;

	// A ']' right after the '[' or the negation is a member of the set.
	size_t first = i;
	matched = false;
	for (; i < pattern.size() && (pattern[i] != ']' || i == first); i++) {
		unsigned char low = pattern[i];
		unsigned char high = low;
		if (i + 2 < pattern.size() && pattern[i + 1] == '-'
			&& pattern[i + 2] != ']') {
			high = pattern[i + 2];
			i += 2;
		}
		if (c >= low && c <= high)
			matched = true;
	}
	if (i >= pattern.size())
		return std::string::npos;

	matched = matched != negated;
	return i;
}


// Matches name, from n on, against a file name pattern, from p on: '*'
// matches any text, '?' any character, "[...]" a character of a set with
// ranges and '!' or '^' negation, and anything else, an unclosed '['
// included, itself.
static bool
GlobMatches(const std::string& pattern, size_t p, const std::string& name,
	size_t n)
{
	for (; p < pattern.size(); p++, n++) {
		if (pattern[p] == '*') {
			for (size_t rest = n; rest <= name.size(); rest++) {
				if (GlobMatches(pattern, p + 1, name, rest))
					return true;
			}
			return false;
		}
		if (n >= name.size())
			return false;
		if (pattern[p] == '?')
			continue;
		if (pattern[p] == '[') {
			bool matched;
			size_t close = MatchBracket(pattern, p, name[n], matched);
			if (close != std::string::npos) {
				if (!matched)
					return false;
				p = close;
				continue;
			}
		}
		if (pattern[p] != name[n])
			return false;
	}
	return n == name.size();
}


// Splits a shell command into the words of its pipeline's commands, with
// quotes and backslashes removed. False for anything else that the shell
// would treat specially outside quotes (; & < > ` $ ( ) { } * ? [ ~ #),
// $ and ` inside double quotes, and an unclosed quote.
static bool
SplitShellCommand(const std::string& command,
	std::vector<std::vector<std::string>>& segments)
{
	static const std::string kSpecial = ";&<>`$(){}*?[~#";
	segments.assign(1, std::vector<std::string>());
	std::string word;
	bool inWord = false;
	for (size_t i = 0; i < command.size(); i++) {
		char c = command[i];
		if (c == '\'') {
			size_t close = command.find('\'', i + 1);
			if (close == std::string::npos)
				return false;
			word += command.substr(i + 1, close - i - 1);
			inWord = true;
			i = close;
		} else if (c == '"') {
			size_t j = i + 1;
			for (; j < command.size() && command[j] != '"'; j++) {
				if (command[j] == '$' || command[j] == '`')
					return false;
				if (command[j] == '\\' && j + 1 < command.size()
					&& std::string("\"\\").find(command[j + 1])
						!= std::string::npos)
					j++;
				word += command[j];
			}
			if (j >= command.size())
				return false;
			inWord = true;
			i = j;
		} else if (c == '\\') {
			if (i + 1 >= command.size())
				return false;
			word += command[++i];
			inWord = true;
		} else if (c == ' ' || c == '\t' || c == '\n' || c == '|') {
			if (inWord)
				segments.back().push_back(word);
			word.clear();
			inWord = false;
			if (c == '|')
				segments.push_back(std::vector<std::string>());
		} else if (kSpecial.find(c) != std::string::npos)
			return false;
		else {
			word += c;
			inWord = true;
		}
	}
	if (inWord)
		segments.back().push_back(word);
	return true;
}


// A test of a find command: "-name" with a pattern or "-type" with "f".
struct FindTest {
	std::string		primary;
	std::string		argument;
};

// Tests that all have to hold.
typedef std::vector<FindTest> FindAlternative;


// Reads the words of a find command: its start points ("." when there are
// none), then -name and -type f tests joined by nothing, -a or -and (and)
// and by -o or -or (or, which binds less tightly), and -print at the end of
// an expression without -o. False for any other primary, option or
// operator, such as -maxdepth, -path, ! or parentheses.
static bool
ParseFind(const std::vector<std::string>& words,
	std::vector<std::string>& paths,
	std::vector<FindAlternative>& alternatives)
{
	paths.clear();
	size_t i = 1;
	for (; i < words.size() && !StartsWith(words[i], "-")
			&& words[i] != "!" && words[i] != "("; i++)
		paths.push_back(words[i]);
	if (paths.empty())
		paths.push_back(".");

	alternatives.assign(1, FindAlternative());
	bool printed = false;
	for (; i < words.size(); i++) {
		const std::string& word = words[i];
		if (printed)
			return false;
		if (word == "-o" || word == "-or" || word == "-a"
			|| word == "-and") {
			if (alternatives.back().empty())
				return false;
			if (word == "-o" || word == "-or")
				alternatives.push_back(FindAlternative());
		} else if (word == "-print") {
			if (alternatives.size() > 1)
				return false;
			printed = true;
		} else if ((word == "-name" || word == "-type")
			&& i + 1 < words.size()) {
			const std::string& argument = words[++i];
			if (word == "-type" && argument != "f")
				return false;
			alternatives.back().push_back({ word, argument });
		} else
			return false;
	}
	return alternatives.size() == 1 || !alternatives.back().empty();
}


// Whether an entry named name passes the tests of one of the alternatives;
// find's -name matches a leading dot like any other character.
static bool
FindMatches(const std::vector<FindAlternative>& alternatives,
	const std::string& name, bool isDirectory)
{
	for (const FindAlternative& alternative : alternatives) {
		bool matches = true;
		for (const FindTest& test : alternative) {
			if (test.primary == "-type")
				matches = matches && !isDirectory;
			else
				matches = matches && GlobMatches(test.argument, 0, name, 0);
		}
		if (matches)
			return true;
	}
	return false;
}


class MakefileReader {
public:
								MakefileReader(
									std::vector<std::string>& warnings,
									const ImportListDirectory& listDirectory);

			void				Read(const std::string& text);

			int					Line(const std::string& name) const;
			bool				Defined(const std::string& name) const;
			// The expanded value, trimmed; empty when undefined.
			std::string			Value(const std::string& name);
			// Whether the Makefile includes the makefile-engine.
			bool				IncludesEngine() const
									{ return fIncludesEngine; }
			std::string			SourceListVariable(
									std::vector<std::string>& others);

private:
			void				ReadLine(const MakeLine& line);
			bool				ReadAssignment(const std::string& text,
									int line);
			void				ReadRule(const std::string& text,
									size_t colon, int line);
			void				WarnRule();

			// Expands a whole value; empty when a reference went too deep.
			std::string			ExpandValue(const std::string& text,
									int line);
			std::string			Expand(const std::string& text, int line,
									int depth);
			std::string			ExpandReference(
									const std::string& reference, int line,
									int depth);
			// False for a function that is not evaluated.
			bool				ExpandFunction(const std::string& function,
									const std::string& arguments, int line,
									int depth, std::string& result);
			std::vector<std::string> Wildcard(
									const std::vector<std::string>& patterns,
									int line);
			bool				Find(const std::string& command, int line,
									std::string& result);
			bool				FindBelow(const std::string& directory,
									std::vector<std::string> names,
									const std::vector<FindAlternative>&
										alternatives,
									int depth, size_t& visited,
									std::vector<std::string>& matches);
			std::string			ExpandVariable(const std::string& name,
									int line, int depth);
			void				Warn(int line, const std::string& message);

			std::vector<std::string>& fWarnings;
			ImportListDirectory	fListDirectory;
			std::map<std::string, MakeVariable> fVariables;
			bool				fTooDeep;
			bool				fQuiet;
			bool				fIncludesEngine;
			int					fConditionalDepth;
			int					fConditionalLine;
			std::string			fConditionalText;
			bool				fInDefine;
			bool				fInRule;
			bool				fRuleWarned;
			int					fRuleLine;
			std::string			fRuleTargets;
};


MakefileReader::MakefileReader(std::vector<std::string>& warnings,
	const ImportListDirectory& listDirectory)
	:
	fWarnings(warnings),
	fListDirectory(listDirectory),
	fTooDeep(false),
	fQuiet(false),
	fIncludesEngine(false),
	fConditionalDepth(0),
	fConditionalLine(0),
	fInDefine(false),
	fInRule(false),
	fRuleWarned(false),
	fRuleLine(0)
{
}


void
MakefileReader::Read(const std::string& text)
{
	for (const MakeLine& line : SplitMakeLines(text))
		ReadLine(line);

	if (fConditionalDepth > 0) {
		Warn(fConditionalLine, "conditional " + Quoted(fConditionalText)
			+ " has no endif; the rest of the file was skipped");
	}
	if (fInDefine)
		Warn(0, "a define has no endef; the rest of the file was skipped");
}


int
MakefileReader::Line(const std::string& name) const
{
	std::map<std::string, MakeVariable>::const_iterator found
		= fVariables.find(name);
	return found == fVariables.end() ? 0 : found->second.line;
}


bool
MakefileReader::Defined(const std::string& name) const
{
	return fVariables.find(name) != fVariables.end();
}


std::string
MakefileReader::Value(const std::string& name)
{
	std::map<std::string, MakeVariable>::const_iterator found
		= fVariables.find(name);
	if (found == fVariables.end())
		return std::string();
	if (found->second.simple)
		return Trim(found->second.value);
	return Trim(ExpandValue(found->second.value, found->second.line));
}


// For a Makefile that does not set SRCS: the variable whose name contains
// SRC or SOURCE, in any case, and whose value is the longest list of C and
// C++ sources with nothing else in it; the first in name order of equally
// long ones. Empty when there is none. others gets the names of the other
// such variables, sorted. Their expansion is not warned about here.
std::string
MakefileReader::SourceListVariable(std::vector<std::string>& others)
{
	others.clear();
	std::string best;
	size_t bestCount = 0;
	fQuiet = true;
	for (const auto& entry : fVariables) {
		const std::string& name = entry.first;
		std::string upper = name;
		for (char& c : upper)
			c = toupper((unsigned char)c);
		if (upper.find("SRC") == std::string::npos
			&& upper.find("SOURCE") == std::string::npos)
			continue;

		std::vector<std::string> words = SplitWords(Value(name));
		bool sources = !words.empty();
		for (const std::string& word : words) {
			sources = sources
				&& FileRoleForPath(NormalizePath(word)) == FileRole::Source;
		}
		if (!sources)
			continue;
		if (words.size() > bestCount) {
			if (!best.empty())
				others.push_back(best);
			best = name;
			bestCount = words.size();
		} else
			others.push_back(name);
	}
	fQuiet = false;
	std::sort(others.begin(), others.end());
	return best;
}


void
MakefileReader::ReadLine(const MakeLine& line)
{
	if (fInDefine) {
		std::string rest;
		if (FirstWord(Trim(line.text), rest) == "endef")
			fInDefine = false;
		return;
	}

	std::string text = Trim(StripMakeComment(line.text));
	if (fConditionalDepth > 0) {
		std::string rest;
		std::string word = FirstWord(text, rest);
		if (IsMakeConditional(word))
			fConditionalDepth++;
		else if (word == "endif" && --fConditionalDepth == 0) {
			Warn(fConditionalLine, "conditional " + Quoted(fConditionalText)
				+ " is not evaluated; lines "
				+ std::to_string(fConditionalLine) + "-"
				+ std::to_string(line.line) + " were skipped");
		}
		return;
	}

	if (fInRule) {
		if (line.startsWithTab) {
			WarnRule();
			return;
		}
		if (text.empty())
			return;
		fInRule = false;
	}
	if (text.empty())
		return;

	std::string rest;
	std::string word = FirstWord(text, rest);
	if (IsMakeConditional(word)) {
		fConditionalDepth = 1;
		fConditionalLine = line.line;
		fConditionalText = text;
		return;
	}
	if (word == "else" || word == "endif") {
		Warn(line.line, Quoted(word) + " without a conditional; ignored");
		return;
	}
	if (word == "define") {
		fInDefine = true;
		Warn(line.line, "multi-line variable " + Quoted(rest)
			+ " (define) is not imported");
		return;
	}
	if (word == "include" || word == "-include" || word == "sinclude") {
		// The makefile-engine, which every such Makefile includes last.
		if (rest.find("makefile-engine") != std::string::npos)
			fIncludesEngine = true;
		else {
			Warn(line.line, Quoted(text) + " is not followed; only the "
				"variables of this file are imported");
		}
		return;
	}
	if (word == "override" || word == "export" || word == "unexport") {
		if (word == "override" || !rest.empty()) {
			size_t position;
			size_t length;
			if (FindMakeOperator(rest, position, length)
					== MakeOperator::Assignment) {
				if (!ReadAssignment(rest, line.line))
					Warn(line.line, Quoted(text) + " is not understood");
				return;
			}
		}
		if (word != "override")
			return;
	}
	if (word == "vpath") {
		Warn(line.line, Quoted(text) + " is not imported; sources are "
			"looked up relative to the Makefile only");
		return;
	}

	size_t position;
	size_t length;
	switch (FindMakeOperator(text, position, length)) {
		case MakeOperator::Assignment:
			if (!ReadAssignment(text, line.line))
				Warn(line.line, Quoted(text) + " is not understood");
			return;
		case MakeOperator::Rule:
			ReadRule(text, position, line.line);
			return;
		case MakeOperator::None:
			break;
	}

	if (text[0] == '$')
		Warn(line.line, Quoted(text) + " is not evaluated");
	else
		Warn(line.line, Quoted(text) + " is not understood; ignored");
}


bool
MakefileReader::ReadAssignment(const std::string& text, int line)
{
	size_t position;
	size_t length;
	if (FindMakeOperator(text, position, length) != MakeOperator::Assignment)
		return false;

	std::string name = Trim(text.substr(0, position));
	std::string op = text.substr(position, length);
	std::string value = Trim(text.substr(position + length));
	if (name.empty() || name.find_first_of(kWhitespace) != std::string::npos)
		return false;
	if (name.find('$') != std::string::npos) {
		Warn(line, "the computed variable name " + Quoted(name)
			+ " is not evaluated; ignored");
		return true;
	}
	// The makefile-engine's location, found with $(shell finddir ...).
	if (name == "DEVEL_DIRECTORY")
		return true;

	std::map<std::string, MakeVariable>::iterator found
		= fVariables.find(name);
	bool defined = found != fVariables.end();
	if (op == "!=") {
		Warn(line, "the shell assignment " + Quoted(name + " != " + value)
			+ " is not evaluated; ignored");
	} else if (op == ":=" || op == "::=") {
		MakeVariable variable;
		variable.value = ExpandValue(value, line);
		variable.simple = true;
		variable.line = line;
		fVariables[name] = variable;
	} else if (op == "+=" && defined) {
		MakeVariable& variable = found->second;
		std::string appended = variable.simple
			? ExpandValue(value, line) : value;
		variable.value = JoinFlags(variable.value, appended);
		variable.line = line;
	} else if (op != "?=" || !defined) {
		MakeVariable variable;
		variable.value = value;
		variable.line = line;
		fVariables[name] = variable;
	}
	return true;
}


void
MakefileReader::ReadRule(const std::string& text, size_t colon, int line)
{
	fInRule = true;
	fRuleWarned = false;
	fRuleLine = line;
	fRuleTargets = Trim(text.substr(0, colon));

	std::string rest = text.substr(colon + 1);
	if (rest.find(';') != std::string::npos)
		WarnRule();
	else if (rest.find('=') != std::string::npos) {
		Warn(line, "the target-specific variable " + Quoted(text)
			+ " is not imported");
	}
}


void
MakefileReader::WarnRule()
{
	if (fRuleWarned)
		return;
	fRuleWarned = true;
	Warn(fRuleLine, "the rule for " + Quoted(fRuleTargets)
		+ " has a recipe, which is not imported");
}


std::string
MakefileReader::ExpandValue(const std::string& text, int line)
{
	fTooDeep = false;
	std::string result = Expand(text, line, 0);
	return fTooDeep ? std::string() : result;
}


std::string
MakefileReader::Expand(const std::string& text, int line, int depth)
{
	std::string result;
	for (size_t i = 0; i < text.size(); i++) {
		char c = text[i];
		if (c != '$' || i + 1 >= text.size()) {
			result += c;
			continue;
		}

		char next = text[i + 1];
		if (next == '$') {
			result += '$';
			i++;
			continue;
		}
		if (next != '(' && next != '{') {
			result += ExpandVariable(std::string(1, next), line, depth + 1);
			i++;
			continue;
		}

		size_t end = MatchingBracket(text, i + 1);
		if (end == std::string::npos) {
			Warn(line, "the variable reference " + Quoted(text.substr(i))
				+ " is not closed; dropped");
			break;
		}
		result += ExpandReference(text.substr(i + 2, end - i - 2), line,
			depth);
		i = end;
	}
	return result;
}


std::string
MakefileReader::ExpandReference(const std::string& reference, int line,
	int depth)
{
	// $(function arguments): a word followed by whitespace.
	size_t space = reference.find_first_of(" \t");
	size_t dollar = reference.find('$');
	if (space != std::string::npos && space > 0
		&& (dollar == std::string::npos || dollar > space)) {
		std::string function = reference.substr(0, space);
		std::string result;
		if (ExpandFunction(function, reference.substr(space + 1), line,
				depth, result))
			return result;
		Warn(line, "$(" + function + " ...) is not evaluated; it expands to "
			"nothing");
		return std::string();
	}

	// $(name:from=to), a substitution reference.
	int nesting = 0;
	for (char c : reference) {
		if (c == '(' || c == '{')
			nesting++;
		else if (c == ')' || c == '}')
			nesting--;
		else if (c == ':' && nesting == 0) {
			Warn(line, "the substitution reference $(" + reference + ") is "
				"not evaluated; it expands to nothing");
			return std::string();
		}
	}

	std::string name = Trim(Expand(reference, line, depth + 1));
	return ExpandVariable(name, line, depth + 1);
}


// Evaluates wildcard and shell with a find command (both only with a
// directory-listing callback), filter, filter-out, strip, addprefix and
// addsuffix.
bool
MakefileReader::ExpandFunction(const std::string& function,
	const std::string& arguments, int line, int depth, std::string& result)
{
	if (function == "shell") {
		std::string rest;
		if (!fListDirectory || FirstWord(Trim(arguments), rest) != "find")
			return false;
		return Find(Trim(Expand(arguments, line, depth + 1)), line, result);
	}
	if (function == "wildcard" && !fListDirectory)
		return false;
	bool single = function == "wildcard" || function == "strip";
	if (!single && function != "filter" && function != "filter-out"
		&& function != "addprefix" && function != "addsuffix")
		return false;

	// A missing argument is empty.
	std::vector<std::string> expanded(2);
	std::vector<std::string> split
		= SplitFunctionArguments(arguments, single ? 1 : 2);
	for (size_t i = 0; i < split.size(); i++)
		expanded[i] = Expand(split[i], line, depth + 1);

	std::vector<std::string> words = SplitWords(expanded[single ? 0 : 1]);
	std::vector<std::string> results;
	if (function == "wildcard")
		results = Wildcard(words, line);
	else if (function == "strip")
		results = words;
	else if (function == "filter" || function == "filter-out") {
		std::vector<std::string> patterns = SplitWords(expanded[0]);
		for (const std::string& word : words) {
			bool matches = false;
			for (const std::string& pattern : patterns)
				matches = matches || FilterMatches(pattern, word);
			if (matches == (function == "filter"))
				results.push_back(word);
		}
	} else {
		for (const std::string& word : words) {
			results.push_back(function == "addprefix"
				? expanded[0] + word : word + expanded[0]);
		}
	}

	result = Join(results, " ");
	return true;
}


// Lists the directory of each pattern as written; only the last component
// of a pattern may contain wildcards. Make sorts the matches of each
// pattern (since GNU make 4.3).
std::vector<std::string>
MakefileReader::Wildcard(const std::vector<std::string>& patterns, int line)
{
	std::vector<std::string> result;
	for (const std::string& pattern : patterns) {
		size_t slash = pattern.rfind('/');
		std::string directory = ".";
		std::string prefix;
		if (slash != std::string::npos) {
			directory = slash == 0 ? "/" : pattern.substr(0, slash);
			prefix = pattern.substr(0, slash + 1);
		}
		if (directory.find_first_of("*?[") != std::string::npos) {
			Warn(line, "$(wildcard " + pattern + ") has a wildcard in a "
				"directory component, which is not evaluated; it expands to "
				"nothing");
			continue;
		}

		std::string namePattern = pattern.substr(prefix.size());
		std::vector<std::string> matches;
		for (const std::string& name : fListDirectory(directory)) {
			bool hidden = StartsWith(name, ".")
				&& !StartsWith(namePattern, ".");
			if (!hidden && GlobMatches(namePattern, 0, name, 0))
				matches.push_back(prefix + name);
		}
		if (matches.empty()) {
			Warn(line, "$(wildcard " + pattern + ") matched no file");
			continue;
		}
		std::sort(matches.begin(), matches.end());
		result.insert(result.end(), matches.begin(), matches.end());
	}
	return result;
}


// Evaluates $(shell <command>) for a find command that ParseFind()
// understands, piped to sort or not ("LC_ALL=C" or "LC_COLLATE=C" may come
// before sort); false for any other command. Without sort the paths come
// depth-first with the entries of each directory in byte order, where find
// would take the file system's order. The start points themselves are not
// tested, and an empty directory counts as a file, because the directory
// listing does not tell them apart.
bool
MakefileReader::Find(const std::string& command, int line,
	std::string& result)
{
	std::vector<std::vector<std::string>> segments;
	if (!SplitShellCommand(command, segments) || segments[0].empty()
		|| segments[0][0] != "find")
		return false;

	bool sorted = false;
	for (size_t i = 1; i < segments.size(); i++) {
		std::vector<std::string> words = segments[i];
		if (!words.empty()
			&& (words[0] == "LC_ALL=C" || words[0] == "LC_COLLATE=C"))
			words.erase(words.begin());
		if (words.size() != 1 || words[0] != "sort")
			return false;
		sorted = true;
	}

	std::vector<std::string> paths;
	std::vector<FindAlternative> alternatives;
	if (!ParseFind(segments[0], paths, alternatives))
		return false;

	std::vector<std::string> matches;
	size_t visited = 0;
	for (std::string path : paths) {
		while (path.size() > 1 && path.back() == '/')
			path.pop_back();
		if (!FindBelow(path, fListDirectory(path), alternatives, 1, visited,
				matches)) {
			Warn(line, "$(shell " + command + ") visits more than "
				+ std::to_string(kMaxFindEntries) + " entries and is not "
				"evaluated; it expands to nothing");
			result.clear();
			return true;
		}
	}
	if (matches.empty())
		Warn(line, "$(shell " + command + ") matched no file");
	if (sorted)
		std::sort(matches.begin(), matches.end());
	result = Join(matches, " ");
	return true;
}


// Adds the paths below directory, whose entries are names, that pass the
// tests; false when more than kMaxFindEntries entries were visited. Below
// kMaxFindDepth levels, entries are not descended into.
bool
MakefileReader::FindBelow(const std::string& directory,
	std::vector<std::string> names,
	const std::vector<FindAlternative>& alternatives, int depth,
	size_t& visited, std::vector<std::string>& matches)
{
	std::sort(names.begin(), names.end());
	for (const std::string& name : names) {
		if (++visited > kMaxFindEntries)
			return false;
		std::string path = directory == "/"
			? "/" + name : directory + "/" + name;
		std::vector<std::string> children;
		if (depth < kMaxFindDepth)
			children = fListDirectory(path);
		bool isDirectory = !children.empty();
		if (FindMatches(alternatives, name, isDirectory))
			matches.push_back(path);
		if (isDirectory && !FindBelow(path, children, alternatives,
				depth + 1, visited, matches))
			return false;
	}
	return true;
}


std::string
MakefileReader::ExpandVariable(const std::string& name, int line, int depth)
{
	if (depth > kMaxExpansionDepth) {
		Warn(line, "$(" + name + ") is nested too deeply (does it refer to "
			"itself?); the value was not expanded");
		fTooDeep = true;
		return std::string();
	}

	std::map<std::string, MakeVariable>::const_iterator found
		= fVariables.find(name);
	if (found == fVariables.end()) {
		// The makefile-engine's C++ standard library.
		if (name == "STDCPPLIBS") {
			Warn(line, std::string("$(STDCPPLIBS) was dropped: ")
				+ kCxxLibraryNote);
		} else {
			Warn(line, "$(" + name + ") is not defined in this Makefile; "
				"dropped");
		}
		return std::string();
	}
	if (found->second.simple)
		return found->second.value;
	return Expand(found->second.value, found->second.line, depth + 1);
}


void
MakefileReader::Warn(int line, const std::string& message)
{
	if (!fQuiet)
		AddWarning(fWarnings, line, message);
}


static std::vector<ImportItem>
MakeItems(MakefileReader& reader, const std::string& name)
{
	std::vector<ImportItem> items;
	int line = reader.Line(name);
	for (const std::string& word : SplitWords(reader.Value(name)))
		items.push_back({ word, line, std::string() });
	return items;
}


// Maps a word of LIBS to the library name linked as -l<name>; directory is
// the directory of a library file named by its path (lib/libz.a), normalized,
// and empty for any other word.
static bool
MakefileLibrary(const std::string& word, int line,
	std::vector<std::string>& warnings, std::string& library,
	std::string& directory)
{
	directory.clear();
	size_t slash = word.rfind('/');
	std::string base = slash == std::string::npos
		? word : word.substr(slash + 1);
	std::string name = word;
	if (StartsWith(name, "-l"))
		name = name.substr(2);
	else if (StartsWith(base, "lib")
		&& (EndsWith(base, ".so") || EndsWith(base, ".a"))) {
		name = base.substr(3, base.rfind('.') - 3);
		if (slash != std::string::npos)
			directory = NormalizePath(word.substr(0, slash + 1));
	} else if (name.find('/') != std::string::npos || EndsWith(name, ".so")
		|| EndsWith(name, ".a") || name == "_APP_" || name == "_KERNEL_") {
		AddWarning(warnings, line, "the library " + Quoted(word) + " is "
			"not a library name; dropped (the project file links libraries "
			"by name, as -l<name>)");
		return false;
	}

	if (name.empty())
		return false;
	library = name;
	return true;
}


bool
ImportMakefile(const std::string& text, const std::string& projectName,
	Project& project, std::vector<std::string>& warnings, std::string& error,
	const ImportFileExists& fileExists,
	const ImportListDirectory& listDirectory)
{
	warnings.clear();
	error.clear();

	MakefileReader reader(warnings, listDirectory);
	reader.Read(text);

	ImportedTarget target;
	target.name = reader.Value("NAME");
	target.line = reader.Line("NAME");
	if (target.name.empty())
		target.name = projectName;
	if (target.name.empty()) {
		error = "the Makefile does not set NAME";
		return false;
	}

	std::string type = reader.Value("TYPE");
	if (type == "SHARED")
		target.type = TargetType::SharedLibrary;
	else if (type == "STATIC")
		target.type = TargetType::StaticLibrary;
	else if (type == "DRIVER") {
		AddWarning(warnings, reader.Line("TYPE"), "TYPE = DRIVER: kernel "
			"drivers are not supported; imported as an application");
	} else if (!type.empty() && type != "APP") {
		AddWarning(warnings, reader.Line("TYPE"), "unknown TYPE "
			+ Quoted(type) + "; imported as an application");
	}

	// A Makefile that is not written for the makefile-engine lists its
	// sources in a variable of its own, if in any variable.
	std::string sourceVariable = "SRCS";
	if (!reader.Defined("SRCS")) {
		std::vector<std::string> others;
		sourceVariable = reader.SourceListVariable(others);
		if (sourceVariable.empty()) {
			error = reader.IncludesEngine()
				? "the Makefile does not set SRCS, and no other variable in "
					"it lists C or C++ sources"
				: "this is not a makefile-engine Makefile: it neither "
					"includes the makefile-engine nor sets SRCS, and no "
					"variable in it lists C or C++ sources";
			return false;
		}
		std::string message = "the Makefile does not set SRCS; the "
			"sources of " + sourceVariable + ", the longest list of C and "
			"C++ sources in it, were imported";
		if (!others.empty())
			message += " (not " + Join(others, ", ") + ")";
		AddWarning(warnings, reader.Line(sourceVariable), message);
	}

	target.signature = ApplicationSignature(reader.Value("APP_MIME_SIG"));
	target.sources = MakeItems(reader, sourceVariable);
	target.resources = MakeItems(reader, "RDEFS");
	for (const ImportItem& item : MakeItems(reader, "RSRCS"))
		target.resources.push_back(item);

	// The LIBPATHS setting: the directories of LIBPATHS, then those of the
	// libraries that LIBS names by a path (../prebuilt/libhelper.a).
	std::vector<std::string> libraryDirectories;
	for (const ImportItem& item : MakeItems(reader, "LIBS")) {
		std::string library;
		std::string directory;
		if (!MakefileLibrary(item.text, item.line, warnings, library,
				directory))
			continue;
		AddUnique(target.libraries, library);
		if (!directory.empty())
			libraryDirectories.push_back(directory);
	}
	std::vector<std::string> libraryPaths;
	for (const std::string& word : SplitWords(reader.Value("LIBPATHS")))
		AddUnique(libraryPaths, NormalizePath(word));
	for (const std::string& directory : libraryDirectories)
		AddUnique(libraryPaths, directory);

	target.includePaths = MakeItems(reader, "LOCAL_INCLUDE_PATHS");
	for (const ImportItem& item : MakeItems(reader, "SYSTEM_INCLUDE_PATHS"))
		target.includePaths.push_back(item);

	// CPPFLAGS, the preprocessor flags of GNU make's built-in rules: -I
	// adds an include directory, -D a define, and any other flag goes to
	// CFLAGS and CXXFLAGS.
	std::vector<std::string> defineList = SplitWords(reader.Value("DEFINES"));
	std::string preprocessorFlags;
	std::vector<std::string> cppFlags = SplitWords(reader.Value("CPPFLAGS"));
	for (size_t i = 0; i < cppFlags.size(); i++) {
		std::string flag = cppFlags[i];
		if ((flag == "-I" || flag == "-D") && i + 1 < cppFlags.size())
			flag += cppFlags[++i];
		if (StartsWith(flag, "-I") && flag.size() > 2) {
			target.includePaths.push_back(
				{ flag.substr(2), reader.Line("CPPFLAGS"), std::string() });
		} else if (StartsWith(flag, "-D") && flag.size() > 2)
			defineList.push_back(flag.substr(2));
		else
			preprocessorFlags = JoinFlags(preprocessorFlags, flag);
	}

	std::string defines = Join(defineList, " ");
	std::string compilerFlags = JoinFlags(reader.Value("COMPILER_FLAGS"),
		preprocessorFlags);
	const std::pair<const char*, std::string> settings[] = {
		{ "DEFINES", defines },
		{ "CFLAGS", JoinFlags(compilerFlags, reader.Value("CFLAGS")) },
		{ "CXXFLAGS", JoinFlags(compilerFlags, reader.Value("CXXFLAGS")) },
		{ "LDFLAGS", JoinFlags(reader.Value("LINKER_FLAGS"),
			reader.Value("LDFLAGS")) },
		{ "LIBPATHS", Join(libraryPaths, " ") }
	};
	for (const auto& [name, value] : settings) {
		if (!value.empty())
			target.settings[name] = value;
	}

	std::string optimize = reader.Value("OPTIMIZE");
	std::string debugger = reader.Value("DEBUGGER");
	const char* configurations = "the Debug configuration builds with "
		"OPTIMIZE 0 and DEBUG 1, Release with OPTIMIZE 2 and DEBUG 0";
	if (!optimize.empty()) {
		AddWarning(warnings, reader.Line("OPTIMIZE"), "OPTIMIZE = "
			+ optimize + " is not imported; " + configurations);
	}
	if (!debugger.empty() && debugger != "TRUE") {
		AddWarning(warnings, reader.Line("DEBUGGER"), "DEBUGGER = "
			+ debugger + " is not imported; " + configurations);
	}

	// Engine variables without a counterpart, with their default values.
	const std::pair<const char*, const char*> unsupported[] = {
		{ "LOCALES", "" },
		{ "WARNINGS", "" },
		{ "SYMBOLS", "" },
		{ "STRIP_SYMBOLS", "" },
		{ "APP_VERSION", "" },
		{ "INSTALL_DIR", "" },
		{ "TARGET_DIR", "" },
		{ "DRIVER_PATH", "misc" }
	};
	for (const auto& [name, defaultValue] : unsupported) {
		std::string value = reader.Value(name);
		if (!value.empty() && value != defaultValue) {
			AddWarning(warnings, reader.Line(name), std::string(name) + " = "
				+ value + " is not imported");
		}
	}

	return BuildProject({ target }, target.name, "Makefile", fileExists,
		project, warnings, error);
}


// #pragma mark - Jamfile


struct JamToken {
	std::string		text;
	int				line;
	bool			quoted;
};


// A word of a statement, or a "[ rule arguments ]" expression.
struct JamItem {
	JamToken		token;
	bool			isBracket = false;
	std::vector<JamItem> items;
};


typedef std::vector<JamItem> JamItemList;
// The ':'-separated lists of a rule invocation.
typedef std::vector<JamItemList> JamArguments;


static std::vector<JamToken>
TokenizeJam(const std::string& text)
{
	std::vector<JamToken> tokens;
	int line = 1;
	size_t i = 0;
	while (i < text.size()) {
		char c = text[i];
		if (c == '\n') {
			line++;
			i++;
			continue;
		}
		if (isspace((unsigned char)c)) {
			i++;
			continue;
		}
		if (c == '#') {
			while (i < text.size() && text[i] != '\n')
				i++;
			continue;
		}

		JamToken token;
		token.line = line;
		token.quoted = false;
		bool inQuote = false;
		while (i < text.size()) {
			c = text[i];
			if (!inQuote && isspace((unsigned char)c))
				break;
			if (c == '"') {
				inQuote = !inQuote;
				token.quoted = true;
				i++;
				continue;
			}
			if (c == '\\' && i + 1 < text.size()) {
				c = text[++i];
			}
			if (c == '\n')
				line++;
			token.text += c;
			i++;
		}
		tokens.push_back(token);
	}
	return tokens;
}


static bool
IsKeyword(const JamToken& token, const char* keyword)
{
	return !token.quoted && token.text == keyword;
}


static std::string
StripGrist(const std::string& name)
{
	if (!StartsWith(name, "<"))
		return name;
	size_t close = name.find('>');
	return close == std::string::npos ? name : name.substr(close + 1);
}


// "libfoo.so" and "libfoo.a" become "foo", the name of the target whose
// product is lib<name>.so or lib<name>.a.
static std::string
LibraryTargetName(const std::string& name)
{
	if (StartsWith(name, "lib") && name.size() > 3) {
		if (EndsWith(name, ".so") && name.size() > 6)
			return name.substr(3, name.size() - 6);
		if (EndsWith(name, ".a") && name.size() > 5)
			return name.substr(3, name.size() - 5);
	}
	return name;
}


// Reads a Jamfile and the Jamfiles that SubInclude names below it. Every
// path it returns is relative to the directory of the Jamfile read first,
// as jam run in that directory makes them.
class JamfileReader {
public:
								JamfileReader(
									std::vector<std::string>& warnings,
									const ImportFileExists& fileExists,
									const ImportReadFile& readFile);

			void				Read(const std::string& text);

			const std::vector<ImportedTarget>& Targets() const
									{ return fTargets; }

private:
	struct PendingItems {
			std::string			targetName;
			int					line;
			std::vector<ImportItem> items;
			std::string			file;
	};

			bool				AtEnd() const;
			const JamToken&		Peek() const;
			JamToken			Next();

			void				ReadStatements(bool inBlock);
			void				ReadLocal(const JamToken& keyword);
			void				ReadAssignment(const JamToken& name,
									const std::string& op);
			bool				ReadArguments(JamArguments& arguments);
			void				ReadItem(JamItem& item);
			int					SkipStatement();
			int					SkipBlockOrStatement();
			void				SkipConstruct(const JamToken& keyword);

			void				Invoke(const JamToken& rule,
									const JamArguments& arguments);
			void				AddTarget(const JamToken& rule,
									const JamArguments& arguments,
									TargetType type);
			void				AddLibraries(ImportedTarget& target,
									const std::vector<ImportItem>& items);
			void				AddInclude(const std::string& path,
									int line);
			void				Include(const std::string& statement,
									const std::vector<std::string>& tokens,
									int line);
			std::vector<ImportItem> Locate(
									const std::vector<ImportItem>& names);
			std::vector<std::string> SearchDirectories() const;
			std::string			SubDirectory() const;
			void				ApplyPending();
			ImportedTarget*		FindTarget(const std::string& name);

			std::vector<ImportItem> Evaluate(const JamArguments& arguments,
									size_t index);
			std::vector<ImportItem> Evaluate(const JamItemList& items);
			std::vector<std::string> EvaluateBracket(const JamItem& item);
			std::vector<std::string> ExpandWord(const std::string& word,
									int line, int depth);
			std::vector<std::string> Lookup(const std::string& name,
									int line);
			std::string			ResolvePath(const std::string& path) const;
			void				Warn(int line, const std::string& message);

			std::vector<std::string>& fWarnings;
			const ImportFileExists& fFileExists;
			const ImportReadFile& fReadFile;
			std::vector<JamToken> fTokens;
			size_t				fIndex;
			// The Jamfile being read, relative to the first one; empty for
			// that one.
			std::string			fFile;
			std::vector<std::string> fIncludedFiles;
			int					fIncludeDepth;
			std::map<std::string, std::vector<std::string>> fVariables;
			bool				fHasSubDir;
			std::string			fTopVariable;
			// The directories below $(TOP) of the first Jamfile's SubDir and
			// of the current one.
			std::vector<std::string> fRootComponents;
			std::vector<std::string> fSubDirComponents;
			std::vector<ImportItem> fIncludes;
			std::vector<ImportedTarget> fTargets;
			// The names the Jamfile gives fTargets, such as "libfoo.so".
			std::vector<std::string> fJamNames;
			std::vector<PendingItems> fPendingResources;
			std::vector<PendingItems> fPendingLibraries;
			std::vector<PendingItems> fPendingSignatures;
};


JamfileReader::JamfileReader(std::vector<std::string>& warnings,
	const ImportFileExists& fileExists, const ImportReadFile& readFile)
	:
	fWarnings(warnings),
	fFileExists(fileExists),
	fReadFile(readFile),
	fIndex(0),
	fIncludeDepth(0),
	fHasSubDir(false)
{
}


void
JamfileReader::Read(const std::string& text)
{
	fTokens = TokenizeJam(text);
	fIndex = 0;
	ReadStatements(false);
	ApplyPending();
}


bool
JamfileReader::AtEnd() const
{
	return fIndex >= fTokens.size();
}


const JamToken&
JamfileReader::Peek() const
{
	return fTokens[fIndex];
}


JamToken
JamfileReader::Next()
{
	return fTokens[fIndex++];
}


void
JamfileReader::ReadStatements(bool inBlock)
{
	while (!AtEnd()) {
		JamToken token = Next();
		if (IsKeyword(token, "}")) {
			if (inBlock)
				return;
			Warn(token.line, "'}' without '{'; ignored");
			continue;
		}
		if (IsKeyword(token, "{")) {
			ReadStatements(true);
			continue;
		}
		if (IsKeyword(token, ";"))
			continue;
		if (IsKeyword(token, "local")) {
			ReadLocal(token);
			continue;
		}

		static const char* const kConstructs[] = {
			"if", "for", "while", "switch", "rule", "actions", "on"
		};
		bool construct = false;
		for (const char* keyword : kConstructs)
			construct = construct || IsKeyword(token, keyword);
		if (construct) {
			SkipConstruct(token);
			continue;
		}
		if (IsKeyword(token, "include") || IsKeyword(token, "return")
			|| IsKeyword(token, "break") || IsKeyword(token, "continue")
			|| IsKeyword(token, "jumptoeof")) {
			SkipStatement();
			Warn(token.line, Quoted(token.text) + " is not evaluated"
				+ (token.text == "include" ? "; included files are not "
					"followed" : ""));
			continue;
		}

		if (!AtEnd() && (IsKeyword(Peek(), "=") || IsKeyword(Peek(), "+=")
				|| IsKeyword(Peek(), "?=") || IsKeyword(Peek(), "default"))) {
			std::string op = Next().text;
			ReadAssignment(token, op);
			continue;
		}
		if (!AtEnd() && IsKeyword(Peek(), "on")) {
			SkipStatement();
			Warn(token.line, "the target variable " + Quoted(token.text
				+ " on ...") + " is not imported");
			continue;
		}

		JamArguments arguments;
		if (!ReadArguments(arguments)) {
			Warn(token.line, Quoted(token.text) + " is not terminated by "
				"';'");
		}
		Invoke(token, arguments);
	}

	if (inBlock)
		Warn(0, "a '{' is not closed by '}'");
}


void
JamfileReader::ReadLocal(const JamToken& keyword)
{
	std::vector<std::string> names;
	while (!AtEnd() && !IsKeyword(Peek(), "=") && !IsKeyword(Peek(), ";"))
		names.push_back(Next().text);

	std::vector<std::string> values;
	if (!AtEnd() && IsKeyword(Peek(), "=")) {
		Next();
		JamArguments arguments;
		if (!ReadArguments(arguments))
			Warn(keyword.line, "'local' is not terminated by ';'");
		for (const ImportItem& item : Evaluate(arguments, 0))
			values.push_back(item.text);
	} else if (!AtEnd())
		Next();

	for (const std::string& name : names)
		fVariables[name] = values;
}


void
JamfileReader::ReadAssignment(const JamToken& name, const std::string& op)
{
	JamArguments arguments;
	if (!ReadArguments(arguments)) {
		Warn(name.line, "the assignment to " + Quoted(name.text)
			+ " is not terminated by ';'");
	}

	std::vector<std::string> values;
	for (const ImportItem& item : Evaluate(arguments, 0))
		values.push_back(item.text);

	std::map<std::string, std::vector<std::string>>::iterator found
		= fVariables.find(name.text);
	if (op == "+=" && found != fVariables.end())
		found->second.insert(found->second.end(), values.begin(),
			values.end());
	else if (op == "=" || op == "+=" || found == fVariables.end())
		fVariables[name.text] = values;
}


// Reads ':'-separated lists up to and including the ';' that ends the
// statement; false when there is none.
bool
JamfileReader::ReadArguments(JamArguments& arguments)
{
	arguments.push_back(JamItemList());
	while (!AtEnd()) {
		const JamToken& token = Peek();
		if (IsKeyword(token, ";")) {
			Next();
			return true;
		}
		if (IsKeyword(token, "{") || IsKeyword(token, "}"))
			return false;
		if (IsKeyword(token, ":")) {
			Next();
			arguments.push_back(JamItemList());
			continue;
		}

		JamItem item;
		ReadItem(item);
		arguments.back().push_back(item);
	}
	return false;
}


void
JamfileReader::ReadItem(JamItem& item)
{
	item.token = Next();
	if (!IsKeyword(item.token, "["))
		return;

	item.isBracket = true;
	while (!AtEnd() && !IsKeyword(Peek(), "]")) {
		const JamToken& token = Peek();
		if (IsKeyword(token, ";") || IsKeyword(token, "{")
			|| IsKeyword(token, "}"))
			return;
		JamItem inner;
		ReadItem(inner);
		item.items.push_back(inner);
	}
	if (!AtEnd())
		Next();
}


// Skips up to and including the next ';' outside brackets; returns the
// line of the last token skipped.
int
JamfileReader::SkipStatement()
{
	int line = AtEnd() ? 0 : Peek().line;
	int depth = 0;
	while (!AtEnd()) {
		JamToken token = Next();
		line = token.line;
		if (IsKeyword(token, "["))
			depth++;
		else if (IsKeyword(token, "]") && depth > 0)
			depth--;
		else if (IsKeyword(token, ";") && depth == 0)
			break;
	}
	return line;
}


// Skips a "{ ... }" block, or a statement when a ';' comes before any '{';
// returns the line of the last token skipped.
int
JamfileReader::SkipBlockOrStatement()
{
	int line = AtEnd() ? 0 : Peek().line;
	int depth = 0;
	while (!AtEnd()) {
		JamToken token = Next();
		line = token.line;
		if (IsKeyword(token, "{"))
			depth++;
		else if (IsKeyword(token, "}")) {
			if (--depth <= 0)
				break;
		} else if (IsKeyword(token, ";") && depth == 0)
			break;
	}
	return line;
}


// Skips if/else, for, while, switch, rule, actions and on; their contents
// are not evaluated.
void
JamfileReader::SkipConstruct(const JamToken& keyword)
{
	int endLine = keyword.line;
	if (IsKeyword(keyword, "on") && !AtEnd()) {
		JamItem target;
		ReadItem(target);
	}
	endLine = SkipBlockOrStatement();

	if (IsKeyword(keyword, "if")) {
		while (!AtEnd() && IsKeyword(Peek(), "else")) {
			Next();
			bool elseIf = !AtEnd() && IsKeyword(Peek(), "if");
			if (elseIf)
				Next();
			endLine = SkipBlockOrStatement();
			if (!elseIf)
				break;
		}
	}

	Warn(keyword.line, Quoted(keyword.text) + " is not evaluated; lines "
		+ std::to_string(keyword.line) + "-" + std::to_string(endLine)
		+ " were skipped");
}


void
JamfileReader::Invoke(const JamToken& rule, const JamArguments& arguments)
{
	const std::string& name = rule.text;
	int line = rule.line;

	auto words = [this, &arguments](size_t index) {
		std::vector<std::string> list;
		for (const ImportItem& item : Evaluate(arguments, index))
			list.push_back(item.text);
		return list;
	};

	if (name == "SubDir") {
		std::vector<std::string> list = words(0);
		if (!list.empty()) {
			if (!fHasSubDir)
				fRootComponents.assign(list.begin() + 1, list.end());
			fHasSubDir = true;
			fTopVariable = list[0];
			fSubDirComponents.assign(list.begin() + 1, list.end());
			// As jam's SubDir: SEARCH_SOURCE = $(SUBDIR), SUBDIRHDRS = .
			fVariables["SEARCH_SOURCE"] = { SubDirectory() };
			fIncludes.clear();
		}
	} else if (name.find("SupportedPlatforms") != std::string::npos) {
		// Which platforms the directory builds for, always Haiku here.
	} else if (name == "Application")
		AddTarget(rule, arguments, TargetType::Application);
	else if (name == "Addon" || name == "SharedLibrary"
		|| name == "KernelAddon")
		AddTarget(rule, arguments, TargetType::SharedLibrary);
	else if (name == "StaticLibrary")
		AddTarget(rule, arguments, TargetType::StaticLibrary);
	else if (name == "UnitTest" || name == "SimpleTest"
		|| name == "UnitTestLib")
		AddTarget(rule, arguments, TargetType::UnitTest);
	else if (name == "AddResources" || name == "LinkAgainst") {
		std::vector<PendingItems>& pending = name == "AddResources"
			? fPendingResources : fPendingLibraries;
		std::vector<ImportItem> items = Evaluate(arguments, 1);
		// Haiku's AddResources searches SEARCH_SOURCE as it is now.
		if (name == "AddResources")
			items = Locate(items);
		for (const std::string& target : words(0))
			pending.push_back({ target, line, items, fFile });
	} else if (name == "DoCatalogs") {
		std::vector<std::string> targets = words(0);
		std::vector<ImportItem> signature = Evaluate(arguments, 1);
		Warn(line, "DoCatalogs " + Join(targets, " ") + ": catalogs are "
			"not imported");
		if (!signature.empty()) {
			for (const std::string& target : targets)
				fPendingSignatures.push_back({ target, line, signature,
					fFile });
		}
	} else if (StartsWith(name, "UsePrivate")) {
		Warn(line, name + " " + Join(words(0), " ") + ": Haiku's private "
			"headers are not available to a makefile build; not imported");
	} else if (name == "UsePublicHeaders") {
		Warn(line, name + " " + Join(words(0), " ") + ": not imported; "
			"Haiku's gcc searches the public headers by default");
	} else if (name == "UseHeaders") {
		for (const ImportItem& item : Evaluate(arguments, 0))
			AddInclude(item.text, item.line);
	} else if (name == "SubDirHdrs" || name == "SubDirSysHdrs") {
		std::vector<std::string> components = words(0);
		if (!components.empty())
			AddInclude(Join(components, "/"), line);
	} else if (name == "SubInclude" || name == "HaikuSubInclude") {
		std::vector<std::string> tokens = words(0);
		std::string statement = name + " " + Join(tokens, " ");
		if (name == "HaikuSubInclude" && fHasSubDir) {
			// Haiku's rule names a directory below the current one.
			tokens.insert(tokens.begin(), fSubDirComponents.begin(),
				fSubDirComponents.end());
			tokens.insert(tokens.begin(), fTopVariable);
		}
		Include(statement, tokens, line);
	} else
		Warn(line, "the rule " + Quoted(name) + " is not imported");
}


void
JamfileReader::AddTarget(const JamToken& rule, const JamArguments& arguments,
	TargetType type)
{
	const std::string& ruleName = rule.text;
	std::vector<ImportItem> names = Evaluate(arguments, 0);
	if (names.empty()) {
		Warn(rule.line, Quoted(ruleName) + " names no target; ignored");
		return;
	}

	std::string jamName = names[0].text;
	ImportedTarget target;
	target.line = rule.line;
	target.file = fFile;
	target.type = type;
	target.name = StripGrist(jamName);
	if (type != TargetType::Application)
		target.name = LibraryTargetName(target.name);
	target.sources = Locate(Evaluate(arguments, 1));

	// Jam compiles with -I for each SEARCH_SOURCE directory, then for the
	// SubDirHdrs ones. A single SEARCH_SOURCE directory that holds every
	// source adds nothing to what the compiler searches for "file.h".
	std::vector<std::string> searched = SearchDirectories();
	bool searchedIncluded = searched.size() > 1;
	for (size_t i = 0; searched.size() == 1 && !searchedIncluded
			&& i < target.sources.size(); i++) {
		const std::string& source = target.sources[i].text;
		size_t slash = source.rfind('/');
		searchedIncluded = NormalizePath(slash == std::string::npos
			? std::string(".") : source.substr(0, slash)) != searched[0];
	}
	if (searchedIncluded) {
		for (const std::string& directory : searched)
			target.includePaths.push_back({ directory, rule.line, fFile });
	}
	for (const ImportItem& include : fIncludes) {
		if (!Contains(searched, include.text))
			target.includePaths.push_back(include);
	}

	std::map<std::string, std::vector<std::string>>::const_iterator defines
		= fVariables.find("DEFINES");
	if (defines != fVariables.end() && !defines->second.empty())
		target.settings["DEFINES"] = Join(defines->second, " ");

	// A kernel add-on needs the kernel's flags, Haiku's private headers and
	// libraries that jam builds in the tree, so jam builds it.
	if (ruleName == "KernelAddon") {
		target.jamTarget = jamName;
		Warn(rule.line, "the kernel add-on " + Quoted(jamName) + " is "
			"imported as a shared library that jam builds: Build runs "
			"'jam -q " + jamName + "' in the project directory, which has to "
			"be in a configured Haiku tree and reached from its top Jamfile "
			"through SubInclude; jam links its libraries, and Clean, Run and "
			"Debug are not available");
		fTargets.push_back(target);
		fJamNames.push_back(jamName);
		return;
	}

	bool unitTestLibrary = ruleName == "UnitTestLib";
	if (ruleName != "StaticLibrary")
		AddLibraries(target, Evaluate(arguments, 2));
	else if (!Evaluate(arguments, 2).empty()) {
		Warn(rule.line, "the other objects of the static library "
			+ Quoted(jamName) + " are not imported");
	}
	if (unitTestLibrary)
		AddLibraries(target, Evaluate(arguments, 3));

	if (ruleName == "Application" || ruleName == "UnitTest"
		|| ruleName == "SimpleTest")
		target.resources = Locate(Evaluate(arguments, 3));
	else if (unitTestLibrary)
		target.resources = Locate(Evaluate(arguments, 4));

	if (ruleName == "Addon") {
		Warn(rule.line, "the add-on " + Quoted(jamName) + " is imported as "
			"a shared library");
	}
	if (type == TargetType::UnitTest) {
		AddUnique(target.libraries, "cppunit");
		Warn(rule.line, ruleName + " " + jamName + ": imported as a "
			"unit-test target linked with cppunit; HiLo runs it with "
			"its own runner, so its main() must speak the runner protocol "
			"of the TestRunner.cpp that File > New Unit Test Target... "
			"generates");
	}

	fTargets.push_back(target);
	fJamNames.push_back(jamName);
}


// Maps library words to the names linked as -l<name>: "be" stays,
// "libbe.so" and "libfoo.a" lose "lib" and the suffix; files of other
// directories and C++ library tokens are dropped.
void
JamfileReader::AddLibraries(ImportedTarget& target,
	const std::vector<ImportItem>& items)
{
	for (const ImportItem& item : items) {
		std::string name = item.text;
		if (StartsWith(name, "<nogrist>"))
			name = StripGrist(name);
		if (StartsWith(name, "<") || name.find('/') != std::string::npos) {
			Warn(item.line, "the library " + Quoted(item.text) + " is a file "
				"of another directory, not a library name; dropped");
			continue;
		}

		std::string library = LibraryTargetName(name);
		if (library == name && (EndsWith(name, ".so") || EndsWith(name, ".a")
				|| EndsWith(name, ".o"))) {
			Warn(item.line, "the library " + Quoted(item.text) + " is not a "
				"library name; dropped (the project file links libraries by "
				"name, as -l<name>)");
			continue;
		}
		if (!library.empty())
			AddUnique(target.libraries, library);
	}
}


void
JamfileReader::AddInclude(const std::string& path, int line)
{
	std::string resolved = ResolvePath(path);
	for (const ImportItem& include : fIncludes) {
		if (include.text == resolved)
			return;
	}
	fIncludes.push_back({ resolved, line, fFile });
}


// Reads the Jamfile of the directory that "SubInclude <tokens>" names, as
// jam includes it, when that directory is below the first Jamfile's and the
// Jamfile was not read yet. The including Jamfile's directory settings come
// back afterwards, as Haiku's SubInclude restores SUBDIR_TOKENS.
void
JamfileReader::Include(const std::string& statement,
	const std::vector<std::string>& tokens, int line)
{
	if (!fReadFile) {
		Warn(line, statement + ": subdirectories are not followed; import "
			"their Jamfiles separately");
		return;
	}
	if (tokens.empty())
		return;
	if (!fHasSubDir) {
		Warn(line, statement + ": no SubDir comes before it; not followed");
		return;
	}
	if (tokens[0] != fTopVariable) {
		Warn(line, statement + ": no SubDir before it names " + tokens[0]
			+ "; not followed");
		return;
	}

	// Below means the first Jamfile's components and then plain directory
	// names: ".." or "." would leave it or name it again.
	std::vector<std::string> components(tokens.begin() + 1, tokens.end());
	bool below = components.size() > fRootComponents.size()
		&& std::equal(fRootComponents.begin(), fRootComponents.end(),
			components.begin());
	for (size_t i = fRootComponents.size(); below && i < components.size();
			i++) {
		const std::string& component = components[i];
		below = !component.empty() && component != "." && component != ".."
			&& component.find('/') == std::string::npos;
	}
	if (!below) {
		Warn(line, statement + ": the directory is not below this "
			"Jamfile's; not followed");
		return;
	}
	if (fIncludeDepth >= kMaxIncludeDepth) {
		Warn(line, statement + ": SubInclude nests deeper than "
			+ std::to_string(kMaxIncludeDepth) + " levels; not followed");
		return;
	}

	std::string file = NormalizePath(Join(std::vector<std::string>(
		components.begin() + fRootComponents.size(), components.end()), "/")
		+ "/Jamfile");
	if (Contains(fIncludedFiles, file)) {
		Warn(line, statement + ": " + file + " was read already; not "
			"followed again");
		return;
	}
	std::string text;
	if (!fReadFile(file, text)) {
		Warn(line, statement + ": " + file + " could not be read; not "
			"followed");
		return;
	}
	fIncludedFiles.push_back(file);

	// Read the included Jamfile's tokens in place of the including one's.
	std::vector<JamToken> tokensBefore = TokenizeJam(text);
	fTokens.swap(tokensBefore);
	size_t indexBefore = fIndex;
	std::string fileBefore = fFile;
	bool hasSubDirBefore = fHasSubDir;
	std::string topBefore = fTopVariable;
	std::vector<std::string> componentsBefore = fSubDirComponents;
	std::vector<ImportItem> includesBefore = fIncludes;
	std::vector<std::string> searchBefore = fVariables["SEARCH_SOURCE"];

	fIndex = 0;
	fFile = file;
	fIncludeDepth++;
	ReadStatements(false);
	fIncludeDepth--;

	fTokens.swap(tokensBefore);
	fIndex = indexBefore;
	fFile = fileBefore;
	fHasSubDir = hasSubDirBefore;
	fTopVariable = topBefore;
	fSubDirComponents = componentsBefore;
	fIncludes = includesBefore;
	fVariables["SEARCH_SOURCE"] = searchBefore;
}


// Binds source or resource names as jam does: the first SEARCH_SOURCE
// directory that holds the file wins, and a file that none holds is bound
// in the directory jam runs in. A name is kept as it is when there is
// nothing else to search, and without a file check the first directory is
// taken.
std::vector<ImportItem>
JamfileReader::Locate(const std::vector<ImportItem>& names)
{
	std::vector<std::string> searched = SearchDirectories();
	std::vector<std::string> candidates = searched;
	AddUnique(candidates, ".");
	if (candidates.size() == 1)
		return names;

	std::vector<ImportItem> result;
	bool warned = false;
	for (const ImportItem& name : names) {
		ImportItem located = name;
		if (name.text.empty() || name.text[0] == '/') {
			result.push_back(located);
			continue;
		}

		bool found = false;
		for (size_t i = 0; fFileExists && !found && i < candidates.size();
				i++) {
			located.text = NormalizePath(candidates[i] + "/" + name.text);
			found = fFileExists(located.text);
		}
		if (!found) {
			located.text = NormalizePath(candidates[0] + "/" + name.text);
			if (fFileExists) {
				Warn(name.line, Quoted(name.text) + " is in none of the "
					"SEARCH_SOURCE directories " + Join(candidates, ", ")
					+ "; imported as " + Quoted(located.text));
			} else if (searched.size() > 1 && !warned) {
				Warn(name.line, "SEARCH_SOURCE names several directories, "
					"which cannot be searched without a file check; the "
					"sources were taken from the first, "
					+ Quoted(candidates[0]));
				warned = true;
			}
		}
		result.push_back(located);
	}
	return result;
}


// The directories of SEARCH_SOURCE, relative to the first Jamfile's.
std::vector<std::string>
JamfileReader::SearchDirectories() const
{
	std::vector<std::string> directories;
	std::map<std::string, std::vector<std::string>>::const_iterator found
		= fVariables.find("SEARCH_SOURCE");
	if (found != fVariables.end()) {
		for (const std::string& directory : found->second) {
			if (!directory.empty())
				AddUnique(directories, ResolvePath(directory));
		}
	}
	return directories;
}


// $(SUBDIR): the current SubDir's directory relative to the first
// Jamfile's.
std::string
JamfileReader::SubDirectory() const
{
	size_t common = 0;
	while (common < fRootComponents.size()
		&& common < fSubDirComponents.size()
		&& fRootComponents[common] == fSubDirComponents[common])
		common++;

	std::vector<std::string> result(fRootComponents.size() - common, "..");
	result.insert(result.end(), fSubDirComponents.begin() + common,
		fSubDirComponents.end());
	return result.empty() ? std::string(".") : Join(result, "/");
}


ImportedTarget*
JamfileReader::FindTarget(const std::string& name)
{
	for (size_t i = 0; i < fTargets.size(); i++) {
		if (fJamNames[i] == name)
			return &fTargets[i];
	}
	return nullptr;
}


// AddResources, LinkAgainst and DoCatalogs may come before or after the
// target they name.
void
JamfileReader::ApplyPending()
{
	for (const PendingItems& pending : fPendingResources) {
		ImportedTarget* target = FindTarget(pending.targetName);
		if (target == nullptr) {
			AddFileWarning(fWarnings, pending.file, pending.line,
				"AddResources: no target " + Quoted(pending.targetName)
				+ " in this Jamfile; ignored");
			continue;
		}
		target->resources.insert(target->resources.end(),
			pending.items.begin(), pending.items.end());
	}
	for (const PendingItems& pending : fPendingLibraries) {
		ImportedTarget* target = FindTarget(pending.targetName);
		if (target == nullptr) {
			AddFileWarning(fWarnings, pending.file, pending.line,
				"LinkAgainst: no target " + Quoted(pending.targetName)
				+ " in this Jamfile; ignored");
			continue;
		}
		AddLibraries(*target, pending.items);
	}
	for (const PendingItems& pending : fPendingSignatures) {
		ImportedTarget* target = FindTarget(pending.targetName);
		if (target != nullptr && target->type == TargetType::Application
			&& target->signature.empty())
			target->signature = ApplicationSignature(pending.items[0].text);
	}
}


std::vector<ImportItem>
JamfileReader::Evaluate(const JamArguments& arguments, size_t index)
{
	if (index >= arguments.size())
		return std::vector<ImportItem>();
	return Evaluate(arguments[index]);
}


std::vector<ImportItem>
JamfileReader::Evaluate(const JamItemList& items)
{
	std::vector<ImportItem> result;
	for (const JamItem& item : items) {
		std::vector<std::string> values = item.isBracket
			? EvaluateBracket(item) : ExpandWord(item.token.text,
				item.token.line, 0);
		for (const std::string& value : values)
			result.push_back({ value, item.token.line, fFile });
	}
	return result;
}


std::vector<std::string>
JamfileReader::EvaluateBracket(const JamItem& item)
{
	int line = item.token.line;
	if (item.items.empty() || item.items[0].isBracket) {
		Warn(line, "a '[ ... ]' expression is not evaluated; dropped");
		return std::vector<std::string>();
	}

	const std::string& rule = item.items[0].token.text;
	if (rule == "FDirName") {
		// Every argument has to be known, or the directory would be wrong.
		std::vector<std::string> components;
		for (size_t i = 1; i < item.items.size(); i++) {
			std::vector<ImportItem> values
				= Evaluate(JamItemList(1, item.items[i]));
			if (values.empty()) {
				Warn(line, "'[ FDirName ... ]' has an argument that is not "
					"known; dropped");
				return std::vector<std::string>();
			}
			for (const ImportItem& value : values)
				components.push_back(value.text);
		}
		if (components.empty())
			return std::vector<std::string>();
		return { Join(components, "/") };
	}

	if (rule == "TargetLibstdc++" || rule == "TargetLibsupc++") {
		Warn(line, "'[ " + rule + " ]' was dropped: " + kCxxLibraryNote);
		return std::vector<std::string>();
	}

	Warn(line, "'[ " + rule + " ... ]' is not evaluated; dropped");
	return std::vector<std::string>();
}


// Expands the $(name) references of a word; a word with several values
// for a reference yields the product, as in Jam, and one that refers to an
// empty or unknown variable yields nothing.
std::vector<std::string>
JamfileReader::ExpandWord(const std::string& word, int line, int depth)
{
	size_t start = word.find("$(");
	if (start == std::string::npos)
		return { word };
	if (depth > kMaxExpansionDepth)
		return std::vector<std::string>();

	size_t end = MatchingBracket(word, start + 1);
	if (end == std::string::npos)
		return { word };

	std::string prefix = word.substr(0, start);
	std::string inner = word.substr(start + 2, end - start - 2);
	if (inner.find_first_of(":[") != std::string::npos) {
		Warn(line, "$(" + inner + ") uses variable modifiers or subscripts, "
			"which are not evaluated; dropped");
		return std::vector<std::string>();
	}

	std::vector<std::string> values;
	for (const std::string& name : ExpandWord(inner, line, depth + 1)) {
		std::vector<std::string> found = Lookup(name, line);
		values.insert(values.end(), found.begin(), found.end());
	}

	std::vector<std::string> suffixes = ExpandWord(word.substr(end + 1),
		line, depth + 1);
	std::vector<std::string> result;
	for (const std::string& value : values) {
		for (const std::string& suffix : suffixes)
			result.push_back(prefix + value + suffix);
	}
	return result;
}


std::vector<std::string>
JamfileReader::Lookup(const std::string& name, int line)
{
	if (name == "SUBDIR")
		return { SubDirectory() };
	if (name == "DOTDOT")
		return { ".." };
	if (fHasSubDir && name == fTopVariable) {
		std::vector<std::string> up(fRootComponents.size(), "..");
		return { up.empty() ? std::string(".") : Join(up, "/") };
	}

	std::map<std::string, std::vector<std::string>>::const_iterator found
		= fVariables.find(name);
	if (found != fVariables.end())
		return found->second;

	if (StartsWith(name, "TARGET_LIBSUPC++")
		|| StartsWith(name, "TARGET_LIBSTDC++"))
		Warn(line, "$(" + name + ") was dropped: " + kCxxLibraryNote);
	else {
		Warn(line, "$(" + name + ") is not defined in this Jamfile; "
			"dropped");
	}
	return std::vector<std::string>();
}


// Makes a path relative to the first Jamfile's directory as short as its
// SubDir statement allows: "../../../headers" from "src/bin/x" with
// "../.." from "src/bin" becomes "../../headers".
std::string
JamfileReader::ResolvePath(const std::string& path) const
{
	std::string normalized = NormalizePath(path);
	if (!fHasSubDir || normalized[0] == '/')
		return normalized;

	std::vector<std::string> full = fRootComponents;
	for (const std::string& component : PathComponents(normalized)) {
		if (component != "..")
			full.push_back(component);
		else if (full.empty())
			return normalized;
		else
			full.pop_back();
	}

	size_t common = 0;
	while (common < full.size() && common < fRootComponents.size()
		&& full[common] == fRootComponents[common])
		common++;

	std::vector<std::string> result(fRootComponents.size() - common, "..");
	result.insert(result.end(), full.begin() + common, full.end());
	return result.empty() ? std::string(".") : Join(result, "/");
}


void
JamfileReader::Warn(int line, const std::string& message)
{
	AddFileWarning(fWarnings, fFile, line, message);
}


bool
ImportJamfile(const std::string& text, const std::string& projectName,
	Project& project, std::vector<std::string>& warnings, std::string& error,
	const ImportFileExists& fileExists, const ImportReadFile& readFile)
{
	warnings.clear();
	error.clear();

	JamfileReader reader(warnings, fileExists, readFile);
	reader.Read(text);

	std::string name = projectName;
	if (name.empty() && !reader.Targets().empty())
		name = reader.Targets()[0].name;
	if (!BuildProject(reader.Targets(), name, "Jamfile", fileExists, project,
			warnings, error))
		return false;

	for (const Target& target : project.targets) {
		if (target.type == TargetType::Application) {
			project.name = target.name;
			break;
		}
	}
	return true;
}


// #pragma mark - Public functions


ImportKind
ImportKindForFileName(const std::string& fileName)
{
	size_t slash = fileName.rfind('/');
	std::string name = slash == std::string::npos
		? fileName : fileName.substr(slash + 1);
	if (name == "Makefile" || name == "makefile" || name == "GNUmakefile"
		|| (name.size() > 3 && EndsWith(name, ".mk")))
		return ImportKind::Makefile;
	if (name == "Jamfile")
		return ImportKind::Jamfile;
	return ImportKind::Unknown;
}


bool
ImportBuildFile(ImportKind kind, const std::string& text,
	const std::string& projectName, Project& project,
	std::vector<std::string>& warnings, std::string& error,
	const ImportFileExists& fileExists,
	const ImportListDirectory& listDirectory, const ImportReadFile& readFile)
{
	switch (kind) {
		case ImportKind::Makefile:
			return ImportMakefile(text, projectName, project, warnings,
				error, fileExists, listDirectory);
		case ImportKind::Jamfile:
			return ImportJamfile(text, projectName, project, warnings, error,
				fileExists, readFile);
		case ImportKind::Unknown:
			break;
	}

	warnings.clear();
	error = "only makefile-engine Makefiles and Jamfiles can be imported";
	return false;
}


// Fills group with the regular files below root/relative and a child group
// per directory that holds any. Dot-entries, project files and links to
// directories are skipped; depth and count stop a loop or a whole disk.
// shortcut: every other file is listed, binaries and build output too, and
// at most kMaxFindEntries; read .gitignore when that gets in the way.
static void
ScanDirectory(const std::string& root, const std::string& relative,
	int depth, size_t& count, Group& group)
{
	DIR* directory = opendir(
		(relative.empty() ? root : root + "/" + relative).c_str());
	if (directory == nullptr)
		return;
	std::vector<std::string> names;
	while (dirent* entry = readdir(directory)) {
		if (entry->d_name[0] != '.')
			names.push_back(entry->d_name);
	}
	closedir(directory);
	std::sort(names.begin(), names.end());

	for (const std::string& name : names) {
		const std::string path
			= relative.empty() ? name : relative + "/" + name;
		const std::string full = root + "/" + path;
		struct stat status;
		if (lstat(full.c_str(), &status) != 0)
			continue;
		if (S_ISLNK(status.st_mode)) {
			if (stat(full.c_str(), &status) != 0 || S_ISDIR(status.st_mode))
				continue;
		}
		if (S_ISDIR(status.st_mode)) {
			Group child;
			child.name = name;
			if (depth < kMaxFindDepth)
				ScanDirectory(root, path, depth + 1, count, child);
			if (!child.files.empty() || !child.groups.empty())
				group.groups.push_back(child);
		} else if (S_ISREG(status.st_mode) && !IsProjectFileName(name)
			&& count < kMaxFindEntries) {
			group.files.push_back(path);
			count++;
		}
	}
}


bool
ProjectFromDirectory(const std::string& directory,
	const std::string& projectName, Project& project, std::string& error)
{
	DIR* opened = opendir(directory.c_str());
	if (opened == nullptr) {
		error = "the directory cannot be read";
		return false;
	}
	closedir(opened);

	Project result;
	result.name = projectName;
	result.configurations = DefaultConfigurations();
	size_t count = 0;
	ScanDirectory(directory, "", 0, count, result.rootGroup);
	project = result;
	return true;
}


} // namespace HiLo
