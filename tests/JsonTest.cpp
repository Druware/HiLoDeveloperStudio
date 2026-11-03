/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "JsonTest.h"

#include <cmath>
#include <cstddef>
#include <limits>
#include <string>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "Json.h"


using namespace HaikuCode;


// Parses text, which must be valid JSON.
static JsonValue
Parsed(const std::string& text)
{
	JsonValue value;
	JsonError error;
	bool parsed = ParseJson(text, value, error);
	CPPUNIT_ASSERT_EQUAL_MESSAGE(text, std::string(), error.message);
	CPPUNIT_ASSERT(parsed);
	return value;
}


// Parses text, which must not be valid JSON, checks that the value was
// reset to null and that the message names the error's offset, and returns
// the message.
static std::string
ErrorMessage(const std::string& text)
{
	JsonValue value = JsonValue::Bool(true);
	JsonError error;
	CPPUNIT_ASSERT_MESSAGE(text, !ParseJson(text, value, error));
	CPPUNIT_ASSERT_MESSAGE(text, value.IsNull());
	CPPUNIT_ASSERT_MESSAGE(error.message, error.message.find("(offset "
		+ std::to_string(error.offset) + "): ") != std::string::npos);
	return error.message;
}


// The part of text that value was parsed from.
static std::string
Spelling(const std::string& text, const JsonValue& value)
{
	return text.substr(value.Offset(), value.EndOffset() - value.Offset());
}


JsonTest::JsonTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
JsonTest::TestParseObject()
{
	JsonValue value = Parsed("{\"name\": \"HaikuCode\", \"count\": 3, "
		"\"ok\": true, \"none\": null, \"list\": [1, 2], "
		"\"inner\": {\"a\": \"b\"}}");
	CPPUNIT_ASSERT(value.IsObject());
	CPPUNIT_ASSERT_EQUAL((size_t)6, value.Size());
	CPPUNIT_ASSERT_EQUAL((size_t)6, value.Members().size());
	CPPUNIT_ASSERT_EQUAL(std::string("HaikuCode"), value.StringAt("name"));
	CPPUNIT_ASSERT_EQUAL(3.0, value.NumberAt("count"));
	CPPUNIT_ASSERT(value.BoolAt("ok"));

	const JsonValue* none = value.Find("none");
	CPPUNIT_ASSERT(none != nullptr);
	CPPUNIT_ASSERT(none->IsNull());
	const JsonValue* list = value.Find("list");
	CPPUNIT_ASSERT(list != nullptr);
	CPPUNIT_ASSERT(list->IsArray());
	CPPUNIT_ASSERT_EQUAL((size_t)2, list->Size());
	const JsonValue* inner = value.Find("inner");
	CPPUNIT_ASSERT(inner != nullptr);
	CPPUNIT_ASSERT(inner->IsObject());
	CPPUNIT_ASSERT_EQUAL(std::string("b"), inner->StringAt("a"));
	CPPUNIT_ASSERT(value.Find("missing") == nullptr);

	// A member of another type than the one asked for, or none at all,
	// gives the fallback.
	CPPUNIT_ASSERT_EQUAL(std::string("x"), value.StringAt("count", "x"));
	CPPUNIT_ASSERT_EQUAL(std::string(), value.StringAt("missing"));
	CPPUNIT_ASSERT_EQUAL(7.0, value.NumberAt("name", 7));
	CPPUNIT_ASSERT_EQUAL(0.0, value.NumberAt("missing"));
	CPPUNIT_ASSERT(value.BoolAt("none", true));
	CPPUNIT_ASSERT(!value.BoolAt("missing"));

	JsonValue empty = Parsed(" { \n } ");
	CPPUNIT_ASSERT(empty.IsObject());
	CPPUNIT_ASSERT_EQUAL((size_t)0, empty.Size());
	CPPUNIT_ASSERT(empty.Members().empty());
}


void
JsonTest::TestParseArray()
{
	JsonValue value = Parsed("[1, \"two\", [3], {}, false, null]");
	CPPUNIT_ASSERT(value.IsArray());
	CPPUNIT_ASSERT_EQUAL((size_t)6, value.Size());
	CPPUNIT_ASSERT_EQUAL(1.0, value.At(0).AsNumber());
	CPPUNIT_ASSERT_EQUAL(std::string("two"), value.At(1).AsString());
	CPPUNIT_ASSERT(value.At(2).IsArray());
	CPPUNIT_ASSERT_EQUAL((size_t)1, value.At(2).Size());
	CPPUNIT_ASSERT_EQUAL(3.0, value.At(2).At(0).AsNumber());
	CPPUNIT_ASSERT(value.At(3).IsObject());
	CPPUNIT_ASSERT_EQUAL((size_t)0, value.At(3).Size());
	CPPUNIT_ASSERT(value.At(4).IsBool());
	CPPUNIT_ASSERT(!value.At(4).AsBool());
	CPPUNIT_ASSERT(value.At(5).IsNull());

	// An array has no members.
	CPPUNIT_ASSERT(value.Members().empty());

	JsonValue empty = Parsed("[ \t\r\n ]");
	CPPUNIT_ASSERT(empty.IsArray());
	CPPUNIT_ASSERT_EQUAL((size_t)0, empty.Size());
}


