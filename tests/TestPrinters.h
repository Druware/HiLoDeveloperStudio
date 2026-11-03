/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef TEST_PRINTERS_H
#define TEST_PRINTERS_H


#include <string>

#include <cppunit/TestAssert.h>

#include "DebugSession.h"
#include "Diagnostic.h"
#include "FileChange.h"
#include "GdbMi.h"
#include "GitStatus.h"
#include "JsonOutline.h"
#include "Project.h"
#include "ProjectEdit.h"
#include "ProjectImport.h"
#include "SyntaxHighlighter.h"
#include "TestOutput.h"


// CppUnit assertion traits for the core enum classes that the tests compare
// with CPPUNIT_ASSERT_EQUAL, so that a failure prints both values by name,
// such as "ChangeKind::Added". A test source that compares one of them
// includes this header before its first comparison.


namespace HaikuCodeTest {


inline const char*
EnumeratorName(HaikuCode::ChangeKind kind)
{
	switch (kind) {
		case HaikuCode::ChangeKind::Modified:
			return "ChangeKind::Modified";
		case HaikuCode::ChangeKind::Added:
			return "ChangeKind::Added";
		case HaikuCode::ChangeKind::Deleted:
			return "ChangeKind::Deleted";
		case HaikuCode::ChangeKind::Renamed:
			return "ChangeKind::Renamed";
		case HaikuCode::ChangeKind::Copied:
			return "ChangeKind::Copied";
		case HaikuCode::ChangeKind::TypeChanged:
			return "ChangeKind::TypeChanged";
		case HaikuCode::ChangeKind::Untracked:
			return "ChangeKind::Untracked";
		case HaikuCode::ChangeKind::Ignored:
			return "ChangeKind::Ignored";
		case HaikuCode::ChangeKind::Unmerged:
			return "ChangeKind::Unmerged";
	}
	return nullptr;
}


inline const char*
EnumeratorName(HaikuCode::DebugState state)
{
	switch (state) {
		case HaikuCode::DebugState::Idle:
			return "DebugState::Idle";
		case HaikuCode::DebugState::Starting:
			return "DebugState::Starting";
		case HaikuCode::DebugState::Running:
			return "DebugState::Running";
		case HaikuCode::DebugState::Stopped:
			return "DebugState::Stopped";
		case HaikuCode::DebugState::Exited:
			return "DebugState::Exited";
	}
	return nullptr;
}


inline const char*
EnumeratorName(HaikuCode::DiskChange change)
{
	switch (change) {
		case HaikuCode::DiskChange::None:
			return "DiskChange::None";
		case HaikuCode::DiskChange::ReloadSilently:
			return "DiskChange::ReloadSilently";
		case HaikuCode::DiskChange::AskToReload:
			return "DiskChange::AskToReload";
		case HaikuCode::DiskChange::Deleted:
			return "DiskChange::Deleted";
	}
	return nullptr;
}


inline const char*
EnumeratorName(HaikuCode::FileRole role)
{
	switch (role) {
		case HaikuCode::FileRole::Source:
			return "FileRole::Source";
		case HaikuCode::FileRole::Header:
			return "FileRole::Header";
		case HaikuCode::FileRole::Resource:
			return "FileRole::Resource";
		case HaikuCode::FileRole::Other:
			return "FileRole::Other";
	}
	return nullptr;
}


inline const char*
EnumeratorName(HaikuCode::ImportKind kind)
{
	switch (kind) {
		case HaikuCode::ImportKind::Makefile:
			return "ImportKind::Makefile";
		case HaikuCode::ImportKind::Jamfile:
			return "ImportKind::Jamfile";
		case HaikuCode::ImportKind::Unknown:
			return "ImportKind::Unknown";
	}
	return nullptr;
}


inline const char*
EnumeratorName(HaikuCode::JsonOutlineKind kind)
{
	switch (kind) {
		case HaikuCode::JsonOutlineKind::Object:
			return "JsonOutlineKind::Object";
		case HaikuCode::JsonOutlineKind::Array:
			return "JsonOutlineKind::Array";
		case HaikuCode::JsonOutlineKind::String:
			return "JsonOutlineKind::String";
		case HaikuCode::JsonOutlineKind::Number:
			return "JsonOutlineKind::Number";
		case HaikuCode::JsonOutlineKind::Bool:
			return "JsonOutlineKind::Bool";
		case HaikuCode::JsonOutlineKind::Null:
			return "JsonOutlineKind::Null";
	}
	return nullptr;
}


inline const char*
EnumeratorName(HaikuCode::MiValue::Type type)
{
	switch (type) {
		case HaikuCode::MiValue::Type::String:
			return "MiValue::Type::String";
		case HaikuCode::MiValue::Type::Tuple:
			return "MiValue::Type::Tuple";
		case HaikuCode::MiValue::Type::List:
			return "MiValue::Type::List";
	}
	return nullptr;
}


inline const char*
EnumeratorName(HaikuCode::Severity severity)
{
	switch (severity) {
		case HaikuCode::Severity::Note:
			return "Severity::Note";
		case HaikuCode::Severity::Warning:
			return "Severity::Warning";
		case HaikuCode::Severity::Error:
			return "Severity::Error";
	}
	return nullptr;
}


inline const char*
EnumeratorName(HaikuCode::SourceLanguage language)
{
	switch (language) {
		case HaikuCode::SourceLanguage::None:
			return "SourceLanguage::None";
		case HaikuCode::SourceLanguage::C:
			return "SourceLanguage::C";
		case HaikuCode::SourceLanguage::CPlusPlus:
			return "SourceLanguage::CPlusPlus";
		case HaikuCode::SourceLanguage::Rdef:
			return "SourceLanguage::Rdef";
		case HaikuCode::SourceLanguage::Markdown:
			return "SourceLanguage::Markdown";
		case HaikuCode::SourceLanguage::Json:
			return "SourceLanguage::Json";
	}
	return nullptr;
}


inline const char*
EnumeratorName(HaikuCode::TargetType type)
{
	switch (type) {
		case HaikuCode::TargetType::Application:
			return "TargetType::Application";
		case HaikuCode::TargetType::CommandLineTool:
			return "TargetType::CommandLineTool";
		case HaikuCode::TargetType::SharedLibrary:
			return "TargetType::SharedLibrary";
		case HaikuCode::TargetType::StaticLibrary:
			return "TargetType::StaticLibrary";
		case HaikuCode::TargetType::UnitTest:
			return "TargetType::UnitTest";
	}
	return nullptr;
}


inline const char*
EnumeratorName(HaikuCode::TestStatus status)
{
	switch (status) {
		case HaikuCode::TestStatus::NotRun:
			return "TestStatus::NotRun";
		case HaikuCode::TestStatus::Running:
			return "TestStatus::Running";
		case HaikuCode::TestStatus::Passed:
			return "TestStatus::Passed";
		case HaikuCode::TestStatus::Failed:
			return "TestStatus::Failed";
		case HaikuCode::TestStatus::Error:
			return "TestStatus::Error";
	}
	return nullptr;
}


// Prints the enumerator's name, or its number when the value is none of
// the enumerators.
template<typename Enum>
struct EnumAssertionTraits {
	static bool
	equal(Enum a, Enum b)
	{
		return a == b;
	}

