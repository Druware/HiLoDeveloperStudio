/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "BreakpointTable.h"


namespace HiLo {


typedef std::map<int32_t, std::string> ConditionMap;
typedef std::map<std::string, ConditionMap> LineMap;


// Appends a project's breakpoints, which the maps keep sorted by path and
// line.
static void
AppendProject(const std::string& project, const LineMap& lines,
	std::vector<SourceBreakpoint>& breakpoints)
{
	for (const auto& [path, conditions] : lines) {
		for (const auto& [line, condition] : conditions) {
			SourceBreakpoint breakpoint;
			breakpoint.project = project;
			breakpoint.path = path;
			breakpoint.line = line;
			breakpoint.condition = condition;
			breakpoints.push_back(breakpoint);
		}
	}
}


void
BreakpointTable::SetProject(const std::string& projectFile)
{
	fProject = projectFile;
}


const std::string&
BreakpointTable::Project() const
{
	return fProject;
}


bool
BreakpointTable::Toggle(const std::string& path, int32_t line)
{
	if (LinesFor(path).count(line) == 0) {
		Set(path, line);
		return true;
	}
	Remove(path, line);
	return false;
}


// A breakpoint that is there keeps its condition.
void
BreakpointTable::Set(const std::string& path, int32_t line)
{
	fProjects[fProject][path].insert(std::make_pair(line, std::string()));
}


void
BreakpointTable::Remove(const std::string& path, int32_t line)
{
	const ConditionMap* found = _ConditionsFor(path);
	if (found == nullptr)
		return;
	ConditionMap conditions = *found;
	conditions.erase(line);
	_SetConditions(path, conditions);
}


void
BreakpointTable::SetLines(const std::string& path,
	const std::set<int32_t>& lines)
{
	const ConditionMap* old = _ConditionsFor(path);
	ConditionMap conditions;
	for (int32_t line : lines) {
		std::string condition;
		if (old != nullptr) {
			ConditionMap::const_iterator found = old->find(line);
			if (found != old->end())
				condition = found->second;
		}
		conditions[line] = condition;
	}
	_SetConditions(path, conditions);
}


void
BreakpointTable::MoveLines(const std::string& path, int32_t firstLine,
	int32_t lineDelta)
{
	const ConditionMap* old = _ConditionsFor(path);
	if (old == nullptr || lineDelta == 0)
		return;

	ConditionMap conditions;
	for (const auto& [line, condition] : *old) {
		int32_t moved;
		if (MovedBreakpointLine(line, firstLine, lineDelta, moved))
			conditions[moved] = condition;
	}
	_SetConditions(path, conditions);
}


std::set<int32_t>
BreakpointTable::LinesFor(const std::string& path) const
{
	std::set<int32_t> lines;
	const ConditionMap* conditions = _ConditionsFor(path);
	if (conditions != nullptr) {
		for (const auto& entry : *conditions)
			lines.insert(entry.first);
	}
	return lines;
}


bool
BreakpointTable::SetCondition(const std::string& path, int32_t line,
	const std::string& condition)
{
	const ConditionMap* found = _ConditionsFor(path);
	if (found == nullptr || found->count(line) == 0)
		return false;
	fProjects[fProject][path][line] = TidyBreakpointCondition(condition);
	return true;
}


std::string
BreakpointTable::ConditionFor(const std::string& path, int32_t line) const
{
	const ConditionMap* conditions = _ConditionsFor(path);
	if (conditions == nullptr)
		return std::string();
	ConditionMap::const_iterator found = conditions->find(line);
	return found != conditions->end() ? found->second : std::string();
}


std::vector<SourceBreakpoint>
BreakpointTable::All() const
{
	std::vector<SourceBreakpoint> breakpoints;
	std::map<std::string, LineMap>::const_iterator project
		= fProjects.find(fProject);
	if (project != fProjects.end())
		AppendProject(project->first, project->second, breakpoints);
	return breakpoints;
}


void
BreakpointTable::Clear()
{
	fProjects.erase(fProject);
}


void
BreakpointTable::Add(const SourceBreakpoint& breakpoint)
{
	if (breakpoint.line > 0) {
		fProjects[breakpoint.project][breakpoint.path][breakpoint.line]
			= TidyBreakpointCondition(breakpoint.condition);
	}
}


std::vector<SourceBreakpoint>
BreakpointTable::Stored() const
{
	std::vector<SourceBreakpoint> breakpoints;
	for (const auto& [project, lines] : fProjects)
		AppendProject(project, lines, breakpoints);
	return breakpoints;
}


// An empty map removes the file, and the project when it was its last.
void
BreakpointTable::_SetConditions(const std::string& path,
	const ConditionMap& conditions)
{
	if (!conditions.empty()) {
		fProjects[fProject][path] = conditions;
		return;
	}

	std::map<std::string, LineMap>::iterator project
		= fProjects.find(fProject);
	if (project == fProjects.end())
		return;
	project->second.erase(path);
	if (project->second.empty())
		fProjects.erase(project);
}


const BreakpointTable::ConditionMap*
BreakpointTable::_ConditionsFor(const std::string& path) const
{
	std::map<std::string, LineMap>::const_iterator project
		= fProjects.find(fProject);
	if (project == fProjects.end())
		return nullptr;

	LineMap::const_iterator found = project->second.find(path);
	return found != project->second.end() ? &found->second : nullptr;
}


bool
MovedBreakpointLine(int32_t line, int32_t firstLine, int32_t lineDelta,
	int32_t& movedLine)
{
	movedLine = line;
	const int32_t index = line - 1;
	if (index <= firstLine)
		return true;
	if (lineDelta < 0 && index <= firstLine - lineDelta)
		return false;
	movedLine = line + lineDelta;
	return true;
}


// Line breaks and tabs become spaces, so that the condition stays one MI
// argument and one line in the settings.
std::string
TidyBreakpointCondition(const std::string& condition)
{
	std::string tidy;
	for (char c : condition)
		tidy += c == '\n' || c == '\r' || c == '\t' ? ' ' : c;

	const size_t first = tidy.find_first_not_of(' ');
	if (first == std::string::npos)
		return std::string();
	const size_t last = tidy.find_last_not_of(' ');
	return tidy.substr(first, last - first + 1);
}


std::string
BreakpointDisplayPath(const std::string& path,
	const std::string& projectDirectory)
{
	if (projectDirectory.empty())
		return path;

	std::string prefix = projectDirectory;
	if (prefix.back() != '/')
		prefix += '/';
	if (path.size() > prefix.size()
		&& path.compare(0, prefix.size(), prefix) == 0) {
		return path.substr(prefix.size());
	}
	return path;
}


} // namespace HiLo
