# A triple-barrel revolver modelled from scratch in Blender for the Quiver library art (2026-12-20).
# Our own design: three barrels in a triangle, a fluted cylinder, a long frame, gold trim and a charm on a chain
# carrying the project's own three-heads icon. Nothing here is traced from or measured off the game.
#
#   blender -b -P src/blender_revolver.py -- <out.png> [width height] [shot]
#
# Run from assets/branding. "shot" picks the camera and scene: "studio" (the gun alone on a dark backdrop).
import bpy, math, sys, os
from mathutils import Vector, Euler, Matrix

argv = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
OUT = os.path.abspath(argv[0] if argv else 'revolver.png')
W = int(argv[1]) if len(argv) > 1 else 1600
H = int(argv[2]) if len(argv) > 2 else 1000
SHOT = argv[3] if len(argv) > 3 else 'studio'
HERE = os.getcwd()

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene

# ---------------------------------------------------------------- materials
def mat(name, color, metal, rough, coat=0.0, emit=None):
    m = bpy.data.materials.new(name); m.use_nodes = True
    b = m.node_tree.nodes['Principled BSDF']
    b.inputs['Base Color'].default_value = (*color, 1)
    b.inputs['Metallic'].default_value = metal
    b.inputs['Roughness'].default_value = rough
    if 'Coat Weight' in b.inputs: b.inputs['Coat Weight'].default_value = coat
    if emit:
        b.inputs['Emission Color'].default_value = (*emit[0], 1); b.inputs['Emission Strength'].default_value = emit[1]
    return m

def scratched(m, scale=60.0, amount=0.25):
    # Fine noise in the roughness so the metal does not look like plastic.
    nt = m.node_tree; b = nt.nodes['Principled BSDF']
    n = nt.nodes.new('ShaderNodeTexNoise'); n.inputs['Scale'].default_value = scale; n.inputs['Detail'].default_value = 12
    r = nt.nodes.new('ShaderNodeMapRange')
    base = b.inputs['Roughness'].default_value
    r.inputs['To Min'].default_value = max(0.02, base - amount / 2); r.inputs['To Max'].default_value = base + amount / 2
    nt.links.new(n.outputs['Fac'], r.inputs['Value']); nt.links.new(r.outputs['Result'], b.inputs['Roughness'])
    return m

def engraved(name, base, line, rough, scale, depth=0.6, img='src/tex_engrave.png', mapping=None, sides_only=False, metal=1.0):
    # Metal or wood with our own Gothic engraving: the lines are inlaid in `line` colour and cut into the surface.
    m = scratched(mat(name, base, metal, rough))
    nt = m.node_tree; L = nt.links; b = nt.nodes['Principled BSDF']
    tc = nt.nodes.new('ShaderNodeTexCoord'); mp = nt.nodes.new('ShaderNodeMapping')
    tex = nt.nodes.new('ShaderNodeTexImage'); tex.image = bpy.data.images.load(os.path.join(HERE, img))
    tex.image.colorspace_settings.name = 'Non-Color'
    L.new(tc.outputs['Object'], mp.inputs['Vector']); L.new(mp.outputs['Vector'], tex.inputs['Vector'])
    if mapping:
        mp.inputs['Scale'].default_value = mapping[0]; mp.inputs['Location'].default_value = mapping[1]
        tex.extension = 'CLIP'
    else:
        mp.inputs['Scale'].default_value = (scale, scale, scale); tex.projection = 'BOX'; tex.projection_blend = 0.3
    mask = tex.outputs['Color']
    if sides_only:
        # Only on the flat sides of an outline shape (local z is the thickness).
        sep = nt.nodes.new('ShaderNodeSeparateXYZ'); L.new(tc.outputs['Normal'], sep.inputs[0])
        ab = nt.nodes.new('ShaderNodeMath'); ab.operation = 'ABSOLUTE'; L.new(sep.outputs['Z'], ab.inputs[0])
        rg = nt.nodes.new('ShaderNodeMapRange'); rg.inputs['From Min'].default_value = 0.85; rg.inputs['From Max'].default_value = 0.97
        L.new(ab.outputs[0], rg.inputs['Value'])
        mul = nt.nodes.new('ShaderNodeMath'); mul.operation = 'MULTIPLY'
        bw = nt.nodes.new('ShaderNodeRGBToBW'); L.new(mask, bw.inputs[0])
        L.new(bw.outputs[0], mul.inputs[0]); L.new(rg.outputs['Result'], mul.inputs[1]); mask = mul.outputs[0]
    mix = nt.nodes.new('ShaderNodeMix'); mix.data_type = 'RGBA'
    mix.inputs['A'].default_value = (*base, 1); mix.inputs['B'].default_value = (*line, 1)
    L.new(mask, mix.inputs['Factor']); L.new(mix.outputs['Result'], b.inputs['Base Color'])
    met = nt.nodes.new('ShaderNodeMapRange'); met.inputs['To Min'].default_value = b.inputs['Metallic'].default_value
    met.inputs['To Max'].default_value = 1.0; L.new(mask, met.inputs['Value']); L.new(met.outputs['Result'], b.inputs['Metallic'])
    inv = nt.nodes.new('ShaderNodeMath'); inv.operation = 'SUBTRACT'; inv.inputs[0].default_value = 1.0
    L.new(mask, inv.inputs[1])
    bump = nt.nodes.new('ShaderNodeBump'); bump.inputs['Strength'].default_value = depth
    bump.inputs['Distance'].default_value = 0.004
    L.new(inv.outputs[0], bump.inputs['Height']); L.new(bump.outputs['Normal'], b.inputs['Normal'])
    return m

