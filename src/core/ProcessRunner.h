/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef PROCESS_RUNNER_H
#define PROCESS_RUNNER_H


#include <atomic>
#include <functional>
#include <string>
#include <sys/types.h>

#include "BuildPlanner.h"


namespace HaikuCode {


// Runs one child process with stdout and stderr merged into a single pipe.
// Wait() blocks, so it is usually called from a worker thread while Kill()
// or KillHard() may be called from another thread.
class ProcessRunner {
public:
								ProcessRunner();
								~ProcessRunner();

								ProcessRunner(const ProcessRunner&) = delete;
			ProcessRunner&		operator=(const ProcessRunner&) = delete;

			bool				Start(const Command& command,
									std::string& error);
			int					Wait(const std::function<void(
									const std::string& line)>& onLine);

			// Kill() asks the child's process group to terminate (SIGTERM);
			// KillHard() forces it (SIGKILL) for a child that ignores
			// SIGTERM. Both fall back to signalling the child alone when the
			// group cannot be signalled, are safe to call while Wait() blocks
			// in another thread, and do nothing when no process is running.
			void				Kill();
			void				KillHard();

			bool				IsRunning() const;
			pid_t				Pid() const;

private:
			void				_Signal(int signal);

			std::atomic<pid_t>	fPid;
			int					fReadFd;
};


} // namespace HaikuCode


#endif // PROCESS_RUNNER_H
