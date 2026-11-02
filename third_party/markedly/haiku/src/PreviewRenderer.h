/*
 * PreviewRenderer.h -- a render tree turned into styled text (§7, Haiku).
 *
 * The preview is a read-only stylable BTextView, so every node becomes text in
 * some font and colour: headings are bigger bold runs, lists are indented
 * lines with marker characters, tables are aligned monospace text, images are
 * "[Image: alt]" placeholders. The renderer produces the text, its style runs,
 * the byte ranges of links (BTextView has no hyperlinks; PreviewView
 * hit-tests these) and the ranges of block quotes (whose bars PreviewView
 * draws). It never parses Markdown: it consumes markedlykit::RenderNode only.
 */
#ifndef MARKEDLY_PREVIEW_RENDERER_H
#define MARKEDLY_PREVIEW_RENDERER_H

#include <string>
#include <vector>

#include <Font.h>
#include <GraphicsDefs.h>

#include <markedlykit/PreviewText.h>
#include <markedlykit/RenderTree.h>

namespace markedly {

//! Fonts, colours and glyphs, taken from the system each time it changes.
struct PreviewTheme {
	BFont						bodyFont;
	BFont						fixedFont;
	rgb_color					text;
	rgb_color					background;
	rgb_color					link;
	rgb_color					secondary;
	//! Bullets, task boxes and table glyphs, each replaced by its §7 ASCII
	//! fallback when the font that draws it lacks it.
	markedlykit::PreviewGlyphs	glyphs;
	//! The thematic-break character: ─, or - as the fallback.
	std::string					ruleGlyph;
	//! Pads ordered-list numbers: U+2007 FIGURE SPACE (as wide as a digit),
	//! or a plain space when the body font lacks it.
	std::string					figureSpace;

	static	PreviewTheme		FromSystem();
};


struct PreviewRun {
	int32						offset;
	BFont						font;
	rgb_color					color;
};


struct PreviewLink {
	int32						start;
	int32						end;
	std::string					href;
	//! Clickable only when true; the click itself re-checks (LinkOpener).
	bool						safe;
	//! Shown while the pointer is over the range; may be empty.
	std::string					toolTip;
};


struct PreviewQuote {
	int32						start;
	int32						end;
	//! Horizontal position of the bar, from the text rect's left edge.
	float						x;
};


struct PreviewContent {
	std::string					text;
	std::vector<PreviewRun>		runs;
	std::vector<PreviewLink>	links;
	std::vector<PreviewQuote>	quotes;
	//! Whether the layout depends on the view width (thematic breaks), so a
	//! resize needs a re-render.
	bool						widthDependent = false;
};


class PreviewRenderer {
public:
								PreviewRenderer(const PreviewTheme& theme,
									float availableWidth);

	//! Renders \a document. Throws only std::bad_alloc.
			PreviewContent		Render(const markedlykit::RenderNode& document);

private:
	enum ColorRole {
		kColorText,
		kColorSecondary,
		kColorLink
	};

	struct InlineStyle {
		bool					bold = false;
		bool					italic = false;
		bool					strike = false;
		bool					underline = false;
		bool					mono = false;
		float					scale = 1.0f;
		ColorRole				color = kColorText;
		//! Inside a block quote: plain text is drawn in the secondary colour.
		bool					quoted = false;
		//! Inside a link: images inside it are part of the link.
		bool					inLink = false;
		//! Inside a table cell: breaks are spaces so columns stay aligned.
		bool					inTable = false;
	};

	struct BlockContext {
		//! Leading text of the block's first line (indent, list marker).
		std::string				firstPrefix;
		//! Leading text of every later line.
		std::string				restPrefix;
		bool					quoted = false;
		int						listDepth = 0;
	};

			void				_Blocks(
									const std::vector<markedlykit::RenderNode>&
										blocks,
									const BlockContext& context, bool gaps);
			void				_Block(const markedlykit::RenderNode& block,
									const BlockContext& context);
			void				_List(const markedlykit::RenderNode& list,
									const BlockContext& context);
			void				_Verbatim(const std::string& literal,
									const BlockContext& context,
									bool secondary);
			void				_Table(const markedlykit::RenderNode& table,
									const BlockContext& context);
			void				_ThematicBreak(const BlockContext& context);
			void				_Inlines(
									const std::vector<markedlykit::RenderNode>&
										inlines,
									const InlineStyle& style,
									const std::string& restPrefix);
			void				_Inline(const markedlykit::RenderNode& node,
									const InlineStyle& style,
									const std::string& restPrefix);

			void				_Append(const std::string& text,
									const InlineStyle& style);
			void				_AppendPrefix(const std::string& prefix);
			void				_AppendGap();
			BFont				_FontFor(const InlineStyle& style) const;
			rgb_color			_ColorFor(const InlineStyle& style) const;
			std::string			_Spaces(float width) const;
			float				_PrefixWidth(const std::string& prefix) const;
			int32				_Offset() const;

			PreviewTheme		fTheme;
			float				fAvailableWidth;
			float				fIndentWidth;
			PreviewContent		fContent;
};

} // namespace markedly

#endif // MARKEDLY_PREVIEW_RENDERER_H
