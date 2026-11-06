#!/usr/bin/env python3
# Copyright 2026, HaikuCode contributors.
# All rights reserved. Distributed under the terms of the MIT License.
#
# Writes the HiLo branding kit to docs/branding/assets:
#
#	make -f Makefile.host icon
#	tools/make-branding-kit.py
#
# Run it from the repository root, after "make -f Makefile.host icon". It
# copies the application icon (resources/HaikuCode.svg, the 64 pixel
# variant, and build/host/HaikuCode.hvif) to hilo-icon.svg and
# hilo-icon.hvif, writes hilo-icon-large.svg (the 256 pixel variant, with
# the backdrop disc) and hilo-icon-<size>.png for 16, 32, 64, 128 and 256
# pixels, each rendered from build/host/make-icon's SVG at that size's
# scale so that it shows that size's level of detail, and generates the
# wordmarks, the horizontal lockups and the palette sheet. The letters of
# the wordmark are paths; "DEVELOPER STUDIO" (Montserrat SemiBold) and the
# tagline (Caveat Brush) stay text elements with fallback font stacks.
# The PNGs need the cairosvg Python module (which needs the cairo library)
# or rsvg-convert on the PATH. Python 3.7 or later.

import os
import re
import shutil
import subprocess
import sys

OUT = 'docs/branding/assets'
MAKE_ICON = 'build/host/make-icon'
ICON_SIZES = (16, 32, 64, 128, 256)

YELLOW = '#F0C541'
BLUE = '#3366CC'
GREEN = '#5CB85C'
ORANGE = '#E67E22'
PANEL = '#F8F6F0'
TEXT = '#8A8A8A'
INK = '#2B2B2B'
OUTLINE = '#1E1E1E'


# Letters on a cap height of 100 (baseline y=100, cap line y=0, x-height
# line y=26); the i dot rises above the cap line. Corners rounded by 3.
R = 3
STEM = 25


def rpoly(points):
	# A closed polygon with every corner rounded by R (quadratic corners).
	n = len(points)
	out = []
	for i in range(n):
		px, py = points[i - 1]
		cx, cy = points[i]
		nx, ny = points[(i + 1) % n]
		def toward(ax, ay, bx, by):
			dx, dy = bx - ax, by - ay
			d = (dx * dx + dy * dy) ** 0.5
			return ax + dx / d * R, ay + dy / d * R
		a = toward(cx, cy, px, py)
		b = toward(cx, cy, nx, ny)
		out.append(('M' if i == 0 else 'L') + '%g,%g Q%g,%g %g,%g' % (a[0],
			a[1], cx, cy, b[0], b[1]))
	return ' '.join(out) + ' Z'


def h_path(x=0, w=79):
	s = STEM
	return rpoly([(x, 0), (x + s, 0), (x + s, 38), (x + w - s, 38),
		(x + w - s, 0), (x + w, 0), (x + w, 100), (x + w - s, 100),
		(x + w - s, 61), (x + s, 61), (x + s, 100), (x, 100)])


def i_stem(x):
	return rpoly([(x, 26), (x + STEM, 26), (x + STEM, 100), (x, 100)])


def i_dot(x):
	cx, cy, r = x + STEM / 2, 4, 13.5
	return 'M%g,%g A%g,%g 0 1,1 %g,%g A%g,%g 0 1,1 %g,%g Z' % (cx - r, cy,
		r, r, cx + r, cy, r, r, cx - r, cy)


def l_path(x, w=66, foot=22):
	return rpoly([(x, 0), (x + STEM, 0), (x + STEM, 100 - foot),
		(x + w, 100 - foot), (x + w, 100), (x, 100)])


def o_path(x, w=75):
	cx, cy = x + w / 2, 63
	rx, ry = w / 2, 37
	ix, iy = 13, 18
	return ('M%g,%g A%g,%g 0 1,1 %g,%g A%g,%g 0 1,1 %g,%g Z '
		'M%g,%g A%g,%g 0 1,0 %g,%g A%g,%g 0 1,0 %g,%g Z') % (cx - rx, cy,
		rx, ry, cx + rx, cy, rx, ry, cx - rx, cy, cx - ix, cy, ix, iy,
		cx + ix, cy, ix, iy, cx - ix, cy)


X_I, X_L, X_O = 95, 136, 211
WORD_W = 286
WORD_TOP = -10
WORD_H = 110


def wordmark_group(colors, outline):
	hc, ic, lc, oc = colors
	stroke = (' stroke="%s" stroke-width="2" stroke-linejoin="round"'
		% OUTLINE) if outline else ''
	return ('<g%s>\n'
		'\t<path fill="%s" d="%s"/>\n'
		'\t<path fill="%s" d="%s"/>\n'
		'\t<path fill="%s" d="%s"/>\n'
		'\t<path fill="%s" d="%s"/>\n'
		'\t<path fill="%s" fill-rule="evenodd" d="%s"/>\n'
		'</g>') % (stroke, hc, h_path(), ic, i_stem(X_I), ic, i_dot(X_I),
		lc, l_path(X_L), oc, o_path(X_O))


