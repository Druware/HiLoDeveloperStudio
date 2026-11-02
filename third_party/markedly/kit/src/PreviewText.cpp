/*
 * PreviewText.cpp
 */
#include <markedlykit/PreviewText.h>

namespace markedlykit {

size_t
codePointCount(const std::string& text)
{
	size_t count = 0;
	for (size_t i = 0; i < text.size(); i++) {
		if (((unsigned char)text[i] & 0xC0) != 0x80)
			count++;
	}
	return count;
}


std::string
imagePlaceholder(const std::string& alt)
{
	if (alt.empty())
		return "[Image]";
	return "[Image: " + alt + "]";
}


std::string
displayText(const RenderNode& node)
{
	switch (node.kind) {
		case NodeKind::kText:
		case NodeKind::kCode:
		case NodeKind::kInlineHtml:
			return node.literal;
		case NodeKind::kSoftBreak:
		case NodeKind::kLineBreak:
			return " ";
		case NodeKind::kImage:
			return imagePlaceholder(node.AttributeOr("alt", std::string()));
		case NodeKind::kLink:
			if (node.children.empty())
				return node.AttributeOr("href", std::string());
			break;
		default:
			break;
	}

	std::string out;
	for (size_t i = 0; i < node.children.size(); i++)
		out += displayText(node.children[i]);
	return out;
}


PreviewGlyphs
PreviewGlyphs::Fallback()
{
	PreviewGlyphs glyphs;
	glyphs.unchecked = "[ ]";
	glyphs.checked = "[x]";
	glyphs.bullet1 = "-";
	glyphs.bullet2 = "-";
	glyphs.columnSeparator = "|";
	glyphs.horizontal = "-";
	glyphs.cross = "+";
	return glyphs;
}


const std::string&
bulletForDepth(const PreviewGlyphs& glyphs, int depth)
{
	if (depth < 0)
		depth = 0;
	switch (depth % 3) {
		case 0:		return glyphs.bullet0;
		case 1:		return glyphs.bullet1;
		default:	return glyphs.bullet2;
	}
}


std::string
orderedMarker(long start, size_t index, size_t count, const std::string& padding)
{
	std::string number = std::to_string(start + (long)index) + ".";
	// CommonMark start numbers are 0-999999999, so the last number is the
	// widest; the first is compared too in case a caller passes count 0.
	long last = start + (long)(count > 0 ? count - 1 : 0);
	size_t widest = std::to_string(last).size() + 1;
	size_t firstWidth = std::to_string(start).size() + 1;
	if (firstWidth > widest)
		widest = firstWidth;

	std::string out;
	for (size_t i = number.size(); i < widest; i++)
		out += padding;
	return out + number;
}


std::vector<ColumnAlign>
parseColumns(const std::string& value)
{
	std::vector<ColumnAlign> aligns;
	if (value.empty())
		return aligns;
	size_t begin = 0;
	for (;;) {
		size_t comma = value.find(',', begin);
		std::string piece = value.substr(begin,
			comma == std::string::npos ? std::string::npos : comma - begin);
		if (piece == "left")
			aligns.push_back(ColumnAlign::kLeft);
		else if (piece == "center")
			aligns.push_back(ColumnAlign::kCenter);
		else if (piece == "right")
			aligns.push_back(ColumnAlign::kRight);
		else
			aligns.push_back(ColumnAlign::kNone);
		if (comma == std::string::npos)
			break;
		begin = comma + 1;
	}
	return aligns;
}


TableLayout
layoutTable(const RenderNode& table)
{
	TableLayout layout;
	layout.aligns = parseColumns(table.AttributeOr("columns", std::string()));
	layout.widths.assign(layout.aligns.size(), 0);

	for (size_t r = 0; r < table.children.size(); r++) {
		const RenderNode& row = table.children[r];
		for (size_t c = 0; c < row.children.size() && c < layout.widths.size();
				c++) {
			size_t width = codePointCount(displayText(row.children[c]));
			if (width > layout.widths[c])
				layout.widths[c] = width;
		}
	}
	return layout;
}


void
cellPadding(size_t columnWidth, size_t contentWidth, ColumnAlign align,
	size_t& outLeft, size_t& outRight)
{
	size_t room = columnWidth > contentWidth ? columnWidth - contentWidth : 0;
	switch (align) {
		case ColumnAlign::kRight:
			outLeft = room;
			outRight = 0;
			break;
		case ColumnAlign::kCenter:
			outLeft = room / 2;
			outRight = room - outLeft;
			break;
		case ColumnAlign::kLeft:
		case ColumnAlign::kNone:
			outLeft = 0;
			outRight = room;
			break;
	}
}


std::string
columnSeparator(const PreviewGlyphs& glyphs)
{
	return " " + glyphs.columnSeparator + " ";
}


std::string
repeatString(const std::string& piece, size_t count)
{
	std::string out;
	out.reserve(piece.size() * count);
	for (size_t i = 0; i < count; i++)
		out += piece;
	return out;
}


std::string
tableRule(const TableLayout& layout, const PreviewGlyphs& glyphs)
{
	std::string out;
	for (size_t c = 0; c < layout.widths.size(); c++) {
		if (c > 0)
			out += glyphs.horizontal + glyphs.cross + glyphs.horizontal;
		out += repeatString(glyphs.horizontal, layout.widths[c]);
	}
	return out;
}

} // namespace markedlykit
