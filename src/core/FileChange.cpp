/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "FileChange.h"


namespace HiLo {


bool
operator==(const FileStamp& a, const FileStamp& b)
{
	if (!a.exists || !b.exists)
		return a.exists == b.exists;
	return a.modificationTime == b.modificationTime && a.size == b.size;
}


bool
operator!=(const FileStamp& a, const FileStamp& b)
{
	return !(a == b);
}


DiskChange
ClassifyDiskChange(const FileStamp& recorded, const FileStamp& current,
	bool documentModified)
{
	if (!recorded.exists)
		return DiskChange::None;
	if (!current.exists)
		return DiskChange::Deleted;
	if (recorded == current)
		return DiskChange::None;
	return documentModified
		? DiskChange::AskToReload : DiskChange::ReloadSilently;
}


}	// namespace HiLo
