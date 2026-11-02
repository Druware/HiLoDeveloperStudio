/*
 * RenderTree.h -- the platform-neutral render tree (specification §5).
 *
 * A node has a kind, an ordered list of attributes, an optional literal and a
 * list of children. The Haiku preview consumes these nodes and nothing else; it
 * never calls the Markdown parser itself.
 *
 * The attributes are kept as name/value strings in the fixed order of §5.2,
 * exactly as they appear in the canonical text form, so the serializer needs no
 * per-kind knowledge beyond which names are quoted. Use the accessors below
 * rather than indexing the vector.
 */
#ifndef MARKEDLYKIT_RENDER_TREE_H
#define MARKEDLYKIT_RENDER_TREE_H

#include <string>
#include <vector>

namespace markedlykit {

enum class NodeKind {
	// Blocks (and the root)
	kDocument,
	kHeading,
	kParagraph,
	kBlockquote,
	kList,
	kItem,
	kCodeBlock,
	kHtml,
	kThematicBreak,
	kTable,
	kRow,
	kCell,

	// Inlines
	kText,
	kSoftBreak,
	kLineBreak,
	kEmphasis,
	kStrong,
	kStrikethrough,
	kCode,
	kLink,
	kImage,
	kInlineHtml
};

//! The kind's name as it appears in the canonical form ("codeblock", ...).
const char* KindName(NodeKind kind);

//! Whether the kind carries a literal (codeblock, html, text, code,
//! inlinehtml). Such a node always has one, possibly empty.
bool KindHasLiteral(NodeKind kind);

//! Whether the kind is one of the block kinds of §5.1 (not the document).
bool KindIsBlock(NodeKind kind);


struct Attribute {
	std::string			name;
	std::string			value;
};


struct RenderNode {
	NodeKind				kind = NodeKind::kDocument;
	std::vector<Attribute>	attributes;
	std::string				literal;
	std::vector<RenderNode>	children;

	RenderNode() = default;
	explicit RenderNode(NodeKind nodeKind) : kind(nodeKind) {}

	//! Appends an attribute. Callers add them in §5.2 order.
	void AddAttribute(const std::string& name, const std::string& value);

	//! The attribute's value, or NULL when the node has no such attribute.
	const std::string* FindAttribute(const char* name) const;

	//! Replaces an existing attribute's value; returns false if absent.
	bool SetAttribute(const char* name, const std::string& value);

	//! The attribute's value, or \a fallback when absent.
	std::string AttributeOr(const char* name, const std::string& fallback) const;

	//! "true" attributes (ordered, tight, safe, header) as a bool.
	bool BoolAttribute(const char* name) const;

	//! Integer attributes (level, start). \a fallback when absent or invalid.
	long IntAttribute(const char* name, long fallback) const;
};

} // namespace markedlykit

#endif // MARKEDLYKIT_RENDER_TREE_H
