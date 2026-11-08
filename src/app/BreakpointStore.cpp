/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "BreakpointStore.h"

#include <Message.h>


static const char* const kFieldProject = "project";
static const char* const kFieldPath = "path";
static const char* const kFieldLine = "line";
static const char* const kFieldCondition = "condition";


void
BreakpointStore::SetProject(const char* projectFile)
{
	fTable.SetProject(projectFile);
}


bool
BreakpointStore::Toggle(const char* path, int32 line)
{
	return fTable.Toggle(path, line);
}


void
BreakpointStore::Set(const char* path, int32 line)
{
	fTable.Set(path, line);
}


void
BreakpointStore::Remove(const char* path, int32 line)
{
	fTable.Remove(path, line);
}


// int32 is long on 32-bit x86, so the line sets are copied, not shared.
void
BreakpointStore::SetLines(const char* path, const std::set<int32>& lines)
{
	fTable.SetLines(path, std::set<int32_t>(lines.begin(), lines.end()));
}


void
BreakpointStore::MoveLines(const char* path, int32 firstLine,
	int32 lineDelta)
{
	fTable.MoveLines(path, firstLine, lineDelta);
}


std::set<int32>
BreakpointStore::LinesFor(const char* path) const
{
	const std::set<int32_t> lines = fTable.LinesFor(path);
	return std::set<int32>(lines.begin(), lines.end());
}


bool
BreakpointStore::SetCondition(const char* path, int32 line,
	const char* condition)
{
	return fTable.SetCondition(path, line, condition != NULL ? condition : "");
}


BString
BreakpointStore::ConditionFor(const char* path, int32 line) const
{
	return BString(fTable.ConditionFor(path, line).c_str());
}


std::vector<BreakpointStore::Breakpoint>
BreakpointStore::All() const
{
	std::vector<Breakpoint> breakpoints;
	for (const HiLo::SourceBreakpoint& source : fTable.All()) {
		Breakpoint breakpoint;
		breakpoint.path = source.path.c_str();
		breakpoint.line = source.line;
		breakpoint.condition = source.condition.c_str();
		breakpoints.push_back(breakpoint);
	}
	return breakpoints;
}


void
BreakpointStore::Clear()
{
	fTable.Clear();
}


// The flat list of 1.0.1-alpha says nothing about projects, and a project
// may lie inside another one's directory (examples/HelloHaiku in HiLo),
// so its breakpoints are given no project rather than a guessed one.
status_t
BreakpointStore::Load(const BMessage& archive)
{
	const std::string project = fTable.Project();
	fTable = HiLo::BreakpointTable();
	fTable.SetProject(project);

	const bool hasProjects = archive.HasString(kFieldProject);
	const bool hasConditions = archive.HasString(kFieldCondition);
	const char* path;
	for (int32 i = 0; archive.FindString(kFieldPath, i, &path) == B_OK; i++) {
		HiLo::SourceBreakpoint breakpoint;
		breakpoint.path = path;
		int32 line;
		status_t status = archive.FindInt32(kFieldLine, i, &line);
		const char* projectFile = "";
		if (status == B_OK && hasProjects)
			status = archive.FindString(kFieldProject, i, &projectFile);
		const char* condition = "";
		if (status == B_OK && hasConditions)
			status = archive.FindString(kFieldCondition, i, &condition);
		if (status != B_OK)
			return status;
		breakpoint.project = projectFile;
		breakpoint.line = line;
		breakpoint.condition = condition;
		fTable.Add(breakpoint);
	}
	return B_OK;
}


status_t
BreakpointStore::Save(BMessage& archive) const
{
	archive.MakeEmpty();
	for (const HiLo::SourceBreakpoint& breakpoint : fTable.Stored()) {
		status_t status = archive.AddString(kFieldProject,
			breakpoint.project.c_str());
		if (status == B_OK)
			status = archive.AddString(kFieldPath, breakpoint.path.c_str());
		if (status == B_OK)
			status = archive.AddInt32(kFieldLine, breakpoint.line);
		if (status == B_OK) {
			status = archive.AddString(kFieldCondition,
				breakpoint.condition.c_str());
		}
		if (status != B_OK)
			return status;
	}
	return B_OK;
}
