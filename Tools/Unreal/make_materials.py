"""Imports the textures, Blender models, voices and recorded sounds in SourceArt, and builds the City materials in /Game/City.

Prepare.bat runs this once. To run it by hand, use Tools > Execute Python Script in the editor.
Anything that fails to import is skipped: the game falls back to plain colours, simple shapes, made-up sounds or silence.
"""
import os
import unreal

FOLDER = "/Game/City"
SOURCE = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "SourceArt", "Textures")
TILE_CM = 800.0     # one repeat of the concrete covers 8 metres
BRIGHTEN = 1.7      # the textures are mid grey, so this keeps the tint close to its real value

lib = unreal.MaterialEditingLibrary
assets = unreal.EditorAssetLibrary


def import_texture(name):
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", os.path.join(SOURCE, name + ".png"))
    task.set_editor_property("destination_path", FOLDER)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", True)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    texture = assets.load_asset(FOLDER + "/" + name)
    if not texture:
        raise RuntimeError("Could not import " + name)
    return texture


def link(source, target, pin, output=""):
    if not lib.connect_material_expressions(source, output, target, pin):
        raise RuntimeError("Could not connect {} to {}.{}".format(source.get_name(), target.get_name(), pin))


def build(name, texture, roughness, metallic, world_aligned, floor=None):
    path = FOLDER + "/" + name
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())

    def node(kind, x, y):
        return lib.create_material_expression(material, kind, x, y)

    def sample(x, y, image=texture):
        result = node(unreal.MaterialExpressionTextureSample, x, y)
        result.set_editor_property("texture", image)
        return result

    def mask(source, channels, x, y):
        result = node(unreal.MaterialExpressionComponentMask, x, y)
        for channel in "rgba":
            result.set_editor_property(channel, channel in channels)
        link(source, result, "")
        return result

    if world_aligned:
        # Projects the texture from three sides, so blocks of any size line up without stretching.
        position = node(unreal.MaterialExpressionWorldPosition, -1700, 0)
        scale = node(unreal.MaterialExpressionConstant, -1700, 160)
        scale.set_editor_property("r", 1.0 / TILE_CM)
        scaled = node(unreal.MaterialExpressionMultiply, -1500, 0)
        link(position, scaled, "A")
        link(scale, scaled, "B")
        normal = node(unreal.MaterialExpressionVertexNormalWS, -1500, 700)
        facing = node(unreal.MaterialExpressionAbs, -1300, 700)
        link(normal, facing, "")

        top = sample(-900, -300, floor or texture)
        link(mask(scaled, "rg", -1200, -300), top, "UVs")
        height = mask(scaled, "b", -1300, 200)
        sides = []
        for channel, y in (("r", 0), ("g", 300)):
            uv = node(unreal.MaterialExpressionAppendVector, -1050, y)
            link(mask(scaled, channel, -1300, y), uv, "A")
            link(height, uv, "B")
            side = sample(-900, y)
            link(uv, side, "UVs")
            sides.append(side)
        walls = node(unreal.MaterialExpressionLinearInterpolate, -550, 150)
        link(sides[0], walls, "A")      # faces that look along Y
        link(sides[1], walls, "B")      # faces that look along X
        link(mask(facing, "r", -1100, 650), walls, "Alpha")
        grey = node(unreal.MaterialExpressionLinearInterpolate, -350, 0)
        link(walls, grey, "A")
        link(top, grey, "B")
        link(mask(facing, "b", -1100, 800), grey, "Alpha")
    else:
        grey = sample(-600, 0)

    tint = node(unreal.MaterialExpressionVectorParameter, -600, -250)
    tint.set_editor_property("parameter_name", "Color")
    tint.set_editor_property("default_value", unreal.LinearColor(0.15, 0.15, 0.16, 1.0))
    bright = node(unreal.MaterialExpressionConstant, -600, 250)
    bright.set_editor_property("r", BRIGHTEN)
    lifted = node(unreal.MaterialExpressionMultiply, -200, 100)
    link(grey, lifted, "A")
    link(bright, lifted, "B")
    colour = node(unreal.MaterialExpressionMultiply, -50, 0)
    link(lifted, colour, "A")
    link(tint, colour, "B")
    lib.connect_material_property(colour, "", unreal.MaterialProperty.MP_BASE_COLOR)

    for value, prop, y in ((roughness, unreal.MaterialProperty.MP_ROUGHNESS, 350), (metallic, unreal.MaterialProperty.MP_METALLIC, 450)):
        constant = node(unreal.MaterialExpressionConstant, -200, y)
        constant.set_editor_property("r", value)
        lib.connect_material_property(constant, "", prop)

    lib.recompile_material(material)
    assets.save_asset(path)
    unreal.log("Built " + path)


ART = os.path.dirname(SOURCE)


def import_file(path, name, options=None):
    task = unreal.AssetImportTask()
    for key, value in dict(filename=path, destination_path=FOLDER, destination_name=name, automated=True, replace_existing=True, save=True).items():
        task.set_editor_property(key, value)
    if options:
        task.set_editor_property("options", options)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    if not assets.does_asset_exist(FOLDER + "/" + name):
        raise RuntimeError("Could not import " + path)


def model_options():
    ui = unreal.FbxImportUI()
    for key, value in dict(import_mesh=True, import_as_skeletal=False, import_animations=False, import_materials=False, import_textures=False,
                           automated_import_should_detect_type=False, mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH).items():
        ui.set_editor_property(key, value)
    data = ui.get_editor_property("static_mesh_import_data")
    for key, value in dict(combine_meshes=True, auto_generate_collision=False, normal_import_method=unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS).items():
        data.set_editor_property(key, value)
    return ui


def import_folder(folder, ending, prefix, options=None):
    path = os.path.join(ART, folder)
    names = sorted(n for n in os.listdir(path) if n.endswith(ending)) if os.path.isdir(path) else []
    done = 0
    for name in names:
        try:
            import_file(os.path.join(path, name), prefix + os.path.splitext(name)[0], options() if options else None)
            done += 1
        except Exception as problem:
            unreal.log_warning(str(problem))
    unreal.log("{}: imported {} of {}".format(folder, done, len(names)))


concrete = import_texture("T_Concrete")
build("M_Concrete", concrete, 0.88, 0.0, True)
# The other acts change the walls. Floors stay concrete.
for look in ("Panel", "Plate", "Growth"):
    build("M_" + look, import_texture("T_" + look), 0.8, 0.0, True, concrete)
build("M_Metal", import_texture("T_Metal"), 0.48, 0.25, False)
build("M_Cloth", import_texture("T_Cloth"), 0.95, 0.0, False)
# The older FBX importer follows the options above exactly.
unreal.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX 0")
import_folder("Models", ".fbx", "", model_options)
import_folder("Voices", ".wav", "V_")
import_folder("Sounds", ".wav", "S_")
import_folder("Music", ".wav", "T_")
# Prepare.bat looks for this file, so it runs again when the number changes.
with open(os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()), "City", "made-3.txt"), "w") as mark:
    mark.write("Made by Tools/Unreal/make_materials.py")
