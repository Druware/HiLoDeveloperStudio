/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef LSP_FRAMING_H
#define LSP_FRAMING_H


#include <cstddef>
#include <string>


namespace HiLo {


// The base protocol of the Language Server Protocol: each message is a
// header part of "Name: value\r\n" fields ended by an empty "\r\n", then
// a body of exactly Content-Length bytes (UTF-8 JSON).


// The body with its header: "Content-Length: <bytes>\r\n\r\n<body>".
std::string		LspFrame(const std::string& body);


// Splits the bytes a server writes into message bodies. The bytes may come
// in chunks of any size; Next() hands out each body once it is complete.
// Header names are matched without regard to letter case, Content-Type and
// unknown fields are ignored, and a header part whose lines end in a bare
// "\n" is accepted as well. A header part without a valid Content-Length,
// one longer than kMaxHeaderLength and a body longer than kMaxBodyLength
// make the stream invalid for good: the reader cannot find the next
// message, and the server is to be stopped.
class LspFrameReader {
public:
	enum class Status {
		Message,
		Incomplete,
		Invalid
	};

	static	constexpr size_t	kMaxHeaderLength = 8 * 1024;
	static	constexpr size_t	kMaxBodyLength = 256 * 1024 * 1024;

								LspFrameReader();

			// Appends bytes read from the server.
			void				Add(const char* data, size_t length);
			void				Add(const std::string& data);

			// Message: body holds the next message's body, which is taken
			// out of the buffer. Incomplete: more bytes are needed. Invalid:
			// error says why, and every later call returns Invalid again.
			Status				Next(std::string& body, std::string& error);

			// The bytes received and not yet handed out.
			size_t				BufferedLength() const;

private:
			Status				_Fail(const std::string& reason,
									std::string& error);

			std::string			fBuffer;
			size_t				fBodyLength;
									// Of the message whose header was read,
									// while fHaveHeader.
			bool				fHaveHeader;
			bool				fInvalid;
			std::string			fError;
};


} // namespace HiLo


#endif // LSP_FRAMING_H
