/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "DebugSession.h"

#include <cinttypes>
#include <cstdio>
#include <cstdlib>

#include "GdbMi.h"


namespace HiLo {


static int32_t
ToInt(const std::string& text, int base = 10)
{
	return (int32_t)strtol(text.c_str(), nullptr, base);
}


static DebugEvent
MakeEvent(DebugEvent::Kind kind)
{
	DebugEvent event;
	event.kind = kind;
	return event;
}


// An MI C string: in quotes, with quotes and backslashes escaped.
static std::string
QuotedString(const std::string& text)
{
	std::string quoted = "\"";
	for (char c : text) {
		if (c == '"' || c == '\\')
			quoted += '\\';
		quoted += c;
	}
	return quoted + "\"";
}


// Quotes an MI command parameter when it contains characters that would
// otherwise split or end it.
static std::string
QuoteParameter(const std::string& parameter)
{
	if (parameter.find_first_of(" \t\"\\") == std::string::npos)
		return parameter;

	return QuotedString(parameter);
}


static StackFrame
FrameFrom(const MiValue& tuple)
{
	StackFrame frame;
	frame.level = ToInt(tuple.String("level", "0"));
	frame.function = tuple.String("func");
	frame.file = tuple.String("fullname", tuple.String("file").c_str());
	frame.line = ToInt(tuple.String("line", "0"));
	frame.address = tuple.String("addr");
	return frame;
}


static int
HexDigit(char c)
{
	if (c >= '0' && c <= '9')
		return c - '0';
	if (c >= 'a' && c <= 'f')
		return c - 'a' + 10;
	if (c >= 'A' && c <= 'F')
		return c - 'A' + 10;
	return -1;
}


// The "contents" of a -data-read-memory-bytes block: two hexadecimal
// digits per byte. Stops at the first pair that is not one.
static void
AppendHexBytes(const std::string& text, std::vector<uint8_t>& bytes)
{
	for (size_t i = 0; i + 1 < text.size(); i += 2) {
		const int high = HexDigit(text[i]);
		const int low = HexDigit(text[i + 1]);
		if (high < 0 || low < 0)
			return;
		bytes.push_back((uint8_t)(high * 16 + low));
	}
}


// The items of an MI list, whether gdb wrote them as plain values or as
// name=value results.
static std::vector<const MiValue*>
ListItems(const MiValue& list)
{
	std::vector<const MiValue*> items;
	for (const MiValue& value : list.values)
		items.push_back(&value);
	for (const MiResult& result : list.results)
		items.push_back(&result.value);
	return items;
}


static Breakpoint
BreakpointFrom(const MiValue& tuple)
{
	Breakpoint breakpoint;
	breakpoint.number = ToInt(tuple.String("number", "0"));
	breakpoint.file = tuple.String("fullname", tuple.String("file").c_str());
	breakpoint.line = ToInt(tuple.String("line", "0"));
	breakpoint.condition = tuple.String("cond");
	return breakpoint;
}


DebugSession::DebugSession()
	:
	fState(DebugState::Idle),
	fExitReported(false),
	fInferiorPid(0),
	fNextToken(1),
	fSelectedLevel(0)
{
}


Command
DebugSession::LaunchCommand(const std::string& gdbPath,
	const Command& program)
{
	Command command = program;
	command.arguments = { gdbPath, "--interpreter=mi2", "-q", "--args" };
	command.arguments.insert(command.arguments.end(),
		program.arguments.begin(), program.arguments.end());
	return command;
}


std::vector<std::string>
DebugSession::SetupCommands()
{
	return { "-gdb-set mi-async off", "-gdb-set confirm off" };
}


std::string
DebugSession::BreakInsertCommand(const std::string& file, int32_t line,
	const std::string& condition)
{
	std::string command = "-break-insert ";
	// Always quoted: a condition such as "-1" must not read as an option.
	if (!condition.empty())
		command += "-c " + QuotedString(condition) + " ";
	return command + QuoteParameter(file + ":" + std::to_string(line));
}


std::string
DebugSession::BreakConditionCommand(int32_t number,
	const std::string& condition)
{
	std::string command = "-break-condition " + std::to_string(number);
	if (!condition.empty())
		command += " " + QuotedString(condition);
	return command;
}


std::string
DebugSession::BreakDeleteCommand(int32_t number)
{
	return "-break-delete " + std::to_string(number);
}


const char*
DebugSession::RunCommand()
{
	return "-exec-run";
}


const char*
DebugSession::ContinueCommand()
{
	return "-exec-continue";
}


const char*
DebugSession::StepOverCommand()
{
	return "-exec-next";
}


const char*
DebugSession::StepIntoCommand()
{
	return "-exec-step";
}


const char*
DebugSession::StepOutCommand()
{
	return "-exec-finish";
}


const char*
DebugSession::InterruptCommand()
{
	return "-exec-interrupt";
}


const char*
DebugSession::FramesCommand()
{
	return "-stack-list-frames";
}


const char*
DebugSession::VariablesCommand()
{
	return "-stack-list-variables --simple-values";
}


std::string
DebugSession::SelectFrameCommand(int32_t level)
{
	return "-stack-select-frame " + std::to_string(level);
}


const char*
DebugSession::ThreadsCommand()
{
	return "-thread-info";
}


std::string
DebugSession::SelectThreadCommand(const std::string& id)
{
	return "-thread-select " + QuoteParameter(id);
}


std::vector<std::string>
DebugSession::RegisterCommands() const
{
	std::vector<std::string> commands;
	if (fRegisterNames.empty())
		commands.push_back("-data-list-register-names");
	commands.push_back("-data-list-register-values --skip-unavailable x");
	return commands;
}


std::string
DebugSession::ReadMemoryCommand(const std::string& expression, int32_t count)
{
	fMemoryToken = std::to_string(fNextToken++);
	fMemoryExpression = expression;
	return fMemoryToken + "-data-read-memory-bytes "
		+ QuoteParameter(expression) + " " + std::to_string(count);
}


const char*
DebugSession::ExitCommand()
{
	return "-gdb-exit";
}


std::vector<DebugEvent>
DebugSession::HandleLine(const std::string& line)
{
	std::vector<DebugEvent> events;
	MiRecord record;
	ParseMiLine(line, record);

	switch (record.kind) {
		case MiRecord::Kind::Result:
			_HandleResult(record, events);
			break;

		case MiRecord::Kind::Exec:
			if (record.className == "running")
				_SetRunning(events);
			else if (record.className == "stopped")
				_HandleStopped(record, events);
			break;

		case MiRecord::Kind::Notify:
			_HandleNotify(record, events);
			break;

		case MiRecord::Kind::Console:
		{
			DebugEvent event = MakeEvent(DebugEvent::Kind::Console);
			event.text = record.text;
			events.push_back(event);
			break;
		}

		case MiRecord::Kind::Target:
		case MiRecord::Kind::Other:
		{
			DebugEvent event = MakeEvent(DebugEvent::Kind::TargetOutput);
			event.text = record.text;
			events.push_back(event);
			break;
		}

		case MiRecord::Kind::Status:
		case MiRecord::Kind::Log:
		case MiRecord::Kind::Prompt:
			break;
	}
	return events;
}


DebugState
DebugSession::State() const
{
	return fState;
}


int32_t
DebugSession::InferiorPid() const
{
	return fInferiorPid;
}


const std::vector<Breakpoint>&
DebugSession::Breakpoints() const
{
	return fBreakpoints;
}


const std::vector<StackFrame>&
DebugSession::Frames() const
{
	return fFrames;
}


std::vector<std::string>
DebugSession::ExpandVariable(const std::string& object, bool expanded)
{
	// Each tree ignores the objects of the other.
	VarRequests requests;
	fVariableTree.SetExpanded(object, expanded, requests);
	VarRequests watchRequests;
	fWatchTree.SetExpanded(object, expanded, watchRequests);
	std::vector<DebugEvent> events;
	_SendRequests(requests, events);
	_SendRequests(watchRequests, events, true);

	std::vector<std::string> commands;
	for (const DebugEvent& event : events)
		commands.push_back(event.text);
	return commands;
}


std::vector<std::string>
DebugSession::ShowMoreChildren(const std::string& object)
{
	VarRequests requests;
	fVariableTree.ShowMore(object, requests);
	VarRequests watchRequests;
	fWatchTree.ShowMore(object, watchRequests);
	std::vector<DebugEvent> events;
	_SendRequests(requests, events);
	_SendRequests(watchRequests, events, true);

	std::vector<std::string> commands;
	for (const DebugEvent& event : events)
		commands.push_back(event.text);
	return commands;
}


// The watch tree's frame is the current one once the stop's locals were
// handled; before that the next _HandleLocals() applies the expressions.
std::vector<std::string>
DebugSession::SetWatches(const std::vector<std::string>& expressions)
{
	fWatchExpressions = expressions;

	std::vector<DebugEvent> events;
	const std::string frame = _FrameKey();
	if (fState == DebugState::Stopped && !frame.empty()
		&& frame == fWatchTree.Frame()) {
		VarRequests requests;
		fWatchTree.SetLocals(_WatchLocals(), requests);
		_SendRequests(requests, events, true);
		// Without a command, such as for a watch that had failed, no reply
		// will send Watches: Watches() has the rows now.
		if (fPending.empty())
			fWatches = fWatchTree.Rows();
	}

	std::vector<std::string> commands;
	for (const DebugEvent& event : events)
		commands.push_back(event.text);
	return commands;
}


void
DebugSession::SelectFrame(int32_t level)
{
	fSelectedLevel = level;
}


const std::vector<Variable>&
DebugSession::Variables() const
{
	return fVariables;
}


const std::vector<Variable>&
DebugSession::Watches() const
{
	return fWatches;
}


const std::vector<DebugThread>&
DebugSession::Threads() const
{
	return fThreads;
}


const std::string&
DebugSession::CurrentThreadId() const
{
	return fCurrentThreadId;
}


const std::vector<Register>&
DebugSession::Registers() const
{
	return fRegisters;
}


const MemoryBlock&
DebugSession::Memory() const
{
	return fMemory;
}


void
DebugSession::_HandleResult(const MiRecord& record,
	std::vector<DebugEvent>& events)
{
	auto pending = fPending.find(record.token);
	if (!record.token.empty() && pending != fPending.end()) {
		VarRequest request = pending->second;
		fPending.erase(pending);
		_HandleVarReply(record, request, events);
		return;
	}
	if (!record.token.empty() && record.token == fMemoryToken) {
		fMemoryToken.clear();
		_HandleMemory(record, events);
		return;
	}

	const MiValue& results = record.results;
	if (record.className == "running") {
		_SetRunning(events);
	} else if (record.className == "error") {
		DebugEvent event = MakeEvent(DebugEvent::Kind::Error);
		event.text = results.String("msg");
		events.push_back(event);
	} else if (record.className == "exit") {
		// gdb is gone, and its variable objects with it.
		fVariableTree = VariableTree();
		fWatchTree = VariableTree();
		fPending.clear();
		_SetExited(0, "", events);
	} else if (record.className == "done") {
		if (results.Find("bkpt") != nullptr) {
			DebugEvent event = MakeEvent(DebugEvent::Kind::BreakpointSet);
			event.breakpoint = _RecordBreakpoint(record);
			events.push_back(event);
		}

		const MiValue* stack = results.Find("stack");
		if (stack != nullptr) {
			fFrames.clear();
			for (const MiResult& frame : stack->results)
				fFrames.push_back(FrameFrom(frame.value));
			for (const MiValue& frame : stack->values)
				fFrames.push_back(FrameFrom(frame));
			DebugEvent event = MakeEvent(DebugEvent::Kind::Frames);
			event.frames = fFrames;
			events.push_back(event);
		}

		const MiValue* variables = results.Find("variables");
		if (variables != nullptr)
			_HandleLocals(*variables, events);

		if (results.Find("threads") != nullptr)
			_HandleThreads(results, events);

		const MiValue* names = results.Find("register-names");
		if (names != nullptr) {
			fRegisterNames.clear();
			for (const MiValue* name : ListItems(*names))
				fRegisterNames.push_back(name->string);
		}

		const MiValue* registerValues = results.Find("register-values");
		if (registerValues != nullptr)
			_HandleRegisterValues(*registerValues, events);

		const MiValue* newThread = results.Find("new-thread-id");
		if (newThread != nullptr) {
			fCurrentThreadId = newThread->string;
			fSelectedLevel = 0;
			for (DebugThread& thread : fThreads)
				thread.current = thread.id == fCurrentThreadId;
			DebugEvent event = MakeEvent(DebugEvent::Kind::ThreadSelected);
			event.text = fCurrentThreadId;
			const MiValue* frame = results.Find("frame");
			if (frame != nullptr)
				event.frame = FrameFrom(*frame);
			events.push_back(event);
		}
	}
}


void
DebugSession::_HandleStopped(const MiRecord& record,
	std::vector<DebugEvent>& events)
{
	const MiValue& results = record.results;
	std::string reason = results.String("reason");
	if (reason == "exited" || reason == "exited-normally"
		|| reason == "exited-signalled") {
		std::string signal = results.String("signal-name");
		int32_t exitCode = reason == "exited-signalled"
			? -1 : ToInt(results.String("exit-code", "0"), 8);
		_SetExited(exitCode, signal, events);
		return;
	}

	fState = DebugState::Stopped;
	fSelectedLevel = 0;
	const std::string thread = results.String("thread-id");
	if (!thread.empty())
		fCurrentThreadId = thread;
	DebugEvent event = MakeEvent(DebugEvent::Kind::StoppedAt);
	event.reason = reason;
	event.text = results.String("signal-name");
	const MiValue* frame = results.Find("frame");
	if (frame != nullptr)
		event.frame = FrameFrom(*frame);
	events.push_back(event);
}


void
DebugSession::_HandleNotify(const MiRecord& record,
	std::vector<DebugEvent>& events)
{
	const std::string& name = record.className;
	if (name == "breakpoint-created") {
		DebugEvent event = MakeEvent(DebugEvent::Kind::BreakpointSet);
		event.breakpoint = _RecordBreakpoint(record);
		events.push_back(event);
	} else if (name == "breakpoint-modified") {
		_RecordBreakpoint(record);
	} else if (name == "breakpoint-deleted") {
		DebugEvent event = MakeEvent(DebugEvent::Kind::BreakpointDeleted);
		event.breakpoint.number = ToInt(record.results.String("id", "0"));
		for (size_t i = 0; i < fBreakpoints.size(); i++) {
			if (fBreakpoints[i].number == event.breakpoint.number) {
				event.breakpoint = fBreakpoints[i];
				fBreakpoints.erase(fBreakpoints.begin() + i);
				break;
			}
		}
		events.push_back(event);
	} else if (name == "thread-group-started") {
		fInferiorPid = ToInt(record.results.String("pid", "0"));
	} else if (name == "thread-group-exited"
		&& record.results.Find("exit-code") != nullptr) {
		_SetExited(ToInt(record.results.String("exit-code"), 8), "", events);
	}
}


void
DebugSession::_SetRunning(std::vector<DebugEvent>& events)
{
	fExitReported = false;
	if (fState == DebugState::Running)
		return;

	fState = DebugState::Running;
	DebugEvent event = MakeEvent(DebugEvent::Kind::StateChanged);
	event.state = fState;
	events.push_back(event);
}


void
DebugSession::_SetExited(int32_t exitCode, const std::string& signal,
	std::vector<DebugEvent>& events)
{
	fState = DebugState::Exited;
	fInferiorPid = 0;
	if (fExitReported)
		return;

	fExitReported = true;
	DebugEvent event = MakeEvent(DebugEvent::Kind::Exited);
	event.exitCode = exitCode;
	event.text = signal;
	events.push_back(event);

	// The objects of a program that ended are deleted.
	VarRequests requests;
	fVariableTree.Reset("", requests);
	_SendRequests(requests, events);
	VarRequests watchRequests;
	fWatchTree.Reset("", watchRequests);
	_SendRequests(watchRequests, events, true);
}


// Adds or updates the breakpoint described by the record's bkpt tuple.
Breakpoint
DebugSession::_RecordBreakpoint(const MiRecord& record)
{
	const MiValue* tuple = record.results.Find("bkpt");
	if (tuple == nullptr)
		return Breakpoint();

	Breakpoint breakpoint = BreakpointFrom(*tuple);
	for (Breakpoint& existing : fBreakpoints) {
		if (existing.number == breakpoint.number) {
			existing = breakpoint;
			return breakpoint;
		}
	}
	fBreakpoints.push_back(breakpoint);
	return breakpoint;
}


void
DebugSession::_HandleThreads(const MiValue& results,
	std::vector<DebugEvent>& events)
{
	const std::string current = results.String("current-thread-id");
	if (!current.empty())
		fCurrentThreadId = current;

	fThreads.clear();
	const MiValue* list = results.Find("threads");
	for (const MiValue* tuple : ListItems(*list)) {
		DebugThread thread;
		thread.id = tuple->String("id");
		thread.targetId = tuple->String("target-id");
		thread.name = tuple->String("name");
		thread.state = tuple->String("state");
		const MiValue* frame = tuple->Find("frame");
		if (frame != nullptr)
			thread.frame = FrameFrom(*frame);
		thread.current = !thread.id.empty() && thread.id == fCurrentThreadId;
		fThreads.push_back(thread);
	}

	DebugEvent event = MakeEvent(DebugEvent::Kind::Threads);
	event.threads = fThreads;
	events.push_back(event);
}


// Numbers without a name (gdb lists raw and pseudo registers that way) are
// left out.
void
DebugSession::_HandleRegisterValues(const MiValue& list,
	std::vector<DebugEvent>& events)
{
	std::map<std::string, std::string> previous;
	for (const Register& old : fRegisters)
		previous[old.name] = old.value;

	fRegisters.clear();
	for (const MiValue* tuple : ListItems(list)) {
		const std::string number = tuple->String("number");
		if (number.empty())
			continue;
		const int32_t index = ToInt(number);
		if (index < 0 || (size_t)index >= fRegisterNames.size()
			|| fRegisterNames[index].empty()) {
			continue;
		}

		Register value;
		value.name = fRegisterNames[index];
		value.value = tuple->String("value");
		auto old = previous.find(value.name);
		value.changed = old != previous.end() && old->second != value.value;
		fRegisters.push_back(value);
	}

	DebugEvent event = MakeEvent(DebugEvent::Kind::Registers);
	event.registers = fRegisters;
	events.push_back(event);
}


// The blocks gdb read, as far as they follow each other from the first.
void
DebugSession::_HandleMemory(const MiRecord& record,
	std::vector<DebugEvent>& events)
{
	MemoryBlock block;
	block.expression = fMemoryExpression;
	if (record.className != "done")
		block.error = record.results.String("msg", "error");
	else if (const MiValue* memory = record.results.Find("memory")) {
		bool first = true;
		for (const MiValue* tuple : ListItems(*memory)) {
			const uint64_t begin = (uint64_t)strtoull(
				tuple->String("begin", "0").c_str(), nullptr, 16);
			if (first)
				block.address = begin;
			else if (begin != block.address + block.bytes.size())
				break;
			first = false;
			AppendHexBytes(tuple->String("contents"), block.bytes);
		}
	}

	fMemory = block;
	DebugEvent event = MakeEvent(DebugEvent::Kind::Memory);
	event.memory = block;
	events.push_back(event);
}


// The locals of the selected frame: their objects are updated when the frame
// is the one they were made in, else made anew.
void
DebugSession::_HandleLocals(const MiValue& list,
	std::vector<DebugEvent>& events)
{
	std::vector<Variable> locals;
	for (const MiValue& item : list.values) {
		Variable local;
		local.name = item.String("name");
		local.type = item.String("type");
		local.value = item.String("value");
		locals.push_back(local);
	}

	// One -var-update covers the objects of both trees.
	const std::string frame = _FrameKey();
	const bool update = (frame == fVariableTree.Frame()
			&& !fVariableTree.RootObjects().empty())
		|| (frame == fWatchTree.Frame() && !fWatchTree.RootObjects().empty());
	VarRequests requests;
	if (frame != fVariableTree.Frame())
		fVariableTree.Reset(frame, requests);
	VarRequests watchRequests;
	if (frame != fWatchTree.Frame())
		fWatchTree.Reset(frame, watchRequests);
	else
		fWatchTree.RetryFailed(watchRequests);
	if (update) {
		VarRequest request;
		request.kind = VarRequest::Kind::Update;
		_Send("-var-update --all-values *", request, events);
	}
	fVariableTree.SetLocals(locals, requests);
	fWatchTree.SetLocals(_WatchLocals(), watchRequests);
	_SendRequests(requests, events);
	_SendRequests(watchRequests, events, true);
	_VariablesIfDone(events);
}


void
DebugSession::_HandleVarReply(const MiRecord& record,
	const VarRequest& request, std::vector<DebugEvent>& events)
{
	// A watch that does not evaluate is marked in its row instead; gdb's
	// message for it says no more than "unable to create variable object".
	const bool failed = record.className != "done";
	if (failed && !request.watch) {
		DebugEvent event = MakeEvent(DebugEvent::Kind::Error);
		event.text = record.results.String("msg");
		events.push_back(event);
	}

	VariableTree& tree = request.watch ? fWatchTree : fVariableTree;
	VarRequests requests;
	VarRequests watchRequests;
	switch (request.kind) {
		case VarRequest::Kind::Create:
		{
			VarObject object;
			if (!failed && ParseVarCreate(record.results, object))
				tree.RootCreated(request.root, object, requests);
			else
				tree.RootFailed(request.root);
			break;
		}

		case VarRequest::Kind::List:
			if (failed)
				tree.ChildrenFailed(request.object);
			else {
				tree.SetChildren(request.object,
					ParseVarChildren(record.results), requests, request.from);
			}
			break;

		case VarRequest::Kind::Update:
			if (!failed) {
				const std::vector<VarChange> changes
					= ParseVarUpdate(record.results);
				fVariableTree.ApplyChanges(changes, requests);
				fWatchTree.ApplyChanges(changes, watchRequests);
			}
			break;

		case VarRequest::Kind::Delete:
			break;
	}
	// The requests of a reply are for the tree it came for, except those
	// of an update, which are for both.
	_SendRequests(requests, events, request.watch);
	_SendRequests(watchRequests, events, true);
	_VariablesIfDone(events);
}


void
DebugSession::_Send(const std::string& command, const VarRequest& request,
	std::vector<DebugEvent>& events)
{
	const std::string token = std::to_string(fNextToken++);
	fPending[token] = request;
	DebugEvent event = MakeEvent(DebugEvent::Kind::Command);
	event.text = token + command;
	events.push_back(event);
}


void
DebugSession::_SendRequests(const VarRequests& requests,
	std::vector<DebugEvent>& events, bool watch)
{
	for (const std::string& object : requests.remove) {
		VarRequest request;
		request.kind = VarRequest::Kind::Delete;
		request.watch = watch;
		_Send("-var-delete " + QuoteParameter(object), request, events);
	}
	for (const auto& create : requests.create) {
		VarRequest request;
		request.kind = VarRequest::Kind::Create;
		request.watch = watch;
		request.root = create.first;
		_Send("-var-create - * " + QuoteParameter(create.second), request,
			events);
	}
	for (const std::string& object : requests.list) {
		VarRequest request;
		request.kind = VarRequest::Kind::List;
		request.watch = watch;
		request.object = object;
		_Send("-var-list-children --all-values " + QuoteParameter(object),
			request, events);
	}
	for (const VarRange& range : requests.listRange) {
		VarRequest request;
		request.kind = VarRequest::Kind::List;
		request.watch = watch;
		request.object = range.object;
		request.from = range.from;
		_Send("-var-list-children --all-values "
			+ QuoteParameter(range.object) + " " + std::to_string(range.from)
			+ " " + std::to_string(range.to), request, events);
	}
}


// Variables is sent once gdb answered every request, so that the pane is
// filled once per stop and per expansion.
void
DebugSession::_VariablesIfDone(std::vector<DebugEvent>& events)
{
	if (!fPending.empty())
		return;

	fVariables = fVariableTree.Rows();
	DebugEvent event = MakeEvent(DebugEvent::Kind::Variables);
	event.variables = fVariables;
	events.push_back(event);

	if (fWatchExpressions.empty() && fWatches.empty())
		return;
	fWatches = fWatchTree.Rows();
	DebugEvent watches = MakeEvent(DebugEvent::Kind::Watches);
	watches.variables = fWatches;
	events.push_back(watches);
}


// The expressions as the tree takes locals: without a type, so that the
// same expression keeps its object from one stop to the next.
std::vector<Variable>
DebugSession::_WatchLocals() const
{
	std::vector<Variable> locals;
	for (const std::string& expression : fWatchExpressions) {
		Variable local;
		local.name = expression;
		locals.push_back(local);
	}
	return locals;
}


// The thread, the selected frame's function and its depth from the bottom
// of the stack, which stay the same while the program runs in that call:
// "1:main@1".
std::string
DebugSession::_FrameKey() const
{
	if (fSelectedLevel < 0 || (size_t)fSelectedLevel >= fFrames.size())
		return std::string();

	const StackFrame& frame = fFrames[fSelectedLevel];
	return fCurrentThreadId + ":" + frame.function + "@"
		+ std::to_string(fFrames.size() - fSelectedLevel);
}


std::vector<std::string>
MemoryDumpLines(const MemoryBlock& block, size_t bytesPerLine)
{
	if (bytesPerLine == 0)
		bytesPerLine = 16;

	std::vector<std::string> lines;
	const size_t size = block.bytes.size();
	for (size_t offset = 0; offset < size; offset += bytesPerLine) {
		char text[32];
		snprintf(text, sizeof(text), "%016" PRIx64,
			block.address + (uint64_t)offset);
		std::string line = text;
		line += "  ";
		std::string ascii;
		for (size_t i = 0; i < bytesPerLine; i++) {
			if (i > 0 && i % 8 == 0)
				line += ' ';
			if (offset + i >= size) {
				line += "   ";
				continue;
			}
			const uint8_t byte = block.bytes[offset + i];
			snprintf(text, sizeof(text), "%02x ", byte);
			line += text;
			ascii += byte >= 0x20 && byte < 0x7f ? (char)byte : '.';
		}
		line += ' ';
		line += ascii;
		lines.push_back(line);
	}
	return lines;
}


} // namespace HiLo
