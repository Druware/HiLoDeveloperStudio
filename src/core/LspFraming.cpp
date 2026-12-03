/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "LspFraming.h"


namespace HiLo {


static std::string
Trimmed(const std::string& text)
{
	size_t start = text.find_first_not_of(" \t");
	if (start == std::string::npos)
		return std::string();
	size_t end = text.find_last_not_of(" \t");
	return text.substr(start, end - start + 1);
}


static std::string
Lowercase(std::string text)
{
	for (char& character : text) {
		if (character >= 'A' && character <= 'Z')
			character += 'a' - 'A';
	}
	return text;
}


std::string
LspFrame(const std::string& body)
{
	return "Content-Length: " + std::to_string(body.size()) + "\r\n\r\n"
		+ body;
}


LspFrameReader::LspFrameReader()
	:
	fBodyLength(0),
	fHaveHeader(false),
	fInvalid(false)
{
}


void
LspFrameReader::Add(const char* data, size_t length)
{
	if (!fInvalid)
		fBuffer.append(data, length);
}


void
LspFrameReader::Add(const std::string& data)
{
	Add(data.data(), data.size());
}


LspFrameReader::Status
LspFrameReader::Next(std::string& body, std::string& error)
{
	if (fInvalid) {
		error = fError;
		return Status::Invalid;
	}

	if (!fHaveHeader) {
		// The header part ends at the first empty line.
		size_t crlfEnd = fBuffer.find("\r\n\r\n");
		size_t lfEnd = fBuffer.find("\n\n");
		size_t end = crlfEnd;
		size_t separatorLength = 4;
		if (lfEnd < end) {
			end = lfEnd;
			separatorLength = 2;
		}
		if (end == std::string::npos) {
			if (fBuffer.size() > kMaxHeaderLength)
				return _Fail("a message header is longer than "
					+ std::to_string(kMaxHeaderLength) + " bytes", error);
			return Status::Incomplete;
		}
		if (end > kMaxHeaderLength) {
			return _Fail("a message header is longer than "
				+ std::to_string(kMaxHeaderLength) + " bytes", error);
		}

		bool haveLength = false;
		unsigned long long length = 0;
		size_t start = 0;
		std::string header = fBuffer.substr(0, end);
		while (start <= header.size()) {
			size_t lineEnd = header.find('\n', start);
			if (lineEnd == std::string::npos)
				lineEnd = header.size();
			std::string line = header.substr(start, lineEnd - start);
			start = lineEnd + 1;
			if (!line.empty() && line.back() == '\r')
				line.pop_back();

			size_t colon = line.find(':');
			if (colon == std::string::npos) {
				return _Fail("malformed message header line '" + line + "'",
					error);
			}
			if (Lowercase(Trimmed(line.substr(0, colon)))
					!= "content-length") {
				continue;
			}

			std::string value = Trimmed(line.substr(colon + 1));
			bool valid = !value.empty() && value.size() <= 12;
			length = 0;
			for (char digit : value) {
				if (digit < '0' || digit > '9') {
					valid = false;
					break;
				}
				length = length * 10 + (digit - '0');
			}
			if (!valid) {
				return _Fail("invalid Content-Length '" + value + "'",
					error);
			}
			if (length > kMaxBodyLength) {
				return _Fail("a message body of " + value
					+ " bytes is longer than "
					+ std::to_string(kMaxBodyLength) + " bytes", error);
			}
			haveLength = true;
		}
		if (!haveLength)
			return _Fail("a message header has no Content-Length", error);

		fBuffer.erase(0, end + separatorLength);
		fBodyLength = length;
		fHaveHeader = true;
	}

	if (fBuffer.size() < fBodyLength)
		return Status::Incomplete;

	body = fBuffer.substr(0, fBodyLength);
	fBuffer.erase(0, fBodyLength);
	fHaveHeader = false;
	fBodyLength = 0;
	return Status::Message;
}


size_t
LspFrameReader::BufferedLength() const
{
	return fBuffer.size();
}


LspFrameReader::Status
LspFrameReader::_Fail(const std::string& reason, std::string& error)
{
	fInvalid = true;
	fError = reason;
	fBuffer.clear();
	error = reason;
	return Status::Invalid;
}


} // namespace HiLo
