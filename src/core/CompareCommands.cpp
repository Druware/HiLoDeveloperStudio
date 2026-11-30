/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "CompareCommands.h"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unistd.h>

#include "GitChanges.h"
#include "RunProcess.h"


namespace HiLo {


int
RunArguments(const std::vector<std::string>& arguments, std::string& out,
	std::string& err)
{
	std::vector<const char*> argv;
	for (const std::string& argument : arguments)
		argv.push_back(argument.c_str());
	argv.push_back(NULL);
	return RunProcess(argv.data(), out, err);
}


std::vector<std::string>
DiffPatchArguments(const std::string& left, const std::string& right,
	const std::string& leftLabel, const std::string& rightLabel)
{
	std::vector<std::string> arguments = {"diff", "-u"};
	if (!leftLabel.empty() || !rightLabel.empty()) {
		arguments.insert(arguments.end(),
			{"--label", leftLabel, "--label", rightLabel});
	}
	arguments.insert(arguments.end(), {"--", left, right});
	return arguments;
}


std::string
GitPatchLabel(const std::string& path, bool left)
{
	return (left ? "a/" : "b/") + path;
}


std::vector<std::string>
ApplyPatchArguments(const std::string& target, const std::string& patch)
{
	return {"patch", "-N", target, patch};
}


std::string
WriteGitHeadFile(const std::string& root, const std::string& path,
	const std::string& tempDirectory, std::string& error)
{
	// RunProcess() rather than ProcessRunner, whose output comes in lines
	// with stderr merged, which would lose a missing final newline. It does
	// not change directories, so git is given the root with -C.
	const Command show = GitShowHeadCommand(root, path);
	std::vector<std::string> arguments = show.arguments;
	arguments.insert(arguments.begin() + 1, {"-C", show.workingDirectory});

	std::string out;
	std::string err;
	const int status = RunArguments(arguments, out, err);
	if (status != 0) {
		error = err.empty() ? "git exited with code " + std::to_string(status)
			: err.substr(0, err.find_last_not_of("\n") + 1);
		return std::string();
	}

	std::string directory = tempDirectory + "/hilo-compare-XXXXXX";
	if (mkdtemp(&directory[0]) == NULL) {
		error = strerror(errno);
		return std::string();
	}

	const size_t slash = path.rfind('/');
	const std::string file = directory + "/"
		+ (slash == std::string::npos ? path : path.substr(slash + 1))
		+ "@HEAD";
	FILE* stream = fopen(file.c_str(), "wb");
	bool written = stream != NULL
		&& fwrite(out.data(), 1, out.size(), stream) == out.size();
	if (stream != NULL && fclose(stream) != 0)
		written = false;
	if (!written) {
		error = strerror(errno);
		unlink(file.c_str());
		rmdir(directory.c_str());
		return std::string();
	}
	return file;
}


void
RemoveGitHeadFile(const std::string& file)
{
	unlink(file.c_str());
	const size_t slash = file.rfind('/');
	if (slash != std::string::npos)
		rmdir(file.substr(0, slash).c_str());
}


} // namespace HiLo