void
JsonTest::TestParseScalars()
{
	JsonValue value = Parsed("true");
	CPPUNIT_ASSERT(value.IsBool());
	CPPUNIT_ASSERT(value.AsBool());
	value = Parsed("false");
	CPPUNIT_ASSERT(value.IsBool());
	CPPUNIT_ASSERT(!value.AsBool());
	value = Parsed("null");
	CPPUNIT_ASSERT(value.IsNull());
	CPPUNIT_ASSERT(value.ValueType() == JsonValue::Type::Null);

	value = Parsed("0");
	CPPUNIT_ASSERT(value.IsNumber());
	CPPUNIT_ASSERT_EQUAL(0.0, value.AsNumber());
	CPPUNIT_ASSERT_EQUAL(42.0, Parsed("42").AsNumber());
	CPPUNIT_ASSERT_EQUAL(-17.0, Parsed("-17").AsNumber());
	CPPUNIT_ASSERT_EQUAL(3.25, Parsed("3.25").AsNumber());
	CPPUNIT_ASSERT_EQUAL(-0.5, Parsed("-0.5").AsNumber());
	CPPUNIT_ASSERT_EQUAL(1000.0, Parsed("1e3").AsNumber());
	CPPUNIT_ASSERT_EQUAL(100.0, Parsed("1E+2").AsNumber());
	CPPUNIT_ASSERT_EQUAL(0.025, Parsed("2.5E-2").AsNumber());
	CPPUNIT_ASSERT_EQUAL(-120.0, Parsed("-1.2e2").AsNumber());
	CPPUNIT_ASSERT_EQUAL(7.0, Parsed(" \t\r\n 7 \n").AsNumber());

	// The accessors of another type give false, 0 and "".
	value = Parsed("\"text\"");
	CPPUNIT_ASSERT(!value.AsBool());
	CPPUNIT_ASSERT_EQUAL(0.0, value.AsNumber());
	CPPUNIT_ASSERT_EQUAL((size_t)0, value.Size());
	CPPUNIT_ASSERT_EQUAL(std::string(), Parsed("1").AsString());
	CPPUNIT_ASSERT(!Parsed("1").AsBool());
}


void
JsonTest::TestParseStrings()
{
	CPPUNIT_ASSERT_EQUAL(std::string("plain"),
		Parsed("\"plain\"").AsString());
	CPPUNIT_ASSERT_EQUAL(std::string(), Parsed("\"\"").AsString());
	CPPUNIT_ASSERT_EQUAL(std::string("\" \\ / \b \f \n \r \t"),
		Parsed("\"\\\" \\\\ \\/ \\b \\f \\n \\r \\t\"").AsString());

	// \u escapes become UTF-8, a surrogate pair one code point.
	CPPUNIT_ASSERT_EQUAL(std::string("A\xC3\xA9\xE2\x82\xAC"),
		Parsed("\"\\u0041\\u00e9\\u20AC\"").AsString());
	CPPUNIT_ASSERT_EQUAL(std::string("\xF0\x9F\x98\x80"),
		Parsed("\"\\ud83d\\uDE00\"").AsString());
	CPPUNIT_ASSERT_EQUAL(std::string(1, '\0'),
		Parsed("\"\\u0000\"").AsString());

	// Raw UTF-8 is kept as it is.
	std::string raw = "gr\xC3\xBC\xC3\x9F \xE2\x82\xAC \xF0\x9F\x98\x80";
	CPPUNIT_ASSERT_EQUAL(raw, Parsed("\"" + raw + "\"").AsString());
}


