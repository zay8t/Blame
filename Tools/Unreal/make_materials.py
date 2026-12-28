"""Imports the textures, Blender models, voices and recorded sounds in SourceArt, and builds the City materials in /Game/City.

Prepare.bat runs this once. To run it by hand, use Tools > Execute Python Script in the editor.
Anything that fails to import is skipped: the game falls back to plain colours, simple shapes, made-up sounds or silence.
"""
import os
import sys
import unreal

FOLDER = "/Game/City"
SOURCE = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "SourceArt", "Textures")
TILE_CM = 800.0     # one repeat of the concrete covers 8 metres
PLAIN = False       # set True for the simple materials only, if the detailed ones ever show as grey checkers
BRIGHTEN = 1.7      # the textures are mid grey, so this keeps the tint close to its real value

# Blender paints dirt and hollows on the points of each model. 0.8 is plain. Engine shapes have no paint and read as 1.
WORN = "return Painted.r > 0.995 ? 1.0 : Painted.r * 1.25;"

lib = unreal.MaterialEditingLibrary
assets = unreal.EditorAssetLibrary


def import_texture(name, path=None):
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", path or os.path.join(SOURCE, name + ".png"))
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


def batchable(material):
    """The City is drawn as thousands of copies at once, and a packaged game needs to be told so."""
    material.set_editor_property("used_with_instanced_static_meshes", True)


def build(name, texture, roughness, metallic, world_aligned, floor=None):
    path = FOLDER + "/" + name
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    batchable(material)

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
    worn = node(unreal.MaterialExpressionCustom, -400, 420)
    pin = unreal.CustomInput()
    pin.set_editor_property("input_name", "Painted")
    for key, value in dict(code=WORN, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT1, inputs=[pin]).items():
        worn.set_editor_property(key, value)
    link(node(unreal.MaterialExpressionVertexColor, -600, 420), worn, "Painted")
    shaded = node(unreal.MaterialExpressionMultiply, -120, 0)
    link(lifted, shaded, "A")
    link(worn, shaded, "B")
    colour = node(unreal.MaterialExpressionMultiply, -50, 0)
    link(shaded, colour, "A")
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

# ---------------------------------------------------------------- detailed materials
# Each one is tried first. If it cannot be made, the plain version above is used instead.

# Walks the view ray through the height map (parallax occlusion), and finds the puddles. Returns uv, brightness, water.
SURFACE = """
float3 U = P / 800.0; float3 A = abs(N); bool Flat = A.z > 0.5;
float3 TX = (!Flat && A.x > 0.5) ? float3(0, 1, 0) : float3(1, 0, 0); float3 BX = Flat ? float3(0, 1, 0) : float3(0, 0, 1);
float2 UV = Flat ? U.xy : (A.x > 0.5 ? U.yz : U.xz); float2 DX = ddx(UV), DY = ddy(UV); PLINTH
float3 E = float3(dot(V, TX), dot(V, BX), abs(dot(V, N)));
float Depth = (Flat ? 0.006 : 0.014) * smoothstep(0.04, 0.45, E.z) * (1.0 - smoothstep(1500.0, 2600.0, Dist));
float2 Step = -E.xy / max(E.z, 0.22) * Depth / 16.0; float Layer = 1.0, H = 0.0, Before = 0.0;
[loop] for (int i = 0; i < 17; i++)
{
	H = 1.3 * (Flat ? Floor.SampleGrad(FloorSampler, UV, DX, DY).r : Side.SampleGrad(SideSampler, UV, DX, DY).r);
	if (H >= Layer || Layer <= 0.0) break;
	Before = H; UV += Step; Layer -= 1.0 / 16.0;
}
float Over = H - Layer, Under = Before - Layer - 1.0 / 16.0; UV -= Step * saturate(Over / (Over - Under + 0.0001)) * (Layer < 1.0 ? 1.0 : 0.0);
float Grey = Flat ? Floor.SampleGrad(FloorSampler, UV, DX, DY).r : Side.SampleGrad(SideSampler, UV, DX, DY).r;
float2 UF = UV * 4.0; float Fine = Flat ? FloorScan.SampleGrad(FloorScanSampler, UF, DX * 4.0, DY * 4.0).r / max(0.04, FloorScan.SampleLevel(FloorScanSampler, UF, 12).r) : SideScan.SampleGrad(SideScanSampler, UF, DX * 4.0, DY * 4.0).r / max(0.04, SideScan.SampleLevel(SideScanSampler, UF, 12).r);
float Pool = 0.0;
if (N.z > 0.5 && abs(P.z) < 2.0)
{
	float Low = Floor.SampleGrad(FloorSampler, U.xy * 0.17 + 0.21, DX * 0.17, DY * 0.17).r * 0.7 + Floor.SampleGrad(FloorSampler, U.xy * 0.06, DX * 0.06, DY * 0.06).r * 0.5;
	Low = Low * 2.0 - 0.375;    // the concrete is drawn calmly, so its clouds are made stronger to shape the puddles
	Pool = smoothstep(1.0 - Wet, 1.06 - Wet, 1.32 - Low - Grey * 0.28);
}
return float4(UV, Grey * lerp(1.0, 0.4 + 0.6 * min(Fine, 2.0), 1.0 - smoothstep(1500.0, 2600.0, Dist)), Pool);
"""

