/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "IssueItem.h"

#include <Catalog.h>
#include <string.h>


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "IssueItem"


static const char*
SeverityLabel(HiLo::Severity severity)
{
	switch (severity) {
		case HiLo::Severity::Note:
			return B_TRANSLATE("note");
		case HiLo::Severity::Warning:
			return B_TRANSLATE("warning");
		case HiLo::Severity::Error:
			break;
	}
	return B_TRANSLATE("error");
}


static BString
IssueLabel(const char* path, int32 line, HiLo::Severity severity,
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
	HiLo::Severity severity, const char* message, bool fromLanguageServer)
	:
	BStringItem(IssueLabel(path, line, severity, message).String()),
	fPath(path),
	fLine(line),
	fColumn(column),
	fSeverity(severity),
	fMessage(message),
	fFromLanguageServer(fromLanguageServer)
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


HiLo::Severity
IssueItem::Severity() const
{
	return fSeverity;
}


const char*
IssueItem::Message() const
{
	return fMessage.String();
}


bool
IssueItem::IsFromLanguageServer() const
{
	return fFromLanguageServer;
}
