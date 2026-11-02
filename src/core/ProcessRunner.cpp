/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ProcessRunner.h"

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>


namespace HaikuCode {


static size_t
AppendText(char* buffer, size_t length, size_t size, const char* text)
{
	while (*text != '\0' && length + 1 < size)
		buffer[length++] = *text++;
	buffer[length] = '\0';
	return length;
}


// Called in the child after fork(): reports the failure through the pipe and
// exits without running any parent cleanup code.
[[noreturn]] static void
ExitChild(const char* action, const char* subject)
{
	const char* reason = strerror(errno);
	char message[1024];
	size_t length = AppendText(message, 0, sizeof(message), "HaikuCode: ");
	length = AppendText(message, length, sizeof(message), action);
	length = AppendText(message, length, sizeof(message), " '");
	length = AppendText(message, length, sizeof(message), subject);
	length = AppendText(message, length, sizeof(message), "': ");
	length = AppendText(message, length, sizeof(message), reason);
	length = AppendText(message, length, sizeof(message), "\n");

	ssize_t written = write(STDERR_FILENO, message, length);
	(void)written;
	_exit(127);
}


ProcessRunner::ProcessRunner()
	:
	fPid(-1),
	fReadFd(-1)
{
}


ProcessRunner::~ProcessRunner()
{
	if (IsRunning()) {
		Kill();
		Wait([](const std::string&) {});
	}
}


bool
ProcessRunner::Start(const Command& command, std::string& error)
{
	if (IsRunning()) {
		error = "a process is already running";
		return false;
	}
	if (command.arguments.empty()) {
		error = "there is no command to run";
		return false;
	}

	// Everything the child needs is prepared before fork().
	std::vector<char*> argv;
	for (const std::string& argument : command.arguments)
		argv.push_back(const_cast<char*>(argument.c_str()));
	argv.push_back(nullptr);
	const char* workingDirectory = command.workingDirectory.empty()
		? nullptr : command.workingDirectory.c_str();

	int fds[2];
	if (pipe(fds) != 0) {
		error = std::string("cannot create a pipe: ") + strerror(errno);
		return false;
	}
	fcntl(fds[0], F_SETFD, FD_CLOEXEC);

	pid_t pid = fork();
	if (pid < 0) {
		error = std::string("cannot start a process: ") + strerror(errno);
		close(fds[0]);
		close(fds[1]);
		return false;
	}

	if (pid == 0) {
		// Own process group, so that Kill() also reaches grandchildren
		// such as the compilers started by make.
		setpgid(0, 0);
		close(fds[0]);
		dup2(fds[1], STDOUT_FILENO);
		dup2(fds[1], STDERR_FILENO);
		if (fds[1] > STDERR_FILENO)
			close(fds[1]);

		int devNull = open("/dev/null", O_RDONLY);
		if (devNull >= 0) {
			dup2(devNull, STDIN_FILENO);
			if (devNull != STDIN_FILENO)
				close(devNull);
		}

		if (workingDirectory != nullptr && chdir(workingDirectory) != 0)
			ExitChild("cannot change to directory", workingDirectory);

		execvp(argv[0], argv.data());
		ExitChild("cannot execute", argv[0]);
	}

	// The child calls setpgid() too; whichever runs first wins, and this
	// call fails harmlessly once the child has called exec.
	setpgid(pid, pid);
	close(fds[1]);
	fReadFd = fds[0];
	fPid = pid;
	return true;
}


int
ProcessRunner::Wait(
	const std::function<void(const std::string& line)>& onLine)
{
	if (fPid <= 0)
		return -1;

	std::string pending;
	char buffer[4096];
	while (true) {
		ssize_t bytesRead = read(fReadFd, buffer, sizeof(buffer));
		if (bytesRead < 0 && errno == EINTR)
			continue;
		if (bytesRead <= 0)
			break;

		pending.append(buffer, bytesRead);
		size_t start = 0;
		size_t newline;
		while ((newline = pending.find('\n', start)) != std::string::npos) {
			onLine(pending.substr(start, newline - start));
			start = newline + 1;
		}
		pending.erase(0, start);
	}
	if (!pending.empty())
		onLine(pending);

	close(fReadFd);
	fReadFd = -1;

	int status;
	pid_t result;
	do {
		result = waitpid(fPid, &status, 0);
	} while (result < 0 && errno == EINTR);
	fPid = -1;

	if (result < 0)
		return -1;
	if (WIFEXITED(status))
		return WEXITSTATUS(status);
	if (WIFSIGNALED(status))
		return 128 + WTERMSIG(status);
	return -1;
}


void
ProcessRunner::Kill()
{
	_Signal(SIGTERM);
}


void
ProcessRunner::KillHard()
{
	_Signal(SIGKILL);
}


bool
ProcessRunner::IsRunning() const
{
	return fPid > 0;
}


pid_t
ProcessRunner::Pid() const
{
	return fPid;
}


void
ProcessRunner::_Signal(int signal)
{
	pid_t pid = fPid;
	if (pid <= 0)
		return;

	if (kill(-pid, signal) != 0)
		kill(pid, signal);
}


} // namespace HaikuCode