void
JsonTest::TestParseErrors()
{
	CPPUNIT_ASSERT_EQUAL(
		std::string("line 1, column 1 (offset 0): unexpected end of input"),
		ErrorMessage(""));
	CPPUNIT_ASSERT_EQUAL(
		std::string("line 1, column 3 (offset 2): unexpected end of input"),
		ErrorMessage("  "));

	// Trailing garbage.
	CPPUNIT_ASSERT_EQUAL(std::string("line 1, column 4 (offset 3): "
		"unexpected 'x' after the document"), ErrorMessage("{} x"));
	CPPUNIT_ASSERT_EQUAL(std::string("line 1, column 3 (offset 2): "
		"unexpected '2' after the document"), ErrorMessage("1 2"));

	// Unterminated strings and containers stop at the end of the input.
	CPPUNIT_ASSERT_EQUAL(
		std::string("line 1, column 5 (offset 4): unterminated string"),
		ErrorMessage("\"abc"));
	CPPUNIT_ASSERT_EQUAL(
		std::string("line 1, column 4 (offset 3): unterminated string"),
		ErrorMessage("\"a\\"));
	CPPUNIT_ASSERT_EQUAL(
		std::string("line 1, column 8 (offset 7): unterminated object"),
		ErrorMessage("{\"a\": 1"));
	CPPUNIT_ASSERT_EQUAL(
		std::string("line 1, column 2 (offset 1): unterminated object"),
		ErrorMessage("{"));
	CPPUNIT_ASSERT_EQUAL(
		std::string("line 1, column 6 (offset 5): unterminated array"),
		ErrorMessage("[1, 2"));

	// Escapes and characters in strings, at the backslash or the byte.
	CPPUNIT_ASSERT_EQUAL(
		std::string("line 1, column 3 (offset 2): invalid escape sequence"),
		ErrorMessage("\"a\\qb\""));
	CPPUNIT_ASSERT_EQUAL(
		std::string("line 1, column 2 (offset 1): invalid \\u escape"),
		ErrorMessage("\"\\u12G4\""));
	CPPUNIT_ASSERT_EQUAL(std::string("line 1, column 3 (offset 2): "
		"control character in string"), ErrorMessage("\"a\tb\""));
	CPPUNIT_ASSERT_EQUAL(std::string("line 1, column 3 (offset 2): "
		"control character in string"),
		ErrorMessage(std::string("\"a\0b\"", 5)));

	// Numbers.
	CPPUNIT_ASSERT_EQUAL(
		std::string("line 1, column 1 (offset 0): leading zero in number"),
		ErrorMessage("012"));
	CPPUNIT_ASSERT_EQUAL(
		std::string("line 1, column 3 (offset 2): leading zero in number"),
		ErrorMessage("[-01]"));
	CPPUNIT_ASSERT_EQUAL(
		std::string("line 1, column 3 (offset 2): expected a digit"),
		ErrorMessage("1."));
	CPPUNIT_ASSERT_EQUAL(
		std::string("line 1, column 2 (offset 1): expected a digit"),
		ErrorMessage("-"));
	CPPUNIT_ASSERT_EQUAL(
		std::string("line 1, column 1 (offset 0): number out of range"),
		ErrorMessage("1e400"));
	CPPUNIT_ASSERT_EQUAL(
		std::string("line 1, column 1 (offset 0): unexpected 'N'"),
		ErrorMessage("NaN"));

	// Surrogates only in pairs: high then low.
	CPPUNIT_ASSERT_EQUAL(std::string("line 1, column 2 (offset 1): "
		"unpaired surrogate in \\u escape"), ErrorMessage("\"\\ud800\""));
	CPPUNIT_ASSERT_EQUAL(std::string("line 1, column 2 (offset 1): "
		"unpaired surrogate in \\u escape"), ErrorMessage("\"\\udc00\""));
	CPPUNIT_ASSERT_EQUAL(std::string("line 1, column 2 (offset 1): "
		"unpaired surrogate in \\u escape"),
		ErrorMessage("\"\\ud800\\u0041\""));

	// Invalid UTF-8: a truncated sequence, an overlong form, an encoded
	// surrogate, a code point past U+10FFFF and a byte that never occurs.
	CPPUNIT_ASSERT_EQUAL(
		std::string("line 1, column 2 (offset 1): invalid UTF-8 in string"),
		ErrorMessage("\"\xC3\""));
	CPPUNIT_ASSERT_EQUAL(
		std::string("line 1, column 2 (offset 1): invalid UTF-8 in string"),
		ErrorMessage("\"\xC0\xAF\""));
	CPPUNIT_ASSERT_EQUAL(
		std::string("line 1, column 2 (offset 1): invalid UTF-8 in string"),
		ErrorMessage("\"\xED\xA0\x80\""));
	CPPUNIT_ASSERT_EQUAL(
		std::string("line 1, column 2 (offset 1): invalid UTF-8 in string"),
		ErrorMessage("\"\xF4\x90\x80\x80\""));
	CPPUNIT_ASSERT_EQUAL(
		std::string("line 1, column 3 (offset 2): invalid UTF-8 in string"),
		ErrorMessage("\"a\xFF\""));

	// Structure.
	CPPUNIT_ASSERT_EQUAL(
		std::string("line 1, column 4 (offset 3): unexpected ']'"),
		ErrorMessage("[1,]"));
	CPPUNIT_ASSERT_EQUAL(
		std::string("line 1, column 4 (offset 3): expected ',' or ']'"),
		ErrorMessage("[1 2]"));
	CPPUNIT_ASSERT_EQUAL(
		std::string("line 1, column 2 (offset 1): expected a string key"),
		ErrorMessage("{1: 2}"));
	CPPUNIT_ASSERT_EQUAL(std::string("line 1, column 6 (offset 5): "
		"expected ':' after the key"), ErrorMessage("{\"a\" 1}"));
	CPPUNIT_ASSERT_EQUAL(
		std::string("line 1, column 1 (offset 0): invalid literal"),
		ErrorMessage("tru"));

	// The message alone; a successful parse clears it, and the JsonError.
	JsonValue value;
	std::string message;
	CPPUNIT_ASSERT(!ParseJson("[", value, message));
	CPPUNIT_ASSERT_EQUAL(
		std::string("line 1, column 2 (offset 1): unterminated array"),
		message);
	CPPUNIT_ASSERT(ParseJson("[]", value, message));
	CPPUNIT_ASSERT_EQUAL(std::string(), message);
	JsonError error;
	CPPUNIT_ASSERT(!ParseJson("[", value, error));
	CPPUNIT_ASSERT(ParseJson("1", value, error));
	CPPUNIT_ASSERT_EQUAL(std::string(), error.message);
	CPPUNIT_ASSERT_EQUAL((size_t)0, error.offset);
	CPPUNIT_ASSERT_EQUAL((int32_t)0, error.line);
	CPPUNIT_ASSERT_EQUAL((int32_t)0, error.column);
}


