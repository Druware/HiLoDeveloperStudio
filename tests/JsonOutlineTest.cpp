/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "JsonOutlineTest.h"

#include <cstdint>
#include <string>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "Json.h"
#include "JsonOutline.h"
#include "TestPrinters.h"


using namespace HiLo;


// The rows of text, which must parse.
static std::vector<JsonOutlineRow>
RowsOf(const std::string& text)
{
	JsonValue root;
	std::string error;
	bool parsed = ParseJson(text, root, error);
	CPPUNIT_ASSERT_MESSAGE(error, parsed);
	return JsonOutlineRows(root);
}


// Compares row with the expected values; a failure names the row's path.
static void
CheckRow(const JsonOutlineRow& row, const std::string& path, int32_t depth,
	const std::string& key, int32_t index, JsonOutlineKind kind,
	int32_t childCount, const std::string& text, int32_t offset)
{
	std::string message = "row \"" + path + "\"";
	CPPUNIT_ASSERT_EQUAL_MESSAGE(message, path, row.path);
	CPPUNIT_ASSERT_EQUAL_MESSAGE(message, depth, row.depth);
	CPPUNIT_ASSERT_EQUAL_MESSAGE(message, key, row.key);
	CPPUNIT_ASSERT_EQUAL_MESSAGE(message, index, row.index);
	CPPUNIT_ASSERT_EQUAL_MESSAGE(message, kind, row.kind);
	CPPUNIT_ASSERT_EQUAL_MESSAGE(message, childCount, row.childCount);
	CPPUNIT_ASSERT_EQUAL_MESSAGE(message, text, row.text);
	CPPUNIT_ASSERT_EQUAL_MESSAGE(message, offset, row.offset);
}


JsonOutlineTest::JsonOutlineTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
JsonOutlineTest::TestNested()
{
	std::string text = "{\"name\": \"x\", \"nested\": {\"a\": 1, "
		"\"b\": [true, null]}, \"list\": []}";
	std::vector<JsonOutlineRow> rows = RowsOf(text);
	CPPUNIT_ASSERT_EQUAL((size_t)8, rows.size());

	CheckRow(rows[0], "", 0, "", -1, JsonOutlineKind::Object, 3, "", 0);
	CheckRow(rows[1], "/name", 1, "name", -1, JsonOutlineKind::String, 0,
		"\"x\"", (int32_t)text.find("\"x\""));
	CheckRow(rows[2], "/nested", 1, "nested", -1, JsonOutlineKind::Object,
		2, "", (int32_t)text.find("{\"a\""));
	CheckRow(rows[3], "/nested/a", 2, "a", -1, JsonOutlineKind::Number, 0,
		"1", (int32_t)text.find("1"));
	CheckRow(rows[4], "/nested/b", 2, "b", -1, JsonOutlineKind::Array, 2,
		"", (int32_t)text.find("[true"));
	CheckRow(rows[5], "/nested/b/0", 3, "", 0, JsonOutlineKind::Bool, 0,
		"true", (int32_t)text.find("true"));
	CheckRow(rows[6], "/nested/b/1", 3, "", 1, JsonOutlineKind::Null, 0,
		"null", (int32_t)text.find("null"));
	CheckRow(rows[7], "/list", 1, "list", -1, JsonOutlineKind::Array, 0, "",
		(int32_t)text.find("[]"));
}


void
JsonOutlineTest::TestScalars()
{
	// A string keeps its escapes and its UTF-8 as the source has them.
	std::string text = "\"a\\\"b\\\\c\\nd \xC3\xA9\"";
	std::vector<JsonOutlineRow> rows = RowsOf(text);
	CPPUNIT_ASSERT_EQUAL((size_t)1, rows.size());
	CheckRow(rows[0], "", 0, "", -1, JsonOutlineKind::String, 0, text, 0);

	// A number as it was spelled.
	rows = RowsOf("1.50e2");
	CPPUNIT_ASSERT_EQUAL((size_t)1, rows.size());
	CheckRow(rows[0], "", 0, "", -1, JsonOutlineKind::Number, 0, "1.50e2",
		0);
	rows = RowsOf("-0");
	CPPUNIT_ASSERT_EQUAL((size_t)1, rows.size());
	CheckRow(rows[0], "", 0, "", -1, JsonOutlineKind::Number, 0, "-0", 0);

	// The offset skips the whitespace before the value.
	rows = RowsOf("  true\n");
	CPPUNIT_ASSERT_EQUAL((size_t)1, rows.size());
	CheckRow(rows[0], "", 0, "", -1, JsonOutlineKind::Bool, 0, "true", 2);
	rows = RowsOf("false");
	CPPUNIT_ASSERT_EQUAL((size_t)1, rows.size());
	CheckRow(rows[0], "", 0, "", -1, JsonOutlineKind::Bool, 0, "false", 0);
	rows = RowsOf("null");
	CPPUNIT_ASSERT_EQUAL((size_t)1, rows.size());
	CheckRow(rows[0], "", 0, "", -1, JsonOutlineKind::Null, 0, "null", 0);
}


