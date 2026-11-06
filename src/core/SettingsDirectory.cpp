/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "SettingsDirectory.h"

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>


namespace HiLo {


static bool
Fail(const std::string& path, std::string& error)
{
	error = path + ": " + std::strerror(errno);
	return false;
}


static bool
Exists(const std::string& path)
{
	struct stat status;
	return lstat(path.c_str(), &status) == 0;
}


// The names in the directory, without "." and "..".
static bool
ListDirectory(const std::string& path, std::vector<std::string>& names,
	std::string& error)
{
	names.clear();
	DIR* directory = opendir(path.c_str());
	if (directory == nullptr)
		return Fail(path, error);
	while (dirent* entry = readdir(directory)) {
		if (std::strcmp(entry->d_name, ".") != 0
			&& std::strcmp(entry->d_name, "..") != 0) {
			names.push_back(entry->d_name);
		}
	}
	closedir(directory);
	return true;
}


static bool
CopyFile(const std::string& source, const std::string& target, mode_t mode,
	std::string& error)
{
	int input = open(source.c_str(), O_RDONLY);
	if (input < 0)
		return Fail(source, error);
	int output = open(target.c_str(), O_WRONLY | O_CREAT | O_EXCL, mode);
	if (output < 0) {
		Fail(target, error);
		close(input);
		return false;
	}

	bool copied = true;
	char buffer[16384];
	while (copied) {
		ssize_t bytesRead = read(input, buffer, sizeof(buffer));
		if (bytesRead < 0 && errno == EINTR)
			continue;
		if (bytesRead < 0) {
			copied = Fail(source, error);
			break;
		}
		if (bytesRead == 0)
			break;
		ssize_t offset = 0;
		while (offset < bytesRead) {
			ssize_t written = write(output, buffer + offset,
				bytesRead - offset);
			if (written < 0 && errno == EINTR)
				continue;
			if (written < 0) {
				copied = Fail(target, error);
				break;
			}
			offset += written;
		}
	}

	close(input);
	if (close(output) != 0 && copied)
		copied = Fail(target, error);
	return copied;
}


static bool CopyTree(const std::string& source, const std::string& target,
	std::string& error);


// Copies what the directory source holds into the directory target.
static bool
CopyEntries(const std::string& source, const std::string& target,
	std::string& error)
{
	std::vector<std::string> names;
	if (!ListDirectory(source, names, error))
		return false;
	for (const std::string& name : names) {
		if (!CopyTree(source + "/" + name, target + "/" + name, error))
			return false;
	}
	return true;
}


// Copies the entry at source to target, which does not exist; symbolic
// links are copied as links, not followed, and entries that are neither
// files, directories nor links are left out.
static bool
CopyTree(const std::string& source, const std::string& target,
	std::string& error)
{
	struct stat status;
	if (lstat(source.c_str(), &status) != 0)
		return Fail(source, error);
	const mode_t mode = status.st_mode & 07777;

	if (S_ISLNK(status.st_mode)) {
		std::vector<char> link(status.st_size > 0 ? status.st_size + 1 : 1024);
		ssize_t length = readlink(source.c_str(), link.data(), link.size());
		if (length < 0)
			return Fail(source, error);
		if (symlink(std::string(link.data(), length).c_str(), target.c_str())
				!= 0) {
			return Fail(target, error);
		}
		return true;
	}

	if (S_ISREG(status.st_mode))
		return CopyFile(source, target, mode, error);

	if (!S_ISDIR(status.st_mode))
		return true;

	if (mkdir(target.c_str(), mode | S_IRWXU) != 0)
		return Fail(target, error);
	if (!CopyEntries(source, target, error))
		return false;
	if (chmod(target.c_str(), mode) != 0)
		return Fail(target, error);
	return true;
}


// Removes the partial copy that CopyTree() made at path; symbolic links are
// removed, not followed.
static void
RemoveTree(const std::string& path)
{
	struct stat status;
	if (lstat(path.c_str(), &status) != 0)
		return;
	if (!S_ISDIR(status.st_mode)) {
		unlink(path.c_str());
		return;
	}
	chmod(path.c_str(), S_IRWXU);
	std::vector<std::string> names;
	std::string error;
	if (ListDirectory(path, names, error)) {
		for (const std::string& name : names)
			RemoveTree(path + "/" + name);
	}
	rmdir(path.c_str());
}


bool
MigrateSettingsDirectory(const std::string& settingsRoot, bool& migrated,
	std::string& error)
{
	migrated = false;
	error.clear();

	const std::string target = settingsRoot + "/" + kSettingsDirectoryName;
	const std::string legacy = settingsRoot + "/"
		+ kLegacySettingsDirectoryName;
	struct stat status;
	if (Exists(target) || stat(legacy.c_str(), &status) != 0
		|| !S_ISDIR(status.st_mode)) {
		return true;
	}

	// A legacy directory that is a link is copied from where it leads, so
	// that the copy shares nothing with it.
	char* resolved = realpath(legacy.c_str(), nullptr);
	if (resolved == nullptr)
		return Fail(legacy, error);
	const std::string source = resolved;
	std::free(resolved);

	std::string temporary = target + ".migrating-XXXXXX";
	if (mkdtemp(&temporary[0]) == nullptr)
		return Fail(temporary, error);
	bool copied = CopyEntries(source, temporary, error);
	if (copied && chmod(temporary.c_str(), status.st_mode & 07777) != 0)
		copied = Fail(temporary, error);
	if (!copied) {
		RemoveTree(temporary);
		return false;
	}
	if (rename(temporary.c_str(), target.c_str()) != 0) {
		Fail(target, error);
		RemoveTree(temporary);
		return false;
	}
	migrated = true;
	return true;
}


} // namespace HiLo
