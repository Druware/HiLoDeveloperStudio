/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include <iostream>
#include <vector>

#include "TestHarness.h"


int
main()
{
	int failedTests = 0;
	const std::vector<HaikuCodeTest::TestCase>& tests
		= HaikuCodeTest::Registry();
	for (const HaikuCodeTest::TestCase& test : tests) {
		int failuresBefore = HaikuCodeTest::gFailures;
		test.function();
		bool passed = HaikuCodeTest::gFailures == failuresBefore;
		if (!passed)
			failedTests++;
		std::cout << (passed ? "[PASS] " : "[FAIL] ") << test.name
			<< std::endl;
	}

	std::cout << tests.size() << " tests, " << failedTests << " failed"
		<< std::endl;
	return failedTests == 0 ? 0 : 1;
}
