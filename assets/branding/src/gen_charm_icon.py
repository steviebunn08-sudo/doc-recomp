import math
def mirror_path(half, close=True):
    # half: list of (x,y) on right side from top-centre to bottom-centre
    pts = half + [(-x, y) for x, y in reversed(half[1:-1])]
    return "M" + " L".join(f"{x:.1f} {y:.1f}" for x, y in pts) + (" Z" if close else "")
def mirrored(poly):
    return [(-x, y) for x, y in poly]
def poly(p): return "M" + " L".join(f"{x:.1f} {y:.1f}" for x, y in p) + " Z"

head_half = [(0,22),(14,20),(26,24),(40,-38),(48,-36),(56,30),(66,52),(84,58),(70,72),(88,88),(68,92),(80,112),(58,110),
             (44,128),(36,150),(34,166),(30,196),(16,210),(0,212)]
head = mirror_path(head_half)
eye = [(12,70),(44,52),(38,70),(18,78)]
brow = [(4,64),(50,36),(52,44),(8,70)]
ear_in = [(30,22),(42,-18),(48,26)]
nose = []
mouth = [(-34,164),(-14,170),(0,168),(14,170),(34,164),(28,196),(14,206),(0,208),(-14,206),(-28,196)]
fangs = [[(19.5, 168), (30.5, 168), (26.5, 210)], [(-30.5, 168), (-19.5, 168), (-26.5, 210)], [(11.5, 170), (16.5, 170), (15.5, 183)], [(4.0, 170), (8.0, 170), (7.5, 181)], [(-8.0, 170), (-4.0, 170), (-7.5, 181)], [(-16.5, 170), (-11.5, 170), (-15.5, 183)], [(15.5, 203), (24.5, 203), (20, 171)], [(-24.5, 203), (-15.5, 203), (-20, 171)], [(7.0, 206), (11.0, 206), (9, 195)], [(-2.0, 207), (2.0, 207), (0, 197)], [(-11.0, 206), (-7.0, 206), (-9, 195)]]
muzzle_lines = "M8 84 L12 146 M-8 84 L-12 146 M0 30 L0 52 M16 112 L30 106 M18 124 L34 116 M20 136 L36 128 M-16 112 L-30 106 M-18 124 L-34 116 M-20 136 L-36 128"
fur = "M60 70 L44 84 M66 96 L48 104 M-60 70 L-44 84 M-66 96 L-48 104"


def tuft(x, y, ang, ln, side=1):
    import math
    a = math.radians(ang)
    ex, ey = x + ln*math.cos(a), y + ln*math.sin(a)
    mx, my = (x+ex)/2 - 4*side*math.sin(a), (y+ey)/2 + 4*side*math.cos(a)
    return f"M{x:.1f} {y:.1f} Q{mx:.1f} {my:.1f} {ex:.1f} {ey:.1f}"
dark_t, light_t = [], []
# forehead fur flowing back
for i,(x,y) in enumerate([(6,30),(14,34),(22,40),(10,44),(20,50),(30,46)]):
    dark_t.append(tuft(x,y,-70-i*4,16)); dark_t.append(tuft(-x,y,-110+i*4,16,-1))
# cheek ruff fur sweeping out and down
for i,(x,y) in enumerate([(46,64),(52,78),(56,92),(50,104),(44,116),(60,72),(62,88)]):
    dark_t.append(tuft(x,y,20+i*8,18)); dark_t.append(tuft(-x,y,160-i*8,18,-1))
for i,(x,y) in enumerate([(40,60),(46,84),(40,100)]):
    light_t.append(tuft(x,y,30+i*10,14)); light_t.append(tuft(-x,y,150-i*10,14,-1))
