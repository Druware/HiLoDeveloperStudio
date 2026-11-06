/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef SSE_PARSER_H
#define SSE_PARSER_H


#include <deque>
#include <string>
#include <vector>


namespace HiLo {


struct SseEvent {
	std::string		event;
		// The "event" field; empty when none was given.
	std::string		data;
		// The "data" lines joined with '\n'.
};


// Line-driven parser of a server-sent event stream (text/event-stream), as
// "curl -N" prints it for the Anthropic Messages API: "event: message_start",
// "data: {...}", then a blank line, per event. The lines come without their
// line end, from a ProcessRunner that merges stdout and stderr, so curl's
// own messages and an error body may be mixed in; those are collected as
// stray lines. The field rules are those of the WHATWG HTML specification.
class SseParser {
public:
								SseParser();

			// Feeds one line without its line end. A trailing '\r' is
			// stripped. A blank line completes the pending event; a line
			// starting with ':' is a comment; a "field: value" line (one
			// space after the colon is removed) sets the event type
			// ("event") or appends a data line ("data", where "data:" alone
			// gives an empty data line) and is ignored for "id", "retry" and
			// unknown field names. Returns true when an event became ready.
			bool				AddLine(const std::string& line);

			// Takes the next ready event in order; false when none is ready.
			bool				NextEvent(SseEvent& event);

			// End of input: a pending event without a closing blank line is
			// completed, unlike in the specification, which discards it, so
			// that a stream cut short still delivers its last event. An
			// event without data lines is dropped, as the specification
			// says.
			void				Finish();

			// The lines that are not part of the protocol, in order, for
			// the caller's error reporting: a line without ':', and one
			// whose field name (the text before the first ':') is not
			// "event", "data", "id" or "retry". That covers a field name
			// that is not a run of letters, digits, '-' and '_', such as
			// the JSON error body curl prints for a response other than
			// 200, and curl's own messages on stderr, such as
			// "curl: (6) Could not resolve host: api.anthropic.com", whose
			// field name would be an unknown one. Unknown fields are still
			// ignored for the events.
			const std::vector<std::string>& StrayLines() const;

private:
			// Completes the pending event; true when it had data and
			// became ready.
			bool				_Dispatch();

			std::deque<SseEvent> fReady;
			std::string			fEventType;
			std::string			fData;
				// Each data line followed by '\n', as the specification
				// builds its data buffer: empty when no data line came.
			std::vector<std::string> fStrayLines;
};


} // namespace HiLo


#endif // SSE_PARSER_H
