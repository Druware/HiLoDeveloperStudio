/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "JsonOutline.h"


namespace HiLo {


// Appends the row of value and then the rows of its children to rows.
static void
AppendRows(std::vector<JsonOutlineRow>& rows, const JsonValue& value,
	const std::string& path, int32_t depth, const std::string& key,
	int32_t index)
{
	JsonOutlineRow row;
	row.path = path;
	row.depth = depth;
	row.key = key;
	row.index = index;
	row.kind = JsonOutlineKind::Null;
	row.childCount = 0;
	row.offset = (int32_t)value.Offset();

	switch (value.ValueType()) {
		case JsonValue::Type::Object:
			row.kind = JsonOutlineKind::Object;
			break;
		case JsonValue::Type::Array:
			row.kind = JsonOutlineKind::Array;
			break;
		case JsonValue::Type::String:
			row.kind = JsonOutlineKind::String;
			break;
		case JsonValue::Type::Number:
			row.kind = JsonOutlineKind::Number;
			break;
		case JsonValue::Type::Bool:
			row.kind = JsonOutlineKind::Bool;
			break;
		case JsonValue::Type::Null:
			row.kind = JsonOutlineKind::Null;
			break;
	}

	if (value.IsObject() || value.IsArray())
		row.childCount = (int32_t)value.Size();
	else
		row.text = value.Serialize();
	rows.push_back(row);

	if (value.IsObject()) {
		for (const JsonMember& member : value.Members()) {
			// The key as a reference token: "~" as "~0", then "/" as "~1".
			std::string token;
			for (char c : member.key) {
				if (c == '~')
					token += "~0";
				else if (c == '/')
					token += "~1";
				else
					token += c;
			}
			AppendRows(rows, member.value, path + "/" + token, depth + 1,
				member.key, -1);
		}
	} else if (value.IsArray()) {
		for (size_t i = 0; i < value.Size(); i++) {
			AppendRows(rows, value.At(i), path + "/" + std::to_string(i),
				depth + 1, "", (int32_t)i);
		}
	}
}


std::vector<JsonOutlineRow>
JsonOutlineRows(const JsonValue& root)
{
	std::vector<JsonOutlineRow> rows;
	AppendRows(rows, root, "", 0, "", -1);
	return rows;
}


} // namespace HiLo
