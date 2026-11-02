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
#include "ProcessRunner.h"


// Runs one HaikuCode::Command at a time on a thread of its own. The thread
// only talks to the target through the messenger: kMsgBuildOutput (string
// "line") for every output line, then the finished message given to Start()
// with int32 "exit_code".
class BuildRunner {
public:
								BuildRunner(BMessenger target);
								~BuildRunner();

			status_t			Start(const HaikuCode::Command& command,
									uint32 finishedWhat, std::string& error);
			void				Stop();
									// SIGTERM to the process group.
			void				KillHard();
									// SIGKILL to the process group.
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
			std::atomic<bool>	fFinished;
			std::atomic<bool>	fQuitting;
};


#endif	// BUILD_RUNNER_H