STEEL = engraved('steel', (0.40, 0.40, 0.42), (0.22, 0.22, 0.24), 0.24, 1.3, 0.3)
DARK = engraved('darksteel', (0.10, 0.10, 0.11), (0.50, 0.40, 0.26), 0.26, 1.2, 0.6)
POLISH = scratched(mat('polish', (0.30, 0.30, 0.32), 1.0, 0.20))
# The barrel housing: blackened steel, the inscription and cross inlaid in pale gold. Object x, y map to the
# picture's area x 0.55..4.05, z -0.50..0.80.
SHROUD = engraved('housing', (0.07, 0.07, 0.08), (0.78, 0.62, 0.36), 0.32, 1, 0.8, img='src/tex_shroud.png',
                  mapping=((1 / 3.5, 1 / 1.3, 1), (-0.55 / 3.5, 0.50 / 1.3, 0)), sides_only=True)
PLAIN = scratched(mat('plainsteel', (0.14, 0.14, 0.15), 1.0, 0.24))
GOLD = scratched(mat('gold', (0.95, 0.66, 0.28), 1.0, 0.20), 80, 0.15)
# The grip: dark oxblood wood, the Gothic window carved in and lined with gold. Object x, y of the outline map to
# the picture's area, x -1.25..-0.30, z -1.95..-0.30.
GRIP = engraved('grip', (0.032, 0.004, 0.005), (0.85, 0.60, 0.28), 0.48, 1, 1.0, img='src/tex_grip.png',
                mapping=((1 / 0.95, 1 / 1.65, 1), (1.25 / 0.95, 1.95 / 1.65, 0)), sides_only=True, metal=0.0)
# Wood grain in the grip: wavy bands of dark oxblood.
_nt = GRIP.node_tree; _L = _nt.links
_tc = _nt.nodes.new('ShaderNodeTexCoord'); _wv = _nt.nodes.new('ShaderNodeTexWave')
_wv.wave_type = 'BANDS'; _wv.bands_direction = 'Y'; _wv.inputs['Scale'].default_value = 4.0
_wv.inputs['Distortion'].default_value = 4.0; _wv.inputs['Detail'].default_value = 4.0
_cr = _nt.nodes.new('ShaderNodeValToRGB')
_cr.color_ramp.elements[0].color = (0.012, 0.0015, 0.002, 1); _cr.color_ramp.elements[1].color = (0.095, 0.022, 0.016, 1)
_L.new(_tc.outputs['Object'], _wv.inputs['Vector']); _L.new(_wv.outputs['Fac'], _cr.inputs['Fac'])
_mix = [n for n in _nt.nodes if n.bl_idname == 'ShaderNodeMix'][0]
_L.new(_cr.outputs['Color'], _mix.inputs['A'])
RUBY = mat('ruby', (0.75, 0.02, 0.04), 0.0, 0.02)
RUBY.node_tree.nodes['Principled BSDF'].inputs['Transmission Weight'].default_value = 1.0
RUBY.node_tree.nodes['Principled BSDF'].inputs['IOR'].default_value = 1.77
BORE = mat('bore', (0.005, 0.005, 0.005), 0.5, 0.6)

# ---------------------------------------------------------------- helpers
def finish(o, m, bevel=0.02, segs=3, smooth=True):
    o.data.materials.append(m)
    if bevel:
        mod = o.modifiers.new('bevel', 'BEVEL'); mod.width = bevel; mod.segments = segs; mod.limit_method = 'ANGLE'
    if smooth:
        for p in o.data.polygons: p.use_smooth = True
        if hasattr(o.data, 'set_sharp_from_angle'): o.data.set_sharp_from_angle(angle=math.radians(35))
    o.parent = GUN
    return o

def box(name, loc, size, m, rot=(0, 0, 0), bevel=0.02):
    bpy.ops.mesh.primitive_cube_add(size=1, location=loc, rotation=rot)
    o = bpy.context.object; o.name = name; o.scale = size
    bpy.ops.object.transform_apply(scale=True)
    return finish(o, m, bevel)

def cyl(name, loc, r, depth, m, axis='X', verts=64, bevel=0.012, rot=None):
    rr = rot or {'X': (0, math.pi / 2, 0), 'Y': (math.pi / 2, 0, 0), 'Z': (0, 0, 0)}[axis]
    bpy.ops.mesh.primitive_cylinder_add(vertices=verts, radius=r, depth=depth, location=loc, rotation=rr)
    o = bpy.context.object; o.name = name
    return finish(o, m, bevel)

def cut(target, cutter):
    mod = target.modifiers.new('cut', 'BOOLEAN'); mod.operation = 'DIFFERENCE'; mod.object = cutter; mod.solver = 'EXACT'
    # Booleans before the bevel, so the cut edges are rounded too.
    target.modifiers.move(len(target.modifiers) - 1, 0)
    cutter.hide_render = True; cutter.hide_viewport = True

bpy.ops.object.empty_add(location=(0, 0, 0)); GUN = bpy.context.object; GUN.name = 'gun'

