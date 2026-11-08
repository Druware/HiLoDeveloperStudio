/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "EditorPreferencesTest.h"

#include <cmath>
#include <limits>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "EditorPreferences.h"


using namespace HiLo;


EditorPreferencesTest::EditorPreferencesTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


// The system's fixed font, a marker at 80 columns and the current line
// highlighted, as the editor was before it had settings; already sane.
void
EditorPreferencesTest::TestDefaults()
{
	const EditorPreferences preferences;
	CPPUNIT_ASSERT(preferences.fontFamily.empty());
	CPPUNIT_ASSERT(preferences.fontStyle.empty());
	CPPUNIT_ASSERT_EQUAL(0.0f, preferences.fontSize);
	CPPUNIT_ASSERT(preferences.showColumnMarker);
	CPPUNIT_ASSERT_EQUAL((int32_t)80, preferences.columnMarker);
	CPPUNIT_ASSERT(preferences.highlightCurrentLine);
	CPPUNIT_ASSERT(SanitizedEditorPreferences(preferences) == preferences);
}


void
EditorPreferencesTest::TestColumnClamped()
{
	EditorPreferences preferences;
	preferences.columnMarker = 0;
	CPPUNIT_ASSERT_EQUAL(kMinColumnMarker,
		SanitizedEditorPreferences(preferences).columnMarker);
	preferences.columnMarker = -5;
	CPPUNIT_ASSERT_EQUAL(kMinColumnMarker,
		SanitizedEditorPreferences(preferences).columnMarker);
	preferences.columnMarker = 120;
	CPPUNIT_ASSERT_EQUAL((int32_t)120,
		SanitizedEditorPreferences(preferences).columnMarker);
	preferences.columnMarker = 100000;
	CPPUNIT_ASSERT_EQUAL(kMaxColumnMarker,
		SanitizedEditorPreferences(preferences).columnMarker);
}


// A positive size is clamped; 0, a negative size and not-a-number mean the
// system's size.
void
EditorPreferencesTest::TestFontSize()
{
	EditorPreferences preferences;
	preferences.fontSize = 13.0f;
	CPPUNIT_ASSERT_EQUAL(13.0f,
		SanitizedEditorPreferences(preferences).fontSize);
	preferences.fontSize = 2.0f;
	CPPUNIT_ASSERT_EQUAL(kMinEditorFontSize,
		SanitizedEditorPreferences(preferences).fontSize);
	preferences.fontSize = 500.0f;
	CPPUNIT_ASSERT_EQUAL(kMaxEditorFontSize,
		SanitizedEditorPreferences(preferences).fontSize);
	preferences.fontSize = -3.0f;
	CPPUNIT_ASSERT_EQUAL(0.0f,
		SanitizedEditorPreferences(preferences).fontSize);
	preferences.fontSize = std::numeric_limits<float>::quiet_NaN();
	CPPUNIT_ASSERT_EQUAL(0.0f,
		SanitizedEditorPreferences(preferences).fontSize);
}


void
EditorPreferencesTest::TestStyleWithoutFamily()
{
	EditorPreferences preferences;
	preferences.fontStyle = "Bold";
	CPPUNIT_ASSERT(SanitizedEditorPreferences(preferences).fontStyle.empty());

	preferences.fontFamily = "Noto Sans Mono";
	CPPUNIT_ASSERT(SanitizedEditorPreferences(preferences).fontStyle
		== "Bold");
}


void
EditorPreferencesTest::TestEquality()
{
	EditorPreferences first;
	EditorPreferences second;
	CPPUNIT_ASSERT(first == second);
	CPPUNIT_ASSERT(!(first != second));

	second.highlightCurrentLine = false;
	CPPUNIT_ASSERT(first != second);
	second = first;
	second.columnMarker = 100;
	CPPUNIT_ASSERT(first != second);
	second = first;
	second.fontFamily = "DejaVu Sans Mono";
	CPPUNIT_ASSERT(first != second);
}


CppUnit::Test*
EditorPreferencesTest::suite()
{
	CppUnit::TestSuite* suite
		= new CppUnit::TestSuite("EditorPreferencesTest");
	suite->addTest(new CppUnit::TestCaller<EditorPreferencesTest>(
		"Defaults", &EditorPreferencesTest::TestDefaults));
	suite->addTest(new CppUnit::TestCaller<EditorPreferencesTest>(
		"ColumnClamped", &EditorPreferencesTest::TestColumnClamped));
	suite->addTest(new CppUnit::TestCaller<EditorPreferencesTest>(
		"FontSize", &EditorPreferencesTest::TestFontSize));
	suite->addTest(new CppUnit::TestCaller<EditorPreferencesTest>(
		"StyleWithoutFamily", &EditorPreferencesTest::TestStyleWithoutFamily));
	suite->addTest(new CppUnit::TestCaller<EditorPreferencesTest>(
		"Equality", &EditorPreferencesTest::TestEquality));
	return suite;
}
