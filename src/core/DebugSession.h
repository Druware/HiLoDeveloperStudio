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
	// As gdb reports it ("cond"); empty without one.
	std::string		condition;
};


struct StackFrame {
	int32_t			level = 0;
	std::string		function;
	std::string		file;
	int32_t			line = 0;
	std::string		address;
};


struct DebugThread {
	// gdb's thread number, as SelectThreadCommand() takes it.
	std::string		id;
	// "team 123 (App) thread 125 (worker)" on Haiku.
	std::string		targetId;
	std::string		name;
	// "stopped" or "running".
	std::string		state;
	// Its innermost frame.
	StackFrame		frame;
	// The thread whose frames, locals and registers gdb shows.
	bool			current = false;
};


struct Register {
	std::string		name;
	// In hexadecimal; a vector register's value is gdb's text of its parts.
	std::string		value;
	// The value differs from the one of the previous Registers event.
	bool			changed = false;
};


struct MemoryBlock {
	// The address expression as it was asked for.
	std::string		expression;
	// The address of bytes[0].
	uint64_t		address = 0;
	std::vector<uint8_t> bytes;
	// gdb's message when the memory could not be read; bytes is empty then.
	std::string		error;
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
		Watches,
		Threads,
		ThreadSelected,
		Registers,
		Memory,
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
	// StoppedAt; ThreadSelected: the selected thread's innermost frame.
	StackFrame		frame;
	// Threads.
	std::vector<DebugThread> threads;
	// Registers: those of the selected frame that have a name.
	std::vector<Register> registers;
	// Memory.
	MemoryBlock		memory;
	// Frames.
	std::vector<StackFrame> frames;
	// Variables: the rows of the Variables pane; Watches: those of the
	// Watches pane, a root row for each watch expression in order.
	std::vector<Variable> variables;
	// BreakpointSet and BreakpointDeleted.
	Breakpoint		breakpoint;
	// Console, TargetOutput and Error; StoppedAt and Exited: the signal
	// name, when a signal stopped or ended the program; Command: an MI
	// command to send to gdb; ThreadSelected: the thread's id.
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
// A frame of another thread counts as another frame.
//
// Watch expressions (SetWatches()) get variable objects of their own, in
// a second tree that follows the same frames: made with the locals, updated
// by the same -var-update, expanded the same way. A watch that gdb cannot
// evaluate is a row marked as failed (Variable::failed), without an Error
// event, and is tried again at the next stop. Watches is sent with
// Variables while there are watch expressions, or rows of them to clear.
//
// The replies to ThreadsCommand(), RegisterCommands() and
// SelectThreadCommand() are recognised by their contents and reported as
// Threads, Registers and ThreadSelected; a register is marked as changed
// when its value differs from the previous Registers event's. The reply to
// ReadMemoryCommand() is matched by its token, so that a failed read is
// reported as Memory with gdb's message rather than as Error.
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
									// Sent once after launch: MI
									// asynchronous mode and confirmation
									// off.
	static	std::string			BreakInsertCommand(const std::string& file,
									int32_t line,
									const std::string& condition = "");
									// -break-insert at the 1-based line
									// of file, quoted as MI needs it,
									// with -c and the condition unless it
									// is empty.
	static	std::string			BreakConditionCommand(int32_t number,
									const std::string& condition);
									// -break-condition of gdb's breakpoint
									// number; an empty condition removes
									// it.
	static	std::string			BreakDeleteCommand(int32_t number);
									// -break-delete of gdb's breakpoint
									// number (Breakpoint::number).
	static	const char*			RunCommand();
									// -exec-run: starts the program.
	static	const char*			ContinueCommand();
									// -exec-continue.
	static	const char*			StepOverCommand();
									// -exec-next.
	static	const char*			StepIntoCommand();
									// -exec-step.
	static	const char*			StepOutCommand();
									// -exec-finish.
	static	const char*			InterruptCommand();
									// -exec-interrupt, which does not work
									// with MI asynchronous mode off; send
									// SIGINT instead.
	static	const char*			FramesCommand();
									// -stack-list-frames; reported as
									// Frames.
	static	const char*			VariablesCommand();
									// The selected frame's locals; reported
									// as Variables once their variable
									// objects are made.
	static	std::string			SelectFrameCommand(int32_t level);
									// -stack-select-frame; call
									// SelectFrame() with the same level.
	static	const char*			ThreadsCommand();
									// -thread-info; reported as Threads.
	static	std::string			SelectThreadCommand(const std::string& id);
									// -thread-select of DebugThread::id;
									// reported as ThreadSelected.
	static	const char*			ExitCommand();
									// -gdb-exit: ends gdb and the program.