# ---------------------------------------------------------------- shapes drawn as side outlines
# A real revolver is a side silhouette with rounded edges: each part here is an outline (x forward, z up) filled,
# given a thickness and rounded over by `rnd`. Points with a third value True are corners, the rest are curves.
def slab(name, pts, half, rnd, m, y=0.0, holes=()):
    cu = bpy.data.curves.new(name, 'CURVE'); cu.dimensions = '2D'; cu.fill_mode = 'BOTH'
    cu.extrude = max(0.0, half - rnd); cu.bevel_depth = rnd; cu.bevel_resolution = 6; cu.resolution_u = 24
    for outline in (pts, *holes):
        sp = cu.splines.new('BEZIER'); sp.bezier_points.add(len(outline) - 1); sp.use_cyclic_u = True
        for bp, pt in zip(sp.bezier_points, outline):
            bp.co = (pt[0], pt[1], 0)
            bp.handle_left_type = bp.handle_right_type = 'VECTOR' if len(pt) > 2 and pt[2] else 'AUTO'
    o = bpy.data.objects.new(name, cu); bpy.context.collection.objects.link(o)
    o.rotation_euler = (math.pi / 2, 0, 0); o.location = (0, y, 0)
    o.data.materials.append(m); o.parent = GUN
    return o

def sweep(name, pts, rx, ry, m, taper=(1.0, 1.0)):
    cu = bpy.data.curves.new(name, 'CURVE'); cu.dimensions = '3D'; cu.resolution_u = 24
    sp = cu.splines.new('BEZIER'); sp.bezier_points.add(len(pts) - 1)
    for bp, (x, z) in zip(sp.bezier_points, pts):
        bp.co = (x, 0, z); bp.handle_left_type = bp.handle_right_type = 'AUTO'
    pr = bpy.data.curves.new(name + 'prof', 'CURVE'); ps = pr.splines.new('BEZIER'); ps.bezier_points.add(3)
    for bp, (px, py) in zip(ps.bezier_points, ((rx, 0), (0, ry), (-rx, 0), (0, -ry))):
        bp.co = (px, py, 0); bp.handle_left_type = bp.handle_right_type = 'AUTO'
    ps.use_cyclic_u = True
    po = bpy.data.objects.new(name + 'prof', pr); bpy.context.collection.objects.link(po); po.hide_render = True
    cu.bevel_mode = 'OBJECT'; cu.bevel_object = po; cu.use_fill_caps = True
    sp.bezier_points[0].radius = taper[0]; sp.bezier_points[-1].radius = taper[1]
    o = bpy.data.objects.new(name, cu); bpy.context.collection.objects.link(o)
    o.data.materials.append(m); o.parent = GUN
    return o

# Proportions from a real large-frame revolver, in units of about 54 mm: the cylinder is 0.8 across, the grip
# about 1.9 long, 0.7 front to back and 0.62 thick, so it fills a hand.
CX, CZ, CR, CL = 0.15, 0.19, 0.40, 0.72

# Frame: the top strap, a window round the cylinder, the curve behind it into the plow-handle grip (concave down
# the back, flaring at the butt), and the front strap behind the trigger guard.
def fingers(top, bottom, depth=0.03, n=3, steps=4):
    # The front strap from `top` down to `bottom` with n finger grooves: points pushed forward at the ridges and
    # back in the grooves. Ridge heights depend on z only, so the frame and the panels line up.
    (x0, z0), (x1, z1) = top, bottom
    pts = []
    for i in range(n * steps + 1):
        t = i / (n * steps)
        x, z = x0 + (x1 - x0) * t, z0 + (z1 - z0) * t
        u = (-0.42 - z) / 1.28
        pts.append((x + depth * math.cos(2 * math.pi * n * u) - depth, z))
    return pts

# Frame: the top strap, a window round the cylinder, the back strap curving down from the hammer into a palm
# swell and out to the heel, the butt, and the front strap with finger grooves behind the trigger guard.
FRAME = ([(0.70, 0.62), (0.73, 0.30), (0.70, -0.20), (0.52, -0.33), (0.10, -0.34), (-0.26, -0.36)] +
         fingers((-0.30, -0.42), (-0.66, -1.70)) +
         [(-0.88, -1.87), (-1.18, -1.87), (-1.40, -1.72), (-1.41, -1.42), (-1.24, -0.95), (-1.01, -0.48),
          (-0.80, 0.05), (-0.62, 0.42), (-0.42, 0.66), (-0.18, 0.75), (0.32, 0.74)])
WINDOW = [(-0.24, 0.61, True), (0.54, 0.61, True), (0.54, -0.23, True), (-0.24, -0.23, True)]
slab('frame', FRAME, 0.26, 0.14, DARK, holes=[WINDOW])
panel = slab('grip', [(-0.58, -0.32), (-0.42, -0.46)] + fingers((-0.40, -0.50), (-0.72, -1.64))[1:] +
             [(-0.92, -1.76), (-1.16, -1.76), (-1.31, -1.62), (-1.32, -1.40), (-1.16, -0.95), (-0.95, -0.48),
              (-0.76, -0.14)], 0.30, 0.12, GRIP)
# Palm swell: the panels bulge out where the palm presses, low on the back of the grip.
bpy.context.view_layer.objects.active = panel; panel.select_set(True)
bpy.ops.object.convert(target='MESH'); panel = bpy.context.object
rm = panel.modifiers.new('remesh', 'REMESH'); rm.mode = 'SMOOTH'; rm.octree_depth = 8; rm.use_smooth_shade = True
bpy.ops.object.modifier_apply(modifier='remesh')
for v in panel.data.vertices:
    d2 = (v.co.x + 1.02) ** 2 + (v.co.y + 1.12) ** 2
    v.co.z *= 1.0 + 0.28 * math.exp(-d2 / 0.30)
