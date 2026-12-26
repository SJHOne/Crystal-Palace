"""Models and renders the window: a clear box on aluminium pillars, after Dave Young's machine. Original work: a photograph was looked at, never copied.
blender -b --factory-startup -P bench.py -- output_folder [quick]. Then pack.py output_folder."""
import os, sys, random
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from tools import *

W, H = 1200, 712                                   # the window's own measure, y downwards. A unit here is 100 of those.
X = lambda x: (x - W / 2) / 100
Y = lambda y: (H / 2 - y) / 100
at = lambda x, y, z=0: (X(x), Y(y), z)
def box(x, y, w, h, r=2): return rounded(X(x), Y(y + h), X(x + w), Y(y), r / 100)
def hole(x, y, r, n=192): return [(X(x) + a, Y(y) + b) for a, b in circle(r / 100, n)]
DRUM = (420, 305); PEN = math.radians(123.75)      # the pen lies between vanes 6 and 7
socket_y = lambda n: 84 + 29.5 * n
PLATES = ((690, 60, 458, 270), (690, 342, 458, 104), (690, 458, 458, 98), (52, 568, 357.3, 104), (421.3, 568, 357.3, 104), (790.6, 568, 357.4, 104))
LEVERS = ((706, 122, 190), (706, 178, 190))         # slots: x, y of the middle, length

def wood():
    m = material("wood", (.1, .04, .02), .36, coat=.25); t = m.node_tree; b = next(n for n in t.nodes if n.type == "BSDF_PRINCIPLED"); c = t.nodes.new("ShaderNodeTexCoord")
    q = t.nodes.new("ShaderNodeMapping"); q.inputs["Scale"].default_value = (.4, 5, 1); t.links.new(c.outputs["Object"], q.inputs["Vector"])
    v = t.nodes.new("ShaderNodeTexNoise"); v.inputs["Scale"].default_value = 2.2; v.inputs["Detail"].default_value = 8; v.inputs["Distortion"].default_value = 1.2; t.links.new(q.outputs[0], v.inputs["Vector"])
    r = t.nodes.new("ShaderNodeValToRGB"); r.color_ramp.elements[0].position = .3; r.color_ramp.elements[0].color = (.045, .016, .009, 1); r.color_ramp.elements[1].position = .72; r.color_ramp.elements[1].color = (.14, .05, .025, 1)
    t.links.new(v.outputs[0], r.inputs[0]); t.links.new(r.outputs[0], b.inputs["Base Color"]); return m

def perspex(name, alpha, colour=(.70, .80, .80), glow=0.):
    m = material(name, colour, .08, coat=1, glow=glow); next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED").inputs["Alpha"].default_value = alpha; return m

def rod(r, a, b, mat):
    """A round bar from a to b."""
    from mathutils import Vector
    d = Vector(b) - Vector(a); o = lathe("rod", [(r * .85, 0, 0), (r, r * .15, 0), (r, d.length - r * .15, 0), (r * .85, d.length, 0)], mat, a, 48); o.rotation_euler = d.to_track_quat("Z", "Y").to_euler(); return o