void
JsonOutlineTest::TestRootArray()
{
	std::string text = "[10, \"s\", {\"k\": false}]";
	std::vector<JsonOutlineRow> rows = RowsOf(text);
	CPPUNIT_ASSERT_EQUAL((size_t)5, rows.size());

	CheckRow(rows[0], "", 0, "", -1, JsonOutlineKind::Array, 3, "", 0);
	CheckRow(rows[1], "/0", 1, "", 0, JsonOutlineKind::Number, 0, "10",
		(int32_t)text.find("10"));
	CheckRow(rows[2], "/1", 1, "", 1, JsonOutlineKind::String, 0, "\"s\"",
		(int32_t)text.find("\"s\""));
	CheckRow(rows[3], "/2", 1, "", 2, JsonOutlineKind::Object, 1, "",
		(int32_t)text.find("{"));
	CheckRow(rows[4], "/2/k", 2, "k", -1, JsonOutlineKind::Bool, 0, "false",
		(int32_t)text.find("false"));
}


void
JsonOutlineTest::TestEmptyContainers()
{
	// Empty containers have no rows below them.
	std::string text = "{\"o\": {}, \"a\": []}";
	std::vector<JsonOutlineRow> rows = RowsOf(text);
	CPPUNIT_ASSERT_EQUAL((size_t)3, rows.size());

	CheckRow(rows[0], "", 0, "", -1, JsonOutlineKind::Object, 2, "", 0);
	CheckRow(rows[1], "/o", 1, "o", -1, JsonOutlineKind::Object, 0, "",
		(int32_t)text.find("{}"));
	CheckRow(rows[2], "/a", 1, "a", -1, JsonOutlineKind::Array, 0, "",
		(int32_t)text.find("[]"));

	rows = RowsOf("[]");
	CPPUNIT_ASSERT_EQUAL((size_t)1, rows.size());
	CheckRow(rows[0], "", 0, "", -1, JsonOutlineKind::Array, 0, "", 0);
}


void
JsonOutlineTest::TestPathEscapes()
{
	// "~" is escaped before "/", so that "~1" does not become "/".
	std::string text = "{\"a/b\": 1, \"~\": 2, \"~1\": {\"/\": 3}}";
	std::vector<JsonOutlineRow> rows = RowsOf(text);
	CPPUNIT_ASSERT_EQUAL((size_t)5, rows.size());

	CheckRow(rows[1], "/a~1b", 1, "a/b", -1, JsonOutlineKind::Number, 0,
		"1", (int32_t)text.find("1"));
	CheckRow(rows[2], "/~0", 1, "~", -1, JsonOutlineKind::Number, 0, "2",
		(int32_t)text.find("2"));
	CheckRow(rows[3], "/~01", 1, "~1", -1, JsonOutlineKind::Object, 1, "",
		(int32_t)text.find("{\"/\""));
	CheckRow(rows[4], "/~01/~1", 2, "/", -1, JsonOutlineKind::Number, 0,
		"3", (int32_t)text.find("3"));
}


void
JsonOutlineTest::TestWhitespace()
{
	std::string compact = "{\"a\":[1,{\"b\":\"c\"}],\"d\":null}";
	std::string spaced = "{\n\t\"a\": [\n\t\t1,\n\t\t{ \"b\": \"c\" }\n\t],"
		"\n\t\"d\": null\n}\n";
	std::vector<JsonOutlineRow> compactRows = RowsOf(compact);
	std::vector<JsonOutlineRow> spacedRows = RowsOf(spaced);
	CPPUNIT_ASSERT_EQUAL((size_t)6, compactRows.size());
	CPPUNIT_ASSERT_EQUAL(compactRows.size(), spacedRows.size());

	for (size_t i = 0; i < compactRows.size(); i++) {
		const JsonOutlineRow& row = compactRows[i];
		CheckRow(spacedRows[i], row.path, row.depth, row.key, row.index,
			row.kind, row.childCount, row.text, spacedRows[i].offset);
	}

	// The offsets are those of each text.
	CPPUNIT_ASSERT_EQUAL((int32_t)compact.find("[1"), compactRows[1].offset);
	CPPUNIT_ASSERT_EQUAL((int32_t)spaced.find("[\n"), spacedRows[1].offset);
	CPPUNIT_ASSERT_EQUAL((int32_t)compact.find("null"),
		compactRows[5].offset);
	CPPUNIT_ASSERT_EQUAL((int32_t)spaced.find("null"), spacedRows[5].offset);
	CPPUNIT_ASSERT_EQUAL((int32_t)spaced.find("{ \"b\""),
		spacedRows[3].offset);
}


CppUnit::Test*
JsonOutlineTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("JsonOutlineTest");
	suite->addTest(new CppUnit::TestCaller<JsonOutlineTest>("Nested",
		&JsonOutlineTest::TestNested));
	suite->addTest(new CppUnit::TestCaller<JsonOutlineTest>("Scalars",
		&JsonOutlineTest::TestScalars));
	suite->addTest(new CppUnit::TestCaller<JsonOutlineTest>("RootArray",
		&JsonOutlineTest::TestRootArray));
	suite->addTest(new CppUnit::TestCaller<JsonOutlineTest>(
		"EmptyContainers", &JsonOutlineTest::TestEmptyContainers));
	suite->addTest(new CppUnit::TestCaller<JsonOutlineTest>("PathEscapes",
		&JsonOutlineTest::TestPathEscapes));
	suite->addTest(new CppUnit::TestCaller<JsonOutlineTest>("Whitespace",
		&JsonOutlineTest::TestWhitespace));
	return suite;
}
