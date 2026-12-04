"""Turning build_people.py's mesh files into skinned outfits; shared by import_people.py and refit_bodies.py."""
import json
import unreal


def mesh_of(work, name, move=None):
    d = json.load(open(f"{work}/out_{name}.json"))
    if move:
        d["v"] = [[a + b for a, b in zip(p, q)] for p, q in zip(d["v"], move)]
    b = unreal.GeometryScriptSimpleMeshBuffers()
    b.vertices = [unreal.Vector(*x) for x in d["v"]]
    b.normals = [unreal.Vector(*x) for x in d["n"]]
    b.uv0 = [unreal.Vector2D(*x) for x in d["uv"]]
    b.triangles = [unreal.IntVector(*x) for x in d["t"]]
    dm = unreal.DynamicMesh()
    unreal.GeometryScript_MeshEdits.append_buffers_to_mesh(dm, b, 0)
    unreal.GeometryScript_Materials.enable_material_i_ds(dm)
    ids = unreal.GeometryScript_List.convert_array_to_index_list(d["m"], unreal.GeometryScriptIndexType.MATERIAL_ID)
    ids = ids[0] if isinstance(ids, tuple) else ids
    unreal.GeometryScript_Materials.set_all_triangle_material_i_ds(dm, ids)
    return dm


def bone_weights():
    return next(getattr(unreal, c) for c in dir(unreal) if c.startswith("GeometryScript_") and hasattr(getattr(unreal, c), "transfer_bone_weights_from_mesh"))


def smooth_armpits(BW, dm, work, name, rounds=24):
    """Neighbouring points of the coat can copy from the arm or from the ribs; blend them so the cloth doesn't tear."""
    d = json.load(open(f"{work}/out_Body_{name}.json"))
    near = lambda p: 13 < abs(p[0]) < 34 and 106 < p[2] < 154
    links = {}
    for tri, mat in zip(d["t"], d["m"]):
        if mat == 0:
            for i in tri:
                links.setdefault(i, set()).update(tri)
    zone = [i for i in links if near(d["v"][i])]
    prof = unreal.GeometryScriptBoneWeightProfile()
    read = lambda i: next(x for x in BW.get_vertex_bone_weights(dm, i, prof) if isinstance(x, (list, unreal.Array)))
    w = {}
    for i in set(zone).union(*(links[i] for i in zone)):
        w[i] = {b.bone_index: b.weight for b in read(i)}
    for _ in range(rounds):
        new = {}
        for i in zone:
            mix = {}
            for j in links[i]:
                for k, x in w[j].items():
                    mix[k] = mix.get(k, 0) + x / len(links[i])
            new[i] = mix
        w.update(new)
    for i in zone:
        top = sorted(w[i].items(), key=lambda p: -p[1])[:8]
        total = sum(x for _, x in top)
        out = []
        for k, x in top:
            bw = unreal.GeometryScriptBoneWeight()
            bw.bone_index, bw.weight = k, x / total
            out.append(bw)
        BW.set_vertex_bone_weights(dm, i, out, prof)
    return len(zone)


def fit(sk, work, name, source, mats=None):
    """Writes outfit `name` into skeletal mesh sk, skinned like the mannequin `source`. mats: new material slots, or
    None to keep the ones sk has. Returns True on success."""
    ed = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
    ed.remove_lods(sk, list(range(1, ed.get_lod_count(sk))))
    dm = mesh_of(work, "Body_" + name)
    old = unreal.DynamicMesh()
    src = unreal.load_asset(f"/Game/Characters/Mannequins/Meshes/{source}")
    unreal.GeometryScript_AssetUtils.copy_mesh_from_skeletal_mesh(src, old, unreal.GeometryScriptCopyMeshFromAssetOptions(), unreal.GeometryScriptMeshReadLOD())
    BW = bone_weights()
    BW.copy_bones_from_mesh(old, dm)
    BW.transfer_bone_weights_from_mesh(old, dm, unreal.GeometryScriptTransferBoneWeightsOptions())
    smooth_armpits(BW, dm, work, name)
    o = unreal.GeometryScriptCopyMeshToAssetOptions()
    o.enable_recompute_normals, o.enable_recompute_tangents = False, True
    if mats is not None:
        o.replace_materials, o.new_materials, o.new_material_slot_names = True, mats, [f"Slot{i}" for i in range(len(mats))]
    out = unreal.GeometryScript_AssetUtils.copy_mesh_to_skeletal_mesh(dm, sk, o, unreal.GeometryScriptMeshWriteLOD())
    ed.regenerate_lod(sk, 3, True, False)
    return unreal.GeometryScriptOutcomePins.SUCCESS in (out if isinstance(out, tuple) else (out,))
