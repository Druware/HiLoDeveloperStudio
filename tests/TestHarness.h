/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef TEST_HARNESS_H
#define TEST_HARNESS_H


#include <iostream>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>


namespace HaikuCodeTest {


struct TestCase {
	const char*	name;
	void		(*function)();
};


inline std::vector<TestCase>&
Registry()
{
	static std::vector<TestCase> sTests;
	return sTests;
}


inline int gFailures = 0;


struct Registrar {
	Registrar(const char* name, void (*function)())
	{
		Registry().push_back({ name, function });
	}
};


template<typename T, typename = void>
struct IsPrintable : std::false_type {};

template<typename T>
struct IsPrintable<T, std::void_t<decltype(std::declval<std::ostream&>()
	<< std::declval<const T&>())>> : std::true_type {};


inline void
ReportFailure(const char* file, int line, const std::string& message)
{
	gFailures++;
	std::cout << "    " << file << ":" << line << ": " << message
		<< std::endl;
}


template<typename A, typename B>
void
CheckEqual(const char* macro, const A& a, const B& b, const char* aText,
	const char* bText, const char* file, int line)
{
	if (a == b)
		return;

	std::string message = std::string(macro) + "(" + aText + ", " + bText
		+ ") failed";
	ReportFailure(file, line, message);
	if constexpr (IsPrintable<A>::value && IsPrintable<B>::value) {
		std::cout << "      left:  " << a << "\n      right: " << b
			<< std::endl;
	}
}


} // namespace HaikuCodeTest


#define TEST(name) \
	static void Test_##name(); \
	static HaikuCodeTest::Registrar sRegistrar_##name(#name, Test_##name); \
	static void Test_##name()

#define EXPECT_TRUE(condition) \
	do { \
		if (!(condition)) { \
			HaikuCodeTest::ReportFailure(__FILE__, __LINE__, \
				"EXPECT_TRUE(" #condition ") failed"); \
		} \
	} while (false)

#define EXPECT_FALSE(condition) \
	do { \
		if (condition) { \
			HaikuCodeTest::ReportFailure(__FILE__, __LINE__, \
				"EXPECT_FALSE(" #condition ") failed"); \
		} \
	} while (false)

#define EXPECT_EQ(a, b) \
	HaikuCodeTest::CheckEqual("EXPECT_EQ", (a), (b), #a, #b, __FILE__, \
		__LINE__)

#define EXPECT_STREQ(a, b) \
	HaikuCodeTest::CheckEqual("EXPECT_STREQ", std::string(a), \
		std::string(b), #a, #b, __FILE__, __LINE__)


#endif // TEST_HARNESS_H
