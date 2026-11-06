/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef BREAKPOINT_TABLE_H
#define BREAKPOINT_TABLE_H


#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>


namespace HiLo {


struct SourceBreakpoint {
	std::string		project;
		// The project file that was open when it was set, or empty when
		// none was.
	std::string		path;
		// Absolute.
	int32_t			line = 0;
		// 1-based.
};


// The breakpoints of every project, keyed by the path of the project file
// that was open when each was set ("" while no project is open), then by
// the absolute source path. Everything except Add() and Stored() works on
// the open project, which SetProject() selects, so that one project's
// breakpoints never reach another project's debug session.
class BreakpointTable {
public:
			void				SetProject(const std::string& projectFile);
									// The project file now open, "" for
									// none.
			const std::string&	Project() const;

			bool				Toggle(const std::string& path, int32_t line);
									// Returns whether the line now has a
									// breakpoint.
			void				Set(const std::string& path, int32_t line);
			void				Remove(const std::string& path, int32_t line);
			void				SetLines(const std::string& path,
									const std::set<int32_t>& lines);
									// Replaces the file's lines; an empty
									// set removes them all.
			std::set<int32_t>	LinesFor(const std::string& path) const;
									// The file's lines; empty for none.
			std::vector<SourceBreakpoint> All() const;
									// Sorted by path, then line.
			void				Clear();
									// Removes the open project's
									// breakpoints; the others' stay.

			void				Add(const SourceBreakpoint& breakpoint);
									// To the breakpoint's own project; a
									// line below 1 is ignored.
			std::vector<SourceBreakpoint> Stored() const;
									// Every project's, sorted by project,
									// path, then line.

private:
	typedef std::map<std::string, std::set<int32_t> > LineMap;

			std::string			fProject;
			std::map<std::string, LineMap> fProjects;
									// No empty line maps or line sets.
};


// The path as the Breakpoints navigator shows it: relative to the project
// directory when the file is inside it, else unchanged. An empty directory
// leaves every path unchanged.
std::string		BreakpointDisplayPath(const std::string& path,
					const std::string& projectDirectory);


} // namespace HiLo


#endif // BREAKPOINT_TABLE_H
