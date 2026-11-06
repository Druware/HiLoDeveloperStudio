/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef SETTINGS_DIRECTORY_H
#define SETTINGS_DIRECTORY_H


#include <string>


namespace HiLo {


// The directory in the user's settings directory that holds the settings
// file and the saved chat conversations.
const char* const kSettingsDirectoryName = "HiLo";

// The one that HaikuCode, HiLo's earlier name, used.
const char* const kLegacySettingsDirectoryName = "HaikuCode";

// The directory of the saved chat conversations, in the settings directory.
const char* const kConversationsDirectoryName = "Conversations";


// When settingsRoot holds no kSettingsDirectoryName but a
// kLegacySettingsDirectoryName, copies the whole legacy tree (files,
// directories and symbolic links, with their permissions) into
// kSettingsDirectoryName and leaves the legacy one as it is. The copy is
// made under a temporary name and renamed when it is complete, so that a
// copy that fails leaves no kSettingsDirectoryName behind and is tried again
// at the next start. migrated tells whether a copy was made; finding nothing
// to copy is not a failure. Returns false and sets error when the copy
// fails.
bool			MigrateSettingsDirectory(const std::string& settingsRoot,
					bool& migrated, std::string& error);


} // namespace HiLo


#endif // SETTINGS_DIRECTORY_H
