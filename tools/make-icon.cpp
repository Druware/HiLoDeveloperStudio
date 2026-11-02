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


#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <vector>

#include "HaikuCodeIcon.h"
#include "HvifSvg.h"
#include "HvifWriter.h"


using namespace HaikuCode;


int
main(int argc, char** argv)
{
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

	fprintf(stderr, "usage: make-icon [hvif | svg [scale]]\n");
	return 1;
}
