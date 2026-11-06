/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef GDB_MI_H
#define GDB_MI_H


#include <string>
#include <vector>


namespace HiLo {


// A parser for the output records of GDB's machine interface (GDB/MI).


struct MiResult;


struct MiValue {
	enum class Type {
		String,
		Tuple,
		List
	};

	Type			type = Type::String;
	// Type::String, already unescaped.
	std::string		string;
	// Type::Tuple, or a Type::List whose items are name=value results.
	std::vector<MiResult> results;
	// A Type::List whose items are plain values.
	std::vector<MiValue> values;

	// The first result with that name in results, or nullptr.
	const MiValue*	Find(const char* name) const;
	// The string of that result when it is a String, else fallback.
	std::string		String(const char* name,
						const char* fallback = "") const;
};


struct MiResult {
	std::string		name;
	MiValue			value;
};


struct MiRecord {
	enum class Kind {
		Result,
		Exec,
		Status,
		Notify,
		Console,
		Target,
		Log,
		Prompt,
		Other
	};

	Kind			kind = Kind::Other;
	// The digits before '^', '*', '+' or '=', possibly empty.
	std::string		token;
	// done, running, connected, error, exit, stopped, thread-created, ...
	std::string		className;
	// A Type::Tuple with the record's results.
	MiValue			results;
	// Console, Target and Log: the unescaped stream text; Other: the line.
	std::string		text;
};


// Parses one output line; a trailing '\r' or '\n' is ignored. Lines that
// are not well-formed MI records become Kind::Other, so this always
// succeeds and returns true.
bool			ParseMiLine(const std::string& line, MiRecord& out);


} // namespace HiLo


#endif // GDB_MI_H
