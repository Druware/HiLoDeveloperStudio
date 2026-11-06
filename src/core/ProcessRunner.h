/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef PROCESS_RUNNER_H
#define PROCESS_RUNNER_H


#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <sys/types.h>

#include "BuildPlanner.h"


namespace HiLo {


// Runs one child process with stdout and stderr merged into a single pipe.
// Its stdin is /dev/null unless Start() is asked to open a pipe for it.
// Wait() blocks, so it is usually called from a worker thread while
// WriteLine(), CloseStdin(), Kill() or KillHard() may be called from
// another thread.
class ProcessRunner {
public:
								ProcessRunner();
								~ProcessRunner();

								ProcessRunner(const ProcessRunner&) = delete;
			ProcessRunner&		operator=(const ProcessRunner&) = delete;

			// Starts command.arguments (the program is looked up on the
			// child's PATH) in command.workingDirectory, unless it is
			// empty, with command.environment applied on top of the
			// inherited environment. Fails without starting anything when
			// the working directory is not an existing directory.
			bool				Start(const Command& command,
									std::string& error,
									bool openStdin = false);
			// Calls onLine for each line of output, without its '\n' (the
			// last one also when it has none), until the child exits.
			// \return The exit code, 128 plus the signal number when a
			// signal ended the child, or -1 when nothing was started or
			// the status could not be read.
			int					Wait(const std::function<void(
									const std::string& line)>& onLine);

			// Kill() asks the child's process group to terminate (SIGTERM);
			// KillHard() forces it (SIGKILL) for a child that ignores
			// SIGTERM; Interrupt() sends SIGINT to the group, which pauses a
			// program run directly. All three fall back to signalling the
			// child alone when the group cannot be signalled, are safe to
			// call while Wait() blocks in another thread, and do nothing when
			// no process is running.
			void				Kill();
			void				KillHard();
			void				Interrupt();

			// Sends SIGINT to the single process pid, not the group. Under
			// gdb this pauses the inferior without signalling gdb, which is
			// in the same group; a group SIGINT would crash gdb. A no-op when
			// pid <= 0 or no process is running.
			void				InterruptChild(pid_t pid);

			// Writes line and a '\n' to the child's stdin, blocking until
			// all of it is written. Fails when Start() did not open stdin,
			// after CloseStdin(), or when the child no longer reads it (this
			// never raises SIGPIPE). Wait() closes stdin when the child
			// exits.
			bool				WriteLine(const std::string& line);
			// Closes the child's stdin, so that it reads end of file.
			void				CloseStdin();

			// From a successful Start() until Wait() returns.
			bool				IsRunning() const;
			// The child's process ID, which also names its process group;
			// -1 or 0 while none runs.
			pid_t				Pid() const;

private:
			void				_Signal(int signal);

			std::atomic<pid_t>	fPid;
			int					fReadFd;
			std::mutex			fStdinLock;
			int					fStdinFd;
};


} // namespace HiLo


#endif // PROCESS_RUNNER_H
