/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef PLURAL_TEXT_H
#define PLURAL_TEXT_H


#include <String.h>
#include <SupportDefs.h>


// The count formatted by a translated ICU plural pattern, such as
// B_TRANSLATE("{0, plural, one{# file} other{# files}}"), with the number
// in the conventions of the user's language. A pattern ICU rejects (a
// broken translation) gives the bare number.
BString PluralText(const char* pattern, int32 count);


#endif	// PLURAL_TEXT_H
