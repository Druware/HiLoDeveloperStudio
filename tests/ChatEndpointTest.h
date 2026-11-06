/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef CHAT_ENDPOINT_TEST_H
#define CHAT_ENDPOINT_TEST_H


#include <string>

#include <cppunit/TestCase.h>


class ChatEndpointTest : public CppUnit::TestCase {
public:
								ChatEndpointTest(std::string name = "");

			void				TestValidate();
			void				TestValidateUrl();
			void				TestLocalUrl();
			void				TestPresets();
			void				TestNewId();
			void				TestUrls();
			void				TestJsonRoundTrip();
			void				TestJsonDropsInvalid();
			void				TestModelList();

	static	CppUnit::Test*		suite();
};


#endif // CHAT_ENDPOINT_TEST_H