void
JsonTest::TestErrorLineColumn()
{
	// The second ',' on line 3 is the error. Columns count bytes, so the
	// two bytes of the 'é' before it count as two.
	std::string text =
		"{\n"
		"\t\"a\": 1,\n"
		"\t\"\xC3\xA9\": [1,, 2]\n"
		"}\n";
	JsonValue value;
	JsonError error;
	CPPUNIT_ASSERT(!ParseJson(text, value, error));
	CPPUNIT_ASSERT_EQUAL(text.find(",,") + 1, error.offset);
	CPPUNIT_ASSERT_EQUAL((size_t)21, error.offset);
	CPPUNIT_ASSERT_EQUAL((int32_t)3, error.line);
	CPPUNIT_ASSERT_EQUAL((int32_t)11, error.column);
	CPPUNIT_ASSERT_EQUAL(
		std::string("line 3, column 11 (offset 21): unexpected ','"),
		error.message);

	// An error at the start of a line is in column 1.
	CPPUNIT_ASSERT(!ParseJson("[1,\n\n]", value, error));
	CPPUNIT_ASSERT_EQUAL((size_t)5, error.offset);
	CPPUNIT_ASSERT_EQUAL((int32_t)3, error.line);
	CPPUNIT_ASSERT_EQUAL((int32_t)1, error.column);
}


void
JsonTest::TestMemberOrder()
{
	JsonValue value = Parsed(
		"{\"zebra\": 1, \"apple\": 2, \"mango\": 3, \"kiwi\": 4}");
	const std::vector<JsonMember>& members = value.Members();
	CPPUNIT_ASSERT_EQUAL((size_t)4, members.size());
	CPPUNIT_ASSERT_EQUAL(std::string("zebra"), members[0].key);
	CPPUNIT_ASSERT_EQUAL(std::string("apple"), members[1].key);
	CPPUNIT_ASSERT_EQUAL(std::string("mango"), members[2].key);
	CPPUNIT_ASSERT_EQUAL(std::string("kiwi"), members[3].key);
	CPPUNIT_ASSERT_EQUAL(3.0, members[2].value.AsNumber());
	CPPUNIT_ASSERT_EQUAL(
		std::string("{\"zebra\":1,\"apple\":2,\"mango\":3,\"kiwi\":4}"),
		value.Serialize());

	// Set adds new members at the end, in the order they are set.
	JsonValue built = JsonValue::Object();
	built.Set("b", JsonValue::Number(1));
	built.Set("a", JsonValue::Number(2));
	built.Set("c", JsonValue::Number(3));
	CPPUNIT_ASSERT_EQUAL(std::string("{\"b\":1,\"a\":2,\"c\":3}"),
		built.Serialize());
}


void
JsonTest::TestDuplicateKeys()
{
	// The last value wins at the first key's position, with the key offset
	// of the last key.
	std::string text = "{\"a\": 1, \"b\": 2, \"a\": 3}";
	JsonValue value = Parsed(text);
	CPPUNIT_ASSERT_EQUAL((size_t)2, value.Size());
	const std::vector<JsonMember>& members = value.Members();
	CPPUNIT_ASSERT_EQUAL(std::string("a"), members[0].key);
	CPPUNIT_ASSERT_EQUAL(3.0, members[0].value.AsNumber());
	CPPUNIT_ASSERT_EQUAL(text.rfind("\"a\""), members[0].keyOffset);
	CPPUNIT_ASSERT_EQUAL(text.rfind('3'), members[0].value.Offset());
	CPPUNIT_ASSERT_EQUAL(std::string("b"), members[1].key);
	CPPUNIT_ASSERT_EQUAL(3.0, value.NumberAt("a"));
	CPPUNIT_ASSERT_EQUAL(std::string("{\"a\":3,\"b\":2}"), value.Serialize());

	// Keys are compared after decoding.
	value = Parsed("{\"\\u0061\": true, \"a\": false}");
	CPPUNIT_ASSERT_EQUAL((size_t)1, value.Size());
	CPPUNIT_ASSERT(!value.BoolAt("a", true));
}


