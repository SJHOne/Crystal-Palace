"""Shared parts for modelling and rendering, as in the Oramics Machine's art/bench.py. Original work."""
import bpy, math, sys, os
import numpy as np
args = sys.argv[sys.argv.index("--") + 1:]; out = os.path.abspath(args[0]); only = args[1:]
TAU = 2 * math.pi
C = bpy.context

def reset(width, height, pixels, samples=96):
    """An empty bench seen from straight above, width units wide. The light comes from the upper left, at the same slant for every picture."""
    for o in list(bpy.data.objects): bpy.data.objects.remove(o, do_unlink=True)
    s = C.scene; s.render.engine = "CYCLES"; s.cycles.samples = samples; s.cycles.use_denoising = True; s.cycles.seed = 1
    p = C.preferences.addons["cycles"].preferences; s.cycles.device = "CPU"
    try:                                       # ask only for NVIDIA: listing every kind of device crashes in Intel's driver on this PC
        p.compute_device_type = "OPTIX"; found = p.get_devices_for_type("OPTIX")
        for d in found: d.use = d.type == "OPTIX"
        if found: s.cycles.device = "GPU"
    except (TypeError, AttributeError): pass
    s.render.film_transparent = True; s.render.image_settings.file_format = "PNG"; s.render.image_settings.color_mode = "RGBA"
    s.view_settings.view_transform = "Standard"; s.view_settings.look = "None"
    s.render.resolution_x = pixels; s.render.resolution_y = round(pixels * height / width); s.render.resolution_percentage = 100
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam")); C.collection.objects.link(cam); s.camera = cam
    cam.location = (0, 0, 20); cam.data.type = "ORTHO"; cam.data.ortho_scale = max(width, height)
    w = s.world or bpy.data.worlds.new("w"); s.world = w; w.use_nodes = True
    b = next(n for n in w.node_tree.nodes if n.type == "BACKGROUND"); b.inputs[0].default_value = (.75, .8, .85, 1); b.inputs[1].default_value = .55
    k = max(width, height) / 2.5
    def area(at, size, power, colour):
        l = bpy.data.lights.new("l", "AREA"); l.size = size * k; l.energy = power * k * k; l.color = colour
        o = bpy.data.objects.new("l", l); C.collection.objects.link(o); o.location = [v * k for v in at]
        o.rotation_euler = (-o.location).to_track_quat("-Z", "Y").to_euler()
    area((-3.6, 4.4, 9), 3, 900, (1, .95, .87)); area((6, -3, 6), 5, 160, (.85, .92, 1))

def material(name, colour, rough=.4, metal=0., aniso=0., coat=0., glow=0., grain=None, rings=0.):
    """grain: scale of the brushing along x and y. rings: how deep the marks of the lathe are."""
    m = bpy.data.materials.new(name); m.use_nodes = True; t = m.node_tree
    b = next(n for n in t.nodes if n.type == "BSDF_PRINCIPLED")
    b.inputs["Base Color"].default_value = (*colour, 1); b.inputs["Roughness"].default_value = rough; b.inputs["Metallic"].default_value = metal; b.inputs["Coat Weight"].default_value = coat
    if glow: b.inputs["Emission Color"].default_value = (*colour, 1); b.inputs["Emission Strength"].default_value = glow
    if aniso:
        b.inputs["Anisotropic"].default_value = aniso
        g = t.nodes.new("ShaderNodeTangent"); g.direction_type = "RADIAL"; g.axis = "Z"; t.links.new(g.outputs[0], b.inputs["Tangent"])
    if grain or rings:
        c = t.nodes.new("ShaderNodeTexCoord"); v = t.nodes.new("ShaderNodeTexNoise"); v.inputs["Detail"].default_value = 3
        if grain:
            q = t.nodes.new("ShaderNodeMapping"); q.inputs["Scale"].default_value = (*grain, 1); t.links.new(c.outputs["Object"], q.inputs["Vector"]); t.links.new(q.outputs[0], v.inputs["Vector"]); v.inputs["Scale"].default_value = 1
        else:                                  # the same all the way round, so that it can turn
            l = t.nodes.new("ShaderNodeVectorMath"); l.operation = "MULTIPLY"; l.inputs[1].default_value = (1, 1, 0); t.links.new(c.outputs["Object"], l.inputs[0])
            r = t.nodes.new("ShaderNodeVectorMath"); r.operation = "LENGTH"; t.links.new(l.outputs[0], r.inputs[0])
            v.noise_dimensions = "1D"; v.inputs["Scale"].default_value = 45; t.links.new(r.outputs["Value"], v.inputs["W"])
        x = t.nodes.new("ShaderNodeMapRange"); x.inputs["From Min"].default_value = .3; x.inputs["From Max"].default_value = .7; d = .09 if grain else rings
        x.inputs["To Min"].default_value = 1 - d; x.inputs["To Max"].default_value = 1 + d; t.links.new(v.outputs[0], x.inputs["Value"])
        k = t.nodes.new("ShaderNodeVectorMath"); k.operation = "SCALE"; k.inputs[0].default_value = colour; t.links.new(x.outputs[0], k.inputs["Scale"]); t.links.new(k.outputs[0], b.inputs["Base Color"])
    return m

