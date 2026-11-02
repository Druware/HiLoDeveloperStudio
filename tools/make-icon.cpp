/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */

// Prints HaikuCode's vector icon as an rdef resource block, for pasting
// into resources/HaikuCode.rdef. Run it with "make -f Makefile.host icon".


#include <cstdint>
#include <cstdio>
#include <vector>

#include "HaikuCodeIcon.h"
#include "HvifWriter.h"


int
main()
{
	std::vector<uint8_t> bytes = HaikuCode::EncodeHvif(
		HaikuCode::HaikuCodeIcon());
	if (bytes.empty()) {
		fprintf(stderr, "make-icon: the icon cannot be encoded\n");
		return 1;
	}

	fputs(HaikuCode::HvifToRdefResource(bytes).c_str(), stdout);
	return 0;
}