def svg(width, height, body, title, viewbox=None):
	vb = viewbox or '0 0 %g %g' % (width, height)
	return ('<?xml version="1.0" encoding="UTF-8"?>\n'
		'<svg xmlns="http://www.w3.org/2000/svg" width="%g" height="%g" '
		'viewBox="%s">\n<title>%s</title>\n%s\n</svg>\n') % (width, height,
		vb, title, body)


def write(name, text):
	with open(OUT + '/' + name, 'w') as f:
		f.write(text)


def wordmark(name, colors, outline, title):
	pad = 4
	vb = '%g %g %g %g' % (-pad, WORD_TOP - pad, WORD_W + 2 * pad,
		WORD_H + 2 * pad)
	write(name, svg((WORD_W + 2 * pad) * 2, (WORD_H + 2 * pad) * 2,
		wordmark_group(colors, outline), title, vb))


def icon_inner():
	# The 256 pixel variant (scale 4.0) of the application icon, with the
	# backdrop disc, as a nested 64 x 64 SVG; ids prefixed to stay unique.
	text = subprocess.run([MAKE_ICON, 'svg', '4.0'],
		check=True, capture_output=True, text=True).stdout
	text = re.sub(r'<\?xml[^>]*>\s*', '', text)
	text = re.sub(r'<!--.*?-->\s*', '', text, flags=re.S)
	text = re.sub(r'<title>.*?</title>\s*', '', text)
	text = text.replace('id="', 'id="icon-').replace('url(#', 'url(#icon-')
	return text


def lockup(name, secondary, title):
	icon = icon_inner()
	icon = re.sub(r'<svg [^>]*>', '<svg x="6" y="8" width="256" '
		'height="256" viewBox="0 0 64 64">', icon, count=1)
	wx, wy = 272, 44
	word_w = WORD_W
	body = []
	body.append(icon.strip())
	body.append('<g transform="translate(%g %g)">\n%s\n</g>' % (wx, wy,
		wordmark_group((YELLOW, YELLOW, BLUE, BLUE), True)))
	body.append('<text x="%g" y="184" textLength="%g" '
		'lengthAdjust="spacing" font-family="Montserrat, \'Noto Sans\', '
		'sans-serif" font-weight="600" font-size="20" letter-spacing="0.2em" '
		'fill="%s">DEVELOPER STUDIO</text>' % (wx + 1, word_w - 2,
		secondary))
	# The brush underline: a tapered stroke rising to the right.
	ux0, ux1 = wx - 4, wx + word_w + 6
	body.append('<path fill="%s" d="M%g,258 C%g,248 %g,238 %g,239 '
		'C%g,244 %g,254 %g,258 Z"/>' % (YELLOW, ux0, ux0 + 110, ux1 - 120,
		ux1, ux1 - 110, ux0 + 120, ux0))
	body.append('<text x="%g" y="232" textLength="%g" '
		'lengthAdjust="spacingAndGlyphs" transform="rotate(-2 %g 232)" '
		'font-family="\'Caveat Brush\', cursive" font-size="34" fill="%s">'
		'Ideas to Applications.</text>' % (wx + 4, word_w - 8, wx,
		secondary))
	width = wx + word_w + 16
	write(name, svg(width, 272, '\n'.join(body), title))


