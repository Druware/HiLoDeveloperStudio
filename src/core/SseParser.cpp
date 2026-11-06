/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "SseParser.h"


namespace HiLo {


SseParser::SseParser()
{
}


bool
SseParser::AddLine(const std::string& line)
{
	std::string text = line;
	if (!text.empty() && text.back() == '\r')
		text.pop_back();

	if (text.empty())
		return _Dispatch();
	if (text[0] == ':')
		return false;

	size_t colon = text.find(':');
	if (colon == std::string::npos) {
		fStrayLines.push_back(text);
		return false;
	}

	std::string field = text.substr(0, colon);
	size_t valueStart = colon + 1;
	if (valueStart < text.size() && text[valueStart] == ' ')
		valueStart++;
	std::string value = text.substr(valueStart);

	if (field == "event")
		fEventType = value;
	else if (field == "data")
		fData += value + "\n";
	else if (field != "id" && field != "retry")
		fStrayLines.push_back(text);
	return false;
}


bool
SseParser::NextEvent(SseEvent& event)
{
	if (fReady.empty())
		return false;
	event = fReady.front();
	fReady.pop_front();
	return true;
}


void
SseParser::Finish()
{
	_Dispatch();
}


const std::vector<std::string>&
SseParser::StrayLines() const
{
	return fStrayLines;
}


bool
SseParser::_Dispatch()
{
	bool ready = !fData.empty();
	if (ready) {
		fData.pop_back();
		fReady.push_back({ fEventType, fData });
	}
	fEventType.clear();
	fData.clear();
	return ready;
}


} // namespace HiLo
