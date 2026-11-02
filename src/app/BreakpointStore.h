/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef BREAKPOINT_STORE_H
#define BREAKPOINT_STORE_H


#include <String.h>
#include <SupportDefs.h>

#include <map>
#include <set>
#include <string>
#include <vector>


class BMessage;


// The breakpoints of all files: absolute path to 1-based line numbers.
class BreakpointStore {
public:
			struct Breakpoint {
				BString			path;
				int32			line;
			};

			bool				Toggle(const char* path, int32 line);
									// Returns whether the line now has a
									// breakpoint.
			void				Set(const char* path, int32 line);
			void				Remove(const char* path, int32 line);
			void				SetLines(const char* path,
									const std::set<int32>& lines);
			std::set<int32>		LinesFor(const char* path) const;
			std::vector<Breakpoint> All() const;
									// Sorted by path, then line.
			void				Clear();

			status_t			Load(const BMessage& archive);
			status_t			Save(BMessage& archive) const;
									// Repeated "path" strings and "line"
									// int32s, one pair per breakpoint.

private:
			std::map<std::string, std::set<int32> > fLines;
};


#endif	// BREAKPOINT_STORE_H
