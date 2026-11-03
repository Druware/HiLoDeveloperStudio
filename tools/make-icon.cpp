/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */

// Prints HaikuCode's vector icon. Run it with "make -f Makefile.host icon".
//
//	make-icon			the rdef resource block for resources/HaikuCode.rdef
//	make-icon hvif		the raw HVIF bytes
//	make-icon svg [scale]
//						the icon as a publishable SVG file
//						(resources/HaikuCode.svg) holding the shapes
//						visible at the given render scale (bitmap width /
//						64, default 1.0), with Haiku's gradient easing and
//						gamma handling; see HvifSvg.h
//	make-icon project	the rdef resource block of the project file icon
//						("BEOS:" + kProjectFileMimeType) for
//						resources/HaikuCode.rdef
//	make-icon project hvif
//						its raw HVIF bytes
//	make-icon project svg [scale]
//						it as an SVG file, for previews
//	make-icon navigator <name> svg [scale]
//						the navigator tab icon of that name (see
//						NavigatorIconName()) as an SVG file, for previews
//	make-icon toolbar <name> svg [scale]
//						the tool bar button icon of that name (see
//						ToolBarIconName()) as an SVG file, for previews


#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include <vector>

#include "HaikuCodeIcon.h"
#include "HvifSvg.h"
#include "HvifWriter.h"
#include "NavigatorIcons.h"
#include "ProjectFile.h"
#include "ToolBarIcons.h"


using namespace HaikuCode;


static int
PrintNavigatorIcon(const char* name, float scale)
{
	for (int i = 0; i < kNavigatorIconCount; i++) {
		NavigatorIcon icon = (NavigatorIcon)i;
		if (strcmp(name, NavigatorIconName(icon)) != 0)
			continue;

		std::string svg = HvifIconToSvg(NavigatorIconShapes(icon), scale);
		if (svg.empty()) {
			fprintf(stderr, "make-icon: the %s icon cannot be encoded\n",
				name);
			return 1;
		}
		fputs(svg.c_str(), stdout);
		return 0;
	}

	fprintf(stderr, "make-icon: no navigator icon named \"%s\"\n", name);
	return 1;
}


static int
PrintToolBarIcon(const char* name, float scale)
{
	for (int i = 0; i < kToolBarIconCount; i++) {
		ToolBarIcon icon = (ToolBarIcon)i;
		if (strcmp(name, ToolBarIconName(icon)) != 0)
			continue;

		std::string svg = HvifIconToSvg(ToolBarIconShapes(icon), scale);
		if (svg.empty()) {
			fprintf(stderr, "make-icon: the %s icon cannot be encoded\n",
				name);
			return 1;
		}
		fputs(svg.c_str(), stdout);
		return 0;
	}

	fprintf(stderr, "make-icon: no tool bar icon named \"%s\"\n", name);
	return 1;
}


// The resource id of the project file icon in resources/HaikuCode.rdef;
// BAppFileInfo finds the icon by its name, so the id only has to be unique.
static const int32_t kProjectIconResourceID = 1;


static int
PrintProjectIcon(int argc, char** argv)
{
	HvifIcon icon = HaikuCodeProjectIcon();
	std::vector<uint8_t> bytes = EncodeHvif(icon);
	if (bytes.empty()) {
		fprintf(stderr, "make-icon: the project icon cannot be encoded\n");
		return 1;
	}

	if (argc == 2) {
		fputs(HvifToRdefResource(bytes, kProjectIconResourceID,
			std::string("BEOS:") + kProjectFileMimeType).c_str(), stdout);
		return 0;
	}
	if (argc == 3 && strcmp(argv[2], "hvif") == 0) {
		if (fwrite(bytes.data(), 1, bytes.size(), stdout) != bytes.size())
			return 1;
		return 0;
	}
	if ((argc == 3 || argc == 4) && strcmp(argv[2], "svg") == 0) {
		float scale = argc == 4 ? strtof(argv[3], NULL) : 1.0f;
		fputs(HvifIconToSvg(icon, scale).c_str(), stdout);
		return 0;
	}
	return -1;
}


int
main(int argc, char** argv)
{
	if (argc >= 2 && strcmp(argv[1], "project") == 0) {
		int status = PrintProjectIcon(argc, argv);
		if (status >= 0)
			return status;
	}
	if ((argc == 4 || argc == 5) && strcmp(argv[1], "navigator") == 0
		&& strcmp(argv[3], "svg") == 0) {
		float scale = argc == 5 ? strtof(argv[4], NULL) : 1.0f;
		return PrintNavigatorIcon(argv[2], scale);
	}
	if ((argc == 4 || argc == 5) && strcmp(argv[1], "toolbar") == 0
		&& strcmp(argv[3], "svg") == 0) {
		float scale = argc == 5 ? strtof(argv[4], NULL) : 1.0f;
		return PrintToolBarIcon(argv[2], scale);
	}

	HvifIcon icon = HaikuCodeIcon();
	std::vector<uint8_t> bytes = EncodeHvif(icon);
	if (bytes.empty()) {
		fprintf(stderr, "make-icon: the icon cannot be encoded\n");
		return 1;
	}

	if (argc == 1) {
		fputs(HvifToRdefResource(bytes).c_str(), stdout);
		return 0;
	}
	if (argc == 2 && strcmp(argv[1], "hvif") == 0) {
		if (fwrite(bytes.data(), 1, bytes.size(), stdout) != bytes.size())
			return 1;
		return 0;
	}
	if ((argc == 2 || argc == 3) && strcmp(argv[1], "svg") == 0) {
		float scale = argc == 3 ? strtof(argv[2], NULL) : 1.0f;
		fputs(HvifIconToSvg(icon, scale).c_str(), stdout);
		return 0;
	}

	fprintf(stderr, "usage: make-icon [hvif | svg [scale]\n"
		"\t| project [hvif | svg [scale]]\n"
		"\t| navigator <name> svg [scale]\n"
		"\t| toolbar <name> svg [scale]]\n");
	return 1;
}
