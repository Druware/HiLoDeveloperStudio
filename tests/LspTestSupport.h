/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef LSP_TEST_SUPPORT_H
#define LSP_TEST_SUPPORT_H


#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

#include "BuildPlanner.h"
#include "LanguageServerCatalog.h"
#include "TestUtilities.h"


namespace HiLoTest {


// python3 on the PATH, or python3.10 as on Haiku; empty when neither is.
inline std::string
PythonPath()
{
	const char* path = getenv("PATH");
	std::string directories = path != nullptr ? path : "";
	std::string python = HiLo::FindProgramOnPath("python3", directories);
	if (python.empty())
		python = HiLo::FindProgramOnPath("python3.10", directories);
	return python;
}


// tools/mock-lsp-server.py with the arguments, run in the checkout.
inline HiLo::Command
MockLspCommand(const std::string& python,
	const std::vector<std::string>& arguments = {})
{
	HiLo::Command command;
	command.workingDirectory = SourceDirectory();
	command.arguments = { python, "tools/mock-lsp-server.py" };
	command.arguments.insert(command.arguments.end(), arguments.begin(),
		arguments.end());
	return command;
}


// Lines that handlers on the client's threads add and the test thread
// waits for.
class EventLog {
public:
	void Add(const std::string& line)
	{
		std::lock_guard<std::mutex> lock(fLock);
		fLines.push_back(line);
		fCondition.notify_all();
	}

	// Waits until a line contains part; false after timeout.
	bool WaitFor(const std::string& part,
		std::chrono::milliseconds timeout = std::chrono::seconds(10))
	{
		std::unique_lock<std::mutex> lock(fLock);
		return fCondition.wait_for(lock, timeout, [this, &part] {
			for (const std::string& line : fLines) {
				if (Contains(line, part))
					return true;
			}
			return false;
		});
	}

	// Waits until there are at least count lines; false after timeout.
	bool WaitForCount(size_t count,
		std::chrono::milliseconds timeout = std::chrono::seconds(10))
	{
		std::unique_lock<std::mutex> lock(fLock);
		return fCondition.wait_for(lock, timeout,
			[this, count] { return fLines.size() >= count; });
	}

	// Waits until at least count lines contain part; false after timeout.
	bool WaitForOccurrences(const std::string& part, size_t count,
		std::chrono::milliseconds timeout = std::chrono::seconds(10))
	{
		std::unique_lock<std::mutex> lock(fLock);
		return fCondition.wait_for(lock, timeout, [this, &part, count] {
			size_t found = 0;
			for (const std::string& line : fLines) {
				if (Contains(line, part))
					found++;
			}
			return found >= count;
		});
	}

	std::vector<std::string> Lines() const
	{
		std::lock_guard<std::mutex> lock(fLock);
		return fLines;
	}

	// All lines, each followed by '\n', for failure messages.
	std::string Text() const
	{
		std::string text;
		for (const std::string& line : Lines())
			text += line + "\n";
		return text;
	}

	// The number of lines that contain part.
	size_t Count(const std::string& part) const
	{
		size_t count = 0;
		for (const std::string& line : Lines()) {
			if (Contains(line, part))
				count++;
		}
		return count;
	}

private:
	mutable std::mutex		fLock;
	std::condition_variable	fCondition;
	std::vector<std::string> fLines;
};


} // namespace HiLoTest


#endif // LSP_TEST_SUPPORT_H
