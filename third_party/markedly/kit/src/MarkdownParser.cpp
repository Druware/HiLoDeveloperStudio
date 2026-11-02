/*
 * MarkdownParser.cpp -- the md4c 0.6.0 adapter.
 *
 * md4c is a push parser: it calls enter/leave for every block and span and a
 * text callback for each run of text. This file turns those events into the
 * render tree of §5 and closes the gaps §4.3 lists for md4c:
 *
 *   H1  the flag set                                  md4cFlags()
 *   H2  tight items carry no paragraph                _InlineParent()
 *   H3  entities verbatim, also in attributes         decodeEntity(),
 *                                                     DecodeAttribute()
 *   H4  trailing punctuation on permissive URLs       _FinishAutolink()
 *   H5  code block info and final newline             _EnterBlock(),
 *                                                     FinishCodeLiteral()
 *   H6  image alt is text between IMG enter/leave     fImageDepth
 *   H7  task state                                    _EnterBlock() (LI)
 *   H8  www./mailto: prefixes are md4c's own          (nothing to do)
 *   H9  breaks, HTML, tables                          _Text(), _LeaveBlock()
 *   H10 adjacent text merged                          _AppendText(),
 *                                                     MergeTextNodes()
 *
 * and one gap the list does not name: md4c re-creates the leading white space
 * of every code-block and HTML-block line as spaces, so a tab there turns into
 * spaces, where N7 says tabs are kept. _VerbatimText() restores it from the
 * source (see ReconstructIndent()).
 *
 * Callbacks are C function pointers, so no exception may escape them: each
 * one catches, records the failure and returns non-zero, which makes md4c
 * stop; parse() then throws.
 *
 * NOTE: makefile-engine names objects after source basenames, so no C++ file
 * in this library may be called md4c.cpp or entity.cpp.
 */
#include <markedlykit/MarkdownParser.h>

#include <cstring>
#include <functional>
#include <new>
#include <vector>

#include <markedlykit/LinkSafety.h>

#include "../third_party/md4c/md4c.h"

extern "C" {
// entity.h has no extern "C" guard of its own.
#include "../third_party/md4c/entity.h"
}

