/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "FileChangeTest.h"

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "FileChange.h"
#include "TestPrinters.h"


using namespace HiLo;


static FileStamp
Stamp(int64_t modificationTime, int64_t size)
{
	FileStamp stamp;
	stamp.exists = true;
	stamp.modificationTime = modificationTime;
	stamp.size = size;
	return stamp;
}


static const FileStamp kLoaded = Stamp(1700000000123456789LL, 4096);


FileChangeTest::FileChangeTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
FileChangeTest::TestStampEquality()
{
	CPPUNIT_ASSERT(kLoaded == Stamp(1700000000123456789LL, 4096));
	CPPUNIT_ASSERT(!(kLoaded != Stamp(1700000000123456789LL, 4096)));
	CPPUNIT_ASSERT(kLoaded != Stamp(1700000000123456790LL, 4096));
	CPPUNIT_ASSERT(kLoaded != Stamp(1700000000123456789LL, 4097));
	CPPUNIT_ASSERT(kLoaded != FileStamp());

	// Missing stamps are equal whatever else they hold.
	FileStamp missing;
	missing.modificationTime = 5;
	missing.size = 7;
	CPPUNIT_ASSERT(missing == FileStamp());
	CPPUNIT_ASSERT(FileStamp() != kLoaded);
}


void
FileChangeTest::TestUnchanged()
{
	CPPUNIT_ASSERT_EQUAL(DiskChange::None,
		ClassifyDiskChange(kLoaded, kLoaded, false));
}


void
FileChangeTest::TestUnchangedModified()
{
	CPPUNIT_ASSERT_EQUAL(DiskChange::None,
		ClassifyDiskChange(kLoaded, kLoaded, true));
}


void
FileChangeTest::TestTimeOnlyUnmodifiedReloads()
{
	const FileStamp current = Stamp(kLoaded.modificationTime + 1,
		kLoaded.size);
	CPPUNIT_ASSERT_EQUAL(DiskChange::ReloadSilently,
		ClassifyDiskChange(kLoaded, current, false));
}


void
FileChangeTest::TestSizeOnlyUnmodifiedReloads()
{
	const FileStamp current = Stamp(kLoaded.modificationTime,
		kLoaded.size + 1);
	CPPUNIT_ASSERT_EQUAL(DiskChange::ReloadSilently,
		ClassifyDiskChange(kLoaded, current, false));
}


void
FileChangeTest::TestBothUnmodifiedReloads()
{
	// An older time counts too: git checkout can set one.
	const FileStamp current = Stamp(kLoaded.modificationTime - 1000, 0);
	CPPUNIT_ASSERT_EQUAL(DiskChange::ReloadSilently,
		ClassifyDiskChange(kLoaded, current, false));
}


void
FileChangeTest::TestTimeOnlyModifiedAsks()
{
	const FileStamp current = Stamp(kLoaded.modificationTime + 1,
		kLoaded.size);
	CPPUNIT_ASSERT_EQUAL(DiskChange::AskToReload,
		ClassifyDiskChange(kLoaded, current, true));
}


void
FileChangeTest::TestSizeOnlyModifiedAsks()
{
	const FileStamp current = Stamp(kLoaded.modificationTime,
		kLoaded.size - 1);
	CPPUNIT_ASSERT_EQUAL(DiskChange::AskToReload,
		ClassifyDiskChange(kLoaded, current, true));
}


void
FileChangeTest::TestBothModifiedAsks()
{
	const FileStamp current = Stamp(kLoaded.modificationTime + 1,
		kLoaded.size + 1);
	CPPUNIT_ASSERT_EQUAL(DiskChange::AskToReload,
		ClassifyDiskChange(kLoaded, current, true));
}


void
FileChangeTest::TestDeletedUnmodified()
{
	CPPUNIT_ASSERT_EQUAL(DiskChange::Deleted,
		ClassifyDiskChange(kLoaded, FileStamp(), false));
}


void
FileChangeTest::TestDeletedModified()
{
	CPPUNIT_ASSERT_EQUAL(DiskChange::Deleted,
		ClassifyDiskChange(kLoaded, FileStamp(), true));
}


// A file not yet saved: nothing to compare with, whatever is on disk.
void
FileChangeTest::TestNeverStamped()
{
	const FileStamp never;
	CPPUNIT_ASSERT_EQUAL(DiskChange::None,
		ClassifyDiskChange(never, FileStamp(), false));
	CPPUNIT_ASSERT_EQUAL(DiskChange::None,
		ClassifyDiskChange(never, FileStamp(), true));
	CPPUNIT_ASSERT_EQUAL(DiskChange::None,
		ClassifyDiskChange(never, kLoaded, false));
	CPPUNIT_ASSERT_EQUAL(DiskChange::None,
		ClassifyDiskChange(never, kLoaded, true));
}


CppUnit::Test*
FileChangeTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("FileChangeTest");
	suite->addTest(new CppUnit::TestCaller<FileChangeTest>("StampEquality",
		&FileChangeTest::TestStampEquality));
	suite->addTest(new CppUnit::TestCaller<FileChangeTest>("Unchanged",
		&FileChangeTest::TestUnchanged));
	suite->addTest(new CppUnit::TestCaller<FileChangeTest>(
		"UnchangedModified", &FileChangeTest::TestUnchangedModified));
	suite->addTest(new CppUnit::TestCaller<FileChangeTest>(
		"TimeOnlyUnmodifiedReloads",
		&FileChangeTest::TestTimeOnlyUnmodifiedReloads));
	suite->addTest(new CppUnit::TestCaller<FileChangeTest>(
		"SizeOnlyUnmodifiedReloads",
		&FileChangeTest::TestSizeOnlyUnmodifiedReloads));
	suite->addTest(new CppUnit::TestCaller<FileChangeTest>(
		"BothUnmodifiedReloads",
		&FileChangeTest::TestBothUnmodifiedReloads));
	suite->addTest(new CppUnit::TestCaller<FileChangeTest>(
		"TimeOnlyModifiedAsks", &FileChangeTest::TestTimeOnlyModifiedAsks));
	suite->addTest(new CppUnit::TestCaller<FileChangeTest>(
		"SizeOnlyModifiedAsks", &FileChangeTest::TestSizeOnlyModifiedAsks));
	suite->addTest(new CppUnit::TestCaller<FileChangeTest>(
		"BothModifiedAsks", &FileChangeTest::TestBothModifiedAsks));
	suite->addTest(new CppUnit::TestCaller<FileChangeTest>(
		"DeletedUnmodified", &FileChangeTest::TestDeletedUnmodified));
	suite->addTest(new CppUnit::TestCaller<FileChangeTest>(
		"DeletedModified", &FileChangeTest::TestDeletedModified));
	suite->addTest(new CppUnit::TestCaller<FileChangeTest>("NeverStamped",
		&FileChangeTest::TestNeverStamped));
	return suite;
}