void
JsonTest::TestSerializeEscapes()
{
	CPPUNIT_ASSERT_EQUAL(std::string("\"say \\\"hi\\\"\""),
		JsonValue::String("say \"hi\"").Serialize());
	// '/' is not escaped.
	CPPUNIT_ASSERT_EQUAL(std::string("\"C:\\\\path/to\""),
		JsonValue::String("C:\\path/to").Serialize());
	CPPUNIT_ASSERT_EQUAL(std::string("\"a\\nb\\tc\\rd\\be\\ff\""),
		JsonValue::String("a\nb\tc\rd\be\ff").Serialize());

	// The other control characters as \u00XX.
	std::string controls = std::string("\x01\x1f") + '\0';
	std::string serialized = JsonValue::String(controls).Serialize();
	CPPUNIT_ASSERT_EQUAL(std::string("\"\\u0001\\u001f\\u0000\""),
		serialized);
	CPPUNIT_ASSERT_EQUAL(controls, Parsed(serialized).AsString());

	// DEL and non-ASCII UTF-8 pass through.
	std::string text = "\x7f gr\xC3\xBC\xC3\x9F \xE2\x82\xAC \xF0\x9F\x98\x80";
	CPPUNIT_ASSERT_EQUAL("\"" + text + "\"",
		JsonValue::String(text).Serialize());

	// Keys are escaped the same way.
	JsonValue object = JsonValue::Object();
	object.Set("a\"b\n", JsonValue());
	CPPUNIT_ASSERT_EQUAL(std::string("{\"a\\\"b\\n\":null}"),
		object.Serialize());
}


void
JsonTest::TestSerializeNumbers()
{
	// Integral numbers up to 2^53 without a fraction.
	CPPUNIT_ASSERT_EQUAL(std::string("0"), JsonValue::Number(0).Serialize());
	CPPUNIT_ASSERT_EQUAL(std::string("-0"),
		JsonValue::Number(-0.0).Serialize());
	CPPUNIT_ASSERT_EQUAL(std::string("42"),
		JsonValue::Number(42).Serialize());
	CPPUNIT_ASSERT_EQUAL(std::string("-7"),
		JsonValue::Number(-7).Serialize());
	CPPUNIT_ASSERT_EQUAL(std::string("1000000000000000"),
		JsonValue::Number(1e15).Serialize());
	CPPUNIT_ASSERT_EQUAL(std::string("5000000000000000"),
		JsonValue::Number(5e15).Serialize());
	CPPUNIT_ASSERT_EQUAL(std::string("9007199254740992"),
		JsonValue::Number(9007199254740992.0).Serialize());
	CPPUNIT_ASSERT_EQUAL(std::string("-9007199254740992"),
		JsonValue::Number(-9007199254740992.0).Serialize());

	// Fractions and larger numbers with as many digits as reading them
	// back takes.
	CPPUNIT_ASSERT_EQUAL(std::string("2.5"),
		JsonValue::Number(2.5).Serialize());
	CPPUNIT_ASSERT_EQUAL(std::string("0.1"),
		JsonValue::Number(0.1).Serialize());
	CPPUNIT_ASSERT_EQUAL(std::string("0.30000000000000004"),
		JsonValue::Number(0.1 + 0.2).Serialize());
	CPPUNIT_ASSERT_EQUAL(std::string("9007199254740994"),
		JsonValue::Number(9007199254740994.0).Serialize());
	CPPUNIT_ASSERT_EQUAL(std::string("1e+16"),
		JsonValue::Number(1e16).Serialize());
	CPPUNIT_ASSERT_EQUAL(std::string("1e+300"),
		JsonValue::Number(1e300).Serialize());
	const double third = 1.0 / 3;
	std::string serialized = JsonValue::Number(third).Serialize();
	CPPUNIT_ASSERT_EQUAL(std::string("0.3333333333333333"), serialized);
	CPPUNIT_ASSERT_EQUAL(third, Parsed(serialized).AsNumber());

	// NaN and the infinities as null.
	JsonValue list = JsonValue::Array();
	list.Append(JsonValue::Number(std::numeric_limits<double>::quiet_NaN()));
	list.Append(JsonValue::Number(std::numeric_limits<double>::infinity()));
	list.Append(JsonValue::Number(-std::numeric_limits<double>::infinity()));
	CPPUNIT_ASSERT_EQUAL(std::string("[null,null,null]"), list.Serialize());
}