for p_ in panel.data.polygons: p_.use_smooth = True
panel.data.materials.clear(); panel.data.materials.append(GRIP)
# Butt cap ending in a Gothic spike, with a lanyard ring.
slab('buttcap', [(-0.64, -1.72), (-0.70, -1.87), (-0.90, -1.96), (-1.20, -1.96), (-1.42, -1.84), (-1.55, -1.86, True),
                 (-1.46, -1.70), (-1.38, -1.68), (-1.18, -1.83), (-0.89, -1.83), (-0.74, -1.72)], 0.26, 0.04, GOLD)
# The ruby set in the quatrefoil of each grip panel (see GRIP in gen_gothic_textures.py).
gcx, gcz, tilt, foil = -0.86, -1.06, math.radians(20), 0.20
for s_ in (-1, 1):
    gx, gz = gcx + foil * math.sin(tilt), gcz + foil * math.cos(tilt)
    swell = 1.0 + 0.28 * math.exp(-((gx + 1.02) ** 2 + (gz + 1.12) ** 2) / 0.30)
    bpy.ops.mesh.primitive_uv_sphere_add(radius=0.038, location=(gx, s_ * (0.30 * swell + 0.004), gz),
                                         segments=32, ring_count=16)
    gem = bpy.context.object; gem.scale = (1, 0.55, 1); finish(gem, RUBY, 0)
    cyl(f'screw{s_}', (-0.36, s_ * 0.33, 0.45), 0.04, 0.02, GOLD, axis='Y', bevel=0.006)
    cyl(f'pin2{s_}', (-0.05, s_ * 0.33, -0.28), 0.03, 0.02, GOLD, axis='Y', bevel=0.006)

# Hammer: a claw curling back over the web of the hand.
# Hammer: a short, thick body with a knurled spur, like a real single-action hammer.
slab('hammer', [(-0.38, 0.60), (-0.46, 0.82), (-0.62, 0.98), (-0.84, 1.04), (-0.98, 0.98), (-0.94, 0.89),
                (-0.76, 0.86), (-0.62, 0.72), (-0.58, 0.48)], 0.12, 0.04, PLAIN)
for k in range(6):
    x = -0.64 - k * 0.05
    box(f'knurl{k}', (x, 0, 1.015 - (k - 2.5) ** 2 * 0.006), (0.014, 0.21, 0.035), PLAIN, bevel=0.005)
# Trigger guard with a thorn at the back, and the trigger.
sweep('guard', [(0.10, -0.30), (0.06, -0.64), (-0.20, -0.74), (-0.38, -0.58), (-0.34, -0.38)], 0.045, 0.06, DARK)
slab('thorn', [(-0.30, -0.66), (-0.48, -0.84, True), (-0.36, -0.58)], 0.04, 0.015, GOLD)
sweep('trigger', [(-0.06, -0.32), (-0.03, -0.46), (-0.10, -0.60), (-0.19, -0.64)], 0.035, 0.03, GOLD, taper=(1.0, 0.7))

# The cylinder: fluted, rounded ends, gold rims, engraved.
drum = cyl('drum', (CX, 0, CZ), CR, CL, STEEL, verts=96, bevel=0.06)
for k in range(6):
    a = k * math.pi / 3 + math.pi / 6
    f = cyl(f'flute{k}', (CX, math.cos(a) * (CR + 0.03), CZ + math.sin(a) * (CR + 0.03)), 0.085, CL * 0.6, BORE, bevel=0)
    cut(drum, f)
for x in (CX - CL / 2 + 0.05, CX + CL / 2 - 0.05):
    cyl(f'rim{x}', (x, 0, CZ), CR + 0.006, 0.03, GOLD, verts=96, bevel=0.01)
cyl('axle', (CX + CL / 2 + 0.06, 0, CZ), 0.07, 0.12, PLAIN)

# Barrels: three in a triangle inside one heavy, slab-sided housing that runs to the muzzle, with a deep underlug.
# Gothic pointed-arch windows are cut through it, so the barrels show inside; the sides carry an inscription of our
# own ("CUSTOS PORTAE INFERNI", guardian of the gate of hell) and a cross (src/tex_shroud.svg).
BX0, BX1, BR = 0.70, 4.12, 0.13
BZ = 0.20
TRI = [(0.0, BZ + 0.150), (-0.130, BZ - 0.075), (0.130, BZ - 0.075)]
SX1 = 3.70                    # the housing's front face; the barrels run on past it
for i, (y, z) in enumerate(TRI):
    bar = cyl(f'barrel{i}', ((BX0 + BX1) / 2, y, z), BR, BX1 - BX0, POLISH, bevel=0.01)
    muzzle = cyl(f'muzzle{i}', (BX1 - 0.07, y, z), BR + 0.028, 0.14, DARK, bevel=0.02)
    cyl(f'muzzleband{i}', (BX1 - 0.19, y, z), BR + 0.012, 0.035, GOLD, bevel=0.008)
    bore = cyl(f'bore{i}', (BX1, y, z), BR * 0.58, 0.6, BORE, bevel=0)
    cut(bar, bore); muzzle.modifiers.new('cut2', 'BOOLEAN').object = bore
    muzzle.modifiers['cut2'].operation = 'DIFFERENCE'; muzzle.modifiers.move(len(muzzle.modifiers) - 1, 0)
    cyl(f'boredark{i}', (BX1 - 0.22, y, z), BR * 0.59, 0.02, BORE, bevel=0)
