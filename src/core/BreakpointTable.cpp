/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "BreakpointTable.h"


namespace HiLo {


typedef std::map<std::string, std::set<int32_t> > LineMap;


// Appends a project's breakpoints, which the maps keep sorted by path and
// line.
static void
AppendProject(const std::string& project, const LineMap& lines,
	std::vector<SourceBreakpoint>& breakpoints)
{
	for (const auto& [path, pathLines] : lines) {
		for (int32_t line : pathLines) {
			SourceBreakpoint breakpoint;
			breakpoint.project = project;
			breakpoint.path = path;
			breakpoint.line = line;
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


void
BreakpointTable::Set(const std::string& path, int32_t line)
{
	fProjects[fProject][path].insert(line);
}


void
BreakpointTable::Remove(const std::string& path, int32_t line)
{
	std::set<int32_t> lines = LinesFor(path);
	lines.erase(line);
	SetLines(path, lines);
}


void
BreakpointTable::SetLines(const std::string& path,
	const std::set<int32_t>& lines)
{
	if (!lines.empty()) {
		fProjects[fProject][path] = lines;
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


std::set<int32_t>
BreakpointTable::LinesFor(const std::string& path) const
{
	std::map<std::string, LineMap>::const_iterator project
		= fProjects.find(fProject);
	if (project == fProjects.end())
		return std::set<int32_t>();

	LineMap::const_iterator found = project->second.find(path);
	return found != project->second.end()
		? found->second : std::set<int32_t>();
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
	if (breakpoint.line > 0)
		fProjects[breakpoint.project][breakpoint.path].insert(breakpoint.line);
}


std::vector<SourceBreakpoint>
BreakpointTable::Stored() const
{
	std::vector<SourceBreakpoint> breakpoints;
	for (const auto& [project, lines] : fProjects)
		AppendProject(project, lines, breakpoints);
	return breakpoints;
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