def scene(samples):
    reset(W / 100, H / 100, W * 2, samples); rnd = random.Random(1967)
    alu = worn(material("alu", ALU, .34, 1, grain=(1.4, 60)), .14, 1.6, .82); shelf = worn(material("shelf", (.215, .235, .235), .5, .1), .2, 1.8, .74); steel = material("steel", (.62, .63, .64), .2, 1)
    slot = material("slot", (.008, .008, .008), .8); dark = worn(material("dark", (.045, .05, .052), .55), .2, 3, .8); grey = worn(material("grey", (.30, .33, .34), .42, .2), .15, 5, .8); tag = worn(material("tag", (.27, .28, .27), .6), .1, 6, .7); tin = material("tin", (.6, .58, .52), .3, 1); insul = material("insul", (.012, .012, .012), .4, coat=.3)
    clear = perspex("clear", .16); edge = perspex("edge", .24, (.66, .82, .80), .02); bright = perspex("bright", .62, (.80, .93, .91), .12)
    def screw(x, y, z, r=.045):
        lathe("cup", [(r * 1.25, z - .002, 0), (r * 1.2, z + .012, 0), (r, z + .02, 0), (r * .8, z + .034, 0), (.004, z + .04, 0)], steel, at(x, y), 48); o = block((r * 1.7, r * .24, .016), at(x, y, z + .036), slot, .002); o.rotation_euler.z = rnd.uniform(0, 3)
    block((12.4, 7.5, .3), at(600, 356, -.35), wood(), .02)
    # The grey shelf at the bottom of the box, and the clear box: its sides seen from above, with the dowels that hold them.
    flat("shelf", [box(24, 56, 1152, 632, 3)], -.12, .08, .012, shelf)
    flat("wall", [box(12, 44, 1176, 656, 3), box(24, 56, 1152, 632, 2)], .2, .7, .01, edge); flat("lip", [box(12, 44, 1176, 656, 3), box(14.5, 46.5, 1171, 651, 2)], .553, .01, .003, bright); flat("lip", [box(21.5, 53.5, 1157, 637, 2), box(24, 56, 1152, 632, 2)], .553, .01, .003, bright)
    for x in (120, 330, 540, 750, 960, 1090):
        for y, s in ((44, 1), (700, -1)): rod(.022, at(x, y - 3 * s, .57), at(x, y + 21 * s, .57), alu)
    for y in (130, 260, 390, 520, 620):
        for x, s in ((12, 1), (1188, -1)): rod(.022, at(x - 3 * s, y, .57), at(x + 21 * s, y, .57), alu)
    for x in (38, 1162):
        for y in (70, 674): pin(.115, .5, alu, at(x, y, -.08), .1); screw(x, y, .42, .06)
    # The column of sockets, each with its grey strip of tags behind.
    flat("strip", [box(58, 64, 40, 482, 3)], .03, .06, .01, clear); flat("lip", [box(58, 64, 40, 482, 3), box(59.5, 65.5, 37, 479, 2)], .063, .008, .002, bright)
    def socket(x, y, z):
        flat("nut", [[(X(x) + .125 * math.cos(TAU * i / 6), Y(y) + .125 * math.sin(TAU * i / 6)) for i in range(6)]], z + .02, .04, .008, steel); lathe("barrel", [(.098, z, 0), (.098, z + .13, 0), (.088, z + .14, 0), (.07, z + .14, 0), (.066, z + .05, 0)], steel, at(x, y), 64, lid=False); pin(.066, .06, slot, at(x, y, z), .05); pin(.016, .1, tin, at(x, y, z), .3)
    for n in range(16):
        y = socket_y(n); socket(78, y, .06); block((.36, .2, .12), at(121, y, 0), tag, .015)
        for k in range(5): pin(.014, .03, tin, at(107 + 7 * k, y - 5.5, .055), .3); pin(.014, .03, tin, at(107 + 7 * k, y + 5.5, .055), .3)
        rod(.012, at(88, y, .03), at(104, y, .06), tin)
    # The drum. Its vanes and what turns are drawn by the plugin.
    flat("floor", [hole(*DRUM, 214)], -.03, .05, .006, dark); flat("rim", [hole(*DRUM, 241), hole(*DRUM, 208)], .06, .16, .015, edge)
    for r in (241, 210): flat("lip", [hole(*DRUM, r), hole(*DRUM, r - 2)], .143, .008, .002, bright)
    for k in range(8): a = TAU * (k + .25) / 8; screw(DRUM[0] + 233 * math.sin(a), DRUM[1] - 233 * math.cos(a), .14, .026)
    # The pickup's amplifier, in a grey case with a silver cylinder on its end.
    s, c = math.sin(PEN), -math.cos(PEN); d = (DRUM[0] + 256 * s, DRUM[1] + 256 * c)
    block((.42, .62, .34), at(649, 497, .08), grey, .03); rod(.13, at(649, 528, .1), at(649, 551, .1), steel); rod(.07, at(d[0] - 8, d[1] - 6, .2), at(645, 475, .2), insul)
    for q in (635, 663): screw(q, 505, .245, .025)
    # The plates.
    for x, y, w, h in PLATES:
        flat("plate", [box(x, y, w, h, 3)], .05, .07, .012, alu)
        for u in (x + 10, x + w - 10):
            for v in (y + 10, y + h - 10): screw(u, v, .085)
    T = .085
    for x, y, l in LEVERS: flat("bezel", [box(x - 4, y - 10, l + 8, 20, 10), box(x, y - 6, l, 12, 6)], T + .012, .035, .008, steel); flat("dark", [box(x, y - 6, l, 12, 6)], T + .003, .006, .001, slot)
    for k in range(4): socket(728 + 38 * k, 516, T - .02)
    flat("frame", [box(930, 204, 200, 42, 4), box(933, 207, 194, 36, 2)], T + .012, .035, .008, steel); flat("dark", [box(933, 207, 194, 36, 2)], T + .003, .006, .001, slot)

