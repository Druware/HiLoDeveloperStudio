/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef FILE_CHANGE_H
#define FILE_CHANGE_H


#include <cstdint>


namespace HaikuCode {


// What the editor records of a file on disk when it loads or saves it, and
// reads again to notice changes made outside HaikuCode. A change of either
// the modification time or the size counts as a change.
struct FileStamp {
	bool			exists = false;
		// False for a missing file, and for one never stamped.
	int64_t			modificationTime = 0;
		// Only compared; the editor stores seconds since the epoch.
	int64_t			size = 0;
};


bool operator==(const FileStamp& a, const FileStamp& b);
	// Two missing stamps are equal whatever their other fields hold.
bool operator!=(const FileStamp& a, const FileStamp& b);


enum class DiskChange {
	None,
	ReloadSilently,
	AskToReload,
	Deleted
};


// What an open document does about its file: nothing while the file is as
// recorded; Deleted when it went missing; otherwise a reload, silent for an
// unmodified document and asked for a modified one. A recorded stamp that
// never existed (a file not yet saved) yields None whatever is on disk.
DiskChange ClassifyDiskChange(const FileStamp& recorded,
	const FileStamp& current, bool documentModified);


}	// namespace HaikuCode


#endif	// FILE_CHANGE_H
