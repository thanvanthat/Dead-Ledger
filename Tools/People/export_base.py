"""Step 1 of the people pipeline: writes the base face and bodies out as plain arrays for build_people.py.

  UnrealEditor-Cmd DeadLedger.uproject -run=pythonscript -script="<project>/Tools/People/export_base.py <work folder>"
      -EnablePlugins=MetaHumanCharacter,GeometryScripting -unattended -nullrhi
"""
import json, sys
import unreal

OUT = sys.argv[1]
GA = unreal.GeometryScript_AssetUtils
GQ = unreal.GeometryScript_MeshQueries
GL = unreal.GeometryScript_List
LODS = unreal.GeometryScriptLODType


def grab(path, lod):
    m = unreal.DynamicMesh()
    r = unreal.GeometryScriptMeshReadLOD()
    r.lod_type, r.lod_index = LODS.SOURCE_MODEL if lod == 0 else LODS.RENDER_DATA, lod
    GA.copy_mesh_from_skeletal_mesh(unreal.load_asset(path), m, unreal.GeometryScriptCopyMeshFromAssetOptions(), r)
    return m


def pick(result, kind):
    return next(x for x in result if isinstance(x, kind)) if isinstance(result, tuple) else result


def dump(m, name, bones=None, uv=False):
    plist = pick(GQ.get_all_vertex_positions(m, False), unreal.GeometryScriptVectorList)
    pos = [v.to_tuple() for v in GL.convert_vector_list_to_array(plist)]
    tlist = pick(GQ.get_all_triangle_indices(m, False), unreal.GeometryScriptTriangleList)
    tri = [t.to_tuple() for t in GL.convert_triangle_list_to_array(tlist)]
    ids = pick(unreal.GeometryScript_Materials.get_all_triangle_material_i_ds(m), unreal.GeometryScriptIndexList)
    mat = list(GL.convert_index_list_to_array(ids))
    uvs = []
    if uv:
        for t in range(len(tri)):
            r = [x for x in GQ.get_triangle_u_vs(m, 0, t) if isinstance(x, unreal.Vector2D)]
            uvs.append([v.to_tuple() for v in r])
    json.dump({"v": pos, "t": tri, "m": mat, "uv": uvs, "bones": bones or {}}, open(f"{OUT}/{name}.json", "w"))
    unreal.log(f"[people] {name}: {len(pos)} verts {len(tri)} tris, materials {sorted(set(mat))}")


def bones(path, names):
    mod = unreal.SkeletonModifier()
    mod.set_skeletal_mesh(unreal.load_asset(path))
    out = {}
    for n in names:
        t = mod.get_bone_transform(n, True)
        out[n] = [t.translation.to_tuple(), [v.to_tuple() for v in (t.rotation.get_axis_x(), t.rotation.get_axis_y(), t.rotation.get_axis_z())]]
    return out


FACE = "/MetaHumanCharacter/Face/SKM_Face"
dump(grab(FACE, 1), "face", bones(FACE, ["head", "neck_01", "FACIAL_L_Eye"]), uv=True)
NAMES = ["head", "neck_01", "spine_05", "spine_03", "pelvis", "hand_l", "lowerarm_l", "upperarm_l", "thigh_l", "calf_l", "foot_l", "ball_l", "hand_r"]
for who in ("Manny", "Quinn"):
    path = f"/Game/Characters/Mannequins/Meshes/SKM_{who}_Simple"
    m = grab(path, 1)
    dump(m, who.lower() + "_raw", bones(path, NAMES))
    # One closed, smooth skin: no robot panels.
    o = unreal.GeometryScriptSolidifyOptions()
    o.grid_parameters.size_method = unreal.GeometryScriptGridSizingMethod.GRID_CELL_SIZE
    o.grid_parameters.grid_cell_size = 1.1
    unreal.GeometryScript_MeshVoxelProcessing.apply_mesh_solidify(m, o)
    s = unreal.GeometryScriptIterativeMeshSmoothingOptions()
    s.num_iterations, s.alpha = 6, 0.3
    unreal.GeometryScript_MeshDeformers.apply_iterative_smoothing_to_mesh(m, unreal.GeometryScriptMeshSelection(), s)
    unreal.GeometryScript_MeshSimplification.apply_simplify_to_triangle_count(m, 16000, unreal.GeometryScriptSimplifyMeshOptions())
    unreal.GeometryScript_MeshRepair.compact_mesh(m)
    dump(m, who.lower(), bones(path, NAMES))
