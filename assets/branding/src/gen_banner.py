s = open('cerberus_gun.svg').read()
defs = s[s.index('<defs>'):s.index('</defs>') + 7]
g0 = s.index('<g filter="url(#relief2)"'); gun = s[g0:s.rindex('</svg>')]
gun = gun.replace('transform="translate(256 236) rotate(-30) scale(0.82)"', 'transform="translate(214 430) rotate(-62) scale(1.05)"')
W, H = 410, 797  # Inno Setup's large wizard image at 250 %, same shape as 164x314
svg = f'''<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}">
{defs}
<rect width="{W}" height="{H}" fill="#0d0103"/>
<rect width="{W}" height="{H}" fill="url(#field)"/>
<rect x="14" y="14" width="{W-28}" height="{H-28}" fill="none" stroke="url(#brass)" stroke-width="4"/>
<rect x="24" y="24" width="{W-48}" height="{H-48}" fill="none" stroke="#c8963a" stroke-width="1.5" stroke-dasharray="2 9" opacity="0.7"/>
<path d="M{W/2-60} 70 L{W/2} 40 L{W/2+60} 70 M{W/2-60} {H-70} L{W/2} {H-40} L{W/2+60} {H-70}" fill="none" stroke="url(#brass)" stroke-width="4"/>
<path d="M{W/2} 40 l-8 16 l8 16 l8 -16 Z M{W/2} {H-40} l-8 -16 l8 -16 l8 16 Z" fill="#9e1f1f" stroke="#0b0b0f" stroke-width="2"/>
{gun}
</svg>'''
open('installer_banner.svg', 'w').write(svg)
