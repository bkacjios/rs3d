# blender -b -P to_fbx.py -- GLB_DIR FBX_DIR    every .glb -> .fbx with its textures embedded
import bpy, sys, pathlib, re, tempfile
work = tempfile.mkdtemp()
a = sys.argv[sys.argv.index('--') + 1:]; src, dst = map(pathlib.Path, a)
def keep_lengths(rig):
    """.fbx has no bone lengths: importers take the mean distance to the children, else the parent's length. A bone whose
    children stand on its own pivot would come out as a dot, so it gets one more child, NAME_end, that makes the mean right."""
    meshes = [o for o in bpy.data.objects if o.type == 'MESH']
    size = max((max(o.dimensions) for o in meshes), default=1) * 0.12
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode='EDIT')
    for b in list(rig.data.edit_bones):
        far = [(c.head - b.head).length for c in b.children]
        if b.parent and not far or far and sum(far) / len(far) > size / 4: continue
        way = (b.tail - b.head).normalized()
        e = rig.data.edit_bones.new(b.name + '_end'); e.parent = b; e.use_deform = False
        e.head = b.head + way * (size * (len(far) + 1) - sum(far)); e.tail = e.head + way * size; e.roll = b.roll
    bpy.ops.object.mode_set(mode='OBJECT')


n = 0
for f in sorted(src.rglob('*.glb')):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    try:
        bpy.context.scene.render.fps = 30
        bpy.ops.import_scene.gltf(filepath=str(f), disable_bone_shape=True)
        for o in bpy.data.objects:
            if o.type == 'ARMATURE': o.name = o.data.name = f.stem + '_rig'; keep_lengths(o)
        tmp = pathlib.Path(tempfile.mkdtemp(dir=work))
        for im in bpy.data.images:          # the exporter embeds files, so unpack them first
            if im.size[0]:
                p = tmp / (re.sub(r'[^\w.-]', '_', im.name.rsplit('.png')[0]) + '.png')
                p.write_bytes(im.packed_file.data); im.unpack(method='REMOVE'); im.filepath = str(p); im.source = 'FILE'; im.reload()
        for m in bpy.data.materials:        # and only follows a texture linked straight to the shader
            if not m.node_tree: continue
            t = next((x for x in m.node_tree.nodes if x.type == 'TEX_IMAGE'), None); b = next((x for x in m.node_tree.nodes if x.type == 'BSDF_PRINCIPLED'), None)
            if t and b:
                m.node_tree.links.new(t.outputs['Color'], b.inputs['Base Color'])
                if m.blend_method != 'OPAQUE': m.node_tree.links.new(t.outputs['Alpha'], b.inputs['Alpha'])
        o = dst / f.relative_to(src).with_suffix('.fbx'); o.parent.mkdir(parents=True, exist_ok=True)
        bpy.ops.export_scene.fbx(filepath=str(o), path_mode='COPY', embed_textures=True, add_leaf_bones=False, bake_anim=bool(bpy.data.actions), bake_anim_use_nla_strips=False, bake_anim_use_all_actions=True,
                                 bake_anim_simplify_factor=0, colors_type='SRGB')
        n += 1
    except Exception as e: print('FAILED', f, e)
print('DONE', n)