# Big pointed-arch windows: the housing is mostly an open frame, and all three barrels show through.
windows = []
for x in (1.38, 2.22, 3.04):
    windows.append([(x - 0.35, -0.12, True), (x + 0.35, -0.12, True), (x + 0.35, 0.26), (x, 0.52, True),
                    (x - 0.35, 0.26)])
# Crisp, machined edges (small rounding), tapering toward a raked front.
slab('housing', [(0.62, 0.66), (1.10, 0.63), (3.50, 0.57), (SX1, 0.53, True), (SX1 - 0.08, -0.24, True),
                 (3.40, -0.33), (1.00, -0.39), (0.66, -0.26)], 0.30, 0.03, SHROUD, holes=windows)
# A gold rail along the top of the housing and a pointed-arch front sight.
slab('toprail', [(0.75, 0.70), (3.50, 0.61), (3.50, 0.585), (0.75, 0.675)], 0.05, 0.015, GOLD)
slab('sight', [(3.30, 0.60, True), (3.52, 0.58, True), (3.48, 0.68), (3.42, 0.76, True), (3.35, 0.69)], 0.03, 0.01, GOLD)

ring_at = Vector((-1.05, 0, -1.99))
along = lambda t: ring_at

# ---------------------------------------------------------------- the charm: a chain and a medallion with our icon
ring = along(0)
prev = ring
links = 7
for i in range(links):
    t = (i + 1) / links
    pt = ring + Vector((0.18 * t, 0, -0.75 * t + 0.25 * t * t))
    bpy.ops.mesh.primitive_torus_add(major_radius=0.045, minor_radius=0.011, location=(prev + pt) / 2,
                                     rotation=(math.pi / 2 if i % 2 else 0, 0, 0), major_segments=24, minor_segments=8)
    finish(bpy.context.object, GOLD, 0); prev = pt
med_c = prev + Vector((0, 0, -0.20))
cyl('medal', med_c, 0.20, 0.04, GOLD, axis='Y', bevel=0.012)
icon = bpy.data.materials.new('icon'); icon.use_nodes = True
nt = icon.node_tree; bsdf = nt.nodes['Principled BSDF']
tex = nt.nodes.new('ShaderNodeTexImage'); tex.image = bpy.data.images.load(os.path.join(HERE, 'app_icon_512.png'))
nt.links.new(tex.outputs['Color'], bsdf.inputs['Base Color'])
bsdf.inputs['Metallic'].default_value = 0.6; bsdf.inputs['Roughness'].default_value = 0.3
bpy.ops.mesh.primitive_circle_add(vertices=64, radius=0.17, fill_type='NGON', location=med_c + Vector((0, -0.022, 0)),
                                  rotation=(math.pi / 2, 0, 0))
face = bpy.context.object; face.data.materials.append(icon); face.parent = GUN
bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.uv.cube_project(); bpy.ops.object.mode_set(mode='OBJECT')
# Planar UVs: map x/z of each vertex to the image.
uv = face.data.uv_layers.active.data
for loop in face.data.loops:
    v = face.data.vertices[loop.vertex_index].co
    uv[loop.index].uv = (v.x / 0.34 + 0.5, v.y / 0.34 + 0.5)

# ---------------------------------------------------------------- render setup
scene.render.engine = 'CYCLES'
prefs = bpy.context.preferences.addons['cycles'].preferences
for kind in ('OPTIX', 'CUDA', 'HIP', 'ONEAPI', 'METAL'):
    try:
        prefs.compute_device_type = kind; prefs.get_devices()
        if any(d.type == kind for d in prefs.devices):
            for d in prefs.devices: d.use = True
            scene.cycles.device = 'GPU'; print('render device', kind); break
    except TypeError:
        pass
scene.cycles.samples = int(os.environ.get('SAMPLES', '160'))
scene.cycles.use_denoising = True
scene.render.resolution_x, scene.render.resolution_y = W, H
scene.render.film_transparent = SHOT == 'transparent'
scene.view_settings.view_transform = 'AgX'
try: scene.view_settings.look = 'AgX - Punchy'
except TypeError: pass

world = bpy.data.worlds.new('w'); scene.world = world; world.use_nodes = True
wn = world.node_tree.nodes; wl = world.node_tree.links
bgc = wn['Background']; bgc.inputs['Color'].default_value = (0.004, 0.001, 0.001, 1)
studio = wn.new('ShaderNodeBackground'); grad = wn.new('ShaderNodeTexGradient'); grad.gradient_type = 'LINEAR'
tc = wn.new('ShaderNodeTexCoord'); sep = wn.new('ShaderNodeSeparateXYZ'); ramp = wn.new('ShaderNodeValToRGB')
wl.new(tc.outputs['Generated'], sep.inputs[0])
# Up = bright grey softbox, horizon = warm, down = dark.
mp = wn.new('ShaderNodeMapRange'); mp.inputs['From Min'].default_value = -0.25; mp.inputs['From Max'].default_value = 0.7
wl.new(sep.outputs['Z'], mp.inputs['Value']); wl.new(mp.outputs['Result'], ramp.inputs['Fac'])
ramp.color_ramp.elements[0].color = (0.01, 0.004, 0.003, 1); ramp.color_ramp.elements[1].color = (0.9, 0.88, 0.85, 1)
e = ramp.color_ramp.elements.new(0.45); e.color = (0.35, 0.12, 0.08, 1)
wl.new(ramp.outputs['Color'], studio.inputs['Color']); studio.inputs['Strength'].default_value = 2.0
lp = wn.new('ShaderNodeLightPath'); mix = wn.new('ShaderNodeMixShader')
wl.new(lp.outputs['Is Camera Ray'], mix.inputs['Fac'])
wl.new(studio.outputs[0], mix.inputs[1]); wl.new(bgc.outputs[0], mix.inputs[2])
wl.new(mix.outputs[0], wn['World Output'].inputs['Surface'])

