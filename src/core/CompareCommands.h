/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef COMPARE_COMMANDS_H
#define COMPARE_COMMANDS_H


#include <string>
#include <vector>


namespace HiLo {


// The commands of the PatchWork comparison (src/plugins/patchwork) and of
// File > Apply Patch, run with PatchWork's RunProcess(): without a shell,
// with stdout and stderr kept apart and byte for byte.


// Runs arguments (the program looked up on PATH) in the current directory.
// \return As RunProcess(): the exit code, 127 when the program could not
//	be run, -1 when it could not be started or waited for.
int				RunArguments(const std::vector<std::string>& arguments,
					std::string& out, std::string& err);

// {"diff", "-u", "--label", leftLabel, "--label", rightLabel, "--", left,
// right}, PatchWork's Save Patch with the file names in the patch's
// headers given; without the --label pairs when both labels are empty, as
// PatchWork has it. diff exits with 1 when the files differ.
std::vector<std::string> DiffPatchArguments(const std::string& left,
					const std::string& right, const std::string& leftLabel,
					const std::string& rightLabel);

// The labels git gives a file's patch, "a/" and "b/" before its path
// relative to the repository root, so that the patch of a comparison with
// HEAD applies with "patch -p1" or "git apply" at the root.
std::string		GitPatchLabel(const std::string& path, bool left);

// {"patch", "-N", target, patch}, PatchWork's Apply Patch: -N makes patch
// refuse a patch already applied instead of offering to reverse it.
std::vector<std::string> ApplyPatchArguments(const std::string& target,
					const std::string& patch);

// Writes the bytes of a file as HEAD has them to a temporary file, as
// <tempDirectory>/hilo-compare-XXXXXX/<name>@HEAD in a directory made for
// it alone. path is relative to the repository root, as the Source Control
// navigator lists it; git runs as GitShowHeadCommand() has it.
// \return The temporary file's path, or an empty string with error set
//	(git's message when it failed, such as for a path not in HEAD).
std::string		WriteGitHeadFile(const std::string& root,
					const std::string& path,
					const std::string& tempDirectory, std::string& error);

// Removes a file WriteGitHeadFile() made and its directory.
void			RemoveGitHeadFile(const std::string& file);


} // namespace HiLo


#endif // COMPARE_COMMANDS_H