socket = [(6,66),(48,44),(48,62),(38,78),(14,82)]
upper_lip = "M-36 162 C-30 158 -24 166 -16 164 C-8 162 -4 168 0 166 C4 168 8 162 16 164 C24 166 30 158 36 162 L34 168 C26 166 20 172 12 170 C6 169 2 172 0 172 C-2 172 -6 169 -12 170 C-20 172 -26 166 -34 168 Z"
lower_lip = "M-29 198 C-20 206 -10 208 0 208 C10 208 20 206 29 198 L28 204 C18 212 -18 212 -28 204 Z"
snarl = "M14 128 C22 126 28 122 34 116 M16 138 C24 136 32 132 38 126 M18 148 C26 147 34 144 40 138 M-14 128 C-22 126 -28 122 -34 116 M-16 138 C-24 136 -32 132 -38 126 M-18 148 C-26 147 -34 144 -40 138"
bridge = "M-12 74 L12 74 L15 146 L-15 146 Z"
head_g = f'''<clipPath id="headclip"><path d="{head}"/></clipPath>
<g id="head">
  <path d="{head}" fill="url(#silver)" stroke="#0b0b0f" stroke-width="5" stroke-linejoin="miter"/>
  <g clip-path="url(#headclip)">
    <path d="{head}" fill="url(#vol)"/>
    <ellipse cx="0" cy="46" rx="30" ry="22" fill="#ffffff" opacity="0.22"/>
    <path d="{bridge}" fill="url(#bridge)"/>
    <path d="{' '.join(dark_t)}" stroke="#23232b" stroke-width="2.6" fill="none" stroke-linecap="round" opacity="0.85"/>
    <path d="{' '.join(light_t)}" stroke="#ffffff" stroke-width="2" fill="none" stroke-linecap="round" opacity="0.5"/>
    <path d="{snarl}" stroke="#1a1a20" stroke-width="3.2" fill="none" stroke-linecap="round"/>
    <path d="M12 130 C20 128 26 124 32 118 M-12 130 C-20 128 -26 124 -32 118" stroke="#ffffff" stroke-width="1.6" fill="none" opacity="0.45"/>
  </g>
  <path d="{poly(ear_in)} {poly(mirrored(ear_in))}" fill="#3a0a10"/>
  <path d="{poly(socket)} {poly(mirrored(socket))}" fill="#15151a" opacity="0.9"/>
  <path d="{poly(brow)} {poly(mirrored(brow))}" fill="#5d5e68" stroke="#0b0b0f" stroke-width="1.5"/>
  <path d="{poly(eye)} {poly(mirrored(eye))}" fill="url(#ember)" stroke="#0b0b0f" stroke-width="2"/>
  <path d="{poly(mouth)}" fill="url(#maw)" stroke="#0b0b0f" stroke-width="2"/>
  <path d="M-26 176 Q0 186 26 176" stroke="#6e0d14" stroke-width="3" fill="none"/>
  <path d="{' '.join(poly(f) for f in fangs)}" fill="url(#tooth)" stroke="#0b0b0f" stroke-width="1.2"/>
  <path d="{upper_lip}" fill="#16161b" stroke="#0b0b0f" stroke-width="1.5"/>
  <path d="{lower_lip}" fill="#16161b" stroke="#0b0b0f" stroke-width="1.5"/>
  <path d="M-17 146 L17 146 L12 162 L4 160 L0 164 L-4 160 L-12 162 Z" fill="#101014" stroke="#000" stroke-width="1.5"/>
  <path d="M-10 154 Q-6 152 -4 157 M10 154 Q6 152 4 157" stroke="#3c3c46" stroke-width="2" fill="none"/>
  <ellipse cx="-4" cy="149" rx="7" ry="2" fill="#ffffff" opacity="0.35"/>
</g>'''
# gothic frame: ring with 12 outward spikes and a pointed-arch inner window
cx = cy = 256
spikes = []
for i in range(12):
    a = math.radians(i * 30 - 90)
    w = math.radians(7)
    r0, r1 = 214, 250 if i % 3 == 0 else 236
    spikes.append([(cx + r0*math.cos(a-w), cy + r0*math.sin(a-w)), (cx + r1*math.cos(a), cy + r1*math.sin(a)), (cx + r0*math.cos(a+w), cy + r0*math.sin(a+w))])
spike_d = " ".join(poly(s) for s in spikes)

