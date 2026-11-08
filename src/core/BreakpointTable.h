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
	std::string		condition;
		// The debugger stops only when this expression is true; empty to
		// stop always.
};


// The breakpoints of every project, keyed by the path of the project file
// that was open when each was set ("" while no project is open), then by
// the absolute source path. Everything except Add() and Stored() works on
// the open project, which SetProject() selects, so that one project's
// breakpoints never reach another project's debug session. A breakpoint's
// condition stays with it while it stays, also when its line moves.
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
									// set removes them all. Lines that stay
									// keep their conditions.
			void				MoveLines(const std::string& path,
									int32_t firstLine, int32_t lineDelta);
									// After an edit, as MovedBreakpointLine()
									// says, with their conditions.
			std::set<int32_t>	LinesFor(const std::string& path) const;
									// The file's lines; empty for none.
			bool				SetCondition(const std::string& path,
									int32_t line,
									const std::string& condition);
									// Tidied with TidyBreakpointCondition();
									// false when the line has no
									// breakpoint.
			std::string			ConditionFor(const std::string& path,
									int32_t line) const;
									// Empty without a condition or a
									// breakpoint.
			std::vector<SourceBreakpoint> All() const;
									// Sorted by path, then line.
			void				Clear();
									// Removes the open project's
									// breakpoints; the others' stay.

			void				Add(const SourceBreakpoint& breakpoint);
									// To the breakpoint's own project, with
									// its condition tidied; a line below 1
									// is ignored.
			std::vector<SourceBreakpoint> Stored() const;
									// Every project's, sorted by project,
									// path, then line.

private:
	typedef std::map<int32_t, std::string> ConditionMap;
		// Line to condition, "" for none.
	typedef std::map<std::string, ConditionMap> LineMap;

			void				_SetConditions(const std::string& path,
									const ConditionMap& conditions);
			const ConditionMap*	_ConditionsFor(const std::string& path) const;

			std::string			fProject;
			std::map<std::string, LineMap> fProjects;
									// No empty line maps or condition maps.
};


// Where an edit moves the 1-based line of a breakpoint: the edit starts in
// the 0-based line firstLine and adds lineDelta lines (removes them when
// negative). Lines after firstLine move; a line among those removed is
// gone, and false is returned. SourceTextView moves its marks by the same
// rule.
bool			MovedBreakpointLine(int32_t line, int32_t firstLine,
					int32_t lineDelta, int32_t& movedLine);

// A condition as the debugger gets it: on one line, without surrounding
// white space.
std::string		TidyBreakpointCondition(const std::string& condition);


// The path as the Breakpoints navigator shows it: relative to the project
// directory when the file is inside it, else unchanged. An empty directory
// leaves every path unchanged.
std::string		BreakpointDisplayPath(const std::string& path,
					const std::string& projectDirectory);


} // namespace HiLo


#endif // BREAKPOINT_TABLE_H
