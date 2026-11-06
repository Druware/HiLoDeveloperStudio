/*
 * Copyright 2026, HiLo Developer Studio contributors.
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


namespace HiLoTest {


inline const char*
EnumeratorName(HiLo::ChangeKind kind)
{
	switch (kind) {
		case HiLo::ChangeKind::Modified:
			return "ChangeKind::Modified";
		case HiLo::ChangeKind::Added:
			return "ChangeKind::Added";
		case HiLo::ChangeKind::Deleted:
			return "ChangeKind::Deleted";
		case HiLo::ChangeKind::Renamed:
			return "ChangeKind::Renamed";
		case HiLo::ChangeKind::Copied:
			return "ChangeKind::Copied";
		case HiLo::ChangeKind::TypeChanged:
			return "ChangeKind::TypeChanged";
		case HiLo::ChangeKind::Untracked:
			return "ChangeKind::Untracked";
		case HiLo::ChangeKind::Ignored:
			return "ChangeKind::Ignored";
		case HiLo::ChangeKind::Unmerged:
			return "ChangeKind::Unmerged";
	}
	return nullptr;
}


inline const char*
EnumeratorName(HiLo::DebugState state)
{
	switch (state) {
		case HiLo::DebugState::Idle:
			return "DebugState::Idle";
		case HiLo::DebugState::Starting:
			return "DebugState::Starting";
		case HiLo::DebugState::Running:
			return "DebugState::Running";
		case HiLo::DebugState::Stopped:
			return "DebugState::Stopped";
		case HiLo::DebugState::Exited:
			return "DebugState::Exited";
	}
	return nullptr;
}


inline const char*
EnumeratorName(HiLo::DiskChange change)
{
	switch (change) {
		case HiLo::DiskChange::None:
			return "DiskChange::None";
		case HiLo::DiskChange::ReloadSilently:
			return "DiskChange::ReloadSilently";
		case HiLo::DiskChange::AskToReload:
			return "DiskChange::AskToReload";
		case HiLo::DiskChange::Deleted:
			return "DiskChange::Deleted";
	}
	return nullptr;
}


inline const char*
EnumeratorName(HiLo::FileRole role)
{
	switch (role) {
		case HiLo::FileRole::Source:
			return "FileRole::Source";
		case HiLo::FileRole::Header:
			return "FileRole::Header";
		case HiLo::FileRole::Resource:
			return "FileRole::Resource";
		case HiLo::FileRole::Other:
			return "FileRole::Other";
	}
	return nullptr;
}


inline const char*
EnumeratorName(HiLo::ImportKind kind)
{
	switch (kind) {
		case HiLo::ImportKind::Makefile:
			return "ImportKind::Makefile";
		case HiLo::ImportKind::Jamfile:
			return "ImportKind::Jamfile";
		case HiLo::ImportKind::Unknown:
			return "ImportKind::Unknown";
	}
	return nullptr;
}


inline const char*
EnumeratorName(HiLo::JsonOutlineKind kind)
{
	switch (kind) {
		case HiLo::JsonOutlineKind::Object:
			return "JsonOutlineKind::Object";
		case HiLo::JsonOutlineKind::Array:
			return "JsonOutlineKind::Array";
		case HiLo::JsonOutlineKind::String:
			return "JsonOutlineKind::String";
		case HiLo::JsonOutlineKind::Number:
			return "JsonOutlineKind::Number";
		case HiLo::JsonOutlineKind::Bool:
			return "JsonOutlineKind::Bool";
		case HiLo::JsonOutlineKind::Null:
			return "JsonOutlineKind::Null";
	}
	return nullptr;
}


inline const char*
EnumeratorName(HiLo::MiValue::Type type)
{
	switch (type) {
		case HiLo::MiValue::Type::String:
			return "MiValue::Type::String";
		case HiLo::MiValue::Type::Tuple:
			return "MiValue::Type::Tuple";
		case HiLo::MiValue::Type::List:
			return "MiValue::Type::List";
	}
	return nullptr;
}


inline const char*
EnumeratorName(HiLo::Severity severity)
{
	switch (severity) {
		case HiLo::Severity::Note:
			return "Severity::Note";
		case HiLo::Severity::Warning:
			return "Severity::Warning";
		case HiLo::Severity::Error:
			return "Severity::Error";
	}
	return nullptr;
}


inline const char*
EnumeratorName(HiLo::SourceLanguage language)
{
	switch (language) {
		case HiLo::SourceLanguage::None:
			return "SourceLanguage::None";
		case HiLo::SourceLanguage::C:
			return "SourceLanguage::C";
		case HiLo::SourceLanguage::CPlusPlus:
			return "SourceLanguage::CPlusPlus";
		case HiLo::SourceLanguage::Rdef:
			return "SourceLanguage::Rdef";
		case HiLo::SourceLanguage::Markdown:
			return "SourceLanguage::Markdown";
		case HiLo::SourceLanguage::Json:
			return "SourceLanguage::Json";
	}
	return nullptr;
}


inline const char*
EnumeratorName(HiLo::TargetType type)
{
	switch (type) {
		case HiLo::TargetType::Application:
			return "TargetType::Application";
		case HiLo::TargetType::CommandLineTool:
			return "TargetType::CommandLineTool";
		case HiLo::TargetType::SharedLibrary:
			return "TargetType::SharedLibrary";
		case HiLo::TargetType::StaticLibrary:
			return "TargetType::StaticLibrary";
		case HiLo::TargetType::UnitTest:
			return "TargetType::UnitTest";
	}
	return nullptr;
}


inline const char*
EnumeratorName(HiLo::TestStatus status)
{
	switch (status) {
		case HiLo::TestStatus::NotRun:
			return "TestStatus::NotRun";
		case HiLo::TestStatus::Running:
			return "TestStatus::Running";
		case HiLo::TestStatus::Passed:
			return "TestStatus::Passed";
		case HiLo::TestStatus::Failed:
			return "TestStatus::Failed";
		case HiLo::TestStatus::Error:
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


} // namespace HiLoTest


namespace CppUnit {


template<>
struct assertion_traits<HiLo::ChangeKind>
	: HiLoTest::EnumAssertionTraits<HiLo::ChangeKind> {};

template<>
struct assertion_traits<HiLo::DebugState>
	: HiLoTest::EnumAssertionTraits<HiLo::DebugState> {};

template<>
struct assertion_traits<HiLo::DiskChange>
	: HiLoTest::EnumAssertionTraits<HiLo::DiskChange> {};

template<>
struct assertion_traits<HiLo::FileRole>
	: HiLoTest::EnumAssertionTraits<HiLo::FileRole> {};

template<>
struct assertion_traits<HiLo::ImportKind>
	: HiLoTest::EnumAssertionTraits<HiLo::ImportKind> {};

template<>
struct assertion_traits<HiLo::JsonOutlineKind>
	: HiLoTest::EnumAssertionTraits<HiLo::JsonOutlineKind> {};

template<>
struct assertion_traits<HiLo::MiValue::Type>
	: HiLoTest::EnumAssertionTraits<HiLo::MiValue::Type> {};

template<>
struct assertion_traits<HiLo::Severity>
	: HiLoTest::EnumAssertionTraits<HiLo::Severity> {};

template<>
struct assertion_traits<HiLo::SourceLanguage>
	: HiLoTest::EnumAssertionTraits<HiLo::SourceLanguage> {};

template<>
struct assertion_traits<HiLo::TargetType>
	: HiLoTest::EnumAssertionTraits<HiLo::TargetType> {};

template<>
struct assertion_traits<HiLo::TestStatus>
	: HiLoTest::EnumAssertionTraits<HiLo::TestStatus> {};


} // namespace CppUnit


#endif // TEST_PRINTERS_H
