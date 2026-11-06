/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "Json.h"

#include <algorithm>
#include <clocale>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>


namespace HiLo {


static const int32_t kMaxDepth = 512;
static const double kMaxExactInteger = 9007199254740992.0;
	// 2^53: up to here every integer is exactly a double.


// strtod() and snprintf() read and write the decimal point of the C
// library's current locale, while JSON always has '.'. This returns the
// locale's point when it is a single character, else '.'.
static char
LocaleDecimalPoint()
{
	const char* point = localeconv()->decimal_point;
	if (point == nullptr || point[0] == '\0' || point[1] != '\0')
		return '.';
	return point[0];
}


static bool
IsDigit(char c)
{
	return c >= '0' && c <= '9';
}


// The length of the well-formed UTF-8 sequence (RFC 3629) at text[at], or
// 0 when there is none: no overlong forms, surrogates or code points past
// U+10FFFF.
static size_t
Utf8SequenceLength(const std::string& text, size_t at)
{
	unsigned char lead = text[at];
	size_t length;
	unsigned char low = 0x80;
	unsigned char high = 0xbf;
		// The range of the second byte; later ones are always 80..BF.
	if (lead >= 0xc2 && lead <= 0xdf)
		length = 2;
	else if (lead >= 0xe0 && lead <= 0xef) {
		length = 3;
		if (lead == 0xe0)
			low = 0xa0;
		else if (lead == 0xed)
			high = 0x9f;
	} else if (lead >= 0xf0 && lead <= 0xf4) {
		length = 4;
		if (lead == 0xf0)
			low = 0x90;
		else if (lead == 0xf4)
			high = 0x8f;
	} else
		return 0;

	if (text.size() - at < length)
		return 0;
	for (size_t i = 1; i < length; i++) {
		unsigned char byte = text[at + i];
		if (byte < low || byte > high)
			return 0;
		low = 0x80;
		high = 0xbf;
	}
	return length;
}


static void
AppendUtf8(std::string& out, uint32_t code)
{
	if (code < 0x80)
		out += (char)code;
	else if (code < 0x800) {
		out += (char)(0xc0 | (code >> 6));
		out += (char)(0x80 | (code & 0x3f));
	} else if (code < 0x10000) {
		out += (char)(0xe0 | (code >> 12));
		out += (char)(0x80 | ((code >> 6) & 0x3f));
		out += (char)(0x80 | (code & 0x3f));
	} else {
		out += (char)(0xf0 | (code >> 18));
		out += (char)(0x80 | ((code >> 12) & 0x3f));
		out += (char)(0x80 | ((code >> 6) & 0x3f));
		out += (char)(0x80 | (code & 0x3f));
	}
}


// A byte as an error message names it: 'x' when it is printable ASCII,
// else as "byte 0xNN".
static std::string
DescribeByte(char c)
{
	if (c > ' ' && c < 0x7f)
		return std::string("'") + c + "'";
	char description[16];
	snprintf(description, sizeof(description), "byte 0x%02x",
		(unsigned char)c);
	return description;
}


static void
AppendQuoted(std::string& out, const std::string& text)
{
	out += '"';
	for (char c : text) {
		switch (c) {
			case '"':
				out += "\\\"";
				break;
			case '\\':
				out += "\\\\";
				break;
			case '\b':
				out += "\\b";
				break;
			case '\f':
				out += "\\f";
				break;
			case '\n':
				out += "\\n";
				break;
			case '\r':
				out += "\\r";
				break;
			case '\t':
				out += "\\t";
				break;
			default:
				if ((unsigned char)c < 0x20) {
					char escape[8];
					snprintf(escape, sizeof(escape), "\\u%04x",
						(unsigned char)c);
					out += escape;
				} else
					out += c;
				break;
		}
	}
	out += '"';
}


static void
AppendNumber(std::string& out, double value)
{
	if (!std::isfinite(value)) {
		out += "null";
		return;
	}

	char buffer[32];
	if (value == std::floor(value) && std::fabs(value) <= kMaxExactInteger)
		snprintf(buffer, sizeof(buffer), "%.0f", value);
	else {
		for (int precision = 15; precision <= 17; precision++) {
			snprintf(buffer, sizeof(buffer), "%.*g", precision, value);
			if (strtod(buffer, nullptr) == value)
				break;
		}
	}

	char point = LocaleDecimalPoint();
	if (point != '.')
		std::replace(buffer, buffer + strlen(buffer), point, '.');
	out += buffer;
}


static void
AppendValue(std::string& out, const JsonValue& value)
{
	switch (value.ValueType()) {
		case JsonValue::Type::Null:
			out += "null";
			break;
		case JsonValue::Type::Bool:
			out += value.AsBool() ? "true" : "false";
			break;
		case JsonValue::Type::Number:
			if (!value.NumberText().empty())
				out += value.NumberText();
			else
				AppendNumber(out, value.AsNumber());
			break;
		case JsonValue::Type::String:
			AppendQuoted(out, value.AsString());
			break;
		case JsonValue::Type::Array:
			out += '[';
			for (size_t i = 0; i < value.Size(); i++) {
				if (i > 0)
					out += ',';
				AppendValue(out, value.At(i));
			}
			out += ']';
			break;
		case JsonValue::Type::Object:
		{
			out += '{';
			bool first = true;
			for (const JsonMember& member : value.Members()) {
				if (!first)
					out += ',';
				first = false;
				AppendQuoted(out, member.key);
				out += ':';
				AppendValue(out, member.value);
			}
			out += '}';
			break;
		}
	}
}


// A strict recursive descent parser for RFC 8259 JSON text. On failure it
// keeps the description of the error and the offset at which it stopped.
class JsonParser {
public:
								JsonParser(const std::string& text);

