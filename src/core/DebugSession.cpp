/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "DebugSession.h"

#include <cstdlib>

#include "GdbMi.h"


namespace HaikuCode {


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


// Quotes an MI command parameter when it contains characters that would
// otherwise split or end it.
static std::string
QuoteParameter(const std::string& parameter)
{
	if (parameter.find_first_of(" \t\"\\") == std::string::npos)
		return parameter;

	std::string quoted = "\"";
	for (char c : parameter) {
		if (c == '"' || c == '\\')
			quoted += '\\';
		quoted += c;
	}
	return quoted + "\"";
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


static Breakpoint
BreakpointFrom(const MiValue& tuple)
{
	Breakpoint breakpoint;
	breakpoint.number = ToInt(tuple.String("number", "0"));
	breakpoint.file = tuple.String("fullname", tuple.String("file").c_str());
	breakpoint.line = ToInt(tuple.String("line", "0"));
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
	const std::string& product, const std::vector<std::string>& arguments,
	const std::string& workingDirectory)
{
	Command command;
	command.workingDirectory = workingDirectory;
	command.arguments = { gdbPath, "--interpreter=mi2", "-q", "--args",
		product };
	command.arguments.insert(command.arguments.end(), arguments.begin(),
		arguments.end());
	return command;
}


std::vector<std::string>
DebugSession::SetupCommands()
{
	return { "-gdb-set mi-async off", "-gdb-set confirm off" };
}


std::string
DebugSession::BreakInsertCommand(const std::string& file, int32_t line)
{
	return "-break-insert " + QuoteParameter(file + ":"
		+ std::to_string(line));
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
	VarRequests requests;
	fVariableTree.SetExpanded(object, expanded, requests);
	std::vector<DebugEvent> events;
	_SendRequests(requests, events);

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

	VarRequests requests;
	const std::string frame = _FrameKey();
	if (frame != fVariableTree.Frame())
		fVariableTree.Reset(frame, requests);
	else if (!fVariableTree.RootObjects().empty()) {
		VarRequest update;
		update.kind = VarRequest::Kind::Update;
		_Send("-var-update --all-values *", update, events);
	}
	fVariableTree.SetLocals(locals, requests);
	_SendRequests(requests, events);
	_VariablesIfDone(events);
}


void
DebugSession::_HandleVarReply(const MiRecord& record,
	const VarRequest& request, std::vector<DebugEvent>& events)
{
	const bool failed = record.className != "done";
	if (failed) {
		DebugEvent event = MakeEvent(DebugEvent::Kind::Error);
		event.text = record.results.String("msg");
		events.push_back(event);
	}

	VarRequests requests;
	switch (request.kind) {
		case VarRequest::Kind::Create:
		{
			VarObject object;
			if (!failed && ParseVarCreate(record.results, object))
				fVariableTree.RootCreated(request.root, object, requests);
			else
				fVariableTree.RootFailed(request.root);
			break;
		}

		case VarRequest::Kind::List:
			if (failed)
				fVariableTree.ChildrenFailed(request.object);
			else {
				fVariableTree.SetChildren(request.object,
					ParseVarChildren(record.results), requests);
			}
			break;

		case VarRequest::Kind::Update:
			if (!failed) {
				fVariableTree.ApplyChanges(ParseVarUpdate(record.results),
					requests);
			}
			break;

		case VarRequest::Kind::Delete:
			break;
	}
	_SendRequests(requests, events);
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
	std::vector<DebugEvent>& events)
{
	for (const std::string& object : requests.remove) {
		VarRequest request;
		request.kind = VarRequest::Kind::Delete;
		_Send("-var-delete " + QuoteParameter(object), request, events);
	}
	for (const auto& create : requests.create) {
		VarRequest request;
		request.kind = VarRequest::Kind::Create;
		request.root = create.first;
		_Send("-var-create - * " + QuoteParameter(create.second), request,
			events);
	}
	for (const std::string& object : requests.list) {
		VarRequest request;
		request.kind = VarRequest::Kind::List;
		request.object = object;
		_Send("-var-list-children --all-values " + QuoteParameter(object),
			request, events);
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
}


// The selected frame's function and its depth from the bottom of the stack,
// which stay the same while the program runs in that call: "main@1".
std::string
DebugSession::_FrameKey() const
{
	if (fSelectedLevel < 0 || (size_t)fSelectedLevel >= fFrames.size())
		return std::string();

	const StackFrame& frame = fFrames[fSelectedLevel];
	return frame.function + "@"
		+ std::to_string(fFrames.size() - fSelectedLevel);
}


} // namespace HaikuCode
