/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef BUILD_RUNNER_H
#define BUILD_RUNNER_H


#include <Messenger.h>
#include <OS.h>

#include <atomic>
#include <string>

#include "BuildPlanner.h"
#include "Messages.h"
#include "ProcessRunner.h"


// Runs one HaikuCode::Command at a time on a thread of its own. The thread
// only talks to the target through the messenger: the output message given
// to Start() (string "line") for every output line, then the finished
// message with int32 "exit_code".
class BuildRunner {
public:
								BuildRunner(BMessenger target);
								~BuildRunner();

			status_t			Start(const HaikuCode::Command& command,
									uint32 finishedWhat, std::string& error,
									bool openStdin = false,
									uint32 outputWhat = kMsgBuildOutput);
			bool				WriteLine(const char* line);
									// To the process's stdin, if Start()
									// opened it.
			void				Stop();
									// SIGTERM to the process group.
			void				KillHard();
									// SIGKILL to the process group.
			void				Interrupt();
									// SIGINT to the process group.
			void				InterruptChild(pid_t pid);
									// SIGINT to one pid only.
			bool				IsRunning() const;

private:
								BuildRunner(const BuildRunner&);
			BuildRunner&		operator=(const BuildRunner&);

	static	status_t			_ThreadEntry(void* data);
			void				_Run();
			void				_Send(BMessage* message);

			BMessenger			fTarget;
			HaikuCode::ProcessRunner fProcess;
			thread_id			fThread;
			uint32				fFinishedWhat;
			uint32				fOutputWhat;
			std::atomic<bool>	fFinished;
			std::atomic<bool>	fQuitting;
};


#endif	// BUILD_RUNNER_H
