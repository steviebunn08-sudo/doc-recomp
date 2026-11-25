s = open('cerberus_charm.svg').read()
a = s.index('<!-- dark mane'); s = s[:a]
# extra gradients for the gun
s = s.replace('</defs>', '''
  <linearGradient id="steel" x1="0" y1="0" x2="0" y2="1">
    <stop offset="0" stop-color="#f2f2f6"/><stop offset="0.35" stop-color="#b4b5be"/><stop offset="0.6" stop-color="#6c6d78"/><stop offset="1" stop-color="#2c2d35"/>
  </linearGradient>
  <linearGradient id="grip" x1="0" y1="0" x2="1" y2="1">
    <stop offset="0" stop-color="#3a1216"/><stop offset="1" stop-color="#0f0406"/>
  </linearGradient>
  <filter id="relief2" x="-15%" y="-15%" width="130%" height="130%">
    <feGaussianBlur in="SourceAlpha" stdDeviation="2" result="b"/>
    <feSpecularLighting in="b" surfaceScale="4" specularConstant="0.7" specularExponent="26" lighting-color="#ffffff" result="s">
      <feDistantLight azimuth="235" elevation="55"/>
    </feSpecularLighting>
    <feComposite in="s" in2="SourceAlpha" operator="in" result="sp"/>
    <feComposite in="SourceGraphic" in2="sp" operator="arithmetic" k2="1" k3="0.25" result="lit"/>
    <feOffset in="SourceAlpha" dx="3" dy="6" result="o"/><feGaussianBlur in="o" stdDeviation="5" result="ob"/>
    <feFlood flood-color="#000"/><feComposite in2="ob" operator="in" result="sh"/>
    <feMerge><feMergeNode in="sh"/><feMergeNode in="lit"/></feMerge>
  </filter>
</defs>''')
gun = '''
<g filter="url(#relief2)" transform="translate(256 236) rotate(-30) scale(0.82)">
  <!-- three stacked barrels -->
  <rect x="20" y="-38" width="214" height="76" rx="6" fill="#121217" stroke="#0b0b0f" stroke-width="4"/>
  <rect x="20" y="-37" width="214" height="22" rx="11" fill="url(#steel)" stroke="#0b0b0f" stroke-width="2.5"/>
  <rect x="20" y="-11" width="214" height="22" rx="11" fill="url(#steel)" stroke="#0b0b0f" stroke-width="2.5"/>
  <rect x="20" y="15" width="214" height="22" rx="11" fill="url(#steel)" stroke="#0b0b0f" stroke-width="2.5"/>
  <path d="M36 -32 L226 -32 M36 -6 L226 -6 M36 20 L226 20" stroke="#ffffff" stroke-width="2" opacity="0.55"/>
  <!-- muzzles -->
  <circle cx="236" cy="-26" r="10" fill="url(#steel)" stroke="#0b0b0f" stroke-width="3"/><circle cx="236" cy="-26" r="4.5" fill="#0b0b0f"/>
  <circle cx="236" cy="0" r="10" fill="url(#steel)" stroke="#0b0b0f" stroke-width="3"/><circle cx="236" cy="0" r="4.5" fill="#0b0b0f"/>
  <circle cx="236" cy="26" r="10" fill="url(#steel)" stroke="#0b0b0f" stroke-width="3"/><circle cx="236" cy="26" r="4.5" fill="#0b0b0f"/>
  <path d="M214 -38 l6 -12 l6 12 Z" fill="url(#brass)" stroke="#0b0b0f" stroke-width="2.5"/>
  <!-- brass barrel bands -->
  <rect x="30" y="-42" width="12" height="84" fill="url(#brass)" stroke="#0b0b0f" stroke-width="2.5"/>
  <rect x="150" y="-42" width="10" height="84" fill="url(#brass)" stroke="#0b0b0f" stroke-width="2.5"/>
  <!-- frame -->
  <path d="M-96 -34 L28 -46 L28 50 L-6 54 L-30 78 L-72 66 L-92 30 Z" fill="url(#steel)" stroke="#0b0b0f" stroke-width="4" stroke-linejoin="round"/>
  <!-- cylinder -->
  <rect x="-60" y="-50" width="84" height="100" rx="16" fill="url(#steel)" stroke="#0b0b0f" stroke-width="4"/>
  <path d="M-44 -40 L-44 40 M-18 -46 L-18 46 M8 -40 L8 40" stroke="#26262e" stroke-width="5" stroke-linecap="round"/>
  <path d="M-40 -40 L-40 40 M-14 -46 L-14 46 M12 -40 L12 40" stroke="#ffffff" stroke-width="1.6" opacity="0.45"/>
  <circle cx="-18" cy="0" r="7" fill="url(#brass)" stroke="#0b0b0f" stroke-width="2"/>
  <!-- hammer -->
  <path d="M-96 -32 L-112 -62 L-98 -70 L-80 -40 Z" fill="url(#steel)" stroke="#0b0b0f" stroke-width="3.5" stroke-linejoin="round"/>
  <!-- trigger guard and trigger -->
  <path d="M-8 52 C-6 98 -70 102 -74 64" fill="none" stroke="url(#steel)" stroke-width="10"/>
  <path d="M-8 52 C-6 98 -70 102 -74 64" fill="none" stroke="#0b0b0f" stroke-width="2" opacity="0.6"/>
  <path d="M-30 58 C-30 72 -38 80 -46 84 C-42 74 -42 66 -44 58 Z" fill="#1a1a20"/>
  <!-- grip -->
  <path d="M-96 -30 L-70 60 L-140 150 C-152 166 -186 160 -192 140 L-148 46 Z" fill="url(#grip)" stroke="#0b0b0f" stroke-width="4" stroke-linejoin="round"/>
  <path d="M-100 66 L-150 130 M-114 60 L-166 124" stroke="#6e0d14" stroke-width="3" opacity="0.9"/>
  <path d="M-130 88 l10 -14 l10 14 l-10 14 Z" fill="url(#brass)" stroke="#0b0b0f" stroke-width="2"/>
  <path d="M-140 150 C-152 166 -186 160 -192 140 L-202 152 C-194 176 -150 182 -134 162 Z" fill="url(#brass)" stroke="#0b0b0f" stroke-width="2.5"/>
  <!-- chain and charm hanging from the butt -->
  <path d="M-178 168 C-184 178 -178 186 -172 192" fill="none" stroke="url(#brass)" stroke-width="5" stroke-dasharray="7 4"/>
  <circle cx="-172" cy="212" r="20" fill="url(#brass)" stroke="#0b0b0f" stroke-width="3"/>
  <circle cx="-172" cy="212" r="12" fill="#5a060c" stroke="#0b0b0f" stroke-width="2"/>
  <path d="M-182 208 l3 -8 l3 6 l4 -9 l4 9 l3 -6 l3 8 Z" fill="url(#steel)"/>
</g>
</svg>'''
open('cerberus_gun.svg', 'w').write(s + gun)