void
JsonTest::TestNumberText()
{
	JsonValue value = Parsed("1.50e2");
	CPPUNIT_ASSERT_EQUAL(150.0, value.AsNumber());
	CPPUNIT_ASSERT_EQUAL(std::string("1.50e2"), value.NumberText());
	CPPUNIT_ASSERT_EQUAL(std::string("1.50e2"), value.Serialize());

	// A negative zero keeps its sign however it is spelt; Haiku's strtod()
	// loses it for "-0" alone.
	const char* negativeZeros[] = { "-0", "-0.0", "-0e0" };
	for (const char* text : negativeZeros) {
		value = Parsed(text);
		CPPUNIT_ASSERT_EQUAL_MESSAGE(text, 0.0, value.AsNumber());
		CPPUNIT_ASSERT_MESSAGE(text, std::signbit(value.AsNumber()));
		CPPUNIT_ASSERT_EQUAL(std::string(text), value.NumberText());
		CPPUNIT_ASSERT_EQUAL(std::string(text), value.Serialize());
	}

	value = Parsed("10");
	CPPUNIT_ASSERT_EQUAL(std::string("10"), value.NumberText());
	CPPUNIT_ASSERT_EQUAL(std::string("10"), value.Serialize());

	// Inside containers and in copies too.
	value = Parsed("[1.0, 2E+1, {\"n\": 0.50}]");
	CPPUNIT_ASSERT_EQUAL(std::string("[1.0,2E+1,{\"n\":0.50}]"),
		value.Serialize());
	JsonValue copy = value.At(1);
	CPPUNIT_ASSERT_EQUAL(std::string("2E+1"), copy.NumberText());

	// A built number and any other value have none.
	CPPUNIT_ASSERT_EQUAL(std::string(), JsonValue::Number(150).NumberText());
	CPPUNIT_ASSERT_EQUAL(std::string("150"),
		JsonValue::Number(150).Serialize());
	CPPUNIT_ASSERT_EQUAL(std::string(), Parsed("\"12\"").NumberText());
	CPPUNIT_ASSERT_EQUAL(std::string(), Parsed("true").NumberText());
}


void
JsonTest::TestRoundTrip()
{
	std::string text =
		"{\n"
		"\t\"name\": \"Haiku\\u00e9 \\ud83d\\ude00\",\n"
		"\t\"version\": [1, 0, 1],\n"
		"\t\"nested\": {\"empty\": {}, \"list\": [[], [null, true, false]],\n"
		"\t\t\"n\": -1.5e-3},\n"
		"\t\"text\": \"a\\nb\\t\\\"c\\\" \\\\ \\/\"\n"
		"}\n";
	std::string first = Parsed(text).Serialize();
	CPPUNIT_ASSERT_EQUAL(std::string(
		"{\"name\":\"Haiku\xC3\xA9 \xF0\x9F\x98\x80\",\"version\":[1,0,1],"
		"\"nested\":{\"empty\":{},\"list\":[[],[null,true,false]],"
		"\"n\":-1.5e-3},\"text\":\"a\\nb\\t\\\"c\\\" \\\\ /\"}"), first);
	std::string second = Parsed(first).Serialize();
	CPPUNIT_ASSERT_EQUAL(first, second);
}


void
JsonTest::TestBuilders()
{
	JsonValue value;
	CPPUNIT_ASSERT(value.IsNull());
	CPPUNIT_ASSERT_EQUAL(std::string("null"), value.Serialize());
	CPPUNIT_ASSERT_EQUAL(std::string("false"),
		JsonValue::Bool(false).Serialize());
	CPPUNIT_ASSERT_EQUAL(std::string("[]"), JsonValue::Array().Serialize());
	CPPUNIT_ASSERT_EQUAL(std::string("{}"), JsonValue::Object().Serialize());

	// Set on a null value makes an object, Append an array.
	JsonValue object;
	object.Set("a", JsonValue::Number(1));
	CPPUNIT_ASSERT(object.IsObject());
	CPPUNIT_ASSERT_EQUAL((size_t)1, object.Size());
	JsonValue list;
	list.Append(JsonValue::String("x"));
	CPPUNIT_ASSERT(list.IsArray());
	CPPUNIT_ASSERT_EQUAL((size_t)1, list.Size());

	// Any other value is replaced the same way.
	JsonValue text = JsonValue::String("text");
	text.Append(JsonValue());
	CPPUNIT_ASSERT_EQUAL(std::string("[null]"), text.Serialize());
	JsonValue array = Parsed("[1, 2]");
	array.Set("k", JsonValue::Bool(true));
	CPPUNIT_ASSERT_EQUAL(std::string("{\"k\":true}"), array.Serialize());

	// Set replaces an existing member in place.
	object.Set("b", JsonValue::Number(2));
	object.Set("c", JsonValue::Number(3));
	object.Set("b", JsonValue::String("two"));
	CPPUNIT_ASSERT_EQUAL((size_t)3, object.Size());
	CPPUNIT_ASSERT_EQUAL(std::string("b"), object.Members()[1].key);
	CPPUNIT_ASSERT_EQUAL(std::string("{\"a\":1,\"b\":\"two\",\"c\":3}"),
		object.Serialize());

	// Set and Append return the value they added, to be built further.
	JsonValue& inner = object.Set("inner", JsonValue::Object());
	inner.Set("x", JsonValue::Bool(true));
	JsonValue& element = list.Append(JsonValue::Array());
	element.Append(JsonValue::Number(2));
	CPPUNIT_ASSERT_EQUAL(
		std::string("{\"a\":1,\"b\":\"two\",\"c\":3,\"inner\":{\"x\":true}}"),
		object.Serialize());
	CPPUNIT_ASSERT_EQUAL(std::string("[\"x\",[2]]"), list.Serialize());

	// A value can be added to itself; it is copied first.
	list.Append(list);
	CPPUNIT_ASSERT_EQUAL(std::string("[\"x\",[2],[\"x\",[2]]]"),
		list.Serialize());
	JsonValue small = JsonValue::Object();
	small.Set("n", JsonValue::Number(1));
	small.Set("self", small);
	CPPUNIT_ASSERT_EQUAL(std::string("{\"n\":1,\"self\":{\"n\":1}}"),
		small.Serialize());
	JsonValue scalar = JsonValue::String("x");
	scalar.Append(scalar);
	CPPUNIT_ASSERT_EQUAL(std::string("[\"x\"]"), scalar.Serialize());
	scalar = JsonValue::Number(1);
	scalar.Set("self", scalar);
	CPPUNIT_ASSERT_EQUAL(std::string("{\"self\":1}"), scalar.Serialize());

	// At out of range or on anything but an array gives null.
	CPPUNIT_ASSERT(list.At(3).IsNull());
	CPPUNIT_ASSERT(list.At(1000).IsNull());
	CPPUNIT_ASSERT(object.At(0).IsNull());
	CPPUNIT_ASSERT(JsonValue::Number(1).At(0).IsNull());

	// Find on anything but an object gives nullptr.
	CPPUNIT_ASSERT(list.Find("x") == nullptr);
	CPPUNIT_ASSERT(JsonValue().Find("a") == nullptr);
	CPPUNIT_ASSERT(JsonValue::String("a").Find("a") == nullptr);
	CPPUNIT_ASSERT(Parsed("[{\"a\": 1}]").Find("a") == nullptr);
	CPPUNIT_ASSERT(list.Members().empty());
	CPPUNIT_ASSERT_EQUAL(std::string(), list.StringAt("x", ""));
}


