/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "PluralText.h"

#include <StringFormat.h>


BString
PluralText(const char* pattern, int32 count)
{
	BStringFormat format(pattern);
	BString text;
	// Format() appends to the buffer and fails when the pattern did not
	// parse.
	if (format.Format(text, count) != B_OK) {
		text.Truncate(0);
		text << count;
	}
	return text;
}