def flat(name, rings, z, thick, bevel, mat):
    """A flat plate: the first ring is its outline and the others are holes."""
    c = bpy.data.curves.new(name, "CURVE"); c.dimensions = "2D"; c.fill_mode = "BOTH"; c.extrude = thick / 2 - bevel; c.bevel_depth = bevel; c.bevel_resolution = 3; c.offset = -bevel
    for r in rings:
        s = c.splines.new("POLY"); s.points.add(len(r) - 1); s.use_cyclic_u = True
        for p, (x, y) in zip(s.points, r): p.co = (x, y, 0, 1)
    o = bpy.data.objects.new(name, c); C.collection.objects.link(o); o.location.z = z; c.materials.append(mat); return o

def lathe(name, profile, mat, at=(0, 0, 0), n=192, flutes=0, lid=True):
    """profile: (radius, height, depth of fluting) from the outside bottom to the middle top. Without a lid it is left open in the middle."""
    v = []; f = []
    for r, z, d in profile:
        for i in range(n):
            a = TAU * i / n; q = r - d * (.5 - .5 * math.cos(flutes * a)); v.append((q * math.cos(a), q * math.sin(a), z))
    for k in range(len(profile) - 1):
        for i in range(n): j = (i + 1) % n; f.append((k * n + i, k * n + j, (k + 1) * n + j, (k + 1) * n + i))
    if lid: f.append(tuple(range((len(profile) - 1) * n, len(profile) * n)))
    m = bpy.data.meshes.new(name); m.from_pydata(v, [], f); m.update(); m.materials.append(mat)
    o = bpy.data.objects.new(name, m); C.collection.objects.link(o); o.location = at
    for p in m.polygons: p.use_smooth = True
    e = o.modifiers.new("e", "EDGE_SPLIT"); e.split_angle = math.radians(35); return o

def pin(r, h, mat, at, round=.12): return lathe("pin", [(r, 0, 0), (r, h - r * round, 0), (r * (1 - round * .3), h - r * round * .3, 0), (r * (1 - round), h, 0)], mat, at)

def block(size, at, mat, bevel=.08):
    bpy.ops.mesh.primitive_cube_add(size=1, location=at); o = C.object; o.scale = size
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    b = o.modifiers.new("b", "BEVEL"); b.width = bevel; b.segments = 5; o.data.materials.append(mat)
    for p in o.data.polygons: p.use_smooth = True
    o.modifiers.new("n", "WEIGHTED_NORMAL"); return o

def floor():
    bpy.ops.mesh.primitive_plane_add(size=60); C.object.is_shadow_catcher = True

def shoot(name, whole=False):
    path = os.path.join(out, name + ".png"); C.scene.render.filepath = path; bpy.ops.render.render(write_still=True)
    if whole: return
    # Round things need a round, soft edge to their shadow.
    im = bpy.data.images.load(path); w, h = im.size; px = np.empty(w * h * 4, np.float32); im.pixels.foreach_get(px); px = px.reshape(h, w, 4)
    g = ((np.arange(w) + .5) / w - .5) * 2.45; px[..., 3] *= np.clip((1.2 - np.hypot(g[None, :], g[:, None])) / .18, 0, 1) ** 1.5
    im.pixels.foreach_set(px.ravel()); im.update(); im.save(); bpy.data.images.remove(im)

circle = lambda r, n=256: [(r * math.cos(TAU * i / n), r * math.sin(TAU * i / n)) for i in range(n)]
def rounded(x0, y0, x1, y1, r, m=12):
    return [(cx + r * math.cos(a + TAU / 4 * i / m), cy + r * math.sin(a + TAU / 4 * i / m)) for cx, cy, a in ((x1 - r, y1 - r, 0), (x0 + r, y1 - r, TAU / 4), (x0 + r, y0 + r, TAU / 2), (x1 - r, y0 + r, TAU * .75)) for i in range(m + 1)]
ALU = (.74, .75, .755)

def worn(m, amount=.35, scale=2.2, dark=.55):
    """Scuffs: patches where the surface is duller and a little darker."""
    t = m.node_tree; b = next(n for n in t.nodes if n.type == "BSDF_PRINCIPLED"); c = t.nodes.new("ShaderNodeTexCoord")
    v = t.nodes.new("ShaderNodeTexNoise"); v.inputs["Scale"].default_value = scale; v.inputs["Detail"].default_value = 9; v.inputs["Roughness"].default_value = .72; t.links.new(c.outputs["Object"], v.inputs["Vector"])
    r = t.nodes.new("ShaderNodeMapRange"); r.inputs["From Min"].default_value = .42; r.inputs["From Max"].default_value = .68; r.inputs["To Min"].default_value = b.inputs["Roughness"].default_value; r.inputs["To Max"].default_value = min(1, b.inputs["Roughness"].default_value + amount)
    t.links.new(v.outputs[0], r.inputs["Value"]); t.links.new(r.outputs[0], b.inputs["Roughness"])
    k = t.nodes.new("ShaderNodeMapRange"); k.inputs["From Min"].default_value = .4; k.inputs["From Max"].default_value = .75; k.inputs["To Min"].default_value = 1; k.inputs["To Max"].default_value = dark; t.links.new(v.outputs[0], k.inputs["Value"])
    s = t.nodes.new("ShaderNodeVectorMath"); s.operation = "SCALE"; was = b.inputs["Base Color"].links
    if was: t.links.new(was[0].from_socket, s.inputs[0])
    else: s.inputs[0].default_value = tuple(b.inputs["Base Color"].default_value)[:3]
    t.links.new(k.outputs[0], s.inputs["Scale"]); t.links.new(s.outputs[0], b.inputs["Base Color"]); return m
