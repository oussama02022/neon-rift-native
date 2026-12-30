"""Blender (4.x, headless) baker for the SAME model specs as bake.py.   blender -b -P tools/asset25d/bake_blender.py -- <model> [out_dir] [size]

STATUS: written for the CI job (.github/workflows/assets25d.yml); NOT yet run — Blender is not available in the authoring sandbox.
The numpy baker (bake.py) produced every asset shipped in this prototype.  Treat this file as the production path to be validated in CI.

Each part of models.py becomes a mesh (poly -> extruded + bevelled, dome -> UV sphere, cyl -> cylinder, ridge -> prism).  An orthographic camera looks
straight down (+x of the model = image right, +y = image down); Cycles renders DIFFUSE colour, NORMAL (object-space-ish, camera space == object space for a
top view) and EMIT passes to the same <name>_a / _n / _e PNGs the game loads.
"""
import math, os, sys
import bpy, bmesh
from mathutils import Vector
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import models as M

argv = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
name = argv[0]; out = argv[1] if len(argv) > 1 else 'lit25'; size = int(argv[2]) if len(argv) > 2 else 512
model = M.MODELS[name]

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene


def material(key):
    m = M.MATS[key]; mat = bpy.data.materials.new(key); mat.use_nodes = True
    b = mat.node_tree.nodes['Principled BSDF']
    b.inputs['Base Color'].default_value = (*m['rgb'], 1); b.inputs['Metallic'].default_value = m['metal']; b.inputs['Roughness'].default_value = 0.45
    if m.get('emit'):
        b.inputs['Emission Color'].default_value = (*m['emit'], 1); b.inputs['Emission Strength'].default_value = 2.0
    return mat


def add(p):
    t = p['t']; z0, z1 = p.get('z', (0.0, 0.3)); at = p.get('at', (0, 0)); rot = math.radians(p.get('rot', 0))
    objs = []
    for sgn in ((1, -1) if p.get('mirror_y') else (1,)):
        if t == 'poly':
            me = bpy.data.meshes.new('p'); bm = bmesh.new()
            vs = [bm.verts.new((x, sgn * y, z0)) for x, y in p['pts']]
            f = bm.faces.new(vs if sgn > 0 else vs[::-1]); r = bmesh.ops.extrude_face_region(bm, geom=[f])
            for v in [e for e in r['geom'] if isinstance(e, bmesh.types.BMVert)]: v.co.z = z1
            bmesh.ops.recalc_face_normals(bm, faces=bm.faces); bm.to_mesh(me); bm.free()
            ob = bpy.data.objects.new('p', me); scene.collection.objects.link(ob)
            bv = ob.modifiers.new('bevel', 'BEVEL'); bv.width = min(p.get('bevel', .04), (z1 - z0) * .9); bv.segments = 3
        elif t in ('dome', 'cyl'):
            rx, ry = p['r']
            if t == 'dome': bpy.ops.mesh.primitive_uv_sphere_add(radius=1, location=(at[0], sgn * at[1], z0)); ob = bpy.context.object; ob.scale = (rx, ry, z1 - z0)
            else: bpy.ops.mesh.primitive_cylinder_add(radius=1, depth=1, location=(at[0], sgn * at[1], (z0 + z1) / 2)); ob = bpy.context.object; ob.scale = (rx, ry, z1 - z0)
            ob.rotation_euler[2] = sgn * rot
        else:  # ridge: a triangular prism
            l, w = p['size']; me = bpy.data.meshes.new('r')
            me.from_pydata([(-l, -w, z0), (l, -w, z0), (l, w, z0), (-l, w, z0), (-l, 0, z1), (l, 0, z1)], [], [(0, 1, 2, 3), (0, 4, 5, 1), (3, 2, 5, 4), (0, 3, 4), (1, 5, 2)])
            ob = bpy.data.objects.new('r', me); scene.collection.objects.link(ob); ob.location = (at[0], sgn * at[1], 0); ob.rotation_euler[2] = rot
        ob.data.materials.append(material(p.get('mat', 'steel'))); objs.append(ob)
    return objs


for p in model['parts']: add(p)
cam = bpy.data.objects.new('cam', bpy.data.cameras.new('cam')); scene.collection.objects.link(cam); scene.camera = cam
cam.data.type = 'ORTHO'; cam.data.ortho_scale = 2.0; cam.location = (0, 0, 5); cam.rotation_euler = (math.pi, 0, 0)  # looking down, +x right, +y down
key = bpy.data.objects.new('key', bpy.data.lights.new('key', 'SUN')); scene.collection.objects.link(key)
key.data.energy = 3.0; key.rotation_euler = (math.radians(35), math.radians(-25), math.radians(-40))  # same key light as the game (upper left, high)
scene.render.engine = 'CYCLES'; scene.cycles.samples = 64; scene.cycles.device = 'CPU'
scene.render.resolution_x = scene.render.resolution_y = size; scene.render.film_transparent = True
vl = scene.view_layers[0]; vl.use_pass_diffuse_color = True; vl.use_pass_normal = True; vl.use_pass_emit = True
scene.use_nodes = True; nt = scene.node_tree; nt.nodes.clear()
rl = nt.nodes.new('CompositorNodeRLayers')
for pas, suffix in (('DiffCol', 'a'), ('Normal', 'n'), ('Emit', 'e')):
    fo = nt.nodes.new('CompositorNodeOutputFile'); fo.base_path = out; fo.file_slots[0].path = f'{name}_{suffix}_'; fo.format.file_format = 'PNG'; fo.format.color_mode = 'RGBA'
    nt.links.new(rl.outputs[pas if pas != 'DiffCol' else 'DiffCol'], fo.inputs[0])
bpy.ops.render.render(write_still=False)
print('baked', name, '->', out, '(rename <name>_<k>_0001.png to <name>_<k>.png; normals need remap n*0.5+0.5 and y flip — validate against bake.py)')