	static std::string
	toString(Enum value)
	{
		const char* name = EnumeratorName(value);
		if (name != nullptr)
			return name;
		return std::to_string(static_cast<long long>(value));
	}
};


} // namespace HaikuCodeTest


namespace CppUnit {


template<>
struct assertion_traits<HaikuCode::ChangeKind>
	: HaikuCodeTest::EnumAssertionTraits<HaikuCode::ChangeKind> {};

template<>
struct assertion_traits<HaikuCode::DebugState>
	: HaikuCodeTest::EnumAssertionTraits<HaikuCode::DebugState> {};

template<>
struct assertion_traits<HaikuCode::DiskChange>
	: HaikuCodeTest::EnumAssertionTraits<HaikuCode::DiskChange> {};

template<>
struct assertion_traits<HaikuCode::FileRole>
	: HaikuCodeTest::EnumAssertionTraits<HaikuCode::FileRole> {};

template<>
struct assertion_traits<HaikuCode::ImportKind>
	: HaikuCodeTest::EnumAssertionTraits<HaikuCode::ImportKind> {};

template<>
struct assertion_traits<HaikuCode::JsonOutlineKind>
	: HaikuCodeTest::EnumAssertionTraits<HaikuCode::JsonOutlineKind> {};

template<>
struct assertion_traits<HaikuCode::MiValue::Type>
	: HaikuCodeTest::EnumAssertionTraits<HaikuCode::MiValue::Type> {};

template<>
struct assertion_traits<HaikuCode::Severity>
	: HaikuCodeTest::EnumAssertionTraits<HaikuCode::Severity> {};

template<>
struct assertion_traits<HaikuCode::SourceLanguage>
	: HaikuCodeTest::EnumAssertionTraits<HaikuCode::SourceLanguage> {};

template<>
struct assertion_traits<HaikuCode::TargetType>
	: HaikuCodeTest::EnumAssertionTraits<HaikuCode::TargetType> {};

template<>
struct assertion_traits<HaikuCode::TestStatus>
	: HaikuCodeTest::EnumAssertionTraits<HaikuCode::TestStatus> {};


} // namespace CppUnit


#endif // TEST_PRINTERS_H
