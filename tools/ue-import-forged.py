"""Import ONLY the new forged-v1 kit. Does not load/save or regenerate the map."""
import json
import os
import unreal

ROOT = '/Game/LightWarrior/ForgedV1'
SOURCE = os.path.abspath(os.path.join(unreal.Paths.project_dir(), '../assets/generated/forged-v1'))
assets = unreal.EditorAssetLibrary
tool = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.MaterialEditingLibrary
unreal.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX 0')


def import_file(filename, name, options=None):
    task = unreal.AssetImportTask()
    task.filename = filename
    task.destination_path = ROOT
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    task.replace_existing_settings = True
    task.save = True
    if options: task.options = options
    tool.import_asset_tasks([task])
    obj = assets.load_asset(ROOT + '/' + name)
    if not obj: raise RuntimeError('Missing imported asset: ' + name)
    return obj


records = json.load(open(os.path.join(SOURCE, 'asset_metadata.json'), encoding='utf-8'))['assets']
for record in records:
    name = record['name']
    folder = os.path.join(SOURCE, name)
    options = unreal.FbxImportUI()
    options.import_mesh = True
    options.import_as_skeletal = False
    options.import_materials = False
    options.import_textures = False
    options.automated_import_should_detect_type = False
    options.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    options.static_mesh_import_data.combine_meshes = True
    options.static_mesh_import_data.auto_generate_collision = False
    options.static_mesh_import_data.generate_lightmap_u_vs = False
    options.static_mesh_import_data.convert_scene = True
    options.static_mesh_import_data.convert_scene_unit = True
    options.static_mesh_import_data.normal_import_method = unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS
    # The legacy FBX factory reimports existing meshes before consuming the task's
    # new ImportUI. Update the owned asset's persisted settings explicitly too.
    if assets.does_asset_exist(ROOT + '/' + name):
        previous = assets.load_asset(ROOT + '/' + name).get_editor_property('asset_import_data')
        previous.set_editor_property('convert_scene', True)
        previous.set_editor_property('convert_scene_unit', True)
        previous.set_editor_property('normal_import_method', unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS)
    mesh = import_file(os.path.join(folder, name + '.fbx'), name, options)
    actual = mesh.get_bounds().box_extent * 2
    expected = sorted(v * 100 for v in record['dimensions_m'])
    if any(abs(a-b) > max(1, b*.03) for a,b in zip(sorted((actual.x, actual.y, actual.z)), expected)):
        raise RuntimeError(f'Bad FBX units: {name} actual={actual} expected_cm={expected}')
    textures = {}
    for kind in ('BaseColor', 'Roughness', 'Normal', 'Metallic'):
        tex = import_file(os.path.join(folder, name + '_' + kind + '.png'), 'T_' + name.removeprefix('SM_') + '_' + kind)
        tex.set_editor_property('srgb', kind == 'BaseColor')
        if kind == 'Normal':
            tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_NORMALMAP)
            tex.set_editor_property('flip_green_channel', True)
        elif kind != 'BaseColor':
            tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_MASKS)
        if not assets.save_loaded_asset(tex, only_if_is_dirty=False): raise RuntimeError('Texture save failed')
        textures[kind] = tex
    mat_name = 'M_' + name.removeprefix('SM_')
    mat = assets.load_asset(ROOT + '/' + mat_name) if assets.does_asset_exist(ROOT + '/' + mat_name) else tool.create_asset(mat_name, ROOT, unreal.Material, unreal.MaterialFactoryNew())
    # Assets referenced by native CDOs can have rooted expressions in UE 5.8.
    # Update owned nodes in place; deleting their graph asserts !IsRooted().
    expressions = list(lib.get_material_expressions(mat))
    props = {'BaseColor': unreal.MaterialProperty.MP_BASE_COLOR, 'Roughness': unreal.MaterialProperty.MP_ROUGHNESS, 'Metallic': unreal.MaterialProperty.MP_METALLIC, 'Normal': unreal.MaterialProperty.MP_NORMAL}
    for index, (kind, texture) in enumerate(textures.items()):
        node = next((e for e in expressions if isinstance(e, unreal.MaterialExpressionTextureSample) and e.texture and e.texture.get_name().endswith('_' + kind)), None)
        if not node: node = lib.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -450, index * 220)
        node.texture = texture
        node.sampler_type = unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL if kind == 'Normal' else unreal.MaterialSamplerType.SAMPLERTYPE_COLOR if kind == 'BaseColor' else unreal.MaterialSamplerType.SAMPLERTYPE_MASKS
        if not lib.connect_material_property(node, 'RGB' if kind in ('BaseColor', 'Normal') else 'R', props[kind]):
            raise RuntimeError('Material connection failed: ' + kind)
        if kind == 'BaseColor' and name.endswith('Crystal'):
            # State tint is a small luminous accent, not a screen-filling white blob.
            tint = next((e for e in expressions if isinstance(e, unreal.MaterialExpressionVectorParameter) and str(e.get_editor_property('parameter_name')) == 'StateColor'), None)
            if not tint: tint = lib.create_material_expression(mat, unreal.MaterialExpressionVectorParameter)
            tint.set_editor_property('parameter_name', 'StateColor')
            tint.set_editor_property('default_value', unreal.LinearColor(.12, .50, .65, 1))
            glow = next((e for e in expressions if isinstance(e, unreal.MaterialExpressionMultiply)), None)
            if not glow: glow = lib.create_material_expression(mat, unreal.MaterialExpressionMultiply)
            glow.set_editor_property('const_b', 1.3)
            if not lib.connect_material_expressions(tint, '', glow, 'A'): raise RuntimeError('Crystal glow connection failed')
            if not lib.connect_material_property(glow, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR): raise RuntimeError('Crystal emissive failed')
    lib.recompile_material(mat)
    mesh.set_material(0, mat)
    for obj in (mat, mesh):
        if not assets.save_loaded_asset(obj, only_if_is_dirty=False): raise RuntimeError('Asset save failed')
    unreal.log(f'LW_FORGED_IMPORTED name={name} bounds_cm={actual} textures=4 material={mat.get_path_name()}')
unreal.log('LW_FORGED_IMPORT_DONE assets=4 maps=16 map_untouched=true')
