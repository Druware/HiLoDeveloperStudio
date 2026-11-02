/*
 * PreviewRenderer.cpp
 */
#include "PreviewRenderer.h"

#include <math.h>

#include <InterfaceDefs.h>

#include <markedlykit/LinkSafety.h>

using markedlykit::NodeKind;
using markedlykit::RenderNode;

namespace markedly {

namespace {

//! Whether \a font can draw the single character \a utf8.
bool
HasGlyph(const BFont& font, const std::string& utf8)
{
	bool has = false;
	// VERIFY: GetHasGlyphs counts characters, not bytes; one character here.
	font.GetHasGlyphs(utf8.c_str(), 1, &has);
	return has;
}


void
UseIfMissing(const BFont& font, std::string& glyph, const std::string& fallback)
{
	if (!HasGlyph(font, glyph))
		glyph = fallback;
}


float
HeadingScale(long level)
{
	// §7: 2.0, 1.6, 1.35, 1.15, 1.0, 1.0 times the body size.
	switch (level) {
		case 1:		return 2.0f;
		case 2:		return 1.6f;
		case 3:		return 1.35f;
		case 4:		return 1.15f;
		default:	return 1.0f;
	}
}


//! Splits a "\n"-terminated literal into its lines; "" is one empty line.
std::vector<std::string>
SplitLines(const std::string& literal)
{
	std::vector<std::string> lines;
	size_t begin = 0;
	while (begin < literal.size()) {
		size_t end = literal.find('\n', begin);
		if (end == std::string::npos) {
			lines.push_back(literal.substr(begin));
			break;
		}
		lines.push_back(literal.substr(begin, end - begin));
		begin = end + 1;
	}
	if (lines.empty())
		lines.push_back(std::string());
	return lines;
}

} // unnamed namespace


PreviewTheme
PreviewTheme::FromSystem()
{
	PreviewTheme theme;
	theme.bodyFont = *be_plain_font;
	theme.fixedFont = *be_fixed_font;
	theme.text = ui_color(B_DOCUMENT_TEXT_COLOR);
	theme.background = ui_color(B_DOCUMENT_BACKGROUND_COLOR);
	theme.link = ui_color(B_LINK_TEXT_COLOR);
	// The secondary colour is derived from two theme colours, so it follows a
	// light/dark switch like they do.
	// VERIFY: mix_color(a, b, amount) moves amount/255 of the way from a to b.
	theme.secondary = mix_color(theme.text, theme.background, 100);

	// §7 fallbacks, checked against the font that draws each glyph: list and
	// task markers in the body font, table glyphs in the fixed font.
	markedlykit::PreviewGlyphs fallback = markedlykit::PreviewGlyphs::Fallback();
	UseIfMissing(theme.bodyFont, theme.glyphs.unchecked, fallback.unchecked);
	UseIfMissing(theme.bodyFont, theme.glyphs.checked, fallback.checked);
	UseIfMissing(theme.bodyFont, theme.glyphs.bullet1, fallback.bullet1);
	UseIfMissing(theme.bodyFont, theme.glyphs.bullet2, fallback.bullet2);
	UseIfMissing(theme.fixedFont, theme.glyphs.columnSeparator,
		fallback.columnSeparator);
	UseIfMissing(theme.fixedFont, theme.glyphs.horizontal, fallback.horizontal);
	UseIfMissing(theme.fixedFont, theme.glyphs.cross, fallback.cross);

	theme.ruleGlyph = "\xE2\x94\x80";		// ─
	UseIfMissing(theme.bodyFont, theme.ruleGlyph, "-");

	theme.figureSpace = "\xE2\x80\x87";		// U+2007
	UseIfMissing(theme.bodyFont, theme.figureSpace, " ");
	return theme;
}


PreviewRenderer::PreviewRenderer(const PreviewTheme& theme,
	float availableWidth)
	:
	fTheme(theme),
	fAvailableWidth(availableWidth),
	fIndentWidth(1.5f * theme.bodyFont.Size())
{
}


PreviewContent
PreviewRenderer::Render(const RenderNode& document)
{
	fContent = PreviewContent();
	BlockContext context;
	_Blocks(document.children, context, true);
	return fContent;
}


// #pragma mark - Blocks

void
PreviewRenderer::_Blocks(const std::vector<RenderNode>& blocks,
	const BlockContext& context, bool gaps)
{
	for (size_t i = 0; i < blocks.size(); i++) {
		if (i > 0 && gaps)
			_AppendGap();
		BlockContext blockContext = context;
		if (i > 0)
			blockContext.firstPrefix = context.restPrefix;
		_Block(blocks[i], blockContext);
	}
}


void
PreviewRenderer::_Block(const RenderNode& block, const BlockContext& context)
{
	switch (block.kind) {
		case NodeKind::kHeading:
		{
			long level = block.IntAttribute("level", 1);
			InlineStyle style;
			style.bold = true;
			style.scale = HeadingScale(level);
			style.quoted = context.quoted;
			if (level == 6)
				style.color = kColorSecondary;
			_AppendPrefix(context.firstPrefix);
			_Inlines(block.children, style, context.restPrefix);
			_Append("\n", style);
			break;
		}

		case NodeKind::kParagraph:
		{
			InlineStyle style;
			style.quoted = context.quoted;
			_AppendPrefix(context.firstPrefix);
			_Inlines(block.children, style, context.restPrefix);
			_Append("\n", style);
			break;
		}

		case NodeKind::kBlockquote:
		{
			// The bar sits in the indent this quote adds; nested quotes nest
			// bars because each one's x is measured from its own prefix.
			PreviewQuote quote;
			quote.start = _Offset();
			quote.x = _PrefixWidth(context.restPrefix) + 1.0f;

			std::string indent = _Spaces(fTheme.bodyFont.Size());
			BlockContext inner = context;
			inner.firstPrefix = context.firstPrefix + indent;
			inner.restPrefix = context.restPrefix + indent;
			inner.quoted = true;
			_Blocks(block.children, inner, true);

			quote.end = _Offset();
			if (quote.end > quote.start)
				fContent.quotes.push_back(quote);
			break;
		}

		case NodeKind::kList:
			_List(block, context);
			break;

		case NodeKind::kCodeBlock:
			_Verbatim(block.literal, context, context.quoted);
			break;

		case NodeKind::kHtml:
			_Verbatim(block.literal, context, true);
			break;

		case NodeKind::kThematicBreak:
			_ThematicBreak(context);
			break;

		case NodeKind::kTable:
			_Table(block, context);
			break;

		default:
			// Not a block kind (§5.1). The kit never produces one here; a
			// container would be shown through its children (N11).
			if (!block.children.empty())
				_Blocks(block.children, context, true);
			break;
	}
}


void
PreviewRenderer::_List(const RenderNode& list, const BlockContext& context)
{
	bool ordered = list.BoolAttribute("ordered");
	bool tight = list.BoolAttribute("tight");
	long start = list.IntAttribute("start", 1);
	size_t count = list.children.size();

	for (size_t i = 0; i < count; i++) {
		const RenderNode& item = list.children[i];
		if (i > 0 && !tight)
			_AppendGap();

		// The marker: a task box, the number, or the bullet for this depth.
		std::string marker;
		const std::string* task = item.FindAttribute("task");
		if (task != NULL) {
			marker = *task == "checked" ? fTheme.glyphs.checked
				: fTheme.glyphs.unchecked;
		} else if (ordered) {
			marker = markedlykit::orderedMarker(start, i, count,
				fTheme.figureSpace);
		} else {
			marker = markedlykit::bulletForDepth(fTheme.glyphs,
				context.listDepth);
		}
		marker += " ";

		// Right-aligned in a marker column about 1.5 em wide.
		float markerWidth = _PrefixWidth(marker);
		std::string lead;
		if (fIndentWidth - markerWidth > _PrefixWidth(" ") / 2)
			lead = _Spaces(fIndentWidth - markerWidth);

		BlockContext inner = context;
		inner.firstPrefix = (i == 0 ? context.firstPrefix : context.restPrefix)
			+ lead + marker;
		inner.restPrefix = context.restPrefix + _Spaces(_PrefixWidth(lead + marker));
		inner.listDepth = context.listDepth + 1;

		if (item.children.empty()) {
			_AppendPrefix(inner.firstPrefix);
			InlineStyle style;
			_Append("\n", style);
			continue;
		}
		_Blocks(item.children, inner, !tight);
	}
}


void
PreviewRenderer::_Verbatim(const std::string& literal,
	const BlockContext& context, bool secondary)
{
	InlineStyle style;
	style.mono = true;
	style.quoted = context.quoted;
	if (secondary)
		style.color = kColorSecondary;

	std::vector<std::string> lines = SplitLines(literal);
	for (size_t i = 0; i < lines.size(); i++) {
		_AppendPrefix(i == 0 ? context.firstPrefix : context.restPrefix);
		_Append(lines[i], style);
		_Append("\n", style);
	}
}


void
PreviewRenderer::_ThematicBreak(const BlockContext& context)
{
	fContent.widthDependent = true;

	float glyphWidth = fTheme.bodyFont.StringWidth(fTheme.ruleGlyph.c_str());
	float room = fAvailableWidth - _PrefixWidth(context.firstPrefix);
	size_t count = 3;
	if (glyphWidth > 0 && room > 0) {
		float fit = floorf(room / glyphWidth) - 1;
		if (fit > 3)
			count = fit > 2000 ? 2000 : (size_t)fit;
	}

	InlineStyle style;
	style.color = kColorSecondary;
	_AppendPrefix(context.firstPrefix);
	_Append(markedlykit::repeatString(fTheme.ruleGlyph, count), style);
	_Append("\n", style);
}


void
PreviewRenderer::_Table(const RenderNode& table, const BlockContext& context)
{
	// §7 Haiku: aligned monospace text. Widths in code points come from the
	// kit, which measures exactly the text _Inlines() draws for a cell.
	markedlykit::TableLayout layout = markedlykit::layoutTable(table);
	std::string separator = markedlykit::columnSeparator(fTheme.glyphs);

	InlineStyle lineStyle;
	lineStyle.mono = true;
	lineStyle.quoted = context.quoted;
	InlineStyle separatorStyle = lineStyle;
	separatorStyle.color = kColorSecondary;

	for (size_t r = 0; r < table.children.size(); r++) {
		const RenderNode& row = table.children[r];
		bool header = row.BoolAttribute("header");

		InlineStyle cellStyle = lineStyle;
		cellStyle.bold = header;
		cellStyle.inTable = true;

		_AppendPrefix(r == 0 ? context.firstPrefix : context.restPrefix);
		for (size_t c = 0; c < row.children.size() && c < layout.widths.size();
				c++) {
			if (c > 0)
				_Append(separator, separatorStyle);
			const RenderNode& cell = row.children[c];
			size_t width = markedlykit::codePointCount(
				markedlykit::displayText(cell));
			size_t left = 0;
			size_t right = 0;
			markedlykit::cellPadding(layout.widths[c], width, layout.aligns[c],
				left, right);
			_Append(std::string(left, ' '), lineStyle);
			_Inlines(cell.children, cellStyle, context.restPrefix);
			_Append(std::string(right, ' '), lineStyle);
		}
		_Append("\n", lineStyle);

		if (header) {
			_AppendPrefix(context.restPrefix);
			_Append(markedlykit::tableRule(layout, fTheme.glyphs),
				separatorStyle);
			_Append("\n", lineStyle);
		}
	}
}


// #pragma mark - Inlines

void
PreviewRenderer::_Inlines(const std::vector<RenderNode>& inlines,
	const InlineStyle& style, const std::string& restPrefix)
{
	for (size_t i = 0; i < inlines.size(); i++)
		_Inline(inlines[i], style, restPrefix);
}


void
PreviewRenderer::_Inline(const RenderNode& node, const InlineStyle& style,
	const std::string& restPrefix)
{
	switch (node.kind) {
		case NodeKind::kText:
			_Append(node.literal, style);
			break;

		case NodeKind::kSoftBreak:
			_Append(" ", style);
			break;

		case NodeKind::kLineBreak:
			if (style.inTable) {
				_Append(" ", style);
			} else {
				_Append("\n", style);
				_AppendPrefix(restPrefix);
			}
			break;

		case NodeKind::kEmphasis:
		{
			InlineStyle inner = style;
			inner.italic = true;
			_Inlines(node.children, inner, restPrefix);
			break;
		}

		case NodeKind::kStrong:
		{
			InlineStyle inner = style;
			inner.bold = true;
			_Inlines(node.children, inner, restPrefix);
			break;
		}

		case NodeKind::kStrikethrough:
		{
			InlineStyle inner = style;
			inner.strike = true;
			_Inlines(node.children, inner, restPrefix);
			break;
		}

		case NodeKind::kCode:
		{
			// Haiku: monospace only, no background (runs carry none).
			InlineStyle inner = style;
			inner.mono = true;
			_Append(node.literal, inner);
			break;
		}

		case NodeKind::kLink:
		{
			// Safe and unsafe links look the same (§7); only the range's
			// `safe` decides whether a click does anything.
			PreviewLink link;
			link.href = node.AttributeOr("href", std::string());
			link.safe = node.BoolAttribute("safe");
			std::string title = node.AttributeOr("title", std::string());
			link.toolTip = link.safe ? title : link.href;

			InlineStyle inner = style;
			inner.color = kColorLink;
			inner.underline = true;
			inner.inLink = true;

			link.start = _Offset();
			if (node.children.empty())
				_Append(link.href, inner);
			else
				_Inlines(node.children, inner, restPrefix);
			link.end = _Offset();
			if (link.end > link.start)
				fContent.links.push_back(link);
			break;
		}

		case NodeKind::kImage:
		{
			// §6.2: never fetched; a placeholder. Inside a link it is part of
			// that link's text and has no range of its own.
			std::string alt = node.AttributeOr("alt", std::string());
			std::string placeholder = markedlykit::imagePlaceholder(alt);
			if (style.inLink) {
				_Append(placeholder, style);
				break;
			}

			std::string src = node.AttributeOr("src", std::string());
			std::string title = node.AttributeOr("title", std::string());
			bool safe = markedlykit::isSafeHref(src);

			// §7: in the secondary colour; a safe one is clickable (the
			// cursor changes over it) but looks the same as an inert one.
			InlineStyle inner = style;
			inner.color = kColorSecondary;

			PreviewLink link;
			link.start = _Offset();
			_Append(placeholder, inner);
			link.end = _Offset();
			link.href = src;
			link.safe = safe;
			link.toolTip = title;
			// An inert image needs a range only to show its title.
			if (link.end > link.start && (safe || !title.empty()))
				fContent.links.push_back(link);
			break;
		}

		case NodeKind::kInlineHtml:
		{
			// §6.3: verbatim, monospace, secondary colour; never interpreted.
			InlineStyle inner = style;
			inner.mono = true;
			inner.color = kColorSecondary;
			std::vector<std::string> lines = SplitLines(node.literal + "\n");
			for (size_t i = 0; i < lines.size(); i++) {
				if (i > 0) {
					if (style.inTable) {
						_Append(" ", inner);
					} else {
						_Append("\n", inner);
						_AppendPrefix(restPrefix);
					}
				}
				_Append(lines[i], inner);
			}
			break;
		}

		default:
			// Not an inline kind; show any children in place (N11).
			_Inlines(node.children, style, restPrefix);
			break;
	}
}


// #pragma mark - Output

int32
PreviewRenderer::_Offset() const
{
	return (int32)fContent.text.size();
}


BFont
PreviewRenderer::_FontFor(const InlineStyle& style) const
{
	BFont font = style.mono ? fTheme.fixedFont : fTheme.bodyFont;
	float size = fTheme.bodyFont.Size() * style.scale;
	if (style.mono)
		size *= 0.9f;
	font.SetSize(size);

	uint16 face = 0;
	if (style.bold)
		face |= B_BOLD_FACE;
	if (style.italic)
		face |= B_ITALIC_FACE;
	if (style.underline)
		face |= B_UNDERSCORE_FACE;
	if (style.strike)
		face |= B_STRIKEOUT_FACE;
	// VERIFY: combined faces (bold italic, bold underlined) resolve to the
	// family's matching style, and underscore/strikeout are drawn by the
	// app_server for any font.
	font.SetFace(face == 0 ? B_REGULAR_FACE : face);
	return font;
}


rgb_color
PreviewRenderer::_ColorFor(const InlineStyle& style) const
{
	switch (style.color) {
		case kColorLink:
			return fTheme.link;
		case kColorSecondary:
			return fTheme.secondary;
		case kColorText:
			break;
	}
	return style.quoted ? fTheme.secondary : fTheme.text;
}


void
PreviewRenderer::_Append(const std::string& text, const InlineStyle& style)
{
	if (text.empty())
		return;
	BFont font = _FontFor(style);
	rgb_color color = _ColorFor(style);
	if (fContent.runs.empty() || !(fContent.runs.back().font == font)
		|| !(fContent.runs.back().color == color)) {
		PreviewRun run;
		run.offset = _Offset();
		run.font = font;
		run.color = color;
		fContent.runs.push_back(run);
	}
	fContent.text += text;
}


void
PreviewRenderer::_AppendPrefix(const std::string& prefix)
{
	InlineStyle style;
	_Append(prefix, style);
}


void
PreviewRenderer::_AppendGap()
{
	// The block gap of about 0.75 em: an empty line in a small font. A
	// BTextView line is as tall as its tallest run, so this line is short.
	BFont font = fTheme.bodyFont;
	font.SetSize(fTheme.bodyFont.Size() * 0.6f);
	font.SetFace(B_REGULAR_FACE);
	if (fContent.runs.empty() || !(fContent.runs.back().font == font)
		|| !(fContent.runs.back().color == fTheme.text)) {
		PreviewRun run;
		run.offset = _Offset();
		run.font = font;
		run.color = fTheme.text;
		fContent.runs.push_back(run);
	}
	fContent.text += "\n";
}


float
PreviewRenderer::_PrefixWidth(const std::string& prefix) const
{
	BFont font = fTheme.bodyFont;
	font.SetFace(B_REGULAR_FACE);
	return font.StringWidth(prefix.c_str());
}


std::string
PreviewRenderer::_Spaces(float width) const
{
	float space = _PrefixWidth(" ");
	if (space <= 0 || width <= 0)
		return std::string();
	int count = (int)roundf(width / space);
	if (count < 1)
		count = 1;
	return std::string((size_t)count, ' ');
}

} // namespace markedly
