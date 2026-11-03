/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef VERSION_H
#define VERSION_H


#include <string>


namespace HaikuCode {


// HaikuCode's version number. The single source of truth is the file
// VERSION at the repository root, one line in the form
//
//	MAJOR.MIDDLE.MINOR[-VARIETY[.INTERNAL]]
//
// where MAJOR, MIDDLE, MINOR and INTERNAL are decimal numbers without
// leading zeros (at most 9 digits), VARIETY is one of "development",
// "alpha", "beta", "gamma" and "golden-master", no suffix means a final
// release and an absent INTERNAL is 0: "1.0.1-alpha", "1.0.1-beta.2",
// "1.0.1". The app_version resource of resources/HaikuCode.rdef, the
// CHANGELOG.md sections and the HaikuPorts recipe name follow it;
// tools/bump-version rewrites them and the core tests check that they
// agree.


// In the order of Haiku's info_variety (B_DEVELOPMENT_VERSION = 0 to
// B_FINAL_VERSION = 5), which rc names B_APPV_DEVELOPMENT to B_APPV_FINAL.
enum class VersionVariety {
	Development,
	Alpha,
	Beta,
	Gamma,
	GoldenMaster,
	Final
};


struct Version {
	int				major = 0;
	int				middle = 0;
	int				minor = 0;
	VersionVariety	variety = VersionVariety::Final;
	int				internal = 0;
};


bool operator==(const Version& a, const Version& b);
bool operator!=(const Version& a, const Version& b);


// Parses the VERSION grammar above. Leading and trailing whitespace,
// including the trailing newline of the file, is ignored. On failure
// returns false and sets error to a message naming what is wrong.
bool ParseVersion(const std::string& text, Version& version,
	std::string& error);

// The canonical VERSION text: "1.0.1-alpha", "1.0.1-alpha.2", "1.0.1".
// An internal number of 0 is left out; a final version has no suffix, so
// its internal number is left out too.
std::string VersionText(const Version& version);

// For people: "1.0.1 alpha", "1.0.1 alpha 2", "1.0.1 golden master",
// "1.0.1".
std::string DisplayVersion(const Version& version);

// For the HaikuPorts recipe and package, where a pre-release is written
// after "~" (which sorts before the final version): "1.0.1~alpha",
// "1.0.1~alpha2", "1.0.1~goldenmaster", "1.0.1".
std::string PackageVersion(const Version& version);

// rc's name for a variety: "B_APPV_DEVELOPMENT" ... "B_APPV_FINAL".
const char* RdefVarietyName(VersionVariety variety);

// Reads major, middle, minor, variety (by its B_APPV_* name) and internal
// from the "resource app_version { ... };" block of an rdef file. All
// five must be present. On failure returns false and sets error.
bool ParseRdefVersion(const std::string& rdefText, Version& version,
	std::string& error);

// The app_version block in the layout of resources/HaikuCode.rdef, from
// "resource app_version {" up to and including the closing "};" (without
// a newline after it). The info strings are written with '"' and '\'
// escaped.
std::string RdefVersionBlock(const Version& version,
	const std::string& shortInfo, const std::string& longInfo);

// True when the changelog has a line "## <VersionText(version)>",
// optionally followed by " - <date>" or " (<text>)".
bool ChangelogHasVersion(const std::string& changelogText,
	const Version& version);

// Builds a Version from the fields of Haiku's version_info. A variety
// index outside 0 to 5 is read as Development.
Version VersionFromParts(int major, int middle, int minor, int varietyIndex,
	int internal);


} // namespace HaikuCode


#endif // VERSION_H