def area(name, loc, target, power, color, size):
    bpy.ops.object.light_add(type='AREA', location=loc); l = bpy.context.object; l.name = name
    l.data.energy = power; l.data.color = color; l.data.size = size
    d = Vector(target) - Vector(loc); l.rotation_euler = d.to_track_quat('-Z', 'Y').to_euler()
    return l

area('key', (1.0, -4.0, 4.0), (0.5, 0, 0), 1400, (1.0, 0.95, 0.9), 6.0)
area('rim', (-1.5, 4.0, 2.0), (0.5, 0, 0), 1400, (1.0, 0.12, 0.08), 2.5)
area('gold', (4.5, -1.5, -1.0), (0.5, 0, 0), 300, (1.0, 0.7, 0.4), 2.0)
area('top', (0.8, 0.0, 5.0), (0.8, 0, 0), 250, (0.8, 0.85, 1.0), 5.0)

def emit_mat(name, color, strength):
    m = bpy.data.materials.new(name); m.use_nodes = True; nt = m.node_tree
    for n in list(nt.nodes):
        if n.bl_idname != 'ShaderNodeOutputMaterial': nt.nodes.remove(n)
    e = nt.nodes.new('ShaderNodeEmission'); e.inputs['Color'].default_value = (*color, 1)
    e.inputs['Strength'].default_value = strength
    nt.links.new(e.outputs[0], nt.nodes['Material Output'].inputs['Surface'])
    return m

if SHOT == 'scene':
    # A night skyline of our own: Gothic spires against a red moon, in haze. Built after the camera is placed
    # (see below), so it sits behind the gun wherever the gun is framed.
    pass
else:
    # Backdrop: a dark red card behind the gun.
    bpy.ops.mesh.primitive_plane_add(size=30, location=(0, 6, 0), rotation=(math.pi / 2, 0, 0))
    bd = bpy.context.object
    bm = bpy.data.materials.new('backdrop'); bm.use_nodes = True
    bb = bm.node_tree.nodes['Principled BSDF']; bb.inputs['Base Color'].default_value = (0.03, 0.002, 0.002, 1)
    bb.inputs['Roughness'].default_value = 0.9
    bd.data.materials.append(bm)
    area('backlight', (0.5, 3.5, 0.5), (0.5, 6, 0.3), 250, (1.0, 0.1, 0.06), 4.0)

# Pose: muzzle up and toward the camera.
POSE = [float(v) for v in os.environ.get('POSE', '10,-26,-38').split(',')]
GUN.rotation_euler = Euler([math.radians(v) for v in POSE])
bpy.context.view_layer.update()
pts = [o.matrix_world @ Vector(c) for o in GUN.children if o.type == 'MESH' and not o.hide_render for c in o.bound_box]
lo = Vector([min(p[i] for p in pts) for i in range(3)]); hi = Vector([max(p[i] for p in pts) for i in range(3)])
centre = (lo + hi) / 2; radius = (hi - lo).length / 2
FILL = float(os.environ.get('FILL', '1.45'))
view = Vector([float(v) for v in os.environ.get('VIEW', '0.18,-1.0,0.10').split(',')]).normalized()
bpy.ops.object.camera_add(); cam = bpy.context.object; scene.camera = cam; cam.data.lens = 70
cam.data.sensor_fit = 'AUTO'
fov = cam.data.angle * min(1.0, H / W) if W >= H else cam.data.angle * min(1.0, W / H)
dist = radius / math.tan(fov / 2) / FILL
cam.location = centre + view * dist
cam.rotation_euler = (centre - cam.location).to_track_quat('-Z', 'Y').to_euler()
# Move the gun within the frame: SHIFT="x,y" in fractions of the frame (positive x puts the gun left).
sx, sy = [float(v) for v in os.environ.get('SHIFT', '0,0').split(',')]
cam.data.shift_x, cam.data.shift_y = sx, sy

