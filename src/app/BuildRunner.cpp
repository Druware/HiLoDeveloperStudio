/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "BuildRunner.h"

#include <Catalog.h>
#include <Message.h>
#include <string.h>

#include "Messages.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "BuildRunner"


// Sends time out regularly so that a full target port cannot block the
// thread forever while the destructor waits for it.
static const bigtime_t kSendTimeout = 100000;
static const bigtime_t kStopGracePeriod = 3000000;
static const bigtime_t kStopPollInterval = 50000;


BuildRunner::BuildRunner(BMessenger target)
	:
	fTarget(target),
	fThread(-1),
	fFinishedWhat(0),
	fOutputWhat(kMsgBuildOutput),
	fFinished(true),
	fQuitting(false)
{
}


BuildRunner::~BuildRunner()
{
	fQuitting = true;
	Stop();
	if (fThread < 0)
		return;

	// A child that ignores SIGTERM must not keep the application from
	// quitting.
	for (bigtime_t waited = 0; !fFinished && waited < kStopGracePeriod;
			waited += kStopPollInterval) {
		snooze(kStopPollInterval);
	}
	if (!fFinished)
		KillHard();

	status_t result;
	wait_for_thread(fThread, &result);
}


status_t
BuildRunner::Start(const HiLo::Command& command, uint32 finishedWhat,
	std::string& error, bool openStdin, uint32 outputWhat)
{
	if (IsRunning()) {
		error = B_TRANSLATE("a process is already running");
		return B_BUSY;
	}

	// The previous thread has sent its finished message and is exiting.
	if (fThread >= 0) {
		status_t result;
		wait_for_thread(fThread, &result);
		fThread = -1;
	}

	if (!fProcess.Start(command, error, openStdin))
		return B_ERROR;

	fFinishedWhat = finishedWhat;
	fOutputWhat = outputWhat;
	fFinished = false;
	fThread = spawn_thread(&_ThreadEntry, "build runner", B_NORMAL_PRIORITY,
		this);
	status_t status = fThread >= 0 ? resume_thread(fThread) : fThread;
	if (status != B_OK) {
		if (fThread >= 0)
			kill_thread(fThread);
		fThread = -1;
		fProcess.Kill();
		fProcess.Wait([](const std::string&) {});
		fFinished = true;
		error = B_TRANSLATE("cannot start the build thread: %error%");
		const std::string::size_type at = error.find("%error%");
		if (at != std::string::npos)
			error.replace(at, strlen("%error%"), strerror(status));
		return status;
	}
	return B_OK;
}


void
BuildRunner::Stop()
{
	fProcess.Kill();
}


bool
BuildRunner::WriteLine(const char* line)
{
	return fProcess.WriteLine(line);
}


void
BuildRunner::Interrupt()
{
	fProcess.Interrupt();
}


void
BuildRunner::InterruptChild(pid_t pid)
{
	fProcess.InterruptChild(pid);
}


void
BuildRunner::KillHard()
{
	fProcess.KillHard();
}


bool
BuildRunner::IsRunning() const
{
	return !fFinished;
}


/*static*/ status_t
BuildRunner::_ThreadEntry(void* data)
{
	static_cast<BuildRunner*>(data)->_Run();
	return B_OK;
}


void
BuildRunner::_Run()
{
	int exitCode = fProcess.Wait([this](const std::string& line) {
		BMessage message(fOutputWhat);
		if (message.AddString("line", line.c_str()) == B_OK)
			_Send(&message);
	});

	BMessage finished(fFinishedWhat);
	finished.AddInt32("exit_code", exitCode);
	fFinished = true;
	_Send(&finished);
}


void
BuildRunner::_Send(BMessage* message)
{
	while (!fQuitting) {
		status_t status = fTarget.SendMessage(message, (BHandler*)NULL,
			kSendTimeout);
		if (status != B_TIMED_OUT && status != B_WOULD_BLOCK)
			return;
	}
}
