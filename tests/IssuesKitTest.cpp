/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "IssuesKitTest.h"

#include <string>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include <issueskit/IssuesJsonCoder.h>

#include "TestUtilities.h"


using namespace issueskit;
using namespace HiLoTest;


IssuesKitTest::IssuesKitTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


// Decoding and encoding again gives the file's bytes, so that opening the
// document in the issues editor and saving it changes nothing.
void
IssuesKitTest::TestRoundTripsProjectIssues()
{
	const std::string text = ReadTextFile(SourcePath("HaikuCode.issues"));
	CPPUNIT_ASSERT(!text.empty());

	IssuesDocumentModel model;
	IssuesError error;
	CPPUNIT_ASSERT_MESSAGE(error.Message(),
		IssuesJsonCoder::Decode(text, model, error));
	CPPUNIT_ASSERT(!model.issues.empty());
	CPPUNIT_ASSERT(model.IssueWithID(model.issues.front().uuid) != NULL);

	std::string encoded;
	CPPUNIT_ASSERT_MESSAGE(error.Message(),
		IssuesJsonCoder::Encode(model, encoded, error));
	CPPUNIT_ASSERT_EQUAL(text, encoded);
}


// The issues editor shows these as an error rather than an empty document
// that an edit would then write over the file.
void
IssuesKitTest::TestRefusesNonIssuesJson()
{
	IssuesDocumentModel model;
	IssuesError error;
	CPPUNIT_ASSERT(!IssuesJsonCoder::Decode("{}", model, error));
	CPPUNIT_ASSERT(!error.Message().empty());
	CPPUNIT_ASSERT(!IssuesJsonCoder::Decode("[1, 2]", model, error));
	CPPUNIT_ASSERT(!IssuesJsonCoder::Decode("{ \"schemaVersion\" : ", model,
		error));
}


CppUnit::Test*
IssuesKitTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("IssuesKitTest");
	suite->addTest(new CppUnit::TestCaller<IssuesKitTest>(
		"RoundTripsProjectIssues",
		&IssuesKitTest::TestRoundTripsProjectIssues));
	suite->addTest(new CppUnit::TestCaller<IssuesKitTest>(
		"RefusesNonIssuesJson", &IssuesKitTest::TestRefusesNonIssuesJson));
	return suite;
}