			bool				Parse(JsonValue& value);
			const std::string&	Description() const;
			size_t				ErrorOffset() const;

private:
			bool				_ParseValue(JsonValue& value,
									int32_t depth);
			bool				_ParseArray(JsonValue& value,
									int32_t depth);
			bool				_ParseObject(JsonValue& value,
									int32_t depth);
			bool				_ParseString(std::string& out);
			bool				_ParseEscape(std::string& out);
			bool				_ParseHex(uint32_t& code);
			bool				_ParseNumber(JsonValue& value);
			bool				_ParseLiteral(const char* literal);
			bool				_SkipDigits();
			void				_SkipWhitespace();
			bool				_AtEnd() const;
			bool				_Fail(const std::string& description,
									size_t offset);

			const std::string&	fText;
			size_t				fPosition;
			std::string			fDescription;
			size_t				fErrorOffset;
};


JsonParser::JsonParser(const std::string& text)
	:
	fText(text),
	fPosition(0),
	fErrorOffset(0)
{
}


bool
JsonParser::Parse(JsonValue& value)
{
	_SkipWhitespace();
	if (!_ParseValue(value, 0))
		return false;
	_SkipWhitespace();
	if (!_AtEnd()) {
		return _Fail("unexpected " + DescribeByte(fText[fPosition])
			+ " after the document", fPosition);
	}
	return true;
}


const std::string&
JsonParser::Description() const
{
	return fDescription;
}


size_t
JsonParser::ErrorOffset() const
{
	return fErrorOffset;
}


// Parses the value that starts at fPosition, inside depth arrays and
// objects.
bool
JsonParser::_ParseValue(JsonValue& value, int32_t depth)
{
	if (_AtEnd())
		return _Fail("unexpected end of input", fPosition);

	size_t start = fPosition;
	char c = fText[fPosition];
	bool parsed;
	switch (c) {
		case '{':
			parsed = _ParseObject(value, depth + 1);
			break;
		case '[':
			parsed = _ParseArray(value, depth + 1);
			break;
		case '"':
			value.fType = JsonValue::Type::String;
			parsed = _ParseString(value.fString);
			break;
		case 't':
		case 'f':
			value.fType = JsonValue::Type::Bool;
			value.fBool = c == 't';
			parsed = _ParseLiteral(c == 't' ? "true" : "false");
			break;
		case 'n':
			parsed = _ParseLiteral("null");
			break;
		default:
			if (c != '-' && !IsDigit(c))
				return _Fail("unexpected " + DescribeByte(c), fPosition);
			parsed = _ParseNumber(value);
			break;
	}
	if (!parsed)
		return false;

	value.fOffset = start;
	value.fEndOffset = fPosition;
	return true;
}


bool
JsonParser::_ParseArray(JsonValue& value, int32_t depth)
{
	if (depth > kMaxDepth) {
		return _Fail("nesting deeper than " + std::to_string(kMaxDepth)
			+ " levels", fPosition);
	}
	fPosition++;
	value.fType = JsonValue::Type::Array;

	_SkipWhitespace();
	if (!_AtEnd() && fText[fPosition] == ']') {
		fPosition++;
		return true;
	}
	while (true) {
		_SkipWhitespace();
		if (_AtEnd())
			return _Fail("unterminated array", fPosition);
		value.fElements.emplace_back();
		if (!_ParseValue(value.fElements.back(), depth))
			return false;

		_SkipWhitespace();
		if (_AtEnd())
			return _Fail("unterminated array", fPosition);
		char c = fText[fPosition];
		if (c == ']') {
			fPosition++;
			return true;
		}
		if (c != ',')
			return _Fail("expected ',' or ']'", fPosition);
		fPosition++;
	}
}


bool
JsonParser::_ParseObject(JsonValue& value, int32_t depth)
{
	if (depth > kMaxDepth) {
		return _Fail("nesting deeper than " + std::to_string(kMaxDepth)
			+ " levels", fPosition);
	}
	fPosition++;
	value.fType = JsonValue::Type::Object;

	_SkipWhitespace();
	if (!_AtEnd() && fText[fPosition] == '}') {
		fPosition++;
		return true;
	}
	while (true) {
		_SkipWhitespace();
		if (_AtEnd())
			return _Fail("unterminated object", fPosition);
		if (fText[fPosition] != '"')
			return _Fail("expected a string key", fPosition);
		JsonMember member;
		member.keyOffset = fPosition;
		if (!_ParseString(member.key))
			return false;

		_SkipWhitespace();
		if (_AtEnd())
			return _Fail("unterminated object", fPosition);
		if (fText[fPosition] != ':')
			return _Fail("expected ':' after the key", fPosition);
		fPosition++;
		_SkipWhitespace();
		if (_AtEnd())
			return _Fail("unterminated object", fPosition);
		if (!_ParseValue(member.value, depth))
			return false;

		// Of duplicate keys the last one wins, at the first one's place.
		std::vector<JsonMember>& members = value.fMembers;
		std::vector<JsonMember>::iterator existing = std::find_if(
			members.begin(), members.end(),
			[&member](const JsonMember& other) {
				return other.key == member.key;
			});
		if (existing != members.end())
			*existing = std::move(member);
		else
			members.push_back(std::move(member));

		_SkipWhitespace();
		if (_AtEnd())
			return _Fail("unterminated object", fPosition);
		char c = fText[fPosition];
		if (c == '}') {
			fPosition++;
			return true;
		}
		if (c != ',')
			return _Fail("expected ',' or '}'", fPosition);
		fPosition++;
	}
}


// Parses the string whose opening quote is at fPosition into out, decoded.
bool
JsonParser::_ParseString(std::string& out)
{
	fPosition++;
	out.clear();
	while (true) {
		if (_AtEnd())
			return _Fail("unterminated string", fPosition);

		unsigned char c = fText[fPosition];
		if (c == '"') {
			fPosition++;
			return true;
		}
		if (c == '\\') {
			if (!_ParseEscape(out))
				return false;
			continue;
		}
		if (c < 0x20)
			return _Fail("control character in string", fPosition);
		if (c < 0x80) {
			out += (char)c;
			fPosition++;
			continue;
		}

		size_t length = Utf8SequenceLength(fText, fPosition);
		if (length == 0)
			return _Fail("invalid UTF-8 in string", fPosition);
		out.append(fText, fPosition, length);
		fPosition += length;
	}
}


// Parses the escape sequence whose backslash is at fPosition and appends
// what it stands for to out.
bool
JsonParser::_ParseEscape(std::string& out)
{
	size_t start = fPosition;
	fPosition++;
	if (_AtEnd())
		return _Fail("unterminated string", fPosition);

	char c = fText[fPosition++];
	switch (c) {
		case '"':
		case '\\':
		case '/':
			out += c;
			return true;
		case 'b':
			out += '\b';
			return true;
		case 'f':
			out += '\f';
			return true;
		case 'n':
			out += '\n';
			return true;
		case 'r':
			out += '\r';
			return true;
		case 't':
			out += '\t';
			return true;
		case 'u':
			break;
		default:
			return _Fail("invalid escape sequence", start);
	}

	uint32_t code;
	if (!_ParseHex(code))
		return _Fail("invalid \\u escape", start);
	if (code >= 0xdc00 && code <= 0xdfff)
		return _Fail("unpaired surrogate in \\u escape", start);
	if (code >= 0xd800 && code <= 0xdbff) {
		// A high surrogate needs a low one in the next escape.
		size_t second = fPosition;
		if (fText.compare(fPosition, 2, "\\u") != 0)
			return _Fail("unpaired surrogate in \\u escape", start);
		fPosition += 2;
		uint32_t low;
		if (!_ParseHex(low))
			return _Fail("invalid \\u escape", second);
		if (low < 0xdc00 || low > 0xdfff)
			return _Fail("unpaired surrogate in \\u escape", start);
		code = 0x10000 + ((code - 0xd800) << 10) + (low - 0xdc00);
	}
	AppendUtf8(out, code);
	return true;
}


// Reads the four hex digits at fPosition.
bool
JsonParser::_ParseHex(uint32_t& code)
{
	if (fText.size() - fPosition < 4)
		return false;
	code = 0;
	for (int i = 0; i < 4; i++) {
		char c = fText[fPosition + i];
		uint32_t digit;
		if (IsDigit(c))
			digit = c - '0';
		else if (c >= 'a' && c <= 'f')
			digit = c - 'a' + 10;
		else if (c >= 'A' && c <= 'F')
			digit = c - 'A' + 10;
		else
			return false;
		code = code * 16 + digit;
	}
	fPosition += 4;
	return true;
}


bool
JsonParser::_ParseNumber(JsonValue& value)
{
	size_t start = fPosition;
	if (fText[fPosition] == '-')
		fPosition++;
	if (!_AtEnd() && fText[fPosition] == '0') {
		fPosition++;
		if (!_AtEnd() && IsDigit(fText[fPosition]))
			return _Fail("leading zero in number", fPosition - 1);
	} else if (!_SkipDigits())
		return _Fail("expected a digit", fPosition);

	if (!_AtEnd() && fText[fPosition] == '.') {
		fPosition++;
		if (!_SkipDigits())
			return _Fail("expected a digit", fPosition);
	}
	if (!_AtEnd() && (fText[fPosition] == 'e' || fText[fPosition] == 'E')) {
		fPosition++;
		if (!_AtEnd() && (fText[fPosition] == '+' || fText[fPosition] == '-'))
			fPosition++;
		if (!_SkipDigits())
			return _Fail("expected a digit", fPosition);
	}

	std::string number(fText, start, fPosition - start);
	std::string converted = number;
	char point = LocaleDecimalPoint();
	if (point != '.')
		std::replace(converted.begin(), converted.end(), '.', point);
	double result = strtod(converted.c_str(), nullptr);
	if (std::isinf(result))
		return _Fail("number out of range", start);
	// Haiku's strtod() reads "-0" as +0 (though "-0.0" and "-0e0" keep
	// their sign), so a negative zero gets its sign here.
	if (result == 0 && number[0] == '-')
		result = std::copysign(0.0, -1.0);

	value.fType = JsonValue::Type::Number;
	value.fNumber = result;
	value.fString = number;
	return true;
}


bool
JsonParser::_ParseLiteral(const char* literal)
{
	size_t length = strlen(literal);
	if (fText.compare(fPosition, length, literal) != 0)
		return _Fail("invalid literal", fPosition);
	fPosition += length;
	return true;
}


// Skips the digits at fPosition; false when there are none.
bool
JsonParser::_SkipDigits()
{
	size_t start = fPosition;
	while (!_AtEnd() && IsDigit(fText[fPosition]))
		fPosition++;
	return fPosition > start;
}


void
JsonParser::_SkipWhitespace()
{
	while (!_AtEnd()) {
		char c = fText[fPosition];
		if (c != ' ' && c != '\t' && c != '\n' && c != '\r')
			return;
		fPosition++;
	}
}


bool
JsonParser::_AtEnd() const
{
	return fPosition >= fText.size();
}


bool
JsonParser::_Fail(const std::string& description, size_t offset)
{
	fDescription = description;
	fErrorOffset = offset;
	return false;
}


JsonValue::JsonValue()
	:
	fType(Type::Null),
	fBool(false),
	fNumber(0),
	fOffset(0),
	fEndOffset(0)
{
}


JsonValue
JsonValue::Bool(bool value)
{
	JsonValue result;
	result.fType = Type::Bool;
	result.fBool = value;
	return result;
}


JsonValue
JsonValue::Number(double value)
{
	JsonValue result;
	result.fType = Type::Number;
	result.fNumber = value;
	return result;
}


JsonValue
JsonValue::String(const std::string& value)
{
	JsonValue result;
	result.fType = Type::String;
	result.fString = value;
	return result;
}


JsonValue
JsonValue::Array()
{
	JsonValue result;
	result.fType = Type::Array;
	return result;
}


JsonValue
JsonValue::Object()
{
	JsonValue result;
	result.fType = Type::Object;
	return result;
}


JsonValue::Type
JsonValue::ValueType() const
{
	return fType;
}


bool
JsonValue::IsNull() const
{
	return fType == Type::Null;
}


bool
JsonValue::IsBool() const
{
	return fType == Type::Bool;
}


bool
JsonValue::IsNumber() const
{
	return fType == Type::Number;
}


bool
JsonValue::IsString() const
{
	return fType == Type::String;
}


bool
JsonValue::IsArray() const
{
	return fType == Type::Array;
}


bool
JsonValue::IsObject() const
{
	return fType == Type::Object;
}


bool
JsonValue::AsBool() const
{
	return fType == Type::Bool && fBool;
}


double
JsonValue::AsNumber() const
{
	return fType == Type::Number ? fNumber : 0;
}


const std::string&
JsonValue::AsString() const
{
	static const std::string sEmpty;
	return fType == Type::String ? fString : sEmpty;
}


const std::string&
JsonValue::NumberText() const
{
	static const std::string sEmpty;
	return fType == Type::Number ? fString : sEmpty;
}


size_t
JsonValue::Size() const
{
	if (fType == Type::Array)
		return fElements.size();
	if (fType == Type::Object)
		return fMembers.size();
	return 0;
}


const JsonValue&
JsonValue::At(size_t index) const
{
	static const JsonValue sNull;
	if (fType != Type::Array || index >= fElements.size())
		return sNull;
	return fElements[index];
}


JsonValue&
JsonValue::Append(const JsonValue& value)
{
	// The copy comes first, since value may be part of this value.
	JsonValue element(value);
	if (fType != Type::Array)
		*this = Array();
	fElements.push_back(std::move(element));
	return fElements.back();
}


const JsonValue*
JsonValue::Find(const std::string& key) const
{
	for (const JsonMember& member : fMembers) {
		if (member.key == key)
			return &member.value;
	}
	return nullptr;
}


JsonValue&
JsonValue::Set(const std::string& key, const JsonValue& value)
{
	// The copy comes first, since value may be part of this value.
	JsonValue copy(value);
	if (fType != Type::Object)
		*this = Object();
	for (JsonMember& member : fMembers) {
		if (member.key == key) {
			member.value = std::move(copy);
			return member.value;
		}
	}
	JsonMember member;
	member.key = key;
	member.value = std::move(copy);
	fMembers.push_back(std::move(member));
	return fMembers.back().value;
}


const std::vector<JsonMember>&
JsonValue::Members() const
{
	return fMembers;
}


std::string
JsonValue::StringAt(const std::string& key,
	const std::string& fallback) const
{
	const JsonValue* value = Find(key);
	return value != nullptr && value->IsString() ? value->fString : fallback;
}


double
JsonValue::NumberAt(const std::string& key, double fallback) const
{
	const JsonValue* value = Find(key);
	return value != nullptr && value->IsNumber() ? value->fNumber : fallback;
}


bool
JsonValue::BoolAt(const std::string& key, bool fallback) const
{
	const JsonValue* value = Find(key);
	return value != nullptr && value->IsBool() ? value->fBool : fallback;
}


size_t
JsonValue::Offset() const
{
	return fOffset;
}


size_t
JsonValue::EndOffset() const
{
	return fEndOffset;
}


std::string
JsonValue::Serialize() const
{
	std::string out;
	AppendValue(out, *this);
	return out;
}


bool
ParseJson(const std::string& text, JsonValue& value, JsonError& error)
{
	// The result is parsed apart from value, since text may belong to it.
	JsonParser parser(text);
	JsonValue result;
	if (parser.Parse(result)) {
		value = std::move(result);
		error = JsonError();
		return true;
	}

	value = JsonValue();
	error.offset = parser.ErrorOffset();
	error.line = 1;
	size_t lineStart = 0;
	for (size_t i = 0; i < error.offset; i++) {
		if (text[i] == '\n') {
			error.line++;
			lineStart = i + 1;
		}
	}
	error.column = (int32_t)(error.offset - lineStart + 1);
	error.message = "line " + std::to_string(error.line) + ", column "
		+ std::to_string(error.column) + " (offset "
		+ std::to_string(error.offset) + "): " + parser.Description();
	return false;
}


bool
ParseJson(const std::string& text, JsonValue& value, std::string& error)
{
	JsonError jsonError;
	bool parsed = ParseJson(text, value, jsonError);
	error = jsonError.message;
	return parsed;
}


} // namespace HiLo
