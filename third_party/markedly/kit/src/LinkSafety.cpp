/*
 * LinkSafety.cpp -- §6.1, with no variation between ports.
 */
#include <markedlykit/LinkSafety.h>

namespace markedlykit {

namespace {

bool
IsAsciiLetter(char c)
{
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}


bool
IsAsciiDigit(char c)
{
	return c >= '0' && c <= '9';
}


char
AsciiLower(char c)
{
	return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
}

} // unnamed namespace


std::string
hrefScheme(const std::string& href)
{
	// Step 2: an ASCII letter, then letters, digits, '+', '-' or '.', then
	// ':'. Nothing is trimmed first, so leading white space or a control
	// character means "no scheme".
	if (href.empty() || !IsAsciiLetter(href[0]))
		return std::string();

	size_t i = 1;
	while (i < href.size()) {
		char c = href[i];
		if (IsAsciiLetter(c) || IsAsciiDigit(c) || c == '+' || c == '-'
			|| c == '.') {
			i++;
			continue;
		}
		break;
	}
	if (i >= href.size() || href[i] != ':')
		return std::string();

	std::string scheme;
	scheme.reserve(i);
	for (size_t j = 0; j < i; j++)
		scheme += AsciiLower(href[j]);
	return scheme;
}


bool
isSafeHref(const std::string& href)
{
	std::string scheme = hrefScheme(href);
	return scheme == "http" || scheme == "https" || scheme == "mailto";
}

} // namespace markedlykit