void
JsonTest::TestValueOffsets()
{
	std::string text = " {\"name\": \"Haiku\", \"list\": [1, [true, 22]]} ";
	JsonValue value = Parsed(text);

	// The root, without the whitespace around it.
	CPPUNIT_ASSERT_EQUAL((size_t)1, value.Offset());
	CPPUNIT_ASSERT_EQUAL(text.size() - 1, value.EndOffset());

	// A member's string value, including its quotes.
	const JsonValue* name = value.Find("name");
	CPPUNIT_ASSERT(name != nullptr);
	CPPUNIT_ASSERT_EQUAL(text.find("\"Haiku\""), name->Offset());
	CPPUNIT_ASSERT_EQUAL(name->Offset() + 7, name->EndOffset());
	CPPUNIT_ASSERT_EQUAL(std::string("\"Haiku\""), Spelling(text, *name));

	// A nested array and its elements.
	const JsonValue* list = value.Find("list");
	CPPUNIT_ASSERT(list != nullptr);
	CPPUNIT_ASSERT_EQUAL(std::string("[1, [true, 22]]"),
		Spelling(text, *list));
	const JsonValue& nested = list->At(1);
	CPPUNIT_ASSERT_EQUAL(text.find("[true"), nested.Offset());
	CPPUNIT_ASSERT_EQUAL(text.find("]]") + 1, nested.EndOffset());
	CPPUNIT_ASSERT_EQUAL(text.find("true"), nested.At(0).Offset());
	CPPUNIT_ASSERT_EQUAL(text.find("true") + 4, nested.At(0).EndOffset());
	CPPUNIT_ASSERT_EQUAL(text.find("22"), nested.At(1).Offset());
	CPPUNIT_ASSERT_EQUAL(text.find("22") + 2, nested.At(1).EndOffset());

	// A copy keeps the offsets of its original, also inside a built value.
	JsonValue built = JsonValue::Array();
	built.Append(*name);
	CPPUNIT_ASSERT_EQUAL(name->Offset(), built.At(0).Offset());
	CPPUNIT_ASSERT_EQUAL(name->EndOffset(), built.At(0).EndOffset());
}


void
JsonTest::TestMemberKeyOffsets()
{
	std::string text = "{\"top\": {\n\t\"inner\": 1}, \"second\": 2}";
	JsonValue value = Parsed(text);
	const std::vector<JsonMember>& members = value.Members();
	CPPUNIT_ASSERT_EQUAL((size_t)2, members.size());
	CPPUNIT_ASSERT_EQUAL((size_t)1, members[0].keyOffset);
	CPPUNIT_ASSERT_EQUAL(text.find("\"second\""), members[1].keyOffset);
	const std::vector<JsonMember>& inner = members[0].value.Members();
	CPPUNIT_ASSERT_EQUAL((size_t)1, inner.size());
	CPPUNIT_ASSERT_EQUAL(text.find("\"inner\""), inner[0].keyOffset);

	// Set keeps an existing member's key offset; a new member has 0.
	value.Set("second", JsonValue::Number(3));
	value.Set("third", JsonValue::Number(4));
	CPPUNIT_ASSERT_EQUAL(text.find("\"second\""),
		value.Members()[1].keyOffset);
	CPPUNIT_ASSERT_EQUAL((size_t)0, value.Members()[2].keyOffset);
}


