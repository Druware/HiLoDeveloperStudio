/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef ATOMIC_FILE_H
#define ATOMIC_FILE_H


#include <SupportDefs.h>


struct entry_ref;


// Writes length bytes of text to the file of ref: into a temporary file
// "."<name>".hctmp" next to it, which gets the permissions and attributes
// (the MIME type among them) of the file it replaces when that exists, and
// is then renamed over it, so that a failure never leaves a half-written
// file. The directory must exist; a file that does not exist yet is
// created.
status_t		WriteFileAtomically(const entry_ref& ref, const char* text,
					size_t length);


#endif	// ATOMIC_FILE_H