def disc(name, colour, rings, rough):
    """Turned metal, the same all round: the plugin cuts vanes out of it, so that the light on them stands still."""
    reset(4.2, 4.2, 840, 128); m = material(name, colour, rough, 1, aniso=.7, rings=rings); lathe("disc", [(2.1, 0, 0), (2.1, .05, 0), (1.4, .0501, 0), (.7, .0502, 0), (.004, .0503, 0)], m, n=256); shoot(name, True)

def pen():
    """The gold nib that touches the shaft, and the pen that holds it, alone but for its shadow."""
    reset(5, 5, 1000, 160); floor(); ink = material("ink", (.02, .012, .01), .16, coat=1); gold = material("gold", (.92, .60, .20), .2, 1); slit = material("slit", (.03, .018, .006), .7)
    from mathutils import Matrix
    first = set(bpy.data.objects)                                                                    # built along x, then turned
    def bar(profile, mat): o = lathe("pen", profile, mat, (0, 0, 0), 96); o.rotation_euler = (0, TAU / 4, 0); return o
    bar([(.004, .74, 0), (.05, .75, 0), (.062, .80, 0), (.07, 1.0, 0), (.082, 1.35, 0), (.085, 1.36, 0)], ink); bar([(.093, 1.35, 0), (.097, 1.36, 0), (.097, 1.42, 0), (.093, 1.43, 0)], gold); bar([(.088, 1.43, 0), (.098, 1.6, 0), (.1, 2.2, 0), (.092, 2.5, 0), (.07, 2.54, 0)], ink)
    half = [(.27, .004), (.34, .02), (.45, .052), (.56, .085), (.64, .098), (.72, .09), (.80, .066)]; flat("nib", [half + [(x, -y) for x, y in reversed(half)], [(.57 + a, b) for a, b in circle(.018, 24)]], .07, .02, .006, gold); block((.27, .006, .006), (.42, 0, .082), slit, .001)
    turn = Matrix.Rotation(-(PEN - TAU / 4), 4, "Z") @ Matrix.Translation((0, 0, .32))
    C.view_layer.update()
    for o in set(bpy.data.objects) - first: o.matrix_world = turn @ o.matrix_world
    shoot("pen", True)

def lever():
    reset(.6, .6, 192, 160); floor(); ink = material("ink", (.006, .006, .006), .34, coat=.35); steel = material("steel", (.62, .63, .64), .2, 1)
    lathe("stem", [(.035, 0, 0), (.035, .12, 0)], steel, n=48); lathe("ball", [(.05, .1, 0), (.09, .12, 0), (.118, .16, 0), (.125, .2, 0), (.118, .245, 0), (.095, .285, 0), (.06, .31, 0), (.03, .318, 0), (.004, .32, 0)], ink); shoot("lever", True)

def plug():
    reset(.5, .5, 160, 160); floor(); ink = material("ink", (.016, .015, .015), .3, coat=.6); steel = material("steel", (.62, .63, .64), .2, 1)
    lathe("cap", [(.13, 0, 0), (.13, .2, .012), (.122, .225, .012), (.095, .23, 0), (.09, .222, 0), (.05, .222, 0), (.045, .26, 0), (.028, .262, 0), (.026, .24, 0), (.004, .24, 0)], ink, flutes=20); shoot("plug", True)

if __name__ == "__main__":
    scene(24 if "quick" in only else 160); shoot("window", True); disc("alu", (.56, .57, .575), .07, .42); disc("brass", (.66, .43, .17), .08, .36); pen(); lever(); plug()
