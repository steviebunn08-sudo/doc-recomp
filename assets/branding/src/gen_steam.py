# Steam library art for the "Add to Steam" shortcut (stop 77): cover, wide capsule, hero and logo, from the same
# pieces as the installer art (the revolver from cerberus_gun.svg, the three heads as app_icon_512.png, crimson and
# brass). The title is plain text, "DoC Recomp": never the game's own logo. Rendered to PNG with a headless browser
# (see the README).
s = open('cerberus_gun.svg').read()
defs = s[s.index('<defs>') + 6:s.index('</defs>')]
g0 = s.index('<g filter="url(#relief2)"'); gun_src = s[g0:s.rindex('</svg>')]
ORIG = 'transform="translate(256 236) rotate(-30) scale(0.82)"'


def gun(x, y, rot, scale, opacity=1.0):
    g = gun_src.replace(ORIG, f'transform="translate({x} {y}) rotate({rot}) scale({scale})"')
    return f'<g opacity="{opacity}">{g}</g>'


EXTRA = '''
<radialGradient id="steamglow" cx="0.5" cy="0.45" r="0.75">
  <stop offset="0" stop-color="#6a1212"/><stop offset="0.55" stop-color="#2a0909"/><stop offset="1" stop-color="#0d0103"/>
</radialGradient>
<linearGradient id="titlebrass" x1="0" y1="0" x2="0" y2="1">
  <stop offset="0" stop-color="#fbe7a6"/><stop offset="0.5" stop-color="#d8a948"/><stop offset="1" stop-color="#7a5218"/>
</linearGradient>
<filter id="titleshadow" x="-10%" y="-10%" width="120%" height="140%">
  <feDropShadow dx="0" dy="4" stdDeviation="5" flood-color="#000" flood-opacity="0.85"/>
</filter>
'''


def frame(w, h, inset=14):
    return (f'<rect x="{inset}" y="{inset}" width="{w-2*inset}" height="{h-2*inset}" fill="none" stroke="url(#brass)" stroke-width="4"/>'
            f'<rect x="{inset+10}" y="{inset+10}" width="{w-2*inset-20}" height="{h-2*inset-20}" fill="none" stroke="#c8963a" '
            f'stroke-width="1.5" stroke-dasharray="2 9" opacity="0.7"/>')


def title(x, y, size, anchor='middle', sub=True):
    t = (f'<g filter="url(#titleshadow)" font-family="Georgia, \'Times New Roman\', serif" text-anchor="{anchor}">'
         f'<text x="{x}" y="{y}" font-size="{size}" font-weight="bold" fill="url(#titlebrass)" stroke="#2a1404" '
         f'stroke-width="{size/40:.1f}" letter-spacing="{size/30:.1f}">DoC</text>')
    if sub:
        t += (f'<text x="{x}" y="{y + size*0.62:.0f}" font-size="{size*0.38:.0f}" font-weight="bold" fill="#eae4de" '
              f'letter-spacing="{size*0.12:.1f}">RECOMP</text>')
    return t + '</g>'


def svg(w, h, body, background=True):
    bg = f'<rect width="{w}" height="{h}" fill="#0d0103"/><rect width="{w}" height="{h}" fill="url(#steamglow)"/>' if background else ''
    return (f'<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" viewBox="0 0 {w} {h}" '
            f'width="{w}" height="{h}"><defs>{defs}{EXTRA}</defs>{bg}{body}</svg>')


heads = lambda x, y, size: f'<image href="app_icon_512.png" x="{x}" y="{y}" width="{size}" height="{size}"/>'

out = {
    # Cover (library grid, portrait): 600x900.
    'steam_cover_600x900': svg(600, 900, gun(300, 330, -62, 1.08) + frame(600, 900) + title(300, 735, 150)),
    # Wide capsule (recent games, horizontal): 920x430.
    'steam_capsule_920x430': svg(920, 430, gun(690, 225, -28, 0.95) + frame(920, 430) + title(250, 230, 150)),
    # Hero (the game page's banner, Steam puts the logo over it): 1920x620. The revolver on the right, faint.
    'steam_hero_1920x620': svg(1920, 620, gun(1500, 330, -20, 1.6, 0.55) +
                               '<rect width="1920" height="620" fill="url(#vol)" opacity="0.6"/>'),
    # Logo (transparent, over the hero): 1280x400, the heads and the title.
    'steam_logo_1280x400': svg(1280, 400, heads(40, 40, 320) + title(400, 230, 210, 'start'), background=False),
}
for name, text in out.items():
    open(name + '.svg', 'w').write(text)
    print(name)
