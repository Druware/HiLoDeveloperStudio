/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ProcessRunner.h"

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>


// POSIX: the environment of the process. Declared by Haiku's <stdlib.h>
// but not by macOS's headers, so declared here, with the C linkage of the
// libraries' own declarations.
extern "C" char** environ;


namespace HiLo {


// The child's environment: the inherited one with the variables applied in
// order, each replacing any entry of the same name or else appended.
static std::vector<std::string>
ChildEnvironment(const std::vector<EnvironmentVariable>& variables)
{
	std::vector<std::string> entries;
	for (char** entry = environ; entry != nullptr && *entry != nullptr;
			entry++) {
		entries.push_back(*entry);
	}

	for (const EnvironmentVariable& variable : variables) {
		const std::string prefix = variable.name + "=";
		const std::string assignment = prefix + variable.value;
		bool replaced = false;
		for (std::string& entry : entries) {
			if (entry.compare(0, prefix.size(), prefix) == 0) {
				entry = assignment;
				replaced = true;
			}
		}
		if (!replaced)
			entries.push_back(assignment);
	}
	return entries;
}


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
	size_t length = AppendText(message, 0, sizeof(message), "HiLo: ");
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
	fReadFd(-1),
	fErrorFd(-1),
	fStdinFd(-1)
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
ProcessRunner::Start(const Command& command, std::string& error,
	bool openStdin, bool separateStderr)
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

	// Without variables of its own the child inherits the environment
	// as it is.
	std::vector<std::string> environment;
	std::vector<char*> envp;
	if (!command.environment.empty()) {
		environment = ChildEnvironment(command.environment);
		for (const std::string& entry : environment)
			envp.push_back(const_cast<char*>(entry.c_str()));
		envp.push_back(nullptr);
	}

	// A mistyped working directory fails here, with the reason, rather
	// than as the child's exit status. The child still reports a chdir()
	// that fails after all.
	if (workingDirectory != nullptr) {
		struct stat status;
		int reason = 0;
		if (stat(workingDirectory, &status) != 0)
			reason = errno;
		else if (!S_ISDIR(status.st_mode))
			reason = ENOTDIR;
		if (reason != 0) {
			error = "cannot change to directory '" + command.workingDirectory
				+ "': " + strerror(reason);
			return false;
		}
	}

	int fds[2];
	if (pipe(fds) != 0) {
		error = std::string("cannot create a pipe: ") + strerror(errno);
		return false;
	}
	fcntl(fds[0], F_SETFD, FD_CLOEXEC);

	int stdinFds[2] = { -1, -1 };
	if (openStdin) {
		if (pipe(stdinFds) != 0) {
			error = std::string("cannot create a pipe: ") + strerror(errno);
			close(fds[0]);
			close(fds[1]);
			return false;
		}
		fcntl(stdinFds[1], F_SETFD, FD_CLOEXEC);
	}

	int errorFds[2] = { -1, -1 };
	if (separateStderr) {
		if (pipe(errorFds) != 0) {
			error = std::string("cannot create a pipe: ") + strerror(errno);
			close(fds[0]);
			close(fds[1]);
			if (openStdin) {
				close(stdinFds[0]);
				close(stdinFds[1]);
			}
			return false;
		}
		fcntl(errorFds[0], F_SETFD, FD_CLOEXEC);
	}

	pid_t pid = fork();
	if (pid < 0) {
		error = std::string("cannot start a process: ") + strerror(errno);
		close(fds[0]);
		close(fds[1]);
		if (openStdin) {
			close(stdinFds[0]);
			close(stdinFds[1]);
		}
		if (separateStderr) {
			close(errorFds[0]);
			close(errorFds[1]);
		}
		return false;
	}

	if (pid == 0) {
		// Own process group, so that Kill() also reaches grandchildren
		// such as the compilers started by make.
		setpgid(0, 0);

		// A child inherits the parent's ignored signals and signal mask.
		// Started in the background by a non-interactive shell, the IDE
		// ignores SIGINT, and so would every child: Interrupt() and
		// Debug > Pause would do nothing. Restore the defaults, using only
		// async-signal-safe calls, since the parent may be multithreaded.
		const int kResetSignals[]
			= { SIGINT, SIGQUIT, SIGTERM, SIGHUP, SIGPIPE };
		for (int resetSignal : kResetSignals)
			signal(resetSignal, SIG_DFL);
		sigset_t noSignals;
		sigemptyset(&noSignals);
		sigprocmask(SIG_SETMASK, &noSignals, nullptr);

		close(fds[0]);
		dup2(fds[1], STDOUT_FILENO);
		if (separateStderr) {
			close(errorFds[0]);
			dup2(errorFds[1], STDERR_FILENO);
			if (errorFds[1] > STDERR_FILENO)
				close(errorFds[1]);
		} else
			dup2(fds[1], STDERR_FILENO);
		if (fds[1] > STDERR_FILENO)
			close(fds[1]);

		int input = openStdin ? stdinFds[0] : open("/dev/null", O_RDONLY);
		if (openStdin)
			close(stdinFds[1]);
		if (input >= 0) {
			dup2(input, STDIN_FILENO);
			if (input != STDIN_FILENO)
				close(input);
		}

		if (workingDirectory != nullptr && chdir(workingDirectory) != 0)
			ExitChild("cannot change to directory", workingDirectory);

		// Only a pointer is assigned here: the block was built before
		// fork(). execvp() gives the program this environment and looks
		// the program up on its PATH, as a shell does for "NAME=value
		// program". (macOS has no execvpe(), so the host tests could not
		// cover it.)
		if (!envp.empty())
			environ = envp.data();

		execvp(argv[0], argv.data());
		ExitChild("cannot execute", argv[0]);
	}

