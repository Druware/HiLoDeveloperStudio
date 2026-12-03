/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "LspFramingTest.h"

#include <string>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "LspFraming.h"


using namespace HiLo;


// The bodies the reader hands out for text, fed in chunks of chunkSize
// bytes; the last status in status.
static std::vector<std::string>
ReadAll(const std::string& text, size_t chunkSize,
	LspFrameReader::Status& status, std::string& error)
{
	LspFrameReader reader;
	std::vector<std::string> bodies;
	status = LspFrameReader::Status::Incomplete;
	for (size_t offset = 0; offset < text.size(); offset += chunkSize) {
		reader.Add(text.substr(offset, chunkSize));
		std::string body;
		while ((status = reader.Next(body, error))
				== LspFrameReader::Status::Message) {
			bodies.push_back(body);
		}
		if (status == LspFrameReader::Status::Invalid)
			break;
	}
	return bodies;
}


LspFramingTest::LspFramingTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


// Content-Length counts bytes, not characters.
void
LspFramingTest::TestFramesByByteLength()
{
	CPPUNIT_ASSERT_EQUAL(std::string("Content-Length: 2\r\n\r\n{}"),
		LspFrame("{}"));
	std::string body = "{\"text\":\"\xc3\xa9\xf0\x9f\x98\x80\"}";
	CPPUNIT_ASSERT_EQUAL("Content-Length: " + std::to_string(body.size())
		+ "\r\n\r\n" + body, LspFrame(body));
	CPPUNIT_ASSERT_EQUAL(std::string("Content-Length: 0\r\n\r\n"),
		LspFrame(""));
}


void
LspFramingTest::TestReadsByteByByte()
{
	std::string body = "{\"id\":1,\"text\":\"\xc3\xa9\"}";
	std::string text = LspFrame(body) + LspFrame("[]");
	LspFrameReader::Status status;
	std::string error;
	std::vector<std::string> bodies = ReadAll(text, 1, status, error);
	CPPUNIT_ASSERT(status == LspFrameReader::Status::Incomplete);
	CPPUNIT_ASSERT(bodies == (std::vector<std::string>{ body, "[]" }));

	// A message cut short waits for the rest.
	LspFrameReader reader;
	reader.Add(text.substr(0, text.size() - 3));
	std::string next;
	CPPUNIT_ASSERT(reader.Next(next, error)
		== LspFrameReader::Status::Message);
	CPPUNIT_ASSERT(reader.Next(next, error)
		== LspFrameReader::Status::Incomplete);
	reader.Add(text.substr(text.size() - 3));
	CPPUNIT_ASSERT(reader.Next(next, error)
		== LspFrameReader::Status::Message);
	CPPUNIT_ASSERT_EQUAL(std::string("[]"), next);
	CPPUNIT_ASSERT_EQUAL((size_t)0, reader.BufferedLength());
}


void
LspFramingTest::TestReadsSeveralMessagesAtOnce()
{
	std::string text;
	std::vector<std::string> expected;
	for (int index = 0; index < 50; index++) {
		std::string body = "{\"id\":" + std::to_string(index) + "}";
		expected.push_back(body);
		text += LspFrame(body);
	}
	for (size_t chunkSize : { (size_t)7, (size_t)4096, text.size() }) {
		LspFrameReader::Status status;
		std::string error;
		CPPUNIT_ASSERT(ReadAll(text, chunkSize, status, error) == expected);
		CPPUNIT_ASSERT(status == LspFrameReader::Status::Incomplete);
	}
}


// Names in any letter case, Content-Type and unknown fields, blanks around
// the value and lines ended by a bare "\n".
void
LspFramingTest::TestHeaderFields()
{
	std::string text = "content-length:2\r\n"
		"Content-Type: application/vscode-jsonrpc; charset=utf-8\r\n"
		"\r\n{}"
		"X-Other: 1\r\nCONTENT-LENGTH:   3  \r\n\r\n[1]"
		"Content-Length: 4\n\nnull";
	LspFrameReader::Status status;
	std::string error;
	std::vector<std::string> bodies = ReadAll(text, text.size(), status,
		error);
	CPPUNIT_ASSERT_MESSAGE(error,
		bodies == (std::vector<std::string>{ "{}", "[1]", "null" }));
}


void
LspFramingTest::TestRejectsInvalidHeaders()
{
	const char* kInvalid[] = {
		"Content-Type: x\r\n\r\n{}",
		"Content-Length: two\r\n\r\n{}",
		"Content-Length: -2\r\n\r\n{}",
		"Content-Length:\r\n\r\n{}",
		"Content-Length: 99999999999999\r\n\r\n{}",
		"Content-Length: 268435457\r\n\r\n{}",
		"this is not the protocol\r\n\r\n"
	};
	for (const char* text : kInvalid) {
		LspFrameReader::Status status;
		std::string error;
		std::vector<std::string> bodies = ReadAll(text, 1000, status, error);
		CPPUNIT_ASSERT_MESSAGE(text, bodies.empty());
		CPPUNIT_ASSERT_MESSAGE(text,
			status == LspFrameReader::Status::Invalid);
		CPPUNIT_ASSERT_MESSAGE(text, !error.empty());
	}

	// A header part that does not end within the limit.
	std::string endless = "X-Padding: "
		+ std::string(LspFrameReader::kMaxHeaderLength, 'x');
	LspFrameReader::Status status;
	std::string error;
	ReadAll(endless, 512, status, error);
	CPPUNIT_ASSERT(status == LspFrameReader::Status::Invalid);
	CPPUNIT_ASSERT_MESSAGE(error, error.find("header") != std::string::npos);
}


void
LspFramingTest::TestInvalidForGood()
{
	LspFrameReader reader;
	reader.Add(LspFrame("{}") + "garbage\r\n\r\n" + LspFrame("[]"));
	std::string body;
	std::string error;
	CPPUNIT_ASSERT(reader.Next(body, error)
		== LspFrameReader::Status::Message);
	CPPUNIT_ASSERT_EQUAL(std::string("{}"), body);
	CPPUNIT_ASSERT(reader.Next(body, error)
		== LspFrameReader::Status::Invalid);
	std::string first = error;

	reader.Add(LspFrame("{}"));
	error.clear();
	CPPUNIT_ASSERT(reader.Next(body, error)
		== LspFrameReader::Status::Invalid);
	CPPUNIT_ASSERT_EQUAL(first, error);
	CPPUNIT_ASSERT_EQUAL((size_t)0, reader.BufferedLength());
}


CppUnit::Test*
LspFramingTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("LspFramingTest");
	suite->addTest(new CppUnit::TestCaller<LspFramingTest>(
		"FramesByByteLength", &LspFramingTest::TestFramesByByteLength));
	suite->addTest(new CppUnit::TestCaller<LspFramingTest>(
		"ReadsByteByByte", &LspFramingTest::TestReadsByteByByte));
	suite->addTest(new CppUnit::TestCaller<LspFramingTest>(
		"ReadsSeveralMessagesAtOnce",
		&LspFramingTest::TestReadsSeveralMessagesAtOnce));
	suite->addTest(new CppUnit::TestCaller<LspFramingTest>(
		"HeaderFields", &LspFramingTest::TestHeaderFields));
	suite->addTest(new CppUnit::TestCaller<LspFramingTest>(
		"RejectsInvalidHeaders", &LspFramingTest::TestRejectsInvalidHeaders));
	suite->addTest(new CppUnit::TestCaller<LspFramingTest>(
		"InvalidForGood", &LspFramingTest::TestInvalidForGood));
	return suite;
}