namespace markedlykit {

namespace {

const char* const kReplacementCharacter = "\xEF\xBF\xBD";	// U+FFFD


void
AppendUTF8(std::string& out, unsigned codepoint)
{
	if (codepoint == 0 || codepoint > 0x10FFFF
		|| (codepoint >= 0xD800 && codepoint <= 0xDFFF)) {
		out += kReplacementCharacter;
		return;
	}
	if (codepoint < 0x80) {
		out += (char)codepoint;
	} else if (codepoint < 0x800) {
		out += (char)(0xC0 | (codepoint >> 6));
		out += (char)(0x80 | (codepoint & 0x3F));
	} else if (codepoint < 0x10000) {
		out += (char)(0xE0 | (codepoint >> 12));
		out += (char)(0x80 | ((codepoint >> 6) & 0x3F));
		out += (char)(0x80 | (codepoint & 0x3F));
	} else {
		out += (char)(0xF0 | (codepoint >> 18));
		out += (char)(0x80 | ((codepoint >> 12) & 0x3F));
		out += (char)(0x80 | ((codepoint >> 6) & 0x3F));
		out += (char)(0x80 | (codepoint & 0x3F));
	}
}


int
HexValue(char c)
{
	if (c >= '0' && c <= '9')
		return c - '0';
	if (c >= 'a' && c <= 'f')
		return c - 'a' + 10;
	if (c >= 'A' && c <= 'F')
		return c - 'A' + 10;
	return -1;
}


void
AppendEntity(std::string& out, const char* text, size_t size)
{
	// Numeric: "&#123;" or "&#x1F;". md4c only reports well-formed ones (1-7
	// decimal or 1-6 hex digits), but the arithmetic is guarded anyway so a
	// malformed one degrades to U+FFFD rather than to garbage.
	if (size >= 4 && text[0] == '&' && text[1] == '#' && text[size - 1] == ';') {
		bool hex = text[2] == 'x' || text[2] == 'X';
		size_t first = hex ? 3 : 2;
		if (first >= size - 1) {
			out.append(text, size);
			return;
		}
		unsigned long codepoint = 0;
		bool valid = true;
		for (size_t i = first; i < size - 1; i++) {
			int digit = hex ? HexValue(text[i])
				: ((text[i] >= '0' && text[i] <= '9') ? text[i] - '0' : -1);
			if (digit < 0) {
				valid = false;
				break;
			}
			codepoint = codepoint * (hex ? 16 : 10) + (unsigned long)digit;
			if (codepoint > 0x10FFFF)
				codepoint = 0x110000;	// saturate: becomes U+FFFD
		}
		if (!valid) {
			out.append(text, size);
			return;
		}
		AppendUTF8(out, (unsigned)codepoint);
		return;
	}

	// Named: through md4c's own table, called exactly as md4c-html.c calls
	// it -- with the '&' and the ';'.
	const ENTITY* entity = entity_lookup(text, size);
	if (entity != NULL) {
		AppendUTF8(out, entity->codepoints[0]);
		if (entity->codepoints[1] != 0)
			AppendUTF8(out, entity->codepoints[1]);
		return;
	}

	// Unknown name: stays as written.
	out.append(text, size);
}


//! H3 for MD_ATTRIBUTE: normal / entity / NUL pieces.
std::string
DecodeAttribute(const MD_ATTRIBUTE& attribute)
{
	std::string out;
	if (attribute.size == 0 || attribute.text == NULL)
		return out;
	for (int i = 0; attribute.substr_offsets[i] < attribute.size; i++) {
		MD_OFFSET offset = attribute.substr_offsets[i];
		MD_SIZE size = attribute.substr_offsets[i + 1] - offset;
		const char* text = attribute.text + offset;
		switch (attribute.substr_types[i]) {
			case MD_TEXT_ENTITY:
				AppendEntity(out, text, size);
				break;
			case MD_TEXT_NULLCHAR:
				out += kReplacementCharacter;
				break;
			default:
				out.append(text, size);
				break;
		}
	}
	return out;
}


bool
IsBlankLineContent(const std::string& text, size_t begin, size_t end)
{
	for (size_t i = begin; i < end; i++) {
		if (text[i] != ' ' && text[i] != '\t')
			return false;
	}
	return true;
}


//! N7 / H5: every line "\n"-terminated; an empty block stays "".
void
FinishCodeLiteral(std::string& literal)
{
	if (!literal.empty() && literal[literal.size() - 1] != '\n')
		literal += '\n';
}


//! N8: every line "\n"-terminated, no trailing blank lines.
void
FinishHtmlLiteral(std::string& literal)
{
	if (!literal.empty() && literal[literal.size() - 1] != '\n')
		literal += '\n';

	while (!literal.empty()) {
		// literal ends in '\n'; look at its last line.
		size_t end = literal.size() - 1;
		size_t begin = end == 0 ? std::string::npos
			: literal.rfind('\n', end - 1);
		size_t lineBegin = begin == std::string::npos ? 0 : begin + 1;
		if (!IsBlankLineContent(literal, lineBegin, end))
			break;
		literal.erase(lineBegin);
	}
}


bool
PointsInto(const char* pointer, const char* begin, size_t size)
{
	// std::less gives a total order even for unrelated pointers.
	std::less<const char*> less;
	return !less(pointer, begin) && less(pointer, begin + size);
}


/*!	md4c reports a verbatim line as \a mdIndent columns of spaces from a
	static string, then the rest of the line from the source starting at
	\a content. When the source white space just before \a content holds a
	tab, rebuild the last \a mdIndent columns of it from the source instead:
	whole tabs stay tabs, and a tab only partly inside those columns gives the
	spaces of its remaining part (CommonMark's rule for partially consumed
	tabs). Columns are absolute, with tab stops every 4, as in CommonMark;
	everything before code content on a line is ASCII container syntax, so
	bytes are columns there. Returns false to keep md4c's spaces.
*/
bool
ReconstructIndent(const char* input, size_t inputSize, const char* content,
	size_t mdIndent, std::string& outIndent)
{
	if (!PointsInto(content, input, inputSize))
		return false;

	const char* wsBegin = content;
	while (wsBegin > input && (wsBegin[-1] == ' ' || wsBegin[-1] == '\t'))
		wsBegin--;
	if (memchr(wsBegin, '\t', (size_t)(content - wsBegin)) == NULL)
		return false;

	const char* lineBegin = wsBegin;
	while (lineBegin > input && lineBegin[-1] != '\n' && lineBegin[-1] != '\r')
		lineBegin--;

	size_t column = 0;
	for (const char* p = lineBegin; p < wsBegin; p++)
		column = *p == '\t' ? (column / 4 + 1) * 4 : column + 1;
	size_t startColumn = column;
	size_t endColumn = column;
	for (const char* p = wsBegin; p < content; p++)
		endColumn = *p == '\t' ? (endColumn / 4 + 1) * 4 : endColumn + 1;

	if (mdIndent > endColumn - startColumn)
		return false;		// inconsistent with md4c; keep its spaces
	size_t boundary = endColumn - mdIndent;

	std::string indent;
	column = startColumn;
	for (const char* p = wsBegin; p < content; p++) {
		size_t next = *p == '\t' ? (column / 4 + 1) * 4 : column + 1;
		if (column >= boundary)
			indent += *p;
		else if (next > boundary)
			indent.append(next - boundary, ' ');
		column = next;
	}
	outIndent = indent;
	return true;
}


//! H10 / N1: adjacent text merged, no empty text, throughout the tree.
void
MergeTextNodes(RenderNode& node)
{
	std::vector<RenderNode> merged;
	merged.reserve(node.children.size());
	for (size_t i = 0; i < node.children.size(); i++) {
		RenderNode& child = node.children[i];
		if (child.kind == NodeKind::kText) {
			if (child.literal.empty())
				continue;
			if (!merged.empty() && merged.back().kind == NodeKind::kText) {
				merged.back().literal += child.literal;
				continue;
			}
		}
		merged.push_back(std::move(child));
	}
	node.children.swap(merged);

	for (size_t i = 0; i < node.children.size(); i++)
		MergeTextNodes(node.children[i]);
}


//! The last child of \a parent if it is raw inline HTML whose tag has not
//! been closed by a '>' yet, else NULL.
RenderNode*
OpenInlineHtml(RenderNode* parent)
{
	if (parent->children.empty())
		return NULL;
	RenderNode& last = parent->children.back();
	if (last.kind != NodeKind::kInlineHtml || last.literal.empty()
		|| last.literal[last.literal.size() - 1] == '>') {
		return NULL;
	}
	return &last;
}


bool
IsAsciiAlnum(char c)
{
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
		|| (c >= '0' && c <= '9');
}


bool
HoldsInlines(NodeKind kind)
{
	switch (kind) {
		case NodeKind::kHeading:
		case NodeKind::kParagraph:
		case NodeKind::kCell:
		case NodeKind::kEmphasis:
		case NodeKind::kStrong:
		case NodeKind::kStrikethrough:
		case NodeKind::kLink:
			return true;
		default:
			return false;
	}
}


bool
HoldsBlocks(NodeKind kind)
{
	return kind == NodeKind::kDocument || kind == NodeKind::kBlockquote
		|| kind == NodeKind::kItem;
}


enum FrameType {
	kFrameNode,			//!< a node of the tree
	kFrameTransparent,	//!< a container with no node of its own (N11)
	kFrameImplicitParagraph	//!< H2: the paragraph md4c omitted
};


struct Frame {
	FrameType			type;
	RenderNode*			node;
	//! For links: an extended (non-angle) autolink to which H4 applies.
	bool				isAutolink;
	//! For links: the first text callback's position, to tell angle
	//! autolinks (preceded by '<') from extended ones.
	const char*			firstText;
};


struct TableContext {
	RenderNode*			table;
	std::vector<std::string> aligns;
	bool				inHead;
};


class Builder {
public:
	Builder(const char* input, size_t size)
		:
		fInput(input),
		fInputSize(size),
		fRoot(NodeKind::kDocument),
		fImageDepth(0),
		fImage(NULL),
		fVerbatimLineStart(0),
		fVerbatimLineHasSource(false),
		fFailed(false)
	{
	}