	// The child calls setpgid() too; whichever runs first wins, and this
	// call fails harmlessly once the child has called exec.
	setpgid(pid, pid);
	close(fds[1]);
	fReadFd = fds[0];
	if (separateStderr) {
		close(errorFds[1]);
		fErrorFd = errorFds[0];
	}
	if (openStdin) {
		close(stdinFds[0]);
		std::lock_guard<std::mutex> lock(fStdinLock);
		fStdinFd = stdinFds[1];
	}
	fPid = pid;
	return true;
}


// Appends data to pending and calls onLine for each complete line in it,
// without its '\n', leaving the incomplete rest in pending.
static void
SplitLines(std::string& pending, const char* data, size_t length,
	const std::function<void(const std::string& line)>& onLine)
{
	pending.append(data, length);
	size_t start = 0;
	size_t newline;
	while ((newline = pending.find('\n', start)) != std::string::npos) {
		onLine(pending.substr(start, newline - start));
		start = newline + 1;
	}
	pending.erase(0, start);
}


int
ProcessRunner::Wait(
	const std::function<void(const std::string& line)>& onLine)
{
	std::string pending;
	int status = WaitData([&pending, &onLine](const char* data,
			size_t length) {
		SplitLines(pending, data, length, onLine);
	}, onLine);
	if (!pending.empty())
		onLine(pending);
	return status;
}


int
ProcessRunner::WaitData(
	const std::function<void(const char* data, size_t length)>& onOutput,
	const std::function<void(const std::string& line)>& onErrorLine)
{
	if (fPid <= 0)
		return -1;

	std::string pendingError;
	char buffer[4096];
	bool outputOpen = true;
	bool errorOpen = fErrorFd >= 0;
	while (outputOpen || errorOpen) {
		struct pollfd fds[2];
		nfds_t count = 0;
		if (outputOpen) {
			fds[count].fd = fReadFd;
			fds[count].events = POLLIN;
			fds[count].revents = 0;
			count++;
		}
		if (errorOpen) {
			fds[count].fd = fErrorFd;
			fds[count].events = POLLIN;
			fds[count].revents = 0;
			count++;
		}
		if (poll(fds, count, -1) < 0) {
			if (errno == EINTR)
				continue;
			break;
		}

		for (nfds_t index = 0; index < count; index++) {
			if (fds[index].revents == 0)
				continue;
			ssize_t bytesRead = read(fds[index].fd, buffer, sizeof(buffer));
			if (bytesRead < 0 && errno == EINTR)
				continue;

			bool isOutput = fds[index].fd == fReadFd;
			if (bytesRead <= 0) {
				if (isOutput)
					outputOpen = false;
				else
					errorOpen = false;
			} else if (isOutput)
				onOutput(buffer, bytesRead);
			else
				SplitLines(pendingError, buffer, bytesRead, onErrorLine);
		}
	}
	if (!pendingError.empty())
		onErrorLine(pendingError);

	close(fReadFd);
	fReadFd = -1;
	if (fErrorFd >= 0) {
		close(fErrorFd);
		fErrorFd = -1;
	}
	CloseStdin();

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


void
ProcessRunner::Interrupt()
{
	_Signal(SIGINT);
}


void
ProcessRunner::InterruptChild(pid_t pid)
{
	if (fPid > 0 && pid > 0)
		kill(pid, SIGINT);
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


bool
ProcessRunner::WriteLine(const std::string& line)
{
	return Write(line + "\n");
}


bool
ProcessRunner::Write(const std::string& data)
{
	std::lock_guard<std::mutex> lock(fStdinLock);
	if (fStdinFd < 0)
		return false;

	// A child that closed its stdin would raise SIGPIPE, which terminates
	// the IDE by default: block it in this thread and discard it.
	sigset_t pipeSignal;
	sigset_t previousMask;
	sigemptyset(&pipeSignal);
	sigaddset(&pipeSignal, SIGPIPE);
	pthread_sigmask(SIG_BLOCK, &pipeSignal, &previousMask);

	size_t written = 0;
	bool failed = false;
	while (written < data.size()) {
		ssize_t result = write(fStdinFd, data.data() + written,
			data.size() - written);
		if (result < 0 && errno == EINTR)
			continue;
		if (result < 0) {
			failed = true;
			break;
		}
		written += result;
	}

	if (failed && errno == EPIPE) {
		sigset_t pending;
		sigpending(&pending);
		if (sigismember(&pending, SIGPIPE)) {
			int received;
			sigwait(&pipeSignal, &received);
		}
	}
	pthread_sigmask(SIG_SETMASK, &previousMask, nullptr);
	return !failed;
}


void
ProcessRunner::CloseStdin()
{
	std::lock_guard<std::mutex> lock(fStdinLock);
	if (fStdinFd >= 0) {
		close(fStdinFd);
		fStdinFd = -1;
	}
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


} // namespace HiLo
