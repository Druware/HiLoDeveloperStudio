/*
 * CanonicalText.cpp -- §5.3, byte for byte.
 */
#include <markedlykit/CanonicalText.h>

namespace markedlykit {

namespace {

void
WriteNode(const RenderNode& node, size_t depth, std::string& out)
{
	out.append(depth * 2, ' ');
	out += KindName(node.kind);

	for (size_t i = 0; i < node.attributes.size(); i++) {
		const Attribute& attribute = node.attributes[i];
		out += ' ';
		out += attribute.name;
		out += '=';
		if (attributeIsQuoted(attribute.name))
			out += quoteCanonical(attribute.value);
		else
			out += attribute.value;
	}

	// A kind with a literal always writes it, even when it is empty.
	if (KindHasLiteral(node.kind)) {
		out += ' ';
		out += quoteCanonical(node.literal);
	}
	out += '\n';

	for (size_t i = 0; i < node.children.size(); i++)
		WriteNode(node.children[i], depth + 1, out);
}

} // unnamed namespace


bool
attributeIsQuoted(const std::string& name)
{
	return name == "info" || name == "href" || name == "src" || name == "alt"
		|| name == "title";
}


std::string
quoteCanonical(const std::string& value)
{
	std::string out;
	out.reserve(value.size() + 2);
	out += '"';
	for (size_t i = 0; i < value.size(); i++) {
		char c = value[i];
		switch (c) {
			case '\\':	out += "\\\\"; break;
			case '"':	out += "\\\""; break;
			case '\n':	out += "\\n"; break;
			case '\t':	out += "\\t"; break;
			// Everything else, CR and other controls included, is raw bytes.
			default:	out += c; break;
		}
	}
	out += '"';
	return out;
}


std::string
canonicalText(const RenderNode& root)
{
	std::string out;
	WriteNode(root, 0, out);
	return out;
}

} // namespace markedlykit
