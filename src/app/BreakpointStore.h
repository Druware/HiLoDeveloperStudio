/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef BREAKPOINT_STORE_H
#define BREAKPOINT_STORE_H


#include <String.h>
#include <SupportDefs.h>

#include <set>
#include <vector>

#include "BreakpointTable.h"


class BMessage;


// The breakpoints of all projects: absolute path to 1-based line numbers,
// for each project file (see HiLo::BreakpointTable). Everything except
// Load() and Save() works on the project that SetProject() selects.
class BreakpointStore {
public:
			struct Breakpoint {
				BString			path;
				int32			line;
				BString			condition;
					// Empty to stop always.
			};

			void				SetProject(const char* projectFile);
									// "" while no project is open.
			bool				Toggle(const char* path, int32 line);
									// Returns whether the line now has a
									// breakpoint.
			void				Set(const char* path, int32 line);
			void				Remove(const char* path, int32 line);
			void				SetLines(const char* path,
									const std::set<int32>& lines);
									// Replaces the file's lines; an empty
									// set removes them all. Lines that stay
									// keep their conditions.
			void				MoveLines(const char* path, int32 firstLine,
									int32 lineDelta);
									// After an edit, with their conditions
									// (HiLo::MovedBreakpointLine()).
			std::set<int32>		LinesFor(const char* path) const;
									// The file's lines; empty for none.
			bool				SetCondition(const char* path, int32 line,
									const char* condition);
									// False without a breakpoint there.
			BString				ConditionFor(const char* path,
									int32 line) const;
			std::vector<Breakpoint> All() const;
									// Sorted by path, then line.
			void				Clear();
									// Removes the selected project's
									// breakpoints; the others' stay.

			status_t			Load(const BMessage& archive);
									// Replaces every project's breakpoints
									// by the archive's, in Save()'s format;
									// the selected project stays.
			status_t			Save(BMessage& archive) const;
									// Repeated "project", "path" and
									// "condition" strings and "line"
									// int32s, one of each per breakpoint
									// of every project. An archive without
									// "project" strings (1.0.1-alpha) loads
									// with no project, one without
									// "condition" strings (before
									// conditional breakpoints) without
									// conditions.

private:
			HiLo::BreakpointTable fTable;
};


#endif	// BREAKPOINT_STORE_H