void
JsonTest::TestBuilderOffsetsAreZero()
{
	JsonValue values[] = {
		JsonValue(),
		JsonValue::Bool(true),
		JsonValue::Number(1.5),
		JsonValue::String("text"),
		JsonValue::Array(),
		JsonValue::Object()
	};
	for (const JsonValue& value : values) {
		CPPUNIT_ASSERT_EQUAL((size_t)0, value.Offset());
		CPPUNIT_ASSERT_EQUAL((size_t)0, value.EndOffset());
	}

	JsonValue object;
	JsonValue& list = object.Set("list", JsonValue::Array());
	list.Append(JsonValue::Number(2));
	CPPUNIT_ASSERT_EQUAL((size_t)0, object.Offset());
	CPPUNIT_ASSERT_EQUAL((size_t)0, object.EndOffset());
	CPPUNIT_ASSERT_EQUAL((size_t)0, object.Members()[0].keyOffset);
	CPPUNIT_ASSERT_EQUAL((size_t)0, list.Offset());
	CPPUNIT_ASSERT_EQUAL((size_t)0, list.At(0).EndOffset());

	// A parsed value that Set or Append turns into a container is a built
	// one from then on.
	JsonValue parsed = Parsed("  null");
	CPPUNIT_ASSERT_EQUAL((size_t)2, parsed.Offset());
	parsed.Append(JsonValue::Number(1));
	CPPUNIT_ASSERT_EQUAL((size_t)0, parsed.Offset());
	CPPUNIT_ASSERT_EQUAL((size_t)0, parsed.EndOffset());
}


void
JsonTest::TestDepthLimit()
{
	// 512 nested arrays are fine, 513 are not.
	std::string deepest = std::string(512, '[') + std::string(512, ']');
	JsonValue value = Parsed(deepest);
	const JsonValue* level = &value;
	for (int32_t i = 1; i < 512; i++) {
		CPPUNIT_ASSERT_EQUAL((size_t)1, level->Size());
		level = &level->At(0);
	}
	CPPUNIT_ASSERT(level->IsArray());
	CPPUNIT_ASSERT_EQUAL((size_t)0, level->Size());
	CPPUNIT_ASSERT_EQUAL(deepest, value.Serialize());

	CPPUNIT_ASSERT_EQUAL(std::string("line 1, column 513 (offset 512): "
		"nesting deeper than 512 levels"),
		ErrorMessage(std::string(513, '[') + std::string(513, ']')));

	// The same for objects.
	std::string objects;
	for (int32_t i = 0; i < 512; i++)
		objects += "{\"a\":";
	Parsed(objects + "1" + std::string(512, '}'));
	CPPUNIT_ASSERT_EQUAL(std::string("line 1, column 2561 (offset 2560): "
		"nesting deeper than 512 levels"),
		ErrorMessage(objects + "{\"a\":1" + std::string(513, '}')));
}


CppUnit::Test*
JsonTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("JsonTest");
	suite->addTest(new CppUnit::TestCaller<JsonTest>("ParseObject",
		&JsonTest::TestParseObject));
	suite->addTest(new CppUnit::TestCaller<JsonTest>("ParseArray",
		&JsonTest::TestParseArray));
	suite->addTest(new CppUnit::TestCaller<JsonTest>("ParseScalars",
		&JsonTest::TestParseScalars));
	suite->addTest(new CppUnit::TestCaller<JsonTest>("ParseStrings",
		&JsonTest::TestParseStrings));
	suite->addTest(new CppUnit::TestCaller<JsonTest>("ParseErrors",
		&JsonTest::TestParseErrors));
	suite->addTest(new CppUnit::TestCaller<JsonTest>("ErrorLineColumn",
		&JsonTest::TestErrorLineColumn));
	suite->addTest(new CppUnit::TestCaller<JsonTest>("MemberOrder",
		&JsonTest::TestMemberOrder));
	suite->addTest(new CppUnit::TestCaller<JsonTest>("DuplicateKeys",
		&JsonTest::TestDuplicateKeys));
	suite->addTest(new CppUnit::TestCaller<JsonTest>("SerializeEscapes",
		&JsonTest::TestSerializeEscapes));
	suite->addTest(new CppUnit::TestCaller<JsonTest>("SerializeNumbers",
		&JsonTest::TestSerializeNumbers));
	suite->addTest(new CppUnit::TestCaller<JsonTest>("NumberText",
		&JsonTest::TestNumberText));
	suite->addTest(new CppUnit::TestCaller<JsonTest>("RoundTrip",
		&JsonTest::TestRoundTrip));
	suite->addTest(new CppUnit::TestCaller<JsonTest>("Builders",
		&JsonTest::TestBuilders));
	suite->addTest(new CppUnit::TestCaller<JsonTest>("ValueOffsets",
		&JsonTest::TestValueOffsets));
	suite->addTest(new CppUnit::TestCaller<JsonTest>("MemberKeyOffsets",
		&JsonTest::TestMemberKeyOffsets));
	suite->addTest(new CppUnit::TestCaller<JsonTest>(
		"BuilderOffsetsAreZero", &JsonTest::TestBuilderOffsetsAreZero));
	suite->addTest(new CppUnit::TestCaller<JsonTest>("DepthLimit",
		&JsonTest::TestDepthLimit));
	return suite;
}