	RenderNode& Root() { return fRoot; }
	bool Failed() const { return fFailed; }
	const std::string& Failure() const { return fFailure; }

	static int EnterBlock(MD_BLOCKTYPE type, void* detail, void* userData);
	static int LeaveBlock(MD_BLOCKTYPE type, void* detail, void* userData);
	static int EnterSpan(MD_SPANTYPE type, void* detail, void* userData);
	static int LeaveSpan(MD_SPANTYPE type, void* detail, void* userData);
	static int Text(MD_TEXTTYPE type, const MD_CHAR* text, MD_SIZE size,
		void* userData);

private:
	template<typename Function>
	int					_Guard(Function function);

	void				_EnterBlock(MD_BLOCKTYPE type, void* detail);
	void				_LeaveBlock(MD_BLOCKTYPE type);
	void				_EnterSpan(MD_SPANTYPE type, void* detail);
	void				_LeaveSpan(MD_SPANTYPE type);
	void				_Text(MD_TEXTTYPE type, const char* text, size_t size);
	void				_VerbatimText(RenderNode* block, MD_TEXTTYPE type,
							const char* text, size_t size);

	RenderNode*			_Top();
	RenderNode*			_PushChild(NodeKind kind, RenderNode* parent);
	void				_PushNode(NodeKind kind);
	void				_PushTransparent();
	void				_Pop();
	void				_CloseImplicitParagraph();
	RenderNode*			_InlineParent();
	void				_AppendText(RenderNode* parent, const std::string& text);
	bool				_InsideLink() const;
	void				_FinishAutolink(const Frame& frame);
	void				_FinishTable(TableContext& context);

	const char*			fInput;
	size_t				fInputSize;
	RenderNode			fRoot;
	std::vector<Frame>	fStack;
	std::vector<TableContext> fTables;

	//! H6: > 0 while inside an image's description.
	int					fImageDepth;
	RenderNode*			fImage;

