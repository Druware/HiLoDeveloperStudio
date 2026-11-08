/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "GdbMi.h"

#include <utility>


namespace HiLo {


// A recursive descent parser for the GDB/MI output syntax.
class MiParser {
public:
								MiParser(const std::string& text,
									size_t position);

			bool				ParseCString(std::string& out);
			bool				ParseValue(MiValue& out);
			bool				ParseResult(MiResult& out);
			bool				ParseResultList(std::vector<MiResult>& out);
			bool				AtEnd() const;
			size_t				Position() const;

private:
			bool				_ParseTuple(MiValue& out);
			bool				_ParseList(MiValue& out);
			char				_Peek() const;

			const std::string&	fText;
			size_t				fPosition;
};


MiParser::MiParser(const std::string& text, size_t position)
	:
	fText(text),
	fPosition(position)
{
}


bool
MiParser::ParseCString(std::string& out)
{
	if (_Peek() != '"')
		return false;
	fPosition++;

	out.clear();
	while (fPosition < fText.size()) {
		char c = fText[fPosition++];
		if (c == '"')
			return true;
		if (c != '\\') {
			out += c;
			continue;
		}
		if (fPosition >= fText.size())
			return false;

		c = fText[fPosition++];
		switch (c) {
			case 'n':
				out += '\n';
				break;
			case 't':
				out += '\t';
				break;
			case 'r':
				out += '\r';
				break;
			case 'a':
				out += '\a';
				break;
			case 'b':
				out += '\b';
				break;
			case 'f':
				out += '\f';
				break;
			case 'v':
				out += '\v';
				break;
			case 'e':
				out += '\033';
				break;
			default:
				if (c >= '0' && c <= '7') {
					int value = c - '0';
					for (int digits = 1; digits < 3
							&& fPosition < fText.size()
							&& fText[fPosition] >= '0'
							&& fText[fPosition] <= '7'; digits++)
						value = value * 8 + (fText[fPosition++] - '0');
					out += (char)value;
				} else
					out += c;
				break;
		}
	}
	return false;
}


bool
MiParser::ParseValue(MiValue& out)
{
	switch (_Peek()) {
		case '"':
			out.type = MiValue::Type::String;
			return ParseCString(out.string);
		case '{':
			return _ParseTuple(out);
		case '[':
			return _ParseList(out);
	}
	return false;
}


bool
MiParser::ParseResult(MiResult& out)
{
	size_t equals = fText.find('=', fPosition);
	if (equals == std::string::npos || equals == fPosition)
		return false;

	out.name = fText.substr(fPosition, equals - fPosition);
	if (out.name.find_first_of(",{}[]\"") != std::string::npos)
		return false;
	fPosition = equals + 1;
	return ParseValue(out.value);
}


// Parses "result (',' result)*".
bool
MiParser::ParseResultList(std::vector<MiResult>& out)
{
	while (true) {
		MiResult result;
		if (!ParseResult(result))
			return false;
		// Moved: a copy would copy everything below it again, at every
		// level, which made the children of a large array take seconds.
		out.push_back(std::move(result));
		if (_Peek() != ',')
			return true;
		fPosition++;
	}
}


bool
MiParser::AtEnd() const
{
	return fPosition == fText.size();
}


size_t
MiParser::Position() const
{
	return fPosition;
}


bool
MiParser::_ParseTuple(MiValue& out)
{
	fPosition++;
	out.type = MiValue::Type::Tuple;
	if (_Peek() == '}') {
		fPosition++;
		return true;
	}
	if (!ParseResultList(out.results) || _Peek() != '}')
		return false;
	fPosition++;
	return true;
}


bool
MiParser::_ParseList(MiValue& out)
{
	fPosition++;
	out.type = MiValue::Type::List;
	if (_Peek() == ']') {
		fPosition++;
		return true;
	}

	char first = _Peek();
	if (first == '"' || first == '{' || first == '[') {
		while (true) {
			MiValue value;
			if (!ParseValue(value))
				return false;
			out.values.push_back(std::move(value));
			if (_Peek() != ',')
				break;
			fPosition++;
		}
	} else if (!ParseResultList(out.results))
		return false;

	if (_Peek() != ']')
		return false;
	fPosition++;
	return true;
}


char
MiParser::_Peek() const
{
	return fPosition < fText.size() ? fText[fPosition] : '\0';
}


const MiValue*
MiValue::Find(const char* name) const
{
	for (const MiResult& result : results) {
		if (result.name == name)
			return &result.value;
	}
	return nullptr;
}


std::string
MiValue::String(const char* name, const char* fallback) const
{
	const MiValue* value = Find(name);
	if (value == nullptr || value->type != Type::String)
		return fallback;
	return value->string;
}


static bool
ParseRecord(const std::string& line, MiRecord& record)
{
	record.results.type = MiValue::Type::Tuple;
	if (line.compare(0, 5, "(gdb)") == 0
		&& line.find_first_not_of(" \t", 5) == std::string::npos) {
		record.kind = MiRecord::Kind::Prompt;
		return true;
	}

	size_t position = 0;
	while (position < line.size() && line[position] >= '0'
		&& line[position] <= '9')
		position++;
	record.token = line.substr(0, position);
	if (position >= line.size())
		return false;

	char marker = line[position];
	if (marker == '~' || marker == '@' || marker == '&') {
		if (!record.token.empty())
			return false;
		MiParser parser(line, position + 1);
		if (!parser.ParseCString(record.text) || !parser.AtEnd())
			return false;
		record.kind = marker == '~' ? MiRecord::Kind::Console
			: marker == '@' ? MiRecord::Kind::Target : MiRecord::Kind::Log;
		return true;
	}

	switch (marker) {
		case '^':
			record.kind = MiRecord::Kind::Result;
			break;
		case '*':
			record.kind = MiRecord::Kind::Exec;
			break;
		case '+':
			record.kind = MiRecord::Kind::Status;
			break;
		case '=':
			record.kind = MiRecord::Kind::Notify;
			break;
		default:
			return false;
	}

	size_t classStart = position + 1;
	size_t classEnd = line.find(',', classStart);
	if (classEnd == std::string::npos)
		classEnd = line.size();
	record.className = line.substr(classStart, classEnd - classStart);
	if (record.className.empty()
		|| record.className.find_first_of(" \t\"{}[]=")
			!= std::string::npos)
		return false;

	if (classEnd == line.size())
		return true;

	MiParser parser(line, classEnd + 1);
	return parser.ParseResultList(record.results.results) && parser.AtEnd();
}


bool
ParseMiLine(const std::string& line, MiRecord& out)
{
	std::string text = line;
	while (!text.empty() && (text.back() == '\n' || text.back() == '\r'))
		text.pop_back();

	MiRecord record;
	if (!ParseRecord(text, record)) {
		record = MiRecord();
		record.results.type = MiValue::Type::Tuple;
		record.text = text;
	}
	out = std::move(record);
	return true;
}


} // namespace HiLo
