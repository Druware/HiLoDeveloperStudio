/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef JSON_OUTLINE_H
#define JSON_OUTLINE_H


#include <cstdint>
#include <string>
#include <vector>

#include "Json.h"


namespace HiLo {


// One row of the structured preview of a JSON document: a value of the
// tree, in pre-order, with the depth of its nesting.
enum class JsonOutlineKind {
	Object,
	Array,
	String,
	Number,
	Bool,
	Null
};


struct JsonOutlineRow {
	std::string		path;
						// The value's JSON pointer (RFC 6901): "" for
						// the root, "/key" for a member, "/key/0" for an
						// array element, with "~" and "/" in a key
						// escaped as "~0" and "~1". Identifies the row
						// across re-parses of an edited text.
	int32_t			depth;
						// 0 for the root.
	std::string		key;
						// The member's key, unescaped; "" for the root
						// and for array elements.
	int32_t			index;
						// The element's index in its array, or -1.
	JsonOutlineKind	kind;
	std::string		text;
						// A scalar as JSON writes it: the string
						// quoted and escaped, the number as it was
						// spelled, true, false or null (JsonValue::
						// Serialize()). Empty for a container.
	int32_t			childCount;
						// The members or elements of a container, 0
						// for a scalar.
	int32_t			offset;
						// The byte offset of the value's first
						// character in the text it was parsed from (a
						// string's opening quote), for placing the
						// caret.
};


// The rows of the tree under root, root first, each container followed
// by its children in document order.
std::vector<JsonOutlineRow> JsonOutlineRows(const JsonValue& root);


} // namespace HiLo


#endif // JSON_OUTLINE_H
