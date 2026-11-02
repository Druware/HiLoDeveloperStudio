/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "BreakpointStore.h"

#include <Message.h>


static const char* const kFieldPath = "path";
static const char* const kFieldLine = "line";


bool
BreakpointStore::Toggle(const char* path, int32 line)
{
	std::set<int32>& lines = fLines[path];
	if (lines.erase(line) == 0) {
		lines.insert(line);
		return true;
	}
	if (lines.empty())
		fLines.erase(path);
	return false;
}


void
BreakpointStore::Set(const char* path, int32 line)
{
	fLines[path].insert(line);
}


void
BreakpointStore::Remove(const char* path, int32 line)
{
	std::map<std::string, std::set<int32> >::iterator found
		= fLines.find(path);
	if (found == fLines.end())
		return;

	found->second.erase(line);
	if (found->second.empty())
		fLines.erase(found);
}


void
BreakpointStore::SetLines(const char* path, const std::set<int32>& lines)
{
	if (lines.empty())
		fLines.erase(path);
	else
		fLines[path] = lines;
}


std::set<int32>
BreakpointStore::LinesFor(const char* path) const
{
	std::map<std::string, std::set<int32> >::const_iterator found
		= fLines.find(path);
	return found != fLines.end() ? found->second : std::set<int32>();
}


std::vector<BreakpointStore::Breakpoint>
BreakpointStore::All() const
{
	std::vector<Breakpoint> breakpoints;
	for (const auto& [path, lines] : fLines) {
		for (int32 line : lines) {
			Breakpoint breakpoint;
			breakpoint.path = path.c_str();
			breakpoint.line = line;
			breakpoints.push_back(breakpoint);
		}
	}
	return breakpoints;
}


void
BreakpointStore::Clear()
{
	fLines.clear();
}


status_t
BreakpointStore::Load(const BMessage& archive)
{
	fLines.clear();

	const char* path;
	int32 line;
	for (int32 i = 0; archive.FindString(kFieldPath, i, &path) == B_OK; i++) {
		status_t status = archive.FindInt32(kFieldLine, i, &line);
		if (status != B_OK)
			return status;
		if (line > 0)
			fLines[path].insert(line);
	}
	return B_OK;
}


status_t
BreakpointStore::Save(BMessage& archive) const
{
	archive.MakeEmpty();
	for (const Breakpoint& breakpoint : All()) {
		status_t status = archive.AddString(kFieldPath, breakpoint.path);
		if (status == B_OK)
			status = archive.AddInt32(kFieldLine, breakpoint.line);
		if (status != B_OK)
			return status;
	}
	return B_OK;
}
