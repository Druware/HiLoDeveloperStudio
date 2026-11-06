/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef JSON_H
#define JSON_H


#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>


namespace HiLo {


struct JsonMember;


// A JSON value (RFC 8259): null, a boolean, a number (a double), a string
// (UTF-8), an array or an object. An object's members keep the order in
// which they were parsed or set. A value made by ParseJson() knows where it
// was in the text it came from; one made by the builders below has the
// offsets 0 and 0, and a copy keeps the offsets of its original. A parsed
// number also keeps its spelling in the text.
class JsonValue {
public:
	enum class Type {
		Null,
		Bool,
		Number,
		String,
		Array,
		Object
	};

								JsonValue();
									// A null value.

	static	JsonValue			Bool(bool value);
									// A boolean.
	static	JsonValue			Number(double value);
									// A number, without a spelling.
	static	JsonValue			String(const std::string& value);
									// A string of UTF-8 text.
	static	JsonValue			Array();
									// An empty array; see Append().
	static	JsonValue			Object();
									// An empty object; see Set().

			// The type of the value; the Is...() checks below test for one.
			Type				ValueType() const;
			bool				IsNull() const;
			bool				IsBool() const;
			bool				IsNumber() const;
			bool				IsString() const;
			bool				IsArray() const;
			bool				IsObject() const;

			// The value, or false, 0 or "" when it is of another type.
			bool				AsBool() const;
			double				AsNumber() const;
			const std::string&	AsString() const;
			// A parsed number as it was written, such as "1.50e2" or "-0";
			// empty for a number made by Number() and for other values.
			const std::string&	NumberText() const;

			// The number of an array's elements or an object's members, 0
			// for any other value.
			size_t				Size() const;
			// An array's element at index; a null value when index is out
			// of range or this is not an array.
			const JsonValue&	At(size_t index) const;
			// Adds a copy of value at the end of an array and returns that
			// element, valid until the array changes again. Any other value
			// first becomes an empty array.
			JsonValue&			Append(const JsonValue& value);

			// The value of the member called key, or nullptr when there is
			// none or this is not an object.
			const JsonValue*	Find(const std::string& key) const;
			// Sets the member called key to a copy of value and returns
			// that member's value, valid until the object changes again. An
			// existing member keeps its position and key offset; a new one
			// is added at the end with the key offset 0. Any value other
			// than an object first becomes an empty object.
			JsonValue&			Set(const std::string& key,
									const JsonValue& value);
			// An object's members in order; empty for any other value.
			const std::vector<JsonMember>& Members() const;

			// The member called key when it is of the type asked for, else
			// fallback.
			std::string			StringAt(const std::string& key,
									const std::string& fallback = "")
									const;
			double				NumberAt(const std::string& key,
									double fallback = 0) const;
			bool				BoolAt(const std::string& key,
									bool fallback = false) const;

			// Where a parsed value was in its text: the byte offset of its
			// first character (for a string the opening quote) and the
			// offset one past its last character.
			size_t				Offset() const;
			size_t				EndOffset() const;

			// Compact JSON text without any whitespace, members in order.
			// Strings escape '"', '\\' and the control characters and pass
			// any other byte through, so non-ASCII UTF-8 stays as it is. A
			// parsed number is written as it was spelled. Other integral
			// numbers up to 2^53 in magnitude are written without a
			// fraction, the rest with the fewest of 15, 16 or 17
			// significant digits that read back as the same double, NaN and
			// the infinities as null.
			std::string			Serialize() const;

private:
	friend class JsonParser;

			Type				fType;
			bool				fBool;
			double				fNumber;
			std::string			fString;
									// A string's value, or a parsed
									// number's spelling.
			std::vector<JsonValue> fElements;
			std::vector<JsonMember> fMembers;
			size_t				fOffset;
			size_t				fEndOffset;
};


// An object's member. keyOffset is the byte offset of the key's opening
// quote in the parsed text, 0 for a member added by JsonValue::Set().
struct JsonMember {
	std::string		key;
	size_t			keyOffset = 0;
	JsonValue		value;
};


// Where and why ParseJson() failed. The line and column are 1-based; the
// column counts bytes from the last '\n' before offset. The message holds
// all of it, as in "line 3, column 7 (offset 41): unexpected ','".
struct JsonError {
	std::string		message;
	size_t			offset = 0;
	int32_t			line = 0;
	int32_t			column = 0;
};


// Parses text as one whole JSON document, strictly as RFC 8259 has it: a
// single value of any type, surrounded by nothing but whitespace, strings
// of well-formed UTF-8 without raw control characters, \u escapes with
// surrogates only in pairs, numbers without leading zeros or infinite
// values, and nesting no deeper than 512 arrays and objects. A \u escape
// becomes UTF-8; of duplicate keys the last one wins, with its key offset
// and value, at the position of the first. On success value holds the
// document and error is cleared; on failure value is null and error says
// where parsing stopped and why.
bool			ParseJson(const std::string& text, JsonValue& value,
					JsonError& error);
// The same with the error message alone.
bool			ParseJson(const std::string& text, JsonValue& value,
					std::string& error);


} // namespace HiLo


#endif // JSON_H