# Bumps from the same height map, and rings on the water from footsteps, blasts and drips.
BUMPS = """
float2 UV = S.xy; float3 A = abs(N); bool Flat = A.z > 0.5; float2 DX = ddx(UV), DY = ddy(UV); float D = 1.5 / 1024.0;
float3 TX = (!Flat && A.x > 0.5) ? float3(0, 1, 0) : float3(1, 0, 0); float3 BX = Flat ? float3(0, 1, 0) : float3(0, 0, 1);
float C = Flat ? Floor.SampleGrad(FloorSampler, UV, DX, DY).r : Side.SampleGrad(SideSampler, UV, DX, DY).r;
float R = Flat ? Floor.SampleGrad(FloorSampler, UV + float2(D, 0), DX, DY).r : Side.SampleGrad(SideSampler, UV + float2(D, 0), DX, DY).r;
float T = Flat ? Floor.SampleGrad(FloorSampler, UV + float2(0, D), DX, DY).r : Side.SampleGrad(SideSampler, UV + float2(0, D), DX, DY).r;
float2 UF = UV * 4.0; DX *= 4.0; DY *= 4.0;
float C4 = Flat ? FloorScan.SampleGrad(FloorScanSampler, UF, DX, DY).r : SideScan.SampleGrad(SideScanSampler, UF, DX, DY).r;
float R4 = Flat ? FloorScan.SampleGrad(FloorScanSampler, UF + float2(D, 0), DX, DY).r : SideScan.SampleGrad(SideScanSampler, UF + float2(D, 0), DX, DY).r;
float T4 = Flat ? FloorScan.SampleGrad(FloorScanSampler, UF + float2(0, D), DX, DY).r : SideScan.SampleGrad(SideScanSampler, UF + float2(0, D), DX, DY).r;
float3 Stone = normalize(N - (TX * (R - C + (R4 - C4) * 0.5) + BX * (T - C + (T4 - C4) * 0.5)) * 2.6);
float2 Slope = float2(0, 0); float4 Drops[4] = { D0, D1, D2, D3 };
for (int i = 0; i < 4; i++)
{
	float2 O = P.xy - Drops[i].xy; float L = length(O), Age = Time - Drops[i].z, Front = L - Age * 170.0;
	if (Age > 0.0 && Age < 4.0) Slope += O / max(L, 1.0) * sin(Front * 0.2) * exp(-Front * Front / 900.0) * exp(-Age * 1.5) * Drops[i].w * 0.35;
}
float2 Cell = floor(P.xy / 260.0); float Seed = frac(sin(dot(Cell, float2(12.9898, 78.233))) * 43758.5453);
float Drip = frac(Time * 0.21 + Seed) * 4.76; float2 Q = P.xy - (Cell + 0.3 + 0.4 * float2(Seed, frac(Seed * 57.0))) * 260.0; float QL = length(Q), QF = QL - Drip * 60.0;
Slope += Q / max(QL, 1.0) * sin(QF * 0.5) * exp(-QF * QF / 90.0) * exp(-Drip * 1.6) * 0.25 * smoothstep(110.0, 70.0, QL);
return normalize(lerp(Stone, float3(-Slope, 1.0), S.w));
"""

