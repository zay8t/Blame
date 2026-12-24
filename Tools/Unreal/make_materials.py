"""Imports SourceArt/Textures and builds the three City materials in /Game/City.

Prepare.bat runs this once. To run it by hand, use Tools > Execute Python Script in the editor.
If it fails, the game still runs, in flat colours.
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


def build(name, texture, roughness, metallic, world_aligned):
    path = FOLDER + "/" + name
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())

    def node(kind, x, y):
        return lib.create_material_expression(material, kind, x, y)

    def sample(x, y):
        result = node(unreal.MaterialExpressionTextureSample, x, y)
        result.set_editor_property("texture", texture)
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

        top = sample(-900, -300)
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


build("M_Concrete", import_texture("T_Concrete"), 0.88, 0.0, True)
build("M_Metal", import_texture("T_Metal"), 0.48, 0.25, False)
build("M_Cloth", import_texture("T_Cloth"), 0.95, 0.0, False)
