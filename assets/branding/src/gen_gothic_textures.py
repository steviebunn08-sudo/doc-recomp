# Gothic engraving textures for the Blender revolver (2026-12-20), drawn from scratch: white lines on black.
#   tex_engrave.svg  a seamless 1024 px tile of thorned vines, curling tendrils and quatrefoils (the steel engraving)
#   tex_grip.svg     the carving on the grip panels: a pointed-arch window with a quatrefoil and two lancets
# Run from assets/branding, then render each with src\render_svg.ps1.
import math

GRIP = dict(cx=-0.86, cz=-1.06, tilt=20, w=0.34, h=0.92, foil=0.20)   # keep in step with blender_revolver.py


def spiral(x0, y0, r0, turns, sign, a0):
    pts = []
    n = 60
    for i in range(n + 1):
        t = i / n
        a = a0 + sign * t * turns * 2 * math.pi
        r = r0 * (1 - 0.85 * t)
        pts.append((x0 + r * math.cos(a), y0 + r * math.sin(a)))
    return 'M' + ' L'.join(f'{x:.1f},{y:.1f}' for x, y in pts)


def quatrefoil(x, y, r, sw):
    s = ''.join(f'<circle cx="{x + dx * r:.1f}" cy="{y + dy * r:.1f}" r="{r:.1f}"/>'
                for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)))
    return f'<g fill="none" stroke="#fff" stroke-width="{sw}">{s}<circle cx="{x}" cy="{y}" r="{r * 0.45:.1f}"/></g>'


def engrave():
    T = 1024
    body = []
    for row, (yc, ph) in enumerate(((256, 0.0), (768, math.pi))):
        # The vine: one sine period per tile, so it joins its neighbours.
        f = lambda x: yc + 80 * math.sin(2 * math.pi * x / T + ph)
        df = lambda x: 80 * 2 * math.pi / T * math.cos(2 * math.pi * x / T + ph)
        pts = [(x, f(x)) for x in range(-16, T + 17, 8)]
        body.append(f'<path d="M' + ' L'.join(f'{x},{y:.1f}' for x, y in pts) + '" stroke-width="9"/>')
        # Thorns along the vine, alternating sides.
        for k, x in enumerate(range(32, T, 64)):
            y = f(x); d = df(x); n = math.hypot(1, d); nx, ny = -d / n, 1 / n
            side = 1 if k % 2 else -1
            tx, ty = 1 / n, d / n
            p1 = (x - tx * 10, y - ty * 10); p2 = (x + tx * 10, y + ty * 10)
            tip = (x + side * nx * 34 + tx * 14, y + side * ny * 34 + ty * 14)
            body.append(f'<path d="M{p1[0]:.1f},{p1[1]:.1f} L{tip[0]:.1f},{tip[1]:.1f} L{p2[0]:.1f},{p2[1]:.1f}Z" '
                        f'fill="#fff" stroke="none"/>')
        # Tendrils curling off each crest and trough.
        for x, side in ((T / 4, -1), (3 * T / 4, 1)):
            if row:
                side = -side
            y = f(x)
            body.append(f'<path d="{spiral(x + 70, y + side * 70, 70, 1.4, side, math.pi + side * 0.0)}" stroke-width="7"/>')
            body.append(f'<path d="{spiral(x - 70, y + side * 70, 70, 1.4, -side, 0)}" stroke-width="7"/>')
    # One quatrefoil per tile, between the vines.
    body.append(quatrefoil(T / 2, T / 2, 30, 7))
    return (f'<svg xmlns="http://www.w3.org/2000/svg" width="{T}" height="{T}" viewBox="0 0 {T} {T}">'
            f'<rect width="{T}" height="{T}" fill="#000"/><g fill="none" stroke="#fff" stroke-linecap="round" '
            f'stroke-linejoin="round">{"".join(body)}</g></svg>')


def lancet(w, h, y0=0):
    # A pointed arch w wide, h tall, centred on x=0, from y0 (bottom) up; SVG y grows down.
    r = w * 0.95
    top = y0 - h; spring = top + math.sqrt(r * r - (r - w / 2) ** 2)
    return (f'M{-w/2:.4f},{y0:.4f} L{-w/2:.4f},{spring:.4f} A{r:.4f},{r:.4f} 0 0 1 0,{top:.4f} '
            f'A{r:.4f},{r:.4f} 0 0 1 {w/2:.4f},{spring:.4f} L{w/2:.4f},{y0:.4f} Z')