# Tiny tilted metal flakes under the clear coat.
FLAKES = """
float2 G = UV * 420.0; float2 C = floor(G); float A = frac(sin(dot(C, float2(12.9898, 78.233))) * 43758.5453); float B = frac(A * 91.7); float K = frac(A * 353.3);
float On = step(0.72, K) * smoothstep(0.55, 0.3, length(frac(G) - 0.5)) * saturate(1.0 - max(length(ddx(G)), length(ddy(G))) * 0.5);
return normalize(float3((float2(A, B) - 0.5) * 0.9 * On, 1.0));
"""

SMOKE = """
float3 Q = P * 0.02 + float3(0.0, 0.0, -Time * 0.9); float Sum = 0.0, Size = 0.6;
for (int o = 0; o < 3; o++)
{
	float3 I = floor(Q), F = frac(Q); F = F * F * (3.0 - 2.0 * F); float N[8];
	for (int k = 0; k < 8; k++) { float3 C = I + float3(k & 1, (k >> 1) & 1, (k >> 2) & 1); N[k] = frac(sin(dot(C, float3(12.9898, 78.233, 37.719))) * 43758.5453); }
	Sum += Size * lerp(lerp(lerp(N[0], N[1], F.x), lerp(N[2], N[3], F.x), F.y), lerp(lerp(N[4], N[5], F.x), lerp(N[6], N[7], F.x), F.y), F.z);
	Q *= 2.1; Size *= 0.5;
}
return Density * smoothstep(0.35, 0.8, Sum);
"""

HAZE = """
float2 W = float2(sin(P.z * 0.16 - Time * 9.0 + 2.0 * sin(P.x * 0.07 + Time * 3.0)), cos((P.x + P.y) * 0.13 - Time * 8.0));
return 1.0 + 0.035 * Strength * smoothstep(0.15, 0.8, saturate(dot(N, V))) * (W.x + 0.6 * W.y);
"""


