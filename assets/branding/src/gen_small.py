# The small-size icon (32 and 16 px): one head from cerberus_charm.svg, filling a brass-rimmed disc.
s = open('cerberus_charm.svg').read()
defs = s[s.index('<defs>'):s.index('</defs>') + 7]
open('cerberus_small.svg', 'w').write(f'''<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 512 512">
{defs}
<circle cx="256" cy="256" r="250" fill="#0b0b0f"/>
<circle cx="256" cy="256" r="236" fill="url(#brass)"/>
<circle cx="256" cy="256" r="216" fill="url(#field)"/>
<use href="#head" transform="translate(256 118) scale(1.62)"/>
</svg>''')