svg = f'''<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 512 512">
<defs>
  <linearGradient id="silver" x1="0" y1="0" x2="0.4" y2="1">
    <stop offset="0" stop-color="#e6e6ea"/><stop offset="0.45" stop-color="#8e8f98"/><stop offset="1" stop-color="#34353d"/>
  </linearGradient>
  <linearGradient id="iron" x1="0" y1="0" x2="1" y2="1">
    <stop offset="0" stop-color="#9a9aa8"/><stop offset="0.5" stop-color="#3c3c48"/><stop offset="1" stop-color="#15151b"/>
  </linearGradient>
  <linearGradient id="brass" x1="0" y1="0" x2="0.3" y2="1">
    <stop offset="0" stop-color="#f6dc8c"/><stop offset="0.45" stop-color="#c8963a"/><stop offset="1" stop-color="#5e3d10"/>
  </linearGradient>
  <radialGradient id="vol" cx="0.5" cy="0.5" r="0.62">
    <stop offset="0.45" stop-color="#000" stop-opacity="0"/><stop offset="1" stop-color="#000" stop-opacity="0.45"/>
  </radialGradient>
  <linearGradient id="bridge" x1="0" y1="0" x2="1" y2="0">
    <stop offset="0" stop-color="#000" stop-opacity="0.25"/><stop offset="0.5" stop-color="#fff" stop-opacity="0.3"/><stop offset="1" stop-color="#000" stop-opacity="0.25"/>
  </linearGradient>
  <linearGradient id="tooth" x1="0" y1="0" x2="0" y2="1">
    <stop offset="0" stop-color="#fffaf0"/><stop offset="0.7" stop-color="#e6dcc0"/><stop offset="1" stop-color="#a89a78"/>
  </linearGradient>
  <radialGradient id="maw" cx="0.5" cy="0.4" r="0.6">
    <stop offset="0" stop-color="#5a060c"/><stop offset="1" stop-color="#140204"/>
  </radialGradient>
  <radialGradient id="ember" cx="0.5" cy="0.5" r="0.6">
    <stop offset="0" stop-color="#ffe0b0"/><stop offset="0.35" stop-color="#ff2a1a"/><stop offset="1" stop-color="#6a0000"/>
  </radialGradient>
  <radialGradient id="field" cx="0.5" cy="0.45" r="0.6">
    <stop offset="0" stop-color="#7a0b12"/><stop offset="0.55" stop-color="#3a0408"/><stop offset="1" stop-color="#0d0103"/>
  </radialGradient>
  <filter id="relief" x="-15%" y="-15%" width="130%" height="130%">
    <feGaussianBlur in="SourceAlpha" stdDeviation="2.5" result="b"/>
    <feSpecularLighting in="b" surfaceScale="4" specularConstant="0.8" specularExponent="22" lighting-color="#ffffff" result="s">
      <feDistantLight azimuth="235" elevation="50"/>
    </feSpecularLighting>
    <feComposite in="s" in2="SourceAlpha" operator="in" result="sp"/>
    <feComposite in="SourceGraphic" in2="sp" operator="arithmetic" k2="1" k3="0.6" result="lit"/>
    <feOffset in="SourceAlpha" dx="3" dy="6" result="o"/><feGaussianBlur in="o" stdDeviation="5" result="ob"/>
    <feFlood flood-color="#000"/><feComposite in2="ob" operator="in" result="sh"/>
    <feMerge><feMergeNode in="sh"/><feMergeNode in="lit"/></feMerge>
  </filter>
  {head_g}
</defs>
<path d="{spike_d}" fill="url(#iron)" stroke="#0b0b0f" stroke-width="3"/>
<circle cx="256" cy="256" r="222" fill="url(#iron)" stroke="#0b0b0f" stroke-width="4"/>
<circle cx="256" cy="256" r="208" fill="url(#brass)" stroke="#0b0b0f" stroke-width="3"/>
<circle cx="256" cy="256" r="200" fill="#0b0b0f"/>
<circle cx="256" cy="256" r="198" fill="url(#field)"/>
<circle cx="256" cy="256" r="186" fill="none" stroke="#c8963a" stroke-width="2" stroke-dasharray="2 10" opacity="0.7"/>
  <!-- dark mane joining the necks -->
  <path d="M150 420 L138 396 L166 402 L170 378 L196 398 L214 376 L234 400 L256 384 L278 400 L298 376 L316 398 L342 378 L346 402 L374 396 L362 420 C330 440 182 440 150 420 Z" fill="#26262e" stroke="#0b0b0f" stroke-width="4"/>
  <path d="M190 404 L196 428 M226 406 L230 432 M286 406 L282 432 M322 404 L316 428" stroke="#45454f" stroke-width="4" fill="none"/>
<g filter="url(#relief)">
  <!-- spiked collar binding the three necks -->
  <path d="M150 420 C190 446 322 446 362 420 L356 446 C316 472 196 472 156 446 Z" fill="url(#iron)" stroke="#c8963a" stroke-width="4"/>
  <path d="M176 444 L184 474 L196 450 Z M226 454 L234 486 L244 456 Z M268 456 L278 486 L286 454 Z M316 450 L328 474 L336 444 Z" fill="url(#brass)" stroke="#0b0b0f" stroke-width="3"/>
  <use href="#head" transform="translate(158 220) rotate(26) scale(0.8)"/>
  <use href="#head" transform="translate(354 220) rotate(-26) scale(0.8)"/>
  <use href="#head" transform="translate(256 168) scale(1.06)"/>
</g>
</svg>'''
open('cerberus_charm.svg', 'w').write(svg)