class Sheet:
    """A new material and short ways to add nodes to it."""

    def __init__(self, name, **settings):
        self.path = FOLDER + "/" + name
        if assets.does_asset_exist(self.path):
            assets.delete_asset(self.path)
        self.material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
        batchable(self.material)
        for key, value in settings.items():
            self.material.set_editor_property(key, value)
        self.row = 0

    def add(self, kind, **settings):
        self.row += 160
        node = lib.create_material_expression(self.material, kind, -1600 + (self.row // 1600) * 400, self.row % 1600)
        for key, value in settings.items():
            node.set_editor_property(key, value)
        return node

    def world(self):
        cut = self.add(unreal.MaterialExpressionTruncateLWC)
        link(self.add(unreal.MaterialExpressionWorldPosition), cut, "")
        return cut

    def scalar(self, name, value):
        return self.add(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=value)

    def four(self, name, value):
        """All four numbers of a vector parameter. Its main output leaves the last one out."""
        source, node = self.vector(name, value), self.add(unreal.MaterialExpressionAppendVector)
        link(source, node, "A")
        link(source, node, "B", "A")
        return node

    def vector(self, name, value):
        return self.add(unreal.MaterialExpressionVectorParameter, parameter_name=name, default_value=value)

    def worn(self):
        return self.code(WORN, 1, Painted=self.add(unreal.MaterialExpressionVertexColor))

    def number(self, value):
        return self.add(unreal.MaterialExpressionConstant, r=value)

    def picture(self, texture):
        return self.add(unreal.MaterialExpressionTextureObject, texture=texture)

    def code(self, text, size, **inputs):
        pins = []
        for name in inputs:
            pin = unreal.CustomInput()
            pin.set_editor_property("input_name", name)
            pins.append(pin)
        kind = [None, unreal.CustomMaterialOutputType.CMOT_FLOAT1, None, unreal.CustomMaterialOutputType.CMOT_FLOAT3, unreal.CustomMaterialOutputType.CMOT_FLOAT4][size]
        node = self.add(unreal.MaterialExpressionCustom, code=text, output_type=kind, inputs=pins)
        for name, source in inputs.items():
            link(source, node, name)
        return node

    def pick(self, source, channel):
        return_node = self.add(unreal.MaterialExpressionComponentMask, r=channel == "r", g=channel == "g", b=channel == "b", a=channel == "a")
        link(source, return_node, "")
        return return_node

    def times(self, a, b):
        node = self.add(unreal.MaterialExpressionMultiply)
        link(a, node, "A")
        link(b, node, "B")
        return node

    def mix(self, a, b, alpha):
        node = self.add(unreal.MaterialExpressionLinearInterpolate)
        link(self.number(a), node, "A")
        link(self.number(b), node, "B")
        link(alpha, node, "Alpha")
        return node

    def out(self, **pins):
        for name, node in pins.items():
            if not lib.connect_material_property(node, "", getattr(unreal.MaterialProperty, "MP_" + name)):
                raise RuntimeError("Could not connect " + name)

    def save(self):
        lib.recompile_material(self.material)
        assets.save_asset(self.path)
        unreal.log("Built " + self.path)


GREY = unreal.LinearColor(0.15, 0.15, 0.16, 1.0)


def stone(name, texture, floor, scan, floor_scan):
    m = Sheet(name, tangent_space_normal=False)
    world, normal, view, time = m.world(), m.add(unreal.MaterialExpressionVertexNormalWS), m.add(unreal.MaterialExpressionCameraVectorWS), m.add(unreal.MaterialExpressionTime)
    side, ground = m.picture(texture), m.picture(floor)
    scans = dict(SideScan=m.picture(scan or grain), FloorScan=m.picture(floor_scan or grain))
    # The Capitol's windows start two metres up, so its ground and low cover are plain. The picture is upside down here compared with the browser.
    plinth = "if (!Flat && P.z > 0.0 && P.z < 200.0) UV.y = (155.0 + P.z * 0.35) / 800.0;" if name == "M_Panel" else ""
    surface = m.code(SURFACE.replace("PLINTH", plinth), 4, P=world, N=normal, V=view, Dist=m.add(unreal.MaterialExpressionPixelDepth), Side=side, Floor=ground, Wet=m.scalar("Wet", 0.4), **scans)
    far = unreal.LinearColor(0.0, 0.0, -100.0, 0.0)
    bumps = m.code(BUMPS, 3, S=surface, P=world, N=normal, Side=side, Floor=ground, Time=time, D0=m.four("Drop0", far), D1=m.four("Drop1", far), D2=m.four("Drop2", far), D3=m.four("Drop3", far), **scans)
    water = m.pick(surface, "a")
    shade = m.times(m.times(m.pick(surface, "b"), m.number(BRIGHTEN * 1.15)), m.mix(1.0, 0.35, water))
    m.out(BASE_COLOR=m.times(m.times(shade, m.worn()), m.vector("Color", GREY)), ROUGHNESS=m.mix(0.86, 0.05, water), NORMAL=bumps)
    m.save()


def flake(name, texture):
    # Python cannot reach the two clear coat pins. Left alone they mean a full, smooth coat, which is what this needs.
    m = Sheet(name, shading_model=unreal.MaterialShadingModel.MSM_CLEAR_COAT)
    picture = m.add(unreal.MaterialExpressionTextureSample, texture=texture)
    colour = m.times(m.times(m.times(picture, m.number(BRIGHTEN)), m.worn()), m.vector("Color", GREY))
    flakes = m.code(FLAKES, 3, UV=m.add(unreal.MaterialExpressionTextureCoordinate))
    m.out(BASE_COLOR=colour, METALLIC=m.number(0.75), ROUGHNESS=m.number(0.4), NORMAL=flakes)
    m.save()


def leaf(name):
    m = Sheet(name, shading_model=unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE, two_sided=True)
    colour = m.vector("Color", GREY)
    m.out(BASE_COLOR=colour, ROUGHNESS=m.number(0.55), SUBSURFACE_COLOR=m.times(colour, m.number(3.5)))
    m.save()


def smoke(name):
    # A volume material: the shape it is on becomes a cloud in the volumetric fog, lit by lamps and the sky.
    m = Sheet(name, material_domain=unreal.MaterialDomain.MD_VOLUME, blend_mode=unreal.BlendMode.BLEND_ADDITIVE)
    m.out(BASE_COLOR=m.vector("Color", GREY), OPACITY=m.code(SMOKE, 1, P=m.world(), Time=m.add(unreal.MaterialExpressionTime), Density=m.scalar("Density", 0.03)))
    m.save()


def haze(name):
    m = Sheet(name, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, refraction_method=unreal.RefractionMode.RM_INDEX_OF_REFRACTION)
    bend = m.code(HAZE, 1, P=m.world(), N=m.add(unreal.MaterialExpressionVertexNormalWS), V=m.add(unreal.MaterialExpressionCameraVectorWS), Time=m.add(unreal.MaterialExpressionTime), Strength=m.scalar("Strength", 0.7))
    m.out(EMISSIVE_COLOR=m.number(0.0), OPACITY=m.number(0.0), REFRACTION=bend)
    m.save()


def light(name):
    m = Sheet(name, shading_model=unreal.MaterialShadingModel.MSM_UNLIT)
    m.out(EMISSIVE_COLOR=m.times(m.vector("Color", GREY), m.number(3.0)))
    m.save()


def size_of(name):
    """How long the compiled shader is. 0 means it did not compile, or this machine cannot say."""
    material = assets.load_asset(FOLDER + "/" + name)
    return lib.get_statistics(material).get_editor_property("num_pixel_shader_instructions") if material else 0


def attempt(name, make, plain=None):
    try:
        if PLAIN:
            raise RuntimeError("Plain materials were asked for")
        make()
        if CAN_MEASURE and size_of(name) == 0:
            raise RuntimeError("The shader did not compile")
    except Exception as problem:
        unreal.log_warning("{}: {}".format(name, problem))
        if assets.does_asset_exist(FOLDER + "/" + name):
            assets.delete_asset(FOLDER + "/" + name)
        if plain:
            plain()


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
    try:
        data.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)
    except Exception as problem:
        unreal.log_warning("Painted shades: {}".format(problem))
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
    return done


# These come first, so that a problem with a texture cannot leave the game without its models.
# The older FBX importer follows the options above exactly.
unreal.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX 0")
models = import_folder("Models", ".fbx", "", model_options)
import_folder("Voices", ".wav", "V_")
import_folder("Sounds", ".wav", "S_")
import_folder("Music", ".wav", "T_")

# Photoscans add the close-up detail. Without them the drawn textures do it.
scans = {}
try:
    sys.path.insert(0, os.path.join(os.path.dirname(ART), "Tools"))
    import get_scans
    for look, path in get_scans.fetch(unreal.log).items():
        scans[look] = import_texture("D_" + look, path)
except Exception as problem:
    unreal.log_warning("Scans: {}".format(problem))

concrete = import_texture("T_Concrete")
grain = import_texture("T_Grain")
metal = import_texture("T_Metal")
build("M_Metal", metal, 0.48, 0.25, False)
build("M_Cloth", import_texture("T_Cloth"), 0.95, 0.0, False)
try:
    CAN_MEASURE = size_of("M_Metal") > 0
except Exception:
    CAN_MEASURE = False
attempt("M_Concrete", lambda: stone("M_Concrete", concrete, concrete, scans.get("Concrete"), scans.get("Concrete")), lambda: build("M_Concrete", concrete, 0.88, 0.0, True))
# The other acts change the walls. Floors stay concrete.
for look in ("Panel", "Plate", "Growth"):
    wall = import_texture("T_" + look)
    attempt("M_" + look, lambda: stone("M_" + look, wall, concrete, scans.get(look), scans.get("Concrete")), lambda: build("M_" + look, wall, 0.8, 0.0, True, concrete))
# The game uses Metal, Cloth, or nothing in place of any of these that is missing.
attempt("M_Flake", lambda: flake("M_Flake", metal))
attempt("M_Leaf", lambda: leaf("M_Leaf"))
attempt("M_Smoke", lambda: smoke("M_Smoke"))
attempt("M_Haze", lambda: haze("M_Haze"))
attempt("M_Light", lambda: light("M_Light"))
# Prepare.bat looks for this file, so it runs again when the number changes, and also when nothing could be imported.
if models:
    with open(os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()), "City", "made-15.txt"), "w") as mark:
        mark.write("Made by Tools/Unreal/make_materials.py")
else:
    unreal.log_error("No model was imported, so this will be tried again at the next start")
