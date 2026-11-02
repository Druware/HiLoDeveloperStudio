/*
 * RenderTree.cpp
 */
#include <markedlykit/RenderTree.h>

#include <cerrno>
#include <cstdlib>
#include <cstring>

namespace markedlykit {

const char*
KindName(NodeKind kind)
{
	switch (kind) {
		case NodeKind::kDocument:		return "document";
		case NodeKind::kHeading:		return "heading";
		case NodeKind::kParagraph:		return "paragraph";
		case NodeKind::kBlockquote:		return "blockquote";
		case NodeKind::kList:			return "list";
		case NodeKind::kItem:			return "item";
		case NodeKind::kCodeBlock:		return "codeblock";
		case NodeKind::kHtml:			return "html";
		case NodeKind::kThematicBreak:	return "thematicbreak";
		case NodeKind::kTable:			return "table";
		case NodeKind::kRow:			return "row";
		case NodeKind::kCell:			return "cell";
		case NodeKind::kText:			return "text";
		case NodeKind::kSoftBreak:		return "softbreak";
		case NodeKind::kLineBreak:		return "linebreak";
		case NodeKind::kEmphasis:		return "emphasis";
		case NodeKind::kStrong:			return "strong";
		case NodeKind::kStrikethrough:	return "strikethrough";
		case NodeKind::kCode:			return "code";
		case NodeKind::kLink:			return "link";
		case NodeKind::kImage:			return "image";
		case NodeKind::kInlineHtml:		return "inlinehtml";
	}
	return "unknown";
}


bool
KindHasLiteral(NodeKind kind)
{
	switch (kind) {
		case NodeKind::kCodeBlock:
		case NodeKind::kHtml:
		case NodeKind::kText:
		case NodeKind::kCode:
		case NodeKind::kInlineHtml:
			return true;
		default:
			return false;
	}
}


bool
KindIsBlock(NodeKind kind)
{
	switch (kind) {
		case NodeKind::kHeading:
		case NodeKind::kParagraph:
		case NodeKind::kBlockquote:
		case NodeKind::kList:
		case NodeKind::kCodeBlock:
		case NodeKind::kHtml:
		case NodeKind::kThematicBreak:
		case NodeKind::kTable:
			return true;
		default:
			return false;
	}
}


void
RenderNode::AddAttribute(const std::string& name, const std::string& value)
{
	Attribute attribute;
	attribute.name = name;
	attribute.value = value;
	attributes.push_back(attribute);
}


const std::string*
RenderNode::FindAttribute(const char* name) const
{
	for (size_t i = 0; i < attributes.size(); i++) {
		if (attributes[i].name == name)
			return &attributes[i].value;
	}
	return NULL;
}


bool
RenderNode::SetAttribute(const char* name, const std::string& value)
{
	for (size_t i = 0; i < attributes.size(); i++) {
		if (attributes[i].name == name) {
			attributes[i].value = value;
			return true;
		}
	}
	return false;
}


std::string
RenderNode::AttributeOr(const char* name, const std::string& fallback) const
{
	const std::string* value = FindAttribute(name);
	return value != NULL ? *value : fallback;
}


bool
RenderNode::BoolAttribute(const char* name) const
{
	const std::string* value = FindAttribute(name);
	return value != NULL && *value == "true";
}


long
RenderNode::IntAttribute(const char* name, long fallback) const
{
	const std::string* value = FindAttribute(name);
	if (value == NULL || value->empty())
		return fallback;
	char* end = NULL;
	errno = 0;
	long result = strtol(value->c_str(), &end, 10);
	if (errno != 0 || end == NULL || *end != '\0')
		return fallback;
	return result;
}

} // namespace markedlykit
