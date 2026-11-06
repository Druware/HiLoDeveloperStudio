/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "AtomicFile.h"

#include <Directory.h>
#include <Entry.h>
#include <File.h>
#include <Node.h>
#include <String.h>
#include <fs_attr.h>
#include <sys/stat.h>
#include <vector>


static status_t
WriteTemporaryFile(const BDirectory& directory, const char* name,
	const entry_ref& original, const char* text, size_t length)
{
	BFile file(&directory, name,
		B_WRITE_ONLY | B_CREATE_FILE | B_FAIL_IF_EXISTS);
	status_t status = file.InitCheck();
	if (status != B_OK)
		return status;

	ssize_t written = file.Write(text, length);
	if (written < 0)
		return written;
	if ((size_t)written != length)
		return B_IO_ERROR;

	// The original may not exist, or have been deleted meanwhile; then
	// there is nothing to copy and the rename creates it.
	BNode originalNode(&original);
	status = originalNode.InitCheck();
	if (status == B_ENTRY_NOT_FOUND)
		return file.Sync();
	if (status != B_OK)
		return status;

	mode_t permissions;
	status = originalNode.GetPermissions(&permissions);
	if (status == B_OK)
		status = file.SetPermissions(permissions);
	if (status != B_OK)
		return status;

	status = originalNode.RewindAttrs();
	char attributeName[B_ATTR_NAME_LENGTH];
	while (status == B_OK
		&& originalNode.GetNextAttrName(attributeName) == B_OK) {
		attr_info info;
		status = originalNode.GetAttrInfo(attributeName, &info);
		if (status != B_OK)
			break;

		std::vector<char> data(info.size > 0 ? info.size : 1);
		ssize_t bytes = originalNode.ReadAttr(attributeName, info.type, 0,
			data.data(), info.size);
		if (bytes == info.size) {
			bytes = file.WriteAttr(attributeName, info.type, 0, data.data(),
				info.size);
		}
		if (bytes < 0)
			status = bytes;
		else if (bytes != info.size)
			status = B_IO_ERROR;
	}
	if (status != B_OK)
		return status;

	return file.Sync();
}


status_t
WriteFileAtomically(const entry_ref& ref, const char* text, size_t length)
{
	BDirectory directory;
	status_t status = BEntry(&ref).GetParent(&directory);
	if (status != B_OK)
		return status;

	BString tempName;
	tempName << "." << ref.name << ".hctmp";
	BEntry tempEntry(&directory, tempName.String());
	status = tempEntry.InitCheck();
	if (status != B_OK)
		return status;
	if (tempEntry.Exists()) {
		status = tempEntry.Remove();
		if (status != B_OK)
			return status;
	}

	status = WriteTemporaryFile(directory, tempName.String(), ref, text,
		length);
	if (status == B_OK) {
		status = tempEntry.SetTo(&directory, tempName.String());
		if (status == B_OK)
			status = tempEntry.Rename(ref.name, true);
	}
	if (status != B_OK)
		BEntry(&directory, tempName.String()).Remove();
	return status;
}