			// The register names while they are not known yet, then the
			// values of the selected frame's registers in hexadecimal.
			std::vector<std::string> RegisterCommands() const;
			// count bytes from the address that expression gives, such as
			// "&buffer" or "$sp"; a later read replaces an unanswered one.
			std::string			ReadMemoryCommand(const std::string& expression,
									int32_t count);

			// Parses one line of gdb's output and returns what it changed;
			// Command events among them are to be sent to gdb.
			std::vector<DebugEvent> HandleLine(const std::string& line);

			// The user expanded or collapsed the row of that variable
			// object, a local's or a watch's: the commands to send to gdb,
			// none when nothing is to be fetched. Variables and Watches follow
			// when the members arrived.
			std::vector<std::string> ExpandVariable(const std::string& object,
									bool expanded);
			// The user asked for the next children of the object, from its
			// more row (Variable::more), a local's or a watch's: the
			// command to send, none while they are being fetched. Variables
			// and Watches follow when they arrived.
			std::vector<std::string> ShowMoreChildren(
									const std::string& object);
			// Replaces the watch expressions. While the program is stopped
			// and the locals of the frame are known, the commands to make
			// and delete their objects are returned, and Watches follows;
			// when there are none, Watches() has the new rows at once.
			// Otherwise they apply from the next stop.
			std::vector<std::string> SetWatches(
									const std::vector<std::string>&
										expressions);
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
			// The rows of the last Watches event.
			const std::vector<Variable>& Watches() const;
			const std::vector<DebugThread>& Threads() const;
			// From the last stop, thread list or thread selection; empty
			// until gdb named one.
			const std::string&	CurrentThreadId() const;
			const std::vector<Register>& Registers() const;
			const MemoryBlock&	Memory() const;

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
			void				_HandleThreads(const MiValue& results,
									std::vector<DebugEvent>& events);
			void				_HandleRegisterValues(const MiValue& list,
									std::vector<DebugEvent>& events);
			void				_HandleMemory(const MiRecord& record,
									std::vector<DebugEvent>& events);

			struct VarRequest {
				enum class Kind {
					Create,
					List,
					Update,
					Delete
				};

				Kind			kind = Kind::Delete;
				// For the watch tree rather than the locals'.
				bool			watch = false;
				// Create: the tree's id of the root.
				int32_t			root = 0;
				// List: the object whose children are listed, and the index
				// of the first one.
				std::string		object;
				int32_t			from = 0;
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
									std::vector<DebugEvent>& events,
									bool watch = false);
			std::vector<Variable> _WatchLocals() const;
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
			std::vector<std::string> fWatchExpressions;
			VariableTree		fWatchTree;
			std::vector<Variable> fWatches;
			// The requests gdb has not answered yet, by token.
			std::map<std::string, VarRequest> fPending;
			int32_t				fNextToken;
			int32_t				fSelectedLevel;
			std::vector<DebugThread> fThreads;
			std::string			fCurrentThreadId;
			// By register number; empty for numbers without a register.
			std::vector<std::string> fRegisterNames;
			std::vector<Register> fRegisters;
			MemoryBlock			fMemory;
			// The token and expression of the unanswered memory read.
			std::string			fMemoryToken;
			std::string			fMemoryExpression;
};


// The rows of a hex dump of the block: the address in 16 hexadecimal
// digits, bytesPerLine bytes as hexadecimal pairs with an extra space after
// every eighth, and the same bytes as text, '.' for those that are not
// printable ASCII. The last row is padded so that its text lines up.
std::vector<std::string> MemoryDumpLines(const MemoryBlock& block,
					size_t bytesPerLine = 16);


} // namespace HiLo


#endif // DEBUG_SESSION_H