	//! Inside a code or HTML block: where the current line starts in the
	//! literal, and whether its source text has been seen yet.
	size_t				fVerbatimLineStart;
	bool				fVerbatimLineHasSource;

	bool				fFailed;
	std::string			fFailure;
};


template<typename Function>
int
Builder::_Guard(Function function)
{
	if (fFailed)
		return 1;
	try {
		function();
		return 0;
	} catch (const std::bad_alloc&) {
		fFailure = "out of memory while building the render tree";
	} catch (const std::exception& exception) {
		fFailure = exception.what();
	} catch (...) {
		fFailure = "unknown failure while building the render tree";
	}
	fFailed = true;
	return 1;
}


int
Builder::EnterBlock(MD_BLOCKTYPE type, void* detail, void* userData)
{
	Builder* self = static_cast<Builder*>(userData);
	return self->_Guard([&]() { self->_EnterBlock(type, detail); });
}


int
Builder::LeaveBlock(MD_BLOCKTYPE type, void* /*detail*/, void* userData)
{
	Builder* self = static_cast<Builder*>(userData);
	return self->_Guard([&]() { self->_LeaveBlock(type); });
}


int
Builder::EnterSpan(MD_SPANTYPE type, void* detail, void* userData)
{
	Builder* self = static_cast<Builder*>(userData);
	return self->_Guard([&]() { self->_EnterSpan(type, detail); });
}


int
Builder::LeaveSpan(MD_SPANTYPE type, void* /*detail*/, void* userData)
{
	Builder* self = static_cast<Builder*>(userData);
	return self->_Guard([&]() { self->_LeaveSpan(type); });
}


int
Builder::Text(MD_TEXTTYPE type, const MD_CHAR* text, MD_SIZE size,
	void* userData)
{
	Builder* self = static_cast<Builder*>(userData);
	return self->_Guard([&]() { self->_Text(type, text, size); });
}


RenderNode*
Builder::_Top()
{
	// The innermost frame that is a node; transparent frames have none.
	for (size_t i = fStack.size(); i > 0; i--) {
		if (fStack[i - 1].node != NULL)
			return fStack[i - 1].node;
	}
	return &fRoot;
}


RenderNode*
Builder::_PushChild(NodeKind kind, RenderNode* parent)
{
	// Only the innermost open node ever gains children, so pointers to the
	// open ancestors on the stack stay valid while siblings are appended.
	parent->children.push_back(RenderNode(kind));
	return &parent->children.back();
}


void
Builder::_PushNode(NodeKind kind)
{
	Frame frame;
	frame.type = kFrameNode;
	frame.node = _PushChild(kind, _Top());
	frame.isAutolink = false;
	frame.firstText = NULL;
	fStack.push_back(frame);
}


void
Builder::_PushTransparent()
{
	Frame frame;
	frame.type = kFrameTransparent;
	frame.node = NULL;
	frame.isAutolink = false;
	frame.firstText = NULL;
	fStack.push_back(frame);
}


void
Builder::_Pop()
{
	if (!fStack.empty())
		fStack.pop_back();
}


void
Builder::_CloseImplicitParagraph()
{
	if (!fStack.empty() && fStack.back().type == kFrameImplicitParagraph)
		fStack.pop_back();
}


RenderNode*
Builder::_InlineParent()
{
	RenderNode* top = _Top();
	if (HoldsInlines(top->kind))
		return top;

	// H2: md4c delivers a tight item's text straight under MD_BLOCK_LI. Give
	// it the paragraph N3 requires; it closes at the next block or at the end
	// of the item.
	if (HoldsBlocks(top->kind)) {
		Frame frame;
		frame.type = kFrameImplicitParagraph;
		frame.node = _PushChild(NodeKind::kParagraph, top);
		frame.isAutolink = false;
		frame.firstText = NULL;
		fStack.push_back(frame);
		return frame.node;
	}

	// Inline content where §5.1 allows none (a list, table or row). md4c
	// does not produce this; dropping it keeps the tree well formed (N11).
	return NULL;
}


void
Builder::_AppendText(RenderNode* parent, const std::string& text)
{
	if (parent == NULL || text.empty())
		return;
	if (!parent->children.empty()
		&& parent->children.back().kind == NodeKind::kText) {
		parent->children.back().literal += text;
		return;
	}
	RenderNode* node = _PushChild(NodeKind::kText, parent);
	node->literal = text;
}


bool
Builder::_InsideLink() const
{
	for (size_t i = 0; i < fStack.size(); i++) {
		if (fStack[i].node != NULL && fStack[i].node->kind == NodeKind::kLink)
			return true;
	}
	return false;
}


void
Builder::_EnterBlock(MD_BLOCKTYPE type, void* detail)
{
	// Any block ends the paragraph H2 opened for a tight item's text.
	_CloseImplicitParagraph();

	switch (type) {
		case MD_BLOCK_DOC:
		{
			// The root already exists; a frame keeps enter/leave balanced.
			Frame frame;
			frame.type = kFrameNode;
			frame.node = &fRoot;
			frame.isAutolink = false;
			frame.firstText = NULL;
			fStack.push_back(frame);
			break;
		}

		case MD_BLOCK_QUOTE:
			_PushNode(NodeKind::kBlockquote);
			break;

		case MD_BLOCK_UL:
		{
			const MD_BLOCK_UL_DETAIL* ul
				= static_cast<const MD_BLOCK_UL_DETAIL*>(detail);
			_PushNode(NodeKind::kList);
			_Top()->AddAttribute("ordered", "false");
			_Top()->AddAttribute("tight", ul->is_tight ? "true" : "false");
			break;
		}

		case MD_BLOCK_OL:
		{
			const MD_BLOCK_OL_DETAIL* ol
				= static_cast<const MD_BLOCK_OL_DETAIL*>(detail);
			_PushNode(NodeKind::kList);
			_Top()->AddAttribute("ordered", "true");
			_Top()->AddAttribute("start",
				std::to_string((unsigned long)ol->start));
			_Top()->AddAttribute("tight", ol->is_tight ? "true" : "false");
			break;
		}

		case MD_BLOCK_LI:
		{
			// H7.
			const MD_BLOCK_LI_DETAIL* li
				= static_cast<const MD_BLOCK_LI_DETAIL*>(detail);
			_PushNode(NodeKind::kItem);
			if (li->is_task) {
				bool checked = li->task_mark == 'x' || li->task_mark == 'X';
				_Top()->AddAttribute("task", checked ? "checked" : "unchecked");
			}
			break;
		}

		case MD_BLOCK_HR:
			_PushNode(NodeKind::kThematicBreak);
			break;

		case MD_BLOCK_H:
		{
			const MD_BLOCK_H_DETAIL* h
				= static_cast<const MD_BLOCK_H_DETAIL*>(detail);
			_PushNode(NodeKind::kHeading);
			_Top()->AddAttribute("level", std::to_string((unsigned long)h->level));
			break;
		}

		case MD_BLOCK_CODE:
		{
			// H5: lang is the first word of the info string; its pieces are
			// decoded per H3. Cut again at white space in case an entity
			// decoded to some (N7: the first word after entities).
			const MD_BLOCK_CODE_DETAIL* code
				= static_cast<const MD_BLOCK_CODE_DETAIL*>(detail);
			_PushNode(NodeKind::kCodeBlock);
			fVerbatimLineStart = 0;
			fVerbatimLineHasSource = false;
			std::string info = DecodeAttribute(code->lang);
			size_t space = info.find_first_of(" \t\n");
			if (space != std::string::npos)
				info.erase(space);
			if (!info.empty())
				_Top()->AddAttribute("info", info);
			break;
		}

		case MD_BLOCK_HTML:
			_PushNode(NodeKind::kHtml);
			fVerbatimLineStart = 0;
			fVerbatimLineHasSource = false;
			break;

		case MD_BLOCK_P:
			_PushNode(NodeKind::kParagraph);
			break;

		case MD_BLOCK_TABLE:
		{
			_PushNode(NodeKind::kTable);
			TableContext context;
			context.table = _Top();
			context.inHead = false;
			fTables.push_back(context);
			break;
		}

		case MD_BLOCK_THEAD:
			if (!fTables.empty())
				fTables.back().inHead = true;
			_PushTransparent();
			break;

		case MD_BLOCK_TBODY:
			if (!fTables.empty())
				fTables.back().inHead = false;
			_PushTransparent();
			break;

		case MD_BLOCK_TR:
			_PushNode(NodeKind::kRow);
			if (!fTables.empty() && fTables.back().inHead)
				_Top()->AddAttribute("header", "true");
			break;

		case MD_BLOCK_TH:
		case MD_BLOCK_TD:
		{
			const MD_BLOCK_TD_DETAIL* td
				= static_cast<const MD_BLOCK_TD_DETAIL*>(detail);
			_PushNode(NodeKind::kCell);
			if (!fTables.empty() && fTables.back().inHead) {
				const char* align = "none";
				switch (td->align) {
					case MD_ALIGN_LEFT:		align = "left"; break;
					case MD_ALIGN_CENTER:	align = "center"; break;
					case MD_ALIGN_RIGHT:	align = "right"; break;
					default:				align = "none"; break;
				}
				fTables.back().aligns.push_back(align);
			}
			break;
		}

		default:
			// Footnotes, admonitions and blank-line blocks are not enabled
			// (H1); anything else md4c might add becomes its children (N11).
			_PushTransparent();
			break;
	}
}


void
Builder::_FinishTable(TableContext& context)
{
	// N5: one entry per header cell; every row exactly that many cells.
	std::string columns;
	for (size_t i = 0; i < context.aligns.size(); i++) {
		if (i > 0)
			columns += ',';
		columns += context.aligns[i];
	}
	context.table->AddAttribute("columns", columns);

	size_t count = context.aligns.size();
	for (size_t r = 0; r < context.table->children.size(); r++) {
		RenderNode& row = context.table->children[r];
		if (row.children.size() > count)
			row.children.resize(count);
		while (row.children.size() < count)
			row.children.push_back(RenderNode(NodeKind::kCell));
	}
}


void
Builder::_LeaveBlock(MD_BLOCKTYPE type)
{
	_CloseImplicitParagraph();
	if (fStack.empty())
		return;

	Frame frame = fStack.back();
	if (frame.node != NULL) {
		switch (frame.node->kind) {
			case NodeKind::kCodeBlock:
				FinishCodeLiteral(frame.node->literal);
				break;
			case NodeKind::kHtml:
				FinishHtmlLiteral(frame.node->literal);
				break;
			case NodeKind::kTable:
				if (!fTables.empty() && fTables.back().table == frame.node) {
					_FinishTable(fTables.back());
					fTables.pop_back();
				}
				break;
			default:
				break;
		}
	}
	(void)type;
	_Pop();
}


void
Builder::_EnterSpan(MD_SPANTYPE type, void* detail)
{
	// H6: inside an image description only text matters; nested spans,
	// including nested images, leave no node.
	if (fImageDepth > 0) {
		if (type == MD_SPAN_IMG)
			fImageDepth++;
		return;
	}

	RenderNode* parent = NULL;
	switch (type) {
		case MD_SPAN_EM:
		case MD_SPAN_STRONG:
		case MD_SPAN_DEL:
		case MD_SPAN_CODE:
		case MD_SPAN_A:
		case MD_SPAN_IMG:
			parent = _InlineParent();
			break;
		default:
			break;
	}

	if (parent == NULL) {
		// An extension span that is not enabled, or nowhere to put it: its
		// content goes to the enclosing node (N11).
		if (type == MD_SPAN_IMG)
			fImageDepth++;		// still swallow its description as alt
		else
			_PushTransparent();
		return;
	}

	Frame frame;
	frame.type = kFrameNode;
	frame.node = NULL;
	frame.isAutolink = false;
	frame.firstText = NULL;

	switch (type) {
		case MD_SPAN_EM:
			frame.node = _PushChild(NodeKind::kEmphasis, parent);
			break;

		case MD_SPAN_STRONG:
			frame.node = _PushChild(NodeKind::kStrong, parent);
			break;

		case MD_SPAN_DEL:
			frame.node = _PushChild(NodeKind::kStrikethrough, parent);
			break;

		case MD_SPAN_CODE:
			frame.node = _PushChild(NodeKind::kCode, parent);
			break;

		case MD_SPAN_A:
		{
			// A link never contains a link (§5.1); md4c does not nest them,
			// and if it ever did the inner one would become its text.
			if (_InsideLink()) {
				_PushTransparent();
				return;
			}
			const MD_SPAN_A_DETAIL* a
				= static_cast<const MD_SPAN_A_DETAIL*>(detail);
			std::string href = DecodeAttribute(a->href);
			std::string title = DecodeAttribute(a->title);
			frame.node = _PushChild(NodeKind::kLink, parent);
			frame.node->AddAttribute("href", href);
			frame.node->AddAttribute("safe", isSafeHref(href) ? "true" : "false");
			if (!title.empty())
				frame.node->AddAttribute("title", title);
			frame.isAutolink = a->is_autolink != 0;
			break;
		}

		case MD_SPAN_IMG:
		{
			const MD_SPAN_IMG_DETAIL* img
				= static_cast<const MD_SPAN_IMG_DETAIL*>(detail);
			std::string src = DecodeAttribute(img->src);
			std::string title = DecodeAttribute(img->title);
			frame.node = _PushChild(NodeKind::kImage, parent);
			frame.node->AddAttribute("src", src);
			frame.node->AddAttribute("alt", std::string());
			if (!title.empty())
				frame.node->AddAttribute("title", title);
			fImage = frame.node;
			fImageDepth = 1;
			break;
		}

		default:
			break;
	}

	fStack.push_back(frame);
}


void
Builder::_FinishAutolink(const Frame& frame)
{
	// H4 applies to extended autolinks only. An angle autolink -- its text
	// sits right after a '<' in the source -- keeps every character.
	if (frame.firstText != NULL && frame.firstText > fInput
		&& frame.firstText <= fInput + fInputSize
		&& frame.firstText[-1] == '<') {
		return;
	}

	RenderNode* link = frame.node;
	if (link->children.empty() || link->children.back().kind != NodeKind::kText)
		return;

	RenderNode& text = link->children.back();
	size_t trim = autolinkTrailingTrim(text.literal);
	if (trim == 0)
		return;

	std::string trailing = text.literal.substr(text.literal.size() - trim);
	text.literal.erase(text.literal.size() - trim);
	if (text.literal.empty())
		link->children.pop_back();

	// The href is the shown text (plus md4c's http:// or mailto: prefix), so
	// it ends with the same characters.
	const std::string* href = link->FindAttribute("href");
	if (href != NULL && href->size() >= trailing.size()
		&& href->compare(href->size() - trailing.size(), trailing.size(),
			trailing) == 0) {
		std::string trimmed = href->substr(0, href->size() - trailing.size());
		link->SetAttribute("href", trimmed);
		link->SetAttribute("safe", isSafeHref(trimmed) ? "true" : "false");
	}

	// The characters move to a text node right after the link; the merge pass
	// joins it with whatever text follows.
	RenderNode* parent = _Top();
	_AppendText(parent, trailing);
}


void
Builder::_LeaveSpan(MD_SPANTYPE type)
{
	if (fImageDepth > 0) {
		if (type != MD_SPAN_IMG)
			return;
		fImageDepth--;
		if (fImageDepth > 0)
			return;
		// The outermost image is done. It had a frame only if it had a node.
		if (fImage != NULL) {
			fImage = NULL;
			_Pop();
		}
		return;
	}

	if (fStack.empty())
		return;
	Frame frame = fStack.back();
	_Pop();
	if (type == MD_SPAN_A && frame.node != NULL && frame.isAutolink)
		_FinishAutolink(frame);
}


void
Builder::_VerbatimText(RenderNode* block, MD_TEXTTYPE type, const char* text,
	size_t size)
{
	std::string& literal = block->literal;
	switch (type) {
		case MD_TEXT_NULLCHAR:
			literal += kReplacementCharacter;
			fVerbatimLineHasSource = true;
			return;
		case MD_TEXT_BR:
		case MD_TEXT_SOFTBR:
			// Not sent inside verbatim blocks; a line end if they ever are.
			literal += '\n';
			fVerbatimLineStart = literal.size();
			fVerbatimLineHasSource = false;
			return;
		default:
			break;
	}

	// The first source piece of a line: what md4c emitted before it on this
	// line is its own indentation, all spaces (see ReconstructIndent()).
	if (!fVerbatimLineHasSource && PointsInto(text, fInput, fInputSize)) {
		fVerbatimLineHasSource = true;
		size_t indent = literal.size() - fVerbatimLineStart;
		bool allSpaces = literal.find_first_not_of(' ', fVerbatimLineStart)
			== std::string::npos;
		std::string rebuilt;
		if (indent > 0 && allSpaces
			&& ReconstructIndent(fInput, fInputSize, text, indent, rebuilt)) {
			literal.erase(fVerbatimLineStart);
			literal += rebuilt;
		}
	}

	literal.append(text, size);
	if (size > 0 && text[size - 1] == '\n') {
		fVerbatimLineStart = literal.size();
		fVerbatimLineHasSource = false;
	}
}


void
Builder::_Text(MD_TEXTTYPE type, const char* text, size_t size)
{
	// H6: the image description accumulates as plain text (N10).
	if (fImageDepth > 0) {
		if (fImage == NULL)
			return;
		std::string& alt = fImage->attributes[1].value;
		switch (type) {
			case MD_TEXT_NORMAL:
			case MD_TEXT_CODE:
			case MD_TEXT_LATEXMATH:
				alt.append(text, size);
				break;
			case MD_TEXT_ENTITY:
				AppendEntity(alt, text, size);
				break;
			case MD_TEXT_NULLCHAR:
				alt += kReplacementCharacter;
				break;
			case MD_TEXT_BR:
			case MD_TEXT_SOFTBR:
				alt += ' ';
				break;
			case MD_TEXT_HTML:
				// Inline HTML contributes nothing to alt (N10).
				break;
		}
		return;
	}

	RenderNode* top = _Top();

	if (top->kind == NodeKind::kCodeBlock || top->kind == NodeKind::kHtml) {
		_VerbatimText(top, type, text, size);
		return;
	}

	// A code span collects its literal.
	if (top->kind == NodeKind::kCode) {
		switch (type) {
			case MD_TEXT_NULLCHAR:
				top->literal += kReplacementCharacter;
				break;
			case MD_TEXT_BR:
			case MD_TEXT_SOFTBR:
				// Inside a code span a line ending is a space (N7).
				top->literal += ' ';
				break;
			default:
				top->literal.append(text, size);
				break;
		}
		return;
	}

	// Remember where an autolink's text starts in the source (see
	// _FinishAutolink).
	if (!fStack.empty() && fStack.back().node != NULL
		&& fStack.back().node->kind == NodeKind::kLink
		&& fStack.back().firstText == NULL) {
		fStack.back().firstText = text;
	}

	RenderNode* parent = _InlineParent();
	if (parent == NULL)
		return;

	switch (type) {
		case MD_TEXT_NORMAL:
		case MD_TEXT_CODE:
		case MD_TEXT_LATEXMATH:
			_AppendText(parent, std::string(text, size));
			break;

		case MD_TEXT_ENTITY:
		{
			std::string decoded;
			AppendEntity(decoded, text, size);
			_AppendText(parent, decoded);
			break;
		}

		case MD_TEXT_NULLCHAR:
			_AppendText(parent, kReplacementCharacter);
			break;

		case MD_TEXT_BR:
			_PushChild(NodeKind::kLineBreak, parent);
			break;

		case MD_TEXT_SOFTBR:
		{
			// Should md4c ever report a line end inside a raw tag as a soft
			// break, it still belongs to the tag (see MD_TEXT_HTML).
			RenderNode* open = OpenInlineHtml(parent);
			if (open != NULL) {
				open->literal += '\n';
				break;
			}
			_PushChild(NodeKind::kSoftBreak, parent);
			break;
		}

		case MD_TEXT_HTML:
		{
			// An inline HTML tag may span lines, and md4c then delivers it in
			// several HTML pieces (the line end is one of them). N8 wants the
			// tag exactly as written, so the pieces are joined until the
			// literal reaches the '>' every kind of raw inline HTML ends
			// with. Two tags in a row ("<b><i>") stay two nodes.
			RenderNode* open = OpenInlineHtml(parent);
			if (open != NULL) {
				open->literal.append(text, size);
				break;
			}
			RenderNode* node = _PushChild(NodeKind::kInlineHtml, parent);
			node->literal.assign(text, size);
			break;
		}
	}
}

} // unnamed namespace


unsigned
md4cFlags()
{
	// H1 / §4.2: exactly these. Not MD_DIALECT_GITHUB, which adds footnotes
	// and admonitions.
	return MD_FLAG_TABLES | MD_FLAG_STRIKETHROUGH | MD_FLAG_TASKLISTS
		| MD_FLAG_PERMISSIVEURLAUTOLINKS | MD_FLAG_PERMISSIVEWWWAUTOLINKS
		| MD_FLAG_PERMISSIVEEMAILAUTOLINKS;
}


std::string
decodeEntity(const std::string& entity)
{
	std::string out;
	AppendEntity(out, entity.data(), entity.size());
	return out;
}


size_t
autolinkTrailingTrim(const std::string& linkText)
{
	// GFM "Autolinks (extension)", extended autolink path validation, applied
	// repeatedly as cmark-gfm does:
	//  - ? ! . , : * _ ~ at the end are not part of the link;
	//  - a final ')' is dropped while the link has more ')' than '(';
	//  - a final ';' ending something that looks like an entity (&alnum+;)
	//    is dropped together with that entity-like text.
	size_t end = linkText.size();
	while (end > 0) {
		char c = linkText[end - 1];
		if (strchr("?!.,:*_~", c) != NULL) {
			end--;
			continue;
		}
		if (c == ')') {
			size_t open = 0;
			size_t close = 0;
			for (size_t i = 0; i < end; i++) {
				if (linkText[i] == '(')
					open++;
				else if (linkText[i] == ')')
					close++;
			}
			if (close > open) {
				end--;
				continue;
			}
			break;
		}
		if (c == ';') {
			size_t i = end - 1;
			while (i > 0 && IsAsciiAlnum(linkText[i - 1]))
				i--;
			if (i > 0 && i < end - 1 && linkText[i - 1] == '&') {
				end = i - 1;
				continue;
			}
			break;
		}
		break;
	}
	return linkText.size() - end;
}


RenderNode
parse(const std::string& text)
{
	if (text.size() > 0xFFFFFFFFu)
		throw ParseError("the document is too large to parse");

	Builder builder(text.data(), text.size());

	MD_PARSER parser;
	memset(&parser, 0, sizeof(parser));
	parser.abi_version = 0;
	parser.flags = md4cFlags();
	parser.enter_block = &Builder::EnterBlock;
	parser.leave_block = &Builder::LeaveBlock;
	parser.enter_span = &Builder::EnterSpan;
	parser.leave_span = &Builder::LeaveSpan;
	parser.text = &Builder::Text;
	parser.debug_log = NULL;
	parser.syntax = NULL;

	int result = md_parse(text.data(), (MD_SIZE)text.size(), &parser, &builder);
	if (builder.Failed())
		throw ParseError(builder.Failure());
	if (result != 0)
		throw ParseError("md4c failed to parse the document (md_parse returned "
			+ std::to_string(result) + ")");

	RenderNode root;
	root.kind = NodeKind::kDocument;
	root.children.swap(builder.Root().children);
	MergeTextNodes(root);
	return root;
}

} // namespace markedlykit
