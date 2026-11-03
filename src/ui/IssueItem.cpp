/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "IssueItem.h"

#include <Catalog.h>
#include <string.h>


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "IssueItem"


static const char*
SeverityLabel(HaikuCode::Severity severity)
{
	switch (severity) {
		case HaikuCode::Severity::Note:
			return B_TRANSLATE("note");
		case HaikuCode::Severity::Warning:
			return B_TRANSLATE("warning");
		case HaikuCode::Severity::Error:
			break;
	}
	return B_TRANSLATE("error");
}


static BString
IssueLabel(const char* path, int32 line, HaikuCode::Severity severity,
	const char* message)
{
	if (path[0] == '\0') {
		BString label(B_TRANSLATE("%severity%: %message%"));
		label.ReplaceFirst("%severity%", SeverityLabel(severity));
		label.ReplaceFirst("%message%", message);
		return label;
	}

	const char* baseName = strrchr(path, '/');
	baseName = baseName != NULL ? baseName + 1 : path;

	BString lineText;
	lineText << line;

	BString label(B_TRANSLATE("%severity%: %file%:%line%: %message%"));
	label.ReplaceFirst("%severity%", SeverityLabel(severity));
	label.ReplaceFirst("%file%", baseName);
	label.ReplaceFirst("%line%", lineText);
	label.ReplaceFirst("%message%", message);
	return label;
}


IssueItem::IssueItem(const char* path, int32 line, int32 column,
	HaikuCode::Severity severity, const char* message)
	:
	BStringItem(IssueLabel(path, line, severity, message).String()),
	fPath(path),
	fLine(line),
	fColumn(column),
	fSeverity(severity),
	fMessage(message)
{
}


const char*
IssueItem::Path() const
{
	return fPath.String();
}


int32
IssueItem::Line() const
{
	return fLine;
}


int32
IssueItem::Column() const
{
	return fColumn;
}


HaikuCode::Severity
IssueItem::Severity() const
{
	return fSeverity;
}


const char*
IssueItem::Message() const
{
	return fMessage.String();
}
