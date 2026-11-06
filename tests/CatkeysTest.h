/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef CATKEYS_TEST_H
#define CATKEYS_TEST_H


#include <string>

#include <cppunit/TestCase.h>


// Keeps locales/*.catkeys in step with the B_TRANSLATE* calls in src: the
// keys collectcatkeys would collect from the sources must be exactly those
// of locales/en.catkeys, and every other catalog must translate exactly
// those keys, keeping their placeholders.
class CatkeysTest : public CppUnit::TestCase {
public:
								CatkeysTest(std::string name = "");

			void				TestScansMultiLineLiteral();
			void				TestScansEllipsisMacro();
			void				TestScansEscapedQuote();
			void				TestScansCommentAndContext();
			void				TestScansSystemName();
			void				TestSkipsWhatIsNotCollected();
			void				TestReadsCatalog();
			void				TestFingerprint();
			void				TestPlaceholders();
			void				TestIcuArgumentNames();
			void				TestEnglishMatchesSources();
			void				TestTranslationsMatchEnglish();

	static	CppUnit::Test*		suite();
};


#endif // CATKEYS_TEST_H
