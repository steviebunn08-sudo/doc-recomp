# The installer's page background (stop 77): the settings window's near-black crimson, a brass frame, and the
# revolver large and faint across the lower right, cut by the edge, so page text stays readable over it.
s = open('cerberus_gun.svg').read()
defs = s[s.index('<defs>'):s.index('</defs>') + 7]
g0 = s.index('<g filter="url(#relief2)"'); gun = s[g0:s.rindex('</svg>')]
gun = gun.replace('transform="translate(256 236) rotate(-30) scale(0.82)"',
                  'transform="translate(1010 640) rotate(-24) scale(2.3)"')
W, H = 1272, 922  # Inno Setup's background image area at 200 % (497:360)
svg = f'''<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}" width="{W}" height="{H}">
{defs}
<radialGradient id="glow" cx="0.82" cy="0.78" r="0.75">
  <stop offset="0" stop-color="#4a0d0d"/><stop offset="0.55" stop-color="#1c0707"/><stop offset="1" stop-color="#120808"/>
</radialGradient>
<rect width="{W}" height="{H}" fill="url(#glow)"/>
<g opacity="0.16">{gun}</g>
<rect x="10" y="10" width="{W-20}" height="{H-20}" fill="none" stroke="#c8963a" stroke-width="2" opacity="0.55"/>
<rect x="20" y="20" width="{W-40}" height="{H-40}" fill="none" stroke="#c8963a" stroke-width="1.5" stroke-dasharray="2 10" opacity="0.35"/>
</svg>'''
open('installer_backdrop.svg', 'w').write(svg)
