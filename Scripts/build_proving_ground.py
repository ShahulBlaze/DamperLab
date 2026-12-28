# Mechanica: Damper Lab — builds the proving-ground test track.
# Run in the editor console:  py "<project>/Scripts/build_proving_ground.py"
#
# Layout (the car drives along +X, lane 8 m wide):
#   1  Calibration   flat strip                      x   0 ..  30 m
#   2  Washboard     33 ripples, 4 cm high, 1.2 m   x  30 ..  70 m
#   3  Speed bumps   6 full-width bumps, 9 cm        x  75 .. 110 m
#   4  Twist bumps   alternating left/right bumps    x 115 .. 150 m
#   5  Jump          12 deg kicker ramp + landing    x 160 ..   on
#   6  Settle lane   parallel lane at y = +20 m, one 12 cm bump at x = 20 m, then 100 m flat
import unreal

MAP_PATH = "/Game/DamperLab/Maps/Lvl_ProvingGround"
MAT_DIR = "/Game/DamperLab/Materials"
TAG = "ProvingGround"


def _mi(name, colour):
    """Material instance of the engine basic-shape material with a solid colour."""
    path = f"{MAT_DIR}/{name}"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        mi = unreal.EditorAssetLibrary.load_asset(path)
    else:
        tools = unreal.AssetToolsHelpers.get_asset_tools()
        mi = tools.create_asset(name, MAT_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        parent = unreal.load_asset("/Engine/BasicShapes/BasicShapeMaterial")
        unreal.MaterialEditingLibrary.set_material_instance_parent(mi, parent)
    unreal.MaterialEditingLibrary.set_material_instance_vector_parameter_value(mi, "Color", unreal.LinearColor(*colour, 1.0))
    unreal.EditorAssetLibrary.save_loaded_asset(mi)
    return mi


def main():
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)

    # fresh, non-partitioned level
    if unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH):
        levels.load_level(MAP_PATH)
        for a in actors.get_all_level_actors():
            if a.actor_has_tag(TAG):
                actors.destroy_actor(a)
    else:
        try:
            levels.new_level(MAP_PATH, False)
        except TypeError:
            levels.new_level(MAP_PATH)

    cube = unreal.load_asset("/Engine/BasicShapes/Cube")
    cyl = unreal.load_asset("/Engine/BasicShapes/Cylinder")

    m_ground = _mi("MI_PG_Ground", (0.16, 0.17, 0.18))
    m_lane = _mi("MI_PG_Lane", (0.09, 0.095, 0.1))
    m_line = _mi("MI_PG_Line", (0.9, 0.9, 0.85))
    m_ripple = _mi("MI_PG_Ripple", (0.85, 0.62, 0.05))
    m_bump = _mi("MI_PG_Bump", (0.85, 0.25, 0.04))
    m_ramp = _mi("MI_PG_Ramp", (0.45, 0.45, 0.47))

    def block(label, folder, mesh, mat, loc, scale, rot=None, collide=True):
        a = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*loc), rot or unreal.Rotator(0, 0, 0))
        smc = a.static_mesh_component
        smc.set_static_mesh(mesh)
        smc.set_material(0, mat)
        a.set_actor_scale3d(unreal.Vector(*scale))
        if not collide:
            smc.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        a.set_actor_label(label)
        a.set_folder_path(folder)
        a.tags = [TAG]
        return a

    def sign(text, x):
        t = actors.spawn_actor_from_class(unreal.TextRenderActor, unreal.Vector(x, -620, 260), unreal.Rotator(roll=0, pitch=0, yaw=180))
        tr = t.text_render
        tr.set_text(text)
        tr.set_editor_property("world_size", 90.0)
        tr.set_editor_property("horizontal_alignment", unreal.HorizTextAligment.EHTA_CENTER)
        tr.set_editor_property("text_render_color", unreal.Color(255, 200, 60, 255))
        t.set_actor_label("Sign_" + text.split()[0])
        t.set_folder_path("ProvingGround/Signs")
        t.tags = [TAG]
        block("SignPost_" + text.split()[0], "ProvingGround/Signs", cube, m_line, (x, -620, 120), (0.08, 0.08, 2.4))

    # ground (top surface at z = 0) and the darker test lane
    # ground runs from x = -45 m to +310 m so there is room to stop after the jump
    gx0, gx1, gy = -4500.0, 31000.0, 3500.0
    block("Ground", "ProvingGround", cube, m_ground, ((gx0 + gx1) / 2, 0, -50), ((gx1 - gx0) / 100, gy * 2 / 100, 1))
    # low perimeter wall so the car cannot fall off the world
    wall_h, wall_t = 150.0, 100.0
    block("Wall_Start", "ProvingGround/Walls", cube, m_bump, (gx0, 0, wall_h / 2), (wall_t / 100, gy * 2 / 100, wall_h / 100))
    block("Wall_End", "ProvingGround/Walls", cube, m_bump, (gx1, 0, wall_h / 2), (wall_t / 100, gy * 2 / 100, wall_h / 100))
    for side, y in (("L", -gy), ("R", gy)):
        block(f"Wall_{side}", "ProvingGround/Walls", cube, m_bump, ((gx0 + gx1) / 2, y, wall_h / 2), ((gx1 - gx0) / 100, wall_t / 100, wall_h / 100))
    block("Lane", "ProvingGround", cube, m_lane, (8000, 0, -49.5), (220, 8, 1), collide=False)
    for y in (-410, 410):
        block(f"LaneLine_{'L' if y < 0 else 'R'}", "ProvingGround", cube, m_line, (8000, y, 0.6), (220, 0.15, 0.01), collide=False)

    # 1 calibration: nothing to build, just the sign
    sign("1  CALIBRATION", 0)

    # 2 washboard: half-buried cylinders across the lane, 4 cm proud, 1.2 m apart
    sign("2  WASHBOARD", 3000)
    across = unreal.Rotator(roll=90, pitch=0, yaw=0)      # cylinder axis Z -> Y
    d = 30.0
    for i in range(33):
        x = 3200 + i * 120
        block(f"Ripple_{i:02d}", "ProvingGround/Washboard", cyl, m_ripple, (x, 0, 4 - d / 2), (d / 100, d / 100, 8), across)

    # 3 speed bumps: full width, 9 cm high, 6 m apart
    sign("3  SPEED BUMPS", 7500)
    d = 60.0
    for i in range(6):
        block(f"SpeedBump_{i}", "ProvingGround/SpeedBumps", cyl, m_bump, (7800 + i * 600, 0, 9 - d / 2), (d / 100, d / 100, 8), across)

    # 4 twist: one-sided bumps, left then right, to roll the chassis
    sign("4  TWIST BUMPS", 11500)
    for i in range(8):
        y = -200 if i % 2 == 0 else 200
        block(f"TwistBump_{i}", "ProvingGround/Twist", cyl, m_bump, (11800 + i * 400, y, 9 - d / 2), (d / 100, d / 100, 3.6), across)

    # 5 jump: 12 degree kicker, 8 m long, landing on the flat
    sign("5  JUMP", 16000)
    import math
    ang = 12.0
    length, thick = 800.0, 50.0
    cx = 16300 + length / 2 * math.cos(math.radians(ang))
    cz = length / 2 * math.sin(math.radians(ang)) - thick / 2 * math.cos(math.radians(ang))
    block("Ramp", "ProvingGround/Jump", cube, m_ramp, (cx, 0, cz), (length / 100, 8, thick / 100), unreal.Rotator(roll=0, pitch=ang, yaw=0))

    # 6 settle-test lane: a parallel lane 20 m to the right with ONE bump and a long flat run-out,
    #   so the test runner can measure how quickly the bounce dies away (decay / settling time)
    ly = 2000.0
    block("SettleLane", "ProvingGround/Settle", cube, m_lane, (3000, ly, -49.5), (140, 8, 1), collide=False)
    for y in (ly - 410, ly + 410):
        block(f"SettleLine_{int(y)}", "ProvingGround/Settle", cube, m_line, (3000, y, 0.6), (140, 0.15, 0.01), collide=False)
    d = 70.0
    block("SettleBump", "ProvingGround/Settle", cyl, m_bump, (2000, ly, 12 - d / 2), (d / 100, d / 100, 8), across)
    t = actors.spawn_actor_from_class(unreal.TextRenderActor, unreal.Vector(1500, ly - 620, 260), unreal.Rotator(roll=0, pitch=0, yaw=180))
    t.text_render.set_text("6  SETTLE TEST")
    t.text_render.set_editor_property("world_size", 90.0)
    t.text_render.set_editor_property("horizontal_alignment", unreal.HorizTextAligment.EHTA_CENTER)
    t.set_actor_label("Sign_6")
    t.set_folder_path("ProvingGround/Signs")
    t.tags = [TAG]

    # lighting
    sun = actors.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 1000), unreal.Rotator(roll=0, pitch=-40, yaw=-35))
    sun.light_component.set_editor_property("atmosphere_sun_light", True)
    sun.light_component.set_intensity(8.0)
    sky = actors.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 900), unreal.Rotator(0, 0, 0))
    sky.light_component.set_editor_property("real_time_capture", True)
    atmo = actors.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
    fog = actors.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
    for a, n in ((sun, "Sun"), (sky, "SkyLight"), (atmo, "SkyAtmosphere"), (fog, "HeightFog")):
        a.set_actor_label(n)
        a.set_folder_path("Lighting")
        a.tags = [TAG]

    start = actors.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(-1800, 0, 120), unreal.Rotator(0, 0, 0))
    start.set_actor_label("PlayerStart")
    start.tags = [TAG]

    levels.save_current_level()
    unreal.log_warning("PROVING GROUND BUILT")


main()
del main, _mi
