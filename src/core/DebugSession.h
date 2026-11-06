/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef DEBUG_SESSION_H
#define DEBUG_SESSION_H


#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "BuildPlanner.h"
#include "VariableTree.h"


namespace HiLo {


struct MiRecord;
struct MiValue;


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
		Command,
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
	// Variables: the rows of the Variables pane.
	std::vector<Variable> variables;
	// BreakpointSet and BreakpointDeleted.
	Breakpoint		breakpoint;
	// Console, TargetOutput and Error; StoppedAt and Exited: the signal
	// name, when a signal stopped or ended the program; Command: an MI
	// command to send to gdb.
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
//
// The locals that VariablesCommand() lists become gdb variable objects (see
// VariableTree), whose members are fetched when a row is expanded: the
// session asks for the MI commands it needs through Command events, with a
// token of its own, and sends Variables once gdb answered them all. A stop
// in the same frame updates the objects (-var-update), another frame
// deletes them and creates its own, and so does the end of the program.
class DebugSession {
public:
								DebugSession();

			// gdb on program (BuildPlanner::RunCommand() for
			// SchemeAction::Debug): "gdbPath --interpreter=mi2 -q --args"
			// followed by program's arguments, the product first, started
			// in program's working directory with program's environment.
			// The program inherits both from gdb, which needs no command
			// of its own for them and passes the values unquoted; gdb
			// itself runs with that environment too.
	static	Command				LaunchCommand(const std::string& gdbPath,
									const Command& program);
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

			// The user expanded or collapsed the row of that variable
			// object: the commands to send to gdb, none when nothing is to
			// be fetched. Variables follows when the members arrived.
			std::vector<std::string> ExpandVariable(const std::string& object,
									bool expanded);
			// The frame whose locals the next VariablesCommand() lists, as
			// sent with SelectFrameCommand(); a stop selects frame 0.
			void				SelectFrame(int32_t level);

			DebugState			State() const;
			// The program's process ID from "=thread-group-started", or 0
			// while it is unknown or after the program exited.
			int32_t				InferiorPid() const;
			const std::vector<Breakpoint>& Breakpoints() const;
			const std::vector<StackFrame>& Frames() const;
			// The rows of the last Variables event.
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

			struct VarRequest {
				enum class Kind {
					Create,
					List,
					Update,
					Delete
				};

				Kind			kind = Kind::Delete;
				// Create: the tree's id of the root.
				int32_t			root = 0;
				// List: the object whose children are listed.
				std::string		object;
			};

			void				_HandleLocals(const MiValue& list,
									std::vector<DebugEvent>& events);
			void				_HandleVarReply(const MiRecord& record,
									const VarRequest& request,
									std::vector<DebugEvent>& events);
			void				_Send(const std::string& command,
									const VarRequest& request,
									std::vector<DebugEvent>& events);
			void				_SendRequests(const VarRequests& requests,
									std::vector<DebugEvent>& events);
			void				_VariablesIfDone(
									std::vector<DebugEvent>& events);
			std::string			_FrameKey() const;

			DebugState			fState;
			bool				fExitReported;
			int32_t				fInferiorPid;
			std::vector<Breakpoint> fBreakpoints;
			std::vector<StackFrame> fFrames;
			std::vector<Variable> fVariables;
			VariableTree		fVariableTree;
			// The requests gdb has not answered yet, by token.
			std::map<std::string, VarRequest> fPending;
			int32_t				fNextToken;
			int32_t				fSelectedLevel;
};


} // namespace HiLo


#endif // DEBUG_SESSION_H
