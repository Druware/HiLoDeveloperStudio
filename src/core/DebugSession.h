/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef DEBUG_SESSION_H
#define DEBUG_SESSION_H


#include <cstdint>
#include <string>
#include <vector>

#include "BuildPlanner.h"


namespace HaikuCode {


struct MiRecord;


struct Breakpoint {
	std::string		file;
	int32_t			line = 0;
	// gdb's breakpoint number; 0 until gdb confirms the breakpoint.
	int32_t			number = 0;
};


struct StackFrame {
	int32_t			level = 0;
	std::string		function;
	std::string		file;
	int32_t			line = 0;
	std::string		address;
};


struct Variable {
	std::string		name;
	std::string		type;
	std::string		value;
};


enum class DebugState {
	Idle,
	Starting,
	Running,
	Stopped,
	Exited
};


struct DebugEvent {
	enum class Kind {
		StateChanged,
		StoppedAt,
		BreakpointSet,
		BreakpointDeleted,
		Frames,
		Variables,
		Console,
		TargetOutput,
		Error,
		Exited
	};

	Kind			kind;
	// StateChanged.
	DebugState		state = DebugState::Idle;
	// StoppedAt: breakpoint-hit, end-stepping-range, signal-received, ...
	std::string		reason;
	// StoppedAt.
	StackFrame		frame;
	// Frames.
	std::vector<StackFrame> frames;
	// Variables.
	std::vector<Variable> variables;
	// BreakpointSet and BreakpointDeleted.
	Breakpoint		breakpoint;
	// Console, TargetOutput and Error; StoppedAt and Exited: the signal
	// name, when a signal stopped or ended the program.
	std::string		text;
	// Exited: the program's exit code, or -1 when it was ended by a signal.
	int32_t			exitCode = 0;
};


// Turns the output of "gdb --interpreter=mi2" into DebugEvents and builds
// the MI commands to send to it.
//
// StateChanged is sent when the program starts running; StoppedAt and
// Exited announce the Stopped and Exited states. A program that exits is
// reported by a single Exited event (no StoppedAt).
//
// SetupCommands() turns MI asynchronous mode off, so that gdb does not read
// its stdin while the program runs and console input reaches the program.
// Commands sent while the program runs are therefore queued by gdb until it
// stops; -exec-interrupt does not work in this mode, so a running program is
// paused by sending SIGINT to gdb or to InferiorPid() instead, which gdb
// reports as a signal-received stop.
class DebugSession {
public:
								DebugSession();

	static	Command				LaunchCommand(const std::string& gdbPath,
									const std::string& product,
									const std::vector<std::string>&
										arguments,
									const std::string& workingDirectory);
	static	std::vector<std::string> SetupCommands();
	static	std::string			BreakInsertCommand(const std::string& file,
									int32_t line);
	static	std::string			BreakDeleteCommand(int32_t number);
	static	const char*			RunCommand();
	static	const char*			ContinueCommand();
	static	const char*			StepOverCommand();
	static	const char*			StepIntoCommand();
	static	const char*			StepOutCommand();
	static	const char*			InterruptCommand();
	static	const char*			FramesCommand();
	static	const char*			VariablesCommand();
	static	std::string			SelectFrameCommand(int32_t level);
	static	const char*			ExitCommand();

			std::vector<DebugEvent> HandleLine(const std::string& line);

			DebugState			State() const;
			// The program's process ID from "=thread-group-started", or 0
			// while it is unknown or after the program exited.
			int32_t				InferiorPid() const;
			const std::vector<Breakpoint>& Breakpoints() const;
			const std::vector<StackFrame>& Frames() const;
			const std::vector<Variable>& Variables() const;

private:
			void				_HandleResult(const MiRecord& record,
									std::vector<DebugEvent>& events);
			void				_HandleStopped(const MiRecord& record,
									std::vector<DebugEvent>& events);
			void				_HandleNotify(const MiRecord& record,
									std::vector<DebugEvent>& events);
			void				_SetRunning(std::vector<DebugEvent>& events);
			void				_SetExited(int32_t exitCode,
									const std::string& signal,
									std::vector<DebugEvent>& events);
			Breakpoint			_RecordBreakpoint(const MiRecord& record);

			DebugState			fState;
			bool				fExitReported;
			int32_t				fInferiorPid;
			std::vector<Breakpoint> fBreakpoints;
			std::vector<StackFrame> fFrames;
			std::vector<Variable> fVariables;
};


} // namespace HaikuCode


#endif // DEBUG_SESSION_H
