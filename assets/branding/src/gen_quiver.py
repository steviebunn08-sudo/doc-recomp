# Quiver Launcher library art (2026-12-20): the Blender scenes (src/blender_revolver.py, rendered to src/renders/)
# with the title laid over them. The title is plain text, "DoC Recomp", in the project's gold, never the game's logo.
# Run from assets/branding, then render each SVG with src\render_svg.ps1.
import random

GOLD = '''
<linearGradient id="gold" x1="0" y1="0" x2="0" y2="1">
  <stop offset="0" stop-color="#fbe7a6"/><stop offset="0.5" stop-color="#d8a948"/><stop offset="1" stop-color="#7a5218"/>
</linearGradient>
<filter id="shadow" x="-20%" y="-20%" width="140%" height="160%">
  <feDropShadow dx="0" dy="3" stdDeviation="6" flood-color="#000" flood-opacity="0.95"/>
</filter>
<linearGradient id="fade" x1="0" y1="0" x2="0" y2="1">
  <stop offset="0" stop-color="#000" stop-opacity="0"/><stop offset="1" stop-color="#000" stop-opacity="0.85"/>
</linearGradient>
<linearGradient id="fadeL" x1="0" y1="0" x2="1" y2="0">
  <stop offset="0" stop-color="#000" stop-opacity="0.75"/><stop offset="1" stop-color="#000" stop-opacity="0"/>
</linearGradient>
'''


def rain(w, h, n, seed=3, opacity=0.10):
    r = random.Random(seed); out = []
    for _ in range(n):
        x = r.uniform(-0.1, 1.1) * w; y = r.uniform(-0.1, 1.0) * h; L = r.uniform(0.04, 0.10) * h
        out.append(f'<line x1="{x:.0f}" y1="{y:.0f}" x2="{x - L * 0.18:.0f}" y2="{y + L:.0f}"/>')
    return f'<g stroke="#ffd8d0" stroke-width="1.2" opacity="{opacity}">{"".join(out)}</g>'


def ornament(cx, y, half, size):
    # A thin gold rule each side of a small quatrefoil: the Gothic touch under the title.
    r = size * 0.22
    foil = ''.join(f'<circle cx="{cx + dx * r:.1f}" cy="{y + dy * r:.1f}" r="{r:.1f}"/>'
                   for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)))
    return (f'<g stroke="#d8a948" stroke-width="{max(1.5, size * 0.07):.1f}" fill="none">'
            f'<line x1="{cx - half}" y1="{y}" x2="{cx - size * 0.7}" y2="{y}"/>'
            f'<line x1="{cx + size * 0.7}" y1="{y}" x2="{cx + half}" y2="{y}"/>{foil}</g>')


def title(x, y, size, anchor='middle'):
    return (f'<g filter="url(#shadow)" font-family="Georgia, \'Times New Roman\', serif" text-anchor="{anchor}">'
            f'<text x="{x}" y="{y}" font-size="{size}" font-weight="bold" fill="url(#gold)" stroke="#2a1404" '
            f'stroke-width="{size / 40:.1f}" letter-spacing="{size / 30:.1f}">DoC</text>'
            f'<text x="{x}" y="{y + size * 0.62:.0f}" font-size="{size * 0.36:.0f}" font-weight="bold" fill="#eae4de" '
            f'letter-spacing="{size * 0.13:.1f}">RECOMP</text></g>')


def svg(w, h, body):
    return (f'<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" width="{w}" '
            f'height="{h}" viewBox="0 0 {w} {h}"><defs>{GOLD}</defs>{body}</svg>')


img = lambda name, w, h: f'<image href="src/renders/{name}.png" x="0" y="0" width="{w}" height="{h}" preserveAspectRatio="xMidYMid slice"/>'

out = {
    # No cover: the owner chose to leave Quiver's Cover slot empty, so Quiver shows its own catalog art there.
    'quiver_header_920x430': svg(920, 430, img('header', 920, 430) + rain(920, 430, 70) +
                                 '<rect width="460" height="430" fill="url(#fadeL)"/>' +
                                 title(205, 205, 118) + ornament(205, 300, 150, 22)),
    # Logo: transparent, one line, with the Gothic rule underneath.
    'quiver_logo_1280x400': svg(1280, 400,
        '<g filter="url(#shadow)" font-family="Georgia, \'Times New Roman\', serif" text-anchor="middle" font-weight="bold">'
        '<text x="640" y="250"><tspan font-size="210" fill="url(#gold)" stroke="#2a1404" stroke-width="5" '
        'letter-spacing="7">DoC</tspan><tspan dx="40" font-size="112" fill="#eae4de" letter-spacing="14">RECOMP</tspan>'
        '</text></g>' + ornament(640, 320, 470, 34)),
    'quiver_background_1920x620': svg(1920, 620, img('background', 1920, 620) + rain(1920, 620, 160, opacity=0.08)),
}
for name, s in out.items():
    open(f'{name}.svg', 'w', encoding='utf-8').write(s)
    print('wrote', name + '.svg')