def palette():
	main = [(YELLOW, 'BeOS Yellow'), (BLUE, 'BeOS Blue'),
		(GREEN, 'Tracker Green'), (ORANGE, 'Accent Orange'),
		(PANEL, 'Panel BG'), (TEXT, 'Text')]
	shades = [
		('Yellow pillar', [('#F9DC72', 'front light'),
			('#E0A82A', 'front dark'), ('#FCEFB8', 'top light'),
			('#F2D26A', 'top dark'), ('#A67812', 'side dark'),
			('#C8961E', 'side light'), ('#7A5608', 'edge')]),
		('Blue pillar', [('#5A8CE4', 'front light'),
			('#2756B4', 'front dark'), ('#B0CCF5', 'top light'),
			('#7EA4EA', 'top dark'), ('#163878', 'side dark'),
			('#2A4E9C', 'side light'), ('#10285C', 'edge')]),
		('Green crossbar', [('#74CC74', 'front light'),
			('#48A448', 'front dark'), ('#C4EDBC', 'top light'),
			('#94D68C', 'top dark'), ('#98BC46', 'glass front light'),
			('#7A9A30', 'glass front dark'), ('#C8D888', 'glass top'),
			('#4E7A26', 'glass edge')]),
		('Backdrop and outline', [('#E4F2FA', 'disc centre'),
			('#9FCDE8', 'disc rim'), ('#000000', 'outline'),
			('#000000', 'shadow, 47% alpha')]),
	]
	font = 'font-family="Montserrat, \'Noto Sans\', sans-serif"'
	out = ['<rect width="100%%" height="100%%" fill="%s"/>' % PANEL]
	out.append('<text x="32" y="48" %s font-size="24" font-weight="600" '
		'fill="%s">HiLo colour palette</text>' % (font, INK))
	for i, (hexv, label) in enumerate(main):
		x = 32 + i * 136
		out.append('<rect x="%d" y="72" width="120" height="80" rx="6" '
			'fill="%s" stroke="#C8C4BA" stroke-width="1"/>' % (x, hexv))
		out.append('<text x="%d" y="176" %s font-size="15" '
			'font-weight="600" fill="%s">%s</text>' % (x, font, INK, hexv))
		out.append('<text x="%d" y="196" %s font-size="14" fill="%s">%s'
			'</text>' % (x, font, INK, label))
	y = 248
	out.append('<text x="32" y="%d" %s font-size="18" font-weight="600" '
		'fill="%s">Icon shades (gradient end points in the vector icon)'
		'</text>' % (y - 18, font, INK))
	for group, items in shades:
		out.append('<text x="32" y="%d" %s font-size="14" '
			'font-weight="600" fill="%s">%s</text>' % (y + 10, font, INK,
			group))
		for i, (hexv, label) in enumerate(items):
			x = 32 + i * 100
			opacity = ' fill-opacity="0.47"' if 'alpha' in label else ''
			out.append('<rect x="%d" y="%d" width="88" height="40" rx="4" '
				'fill="%s"%s stroke="#C8C4BA" stroke-width="1"/>' % (x,
				y + 20, hexv, opacity))
			out.append('<text x="%d" y="%d" %s font-size="12" '
				'font-weight="600" fill="%s">%s</text>' % (x, y + 76, font,
				INK, hexv))
			out.append('<text x="%d" y="%d" %s font-size="11" fill="%s">%s'
				'</text>' % (x, y + 92, font, INK, label))
		y += 116
	write('hilo-palette.svg', svg(864, y + 8, '\n'.join(out),
		'HiLo colour palette'))


def render_png(svg_path, png_path, size):
	try:
		import cairosvg
	except (ImportError, OSError):
		cairosvg = None
	if cairosvg is not None:
		cairosvg.svg2png(url=svg_path, write_to=png_path, output_width=size,
			output_height=size)
		return
	if shutil.which('rsvg-convert') is None:
		sys.exit('make-branding-kit: the PNGs need the cairosvg module or '
			'rsvg-convert')
	subprocess.run(['rsvg-convert', '-w', str(size), '-h', str(size), '-o',
		png_path, svg_path], check=True)


def icons():
	shutil.copyfile('resources/HaikuCode.svg', OUT + '/hilo-icon.svg')
	shutil.copyfile('build/host/HaikuCode.hvif', OUT + '/hilo-icon.hvif')
	large = subprocess.run([MAKE_ICON, 'svg', '4.0'], check=True,
		capture_output=True, text=True).stdout
	write('hilo-icon-large.svg', large)
	for size in ICON_SIZES:
		svg_path = '%s/.hilo-icon-%d.svg' % (OUT, size)
		with open(svg_path, 'w') as f:
			f.write(subprocess.run([MAKE_ICON, 'svg', '%g' % (size / 64)],
				check=True, capture_output=True, text=True).stdout)
		try:
			render_png(svg_path, '%s/hilo-icon-%d.png' % (OUT, size), size)
		finally:
			os.remove(svg_path)


def main():
	for path in (MAKE_ICON, 'build/host/HaikuCode.hvif',
			'resources/HaikuCode.svg'):
		if not os.path.exists(path):
			sys.exit('make-branding-kit: %s is missing; run it from the '
				'repository root after "make -f Makefile.host icon"' % path)
	os.makedirs(OUT, exist_ok=True)
	icons()
	wordmark('hilo-wordmark.svg', (YELLOW, YELLOW, BLUE, BLUE), True,
		'HiLo wordmark')
	wordmark('hilo-wordmark-mono-dark.svg', (INK,) * 4, False,
		'HiLo wordmark, mono dark')
	wordmark('hilo-wordmark-mono-light.svg', ('#FFFFFF',) * 4, False,
		'HiLo wordmark, mono light')
	lockup('hilo-lockup-horizontal.svg', INK,
		'HiLo Developer Studio lockup')
	lockup('hilo-lockup-horizontal-dark.svg', PANEL,
		'HiLo Developer Studio lockup, dark backgrounds')
	palette()


main()