def grip():
    # World coordinates (x, -z), the panel's area x -1.25..-0.30, z -1.95..-0.30.
    W, H = 512, 890
    # In thousandths of a unit: Edge draws tiny arcs in a tiny viewBox wrongly.
    K = 1000.0
    g = {k: (v * K if k in ('cx', 'cz', 'w', 'h', 'foil') else v) for k, v in GRIP.items()}; w, h = g['w'], g['h']
    sw = 0.016 * K
    inner = []
    inner.append(f'<path d="{lancet(w, h, h / 2)}" stroke-width="{sw * 1.4}"/>')
    inner.append(f'<path d="{lancet(w - 70, h - 70, h / 2 - 35)}" stroke-width="{sw * 0.7}"/>')
    # Two small lancets below, split by a mullion.
    for x in (-w / 4 + 5, w / 4 - 5):
        inner.append(f'<g transform="translate({x:.4f} 0)"><path d="{lancet(w / 2 - 70, h * 0.42, h / 2 - 70)}" '
                     f'stroke-width="{sw}"/></g>')
    fy = -g['foil']
    r = 45
    inner.append(''.join(f'<circle cx="{dx * r:.4f}" cy="{fy + dy * r:.4f}" r="{r:.4f}" stroke-width="{sw}"/>'
                         for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))))
    # A thorn at the arch's point.
    inner.append(f'<path d="M-20,{-h/2 - 5:.1f} L0,{-h/2 - 80:.1f} L20,{-h/2 - 5:.1f}Z" fill="#fff"/>')
    grp = (f'<g transform="translate({g["cx"]} {-g["cz"]}) rotate({g["tilt"]})" fill="none" stroke="#fff" '
           f'stroke-linejoin="round">{"".join(inner)}</g>')
    return (f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="-1250 300 950 1650" '
            f'preserveAspectRatio="none"><rect x="-2000" y="-1000" width="4000" height="4000" fill="#000"/>{grp}</svg>')


def shroud():
    # The barrel housing's side, world x 0.55..4.05, z -0.50..0.80, at 400 px a unit. The windows are at x 1.30,
    # 2.05, 2.80 (z -0.06..0.56), so the inscription runs below them and the cross sits ahead of the frame.
    K = 400; W, H = int(3.5 * K), int(1.3 * K)
    X = lambda x: (x - 0.55) * K; Y = lambda z: (0.80 - z) * K
    out = [f'<rect width="{W}" height="{H}" fill="#000"/>']
    # Inscription between two thin rules on the underlug.
    for z in (-0.17, -0.335):
        out.append(f'<line x1="{X(1.00)}" y1="{Y(z)}" x2="{X(3.45)}" y2="{Y(z)}" stroke="#fff" stroke-width="5"/>')
    out.append(f'<text x="{X(2.22)}" y="{Y(-0.30)}" font-family="Georgia, \'Times New Roman\', serif" font-size="{0.11 * K:.0f}" '
               f'font-weight="bold" fill="#fff" text-anchor="middle" letter-spacing="{0.018 * K:.0f}">'
               f'CUSTOS \u2020 PORTAE \u2020 INFERNI</text>')
    # A Gothic cross with pointed ends, ahead of the first window.
    cx, cz, a = 0.85, 0.22, 0.16
    arm = lambda: (f'M0,-{a*K*0.10:.0f} L{a*K*0.70:.0f},-{a*K*0.13:.0f} L{a*K:.0f},0 L{a*K*0.70:.0f},{a*K*0.13:.0f} '
                   f'L0,{a*K*0.10:.0f}Z')
    arms = ''.join(f'<path d="{arm()}" transform="rotate({r})" fill="#fff"/>' for r in (0, 90, 180, 270))
    out.append(f'<g transform="translate({X(cx):.0f} {Y(cz):.0f}) scale(1 1.25)">{arms}'
               f'<circle r="{a*K*0.22:.0f}" fill="none" stroke="#fff" stroke-width="6"/></g>')
    return f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}">{"".join(out)}</svg>'


open('src/tex_shroud.svg', 'w', encoding='utf-8').write(shroud())
open('src/tex_engrave.svg', 'w').write(engrave())
open('src/tex_grip.svg', 'w').write(grip())
print('wrote src/tex_engrave.svg src/tex_grip.svg')