if SHOT == 'scene':
    import random
    rnd_ = random.Random(7)
    fwd = (centre - cam.location).normalized()
    right = fwd.cross(Vector((0, 0, 1))).normalized(); up = right.cross(fwd).normalized()
    # Points on a plane D units behind the gun, in frame fractions: the frame spans about tan(fov/2) * dist.
    half_w = math.tan(cam.data.angle / 2) if W >= H else math.tan(cam.data.angle / 2) * W / H
    def at(D, fx, fy):
        far = dist + D
        aspect_h = half_w * H / W
        return (cam.location + fwd * far + right * (fx + sx * 2) * half_w * far + up * (fy + sy * 2 * W / H) * aspect_h * far)
    # Very wide frames: keep the moon and buildings the size they have in the header (H/W 0.47).
    WIDE = min(1.0, (H / W) / 0.47)
    MOON = [float(v) for v in os.environ.get('MOON', '-0.45,0.45').split(',')]
    moon_c = at(140, MOON[0], MOON[1])
    bpy.ops.mesh.primitive_circle_add(vertices=96, radius=0.22 * (dist + 140) * half_w * WIDE, fill_type='NGON', location=moon_c)
    moon = bpy.context.object; moon.rotation_euler = fwd.to_track_quat('Z', 'Y').to_euler()
    mm = emit_mat('moon', (1.0, 0.10, 0.04), 2.2); mt = mm.node_tree
    mn = mt.nodes.new('ShaderNodeTexNoise'); mn.inputs['Scale'].default_value = 3.0; mn.inputs['Detail'].default_value = 8.0
    mtc = mt.nodes.new('ShaderNodeTexCoord'); mt.links.new(mtc.outputs['Object'], mn.inputs['Vector'])
    mmp = mt.nodes.new('ShaderNodeMapping'); mmp.inputs['Scale'].default_value = [1 / (0.22 * (dist + 140) * half_w * WIDE)] * 3
    mt.links.new(mtc.outputs['Object'], mmp.inputs['Vector']); mt.links.new(mmp.outputs['Vector'], mn.inputs['Vector'])
    mramp = mt.nodes.new('ShaderNodeValToRGB')
    mramp.color_ramp.elements[0].position = 0.42; mramp.color_ramp.elements[0].color = (0.55, 0.04, 0.02, 1)
    mramp.color_ramp.elements[1].position = 0.62; mramp.color_ramp.elements[1].color = (1.0, 0.13, 0.05, 1)
    mt.links.new(mn.outputs['Fac'], mramp.inputs['Fac'])
    mt.links.new(mramp.outputs['Color'], [n for n in mt.nodes if n.bl_idname == 'ShaderNodeEmission'][0].inputs['Color'])
    moon.data.materials.append(mm)
    # The skyline: low rooftops and gabled halls, with a few tall spires and a cathedral, black in the haze.
    sil = bpy.data.materials.new('sil'); sil.use_nodes = True
    sb = sil.node_tree.nodes['Principled BSDF']; sb.inputs['Base Color'].default_value = (0.004, 0.002, 0.002, 1)
    sb.inputs['Roughness'].default_value = 1.0
    qa = up.to_track_quat('Z', 'Y').to_euler()
    lit = emit_mat('window', (1.0, 0.40, 0.12), 2.5)
    face_q = (-fwd).to_track_quat('Z', 'Y').to_euler()
    def obj(prim, loc, scale=(1, 1, 1), rot=None, **kw):
        getattr(bpy.ops.mesh, prim)(location=loc, **kw)
        o = bpy.context.object; o.scale = scale; o.rotation_euler = rot or qa; o.data.materials.append(sil)
        return o
    def tower(D, fx, fy_top, wf, roof, kind=None):
        # A building: body, then a spire, a gabled roof or battlements, and a few lit pointed windows.
        far = dist + D; span = half_w * far
        base = at(D, fx, -1.3); top = at(D, fx, fy_top)
        h = (top - base).length; w = span * wf * WIDE
        obj('primitive_cube_add', (base + top) / 2, (w, w * 0.8, h), size=1)
        kind = kind or rnd_.choice(('spire', 'spire', 'gable', 'battlement'))
        if kind == 'spire':
            obj('primitive_cone_add', top + up * w * roof / 2, vertices=8, radius1=w * 0.62, depth=w * roof)
            for side in (-1, 1):
                obj('primitive_cone_add', top + right * side * w * 0.46 + up * w * roof * 0.16, vertices=6,
                    radius1=w * 0.11, depth=w * roof * 0.34)
        elif kind == 'gable':
            # A steep church roof seen end-on: a triangle, with a small cross-less finial.
            obj('primitive_cylinder_add', top + up * w * 0.55, (w * 0.62, w * 0.62, w * 0.45),
                rot=Matrix((up.cross(fwd), up, fwd)).transposed().to_euler(),
                vertices=3, radius=1.0, depth=1.0)
            obj('primitive_cone_add', top + up * w * 1.35, vertices=6, radius1=w * 0.05, depth=w * 0.5)
        else:
            for k in range(5):
                obj('primitive_cube_add', top + right * (k - 2) * w * 0.22 + up * w * 0.08, (w * 0.12, w * 0.8, w * 0.16), size=1)
        # Lit windows on the side facing us: narrow, pointed, warm.
        rows = max(1, int(h / (w * 1.4)))
        for r_ in range(rows):
            if rnd_.random() < 0.22:
                for col in ((0,) if w < span * 0.06 * WIDE else (-0.22, 0.22)):
                    c = base + up * (h * (0.35 + 0.55 * (r_ + 0.5) / rows)) + right * col * w - fwd * (w * 0.42)
                    bpy.ops.mesh.primitive_plane_add(size=1, location=c)
                    win = bpy.context.object; win.rotation_euler = face_q; win.scale = (w * 0.08, w * 0.26, 1)
                    win.data.materials.append(lit)
    SKY = os.environ.get('SKY', 'wide')
    for D, n, lo_, hi_ in ((70, 26, -0.95, -0.70), (110, 34, -0.85, -0.55)):
        for i in range(n):
            fx = -1.4 + 2.8 * (i + rnd_.random()) / n
            tower(D, fx, lo_ + rnd_.random() * (hi_ - lo_), 0.05 + rnd_.random() * 0.07, 1.4 + rnd_.random() * 0.8)
    # A few tall spires and one cathedral with two towers, placed away from the moon.
    for fx, fy, wf, roof in ((-0.95, -0.25, 0.030, 6.0), (0.62, -0.38, 0.026, 7.0), (0.95, -0.15, 0.034, 6.5),
                             (-0.55, -0.48, 0.024, 6.0)):
        tower(90, fx, fy, wf, roof, 'spire')
    # A cathedral: two west towers and the nave's gable between them.
    for dx in (-0.06, 0.06):
        tower(85, 0.10 + dx, -0.42, 0.035, 5.5, 'spire')
    tower(85, 0.10, -0.60, 0.085, 2.2, 'gable')
    # Haze between the gun and the skyline, lit red by the moon.
    bpy.ops.mesh.primitive_cube_add(size=1, location=at(40, 0, 0))
    hz = bpy.context.object; hz.scale = (400, 400, 400); hz.location = cam.location + fwd * (dist + 8 + 200)
    hm = bpy.data.materials.new('haze'); hm.use_nodes = True; hnt = hm.node_tree
    hnt.nodes.remove(hnt.nodes['Principled BSDF'])
    pv = hnt.nodes.new('ShaderNodeVolumePrincipled'); pv.inputs['Density'].default_value = 0.0035
    pv.inputs['Color'].default_value = (0.0, 0.0, 0.0, 1)
    pv.inputs['Emission Color'].default_value = (1.0, 0.06, 0.03, 1); pv.inputs['Emission Strength'].default_value = 0.0004
    hnt.links.new(pv.outputs[0], hnt.nodes['Material Output'].inputs['Volume']); hz.data.materials.append(hm)
    bpy.ops.object.light_add(type='SUN', location=moon_c); sun = bpy.context.object
    sun.rotation_euler = (centre - moon_c).to_track_quat('-Z', 'Y').to_euler()
    sun.data.energy = 1.0; sun.data.color = (1.0, 0.25, 0.12); sun.data.angle = math.radians(4)
    sun.visible_volume_scatter = False
    # A soft halo round the moon.
    bpy.ops.mesh.primitive_circle_add(vertices=96, radius=0.75 * (dist + 140) * half_w * WIDE, fill_type='NGON',
                                      location=moon_c + fwd * 1.0)
    halo = bpy.context.object; halo.rotation_euler = moon.rotation_euler
    hmat = bpy.data.materials.new('halo'); hmat.use_nodes = True; ht = hmat.node_tree
    for n in list(ht.nodes):
        if n.bl_idname != 'ShaderNodeOutputMaterial': ht.nodes.remove(n)
    htc = ht.nodes.new('ShaderNodeTexCoord'); hmp = ht.nodes.new('ShaderNodeMapping')
    hmp.inputs['Scale'].default_value = [1 / (0.75 * (dist + 140) * half_w * WIDE)] * 3
    hg = ht.nodes.new('ShaderNodeTexGradient'); hg.gradient_type = 'SPHERICAL'
    hpw = ht.nodes.new('ShaderNodeMath'); hpw.operation = 'POWER'; hpw.inputs[1].default_value = 3.0
    hem = ht.nodes.new('ShaderNodeEmission'); hem.inputs['Color'].default_value = (1.0, 0.07, 0.03, 1)
    hmul = ht.nodes.new('ShaderNodeMath'); hmul.operation = 'MULTIPLY'; hmul.inputs[1].default_value = 1.2
    htr = ht.nodes.new('ShaderNodeBsdfTransparent'); hadd = ht.nodes.new('ShaderNodeAddShader')
    ht.links.new(htc.outputs['Object'], hmp.inputs['Vector']); ht.links.new(hmp.outputs['Vector'], hg.inputs['Vector'])
    ht.links.new(hg.outputs['Fac'], hpw.inputs[0]); ht.links.new(hpw.outputs[0], hmul.inputs[0])
    ht.links.new(hmul.outputs[0], hem.inputs['Strength'])
    ht.links.new(hem.outputs[0], hadd.inputs[0]); ht.links.new(htr.outputs[0], hadd.inputs[1])
    ht.links.new(hadd.outputs[0], ht.nodes['Material Output'].inputs['Surface'])
    hmat.blend_method = 'BLEND' if hasattr(hmat, 'blend_method') else None
    halo.data.materials.append(hmat)
    # The night sky: deep crimson at the horizon, black overhead.
    skyg = wn.new('ShaderNodeMapRange'); skyg.inputs['From Min'].default_value = -0.1; skyg.inputs['From Max'].default_value = 0.45
    wl.new(sep.outputs['Z'], skyg.inputs['Value'])
    skyr = wn.new('ShaderNodeValToRGB')
    skyr.color_ramp.elements[0].color = (0.10, 0.008, 0.006, 1); skyr.color_ramp.elements[1].color = (0.004, 0.001, 0.001, 1)
    wl.new(skyg.outputs['Result'], skyr.inputs['Fac']); wl.new(skyr.outputs['Color'], bgc.inputs['Color'])
    scene.cycles.volume_step_rate = 4
    # Only shiny reflections see the studio; the haze and everything else see the night.
    wl.new(lp.outputs['Is Glossy Ray'], mix.inputs['Fac'])
    wl.new(studio.outputs[0], mix.inputs[2]); wl.new(bgc.outputs[0], mix.inputs[1])
    for o in scene.objects:
        if o.type == 'LIGHT' and o.data.type == 'AREA':
            o.visible_volume_scatter = False

scene.render.filepath = OUT
bpy.ops.render.render(write_still=True)
print('wrote', OUT)
