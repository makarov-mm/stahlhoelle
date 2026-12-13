"""Generate Bay 02 (Autopsy B-14) and Bay 03 (Observer) `.smdl` models in Blender 5.3+."""

from __future__ import annotations

import argparse
import math
import pathlib
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from smdl_baker import (
    add_box_beveled,
    add_ellipsoid_mesh,
    add_lathe,
    add_meta_capsule,
    add_meta_curve,
    add_meta_ellipsoid,
    export_smdl_object,
    fbm3_np,
    finalize_bmesh_to_object,
    mix_col,
    new_metaball,
    remesh_metaball,
    reset_scene,
    ridged3_np,
    smoothstep_np,
    sweep_tube,
)

# Material IDs for Autopsy Remains (B-14)
AM_SUIT = 0       # Torn olive-drab padded astro-recovery suit
AM_DARK_GEAR = 1  # Black pressure gloves, boots, hoses, belt & rubber seals
AM_METAL = 2      # Iron/gunmetal collar, buckles, knee plate & boot sole treads
AM_COPPER = 3     # Oxidized copper bio-harness latches & cuff rings
AM_HELMET = 4     # Scuffed ceramic-white recovery helmet shell
AM_VISOR = 5      # Cracked blood-smeared dark gold/obsidian helmet visor
AM_FLESH = 6      # Torn chestburster exit-wound viscera & severed muscle stumps
AM_BLOOD = 7      # Pooled viscous dark arterial blood on the autopsy slab
AM_BONE = 8       # Exploded outward-splayed ivory ribs & splintered femur shaft
AM_GLOW = 9       # Helmet distress beacon LED (Amber glow)


def build_autopsy_remains() -> bpy.types.Object:
    """Authored in `table = bay.at({0, 0, .22f})` coordinates; slab top is at y = 1.206."""
    reset_scene()
    mb, mb_obj = new_metaball("AutopsySuit", resolution=0.014)

    # Torn padded recovery suit torso (x: -0.68 .. +0.08, y ~ 1.38, z = -0.06)
    add_meta_ellipsoid(mb, (-0.34, 1.37, -0.06), (0.36, 0.165, 0.235), stiffness=2.0)
    add_meta_capsule(mb, (-0.68, 1.38, -0.06), (0.28, 1.34, -0.06), 0.145, stiffness=2.0)
    # Shoulder pads & pelvis of suit
    for s in (-1.0, 1.0):
        add_meta_ellipsoid(mb, (-0.56, 1.39, -0.06 + s * 0.24), (0.115, 0.105, 0.105), stiffness=2.0)
    add_meta_ellipsoid(mb, (0.22, 1.34, -0.05), (0.175, 0.135, 0.215), stiffness=2.0)
    # Negative carve: gaping violent chestburster exit cavity in the upper sternum!
    add_meta_ellipsoid(mb, (-0.33, 1.54, -0.06), (0.235, 0.115, 0.135), stiffness=2.4, negative=True)

    # Intact rear-side (left) arm lying on slab (z ~ -0.44)
    add_meta_curve(mb, [(-0.56, 1.37, -0.27), (-0.36, 1.32, -0.43), (-0.16, 1.29, -0.47), (0.16, 1.275, -0.47)], 0.074, 0.056, segs=8)
    # Torn viewer-side (right) upper-arm stump (x = -0.33, z = +0.35)
    add_meta_capsule(mb, (-0.54, 1.37, 0.18), (-0.33, 1.30, 0.35), 0.074, stiffness=2.0)
    # Detached viewer-side forearm lying near front edge (x: -0.03 .. +0.33, z: +0.44 .. +0.48)
    add_meta_capsule(mb, (-0.02, 1.285, 0.44), (0.33, 1.275, 0.48), 0.064, stiffness=2.0)

    # Intact rear-side (right) leg in quilted trousers (x: +0.28 -> +0.92, z = -0.21)
    add_meta_curve(mb, [(0.26, 1.34, -0.17), (0.62, 1.32, -0.21), (0.94, 1.295, -0.22)], 0.095, 0.078, segs=8)
    # Severed viewer-side (left) thigh stump (x: +0.26 -> +0.58, z = +0.11)
    add_meta_capsule(mb, (0.25, 1.34, 0.07), (0.58, 1.33, 0.115), 0.102, stiffness=2.0)
    # Detached lower calf lying in blood near front right (x: +0.80 -> +1.06, z = +0.37)
    add_meta_capsule(mb, (0.80, 1.295, 0.36), (1.06, 1.295, 0.39), 0.076, stiffness=2.0)

    def sculpt_suit(coords: np.ndarray, _norms: np.ndarray) -> np.ndarray:
        x, y, z = coords[:, 0], coords[:, 1], coords[:, 2]
        # Quilted pressure-suit cloth wrinkles & seam folds
        folds = 0.0055 * np.sin(x * 38.0 + np.sin(z * 19.0) * 2.2) + 0.0035 * (fbm3_np(x * 11.0, y * 11.0, z * 11.0, 3) - 0.5)
        return folds.astype(np.float32)

    suit_obj = remesh_metaball(mb, mb_obj, voxel_size=0.010, target_faces=9500, sculpt_fn=sculpt_suit)

    bm = bmesh.new()
    bm.from_mesh(suit_obj.data)
    mat_layer = bm.faces.layers.int.new("mat_id")
    for f in bm.faces:
        c = f.calc_center_median()
        # Tag deep burst chest wound interior as AM_FLESH
        if -0.56 < c.x < -0.10 and c.y > 1.44 and abs(c.z + 0.06) < 0.145:
            f[mat_layer] = AM_FLESH
        else:
            f[mat_layer] = AM_SUIT

    # Pooled arterial blood sheets & spatter droplets on the stainless slab (y = 1.208..1.216)
    blood_pools = [
        ((-0.24, 1.209, 0.21), (0.78, 0.009, 0.34), (0.0, 0.08, 0.0)),
        ((-0.30, 1.209, 0.48), (0.22, 0.008, 0.18), (0.0, -0.15, 0.0)),
        ((0.72, 1.209, 0.36), (0.48, 0.009, 0.27), (0.0, 0.12, 0.0)),
        ((0.86, 1.209, 0.52), (0.20, 0.008, 0.16), (0.0, 0.0, 0.0)),
    ]
    for center, rad, rot in blood_pools:
        add_ellipsoid_mesh(bm, mat_layer, center, rad, AM_BLOOD, rot_euler=rot, segments=22, rings=8)
    for i in range(14):
        bx = -0.72 + 0.12 * i
        bz = 0.48 + 0.13 * math.sin(i * 2.3)
        r = 0.022 + 0.012 * (i % 3)
        add_ellipsoid_mesh(bm, mat_layer, (bx, 1.210, bz), (r * 1.3, 0.007, r), AM_BLOOD, segments=10, rings=6)

    # Glistening torn viscera & ragged bloody stumps at the 4 severance sites + burst thorax
    stumps = [
        ((-0.32, 1.49, -0.06), (0.22, 0.065, 0.135)),
        ((-0.26, 1.53, -0.05), (0.13, 0.055, 0.092)),
        ((-0.325, 1.30, 0.355), (0.055, 0.078, 0.078)),
        ((-0.025, 1.285, 0.435), (0.052, 0.068, 0.068)),
        ((0.585, 1.33, 0.115), (0.062, 0.105, 0.105)),
        ((0.795, 1.295, 0.358), (0.048, 0.082, 0.082)),
    ]
    for center, rad in stumps:
        add_ellipsoid_mesh(bm, mat_layer, center, rad, AM_FLESH, segments=16, rings=10)

    # Outward-exploded curved anatomical rib-arches (6 pairs curving up from flanks & snapped open!) + exposed femur
    for i in range(6):
        rx = -0.53 + i * 0.072
        for s in (-1.0, 1.0):
            flare = 0.025 * math.sin(i * 1.9 + s)
            sweep_tube(
                bm, mat_layer,
                [
                    (rx, 1.38, -0.06 + s * 0.20),
                    (rx + 0.01, 1.50, -0.06 + s * 0.19),
                    (rx + 0.02 + flare, 1.59 + 0.02 * (i % 2), -0.06 + s * (0.12 + 0.025 * (i % 3))),
                ],
                0.026, 0.008, AM_BONE, steps=12, sides=9, flatten=0.45,
            )
    # Splintered white femur shaft protruding from the severed left thigh!
    sweep_tube(bm, mat_layer, [(0.56, 1.335, 0.115), (0.65, 1.332, 0.120), (0.725, 1.328, 0.124)], 0.030, 0.021, AM_BONE, steps=8, sides=10)

    # Sealed Astro-Recovery Helmet (`x = -0.90, y = 1.40, z = -0.06`)
    add_lathe(
        bm, mat_layer, (-0.75, 1.41, -0.06), (1.0, 0.0, 0.0),
        [(0.0, 0.14), (0.02, 0.172), (0.07, 0.172), (0.09, 0.145)],
        AM_METAL, sides=24,
    )
    add_ellipsoid_mesh(bm, mat_layer, (-0.91, 1.41, -0.06), (0.215, 0.208, 0.205), AM_HELMET, segments=26, rings=16)
    # Recessed curved dark visor turned slightly toward the viewer (+Z/+Y)
    add_ellipsoid_mesh(bm, mat_layer, (-0.89, 1.49, 0.015), (0.172, 0.148, 0.165), AM_VISOR, rot_euler=(0.22, 0.15, -0.18), segments=24, rings=14)
    # Helmet comms/lamp pod + glowing amber beacon + corrugated air hose
    add_lathe(
        bm, mat_layer, (-0.92, 1.39, 0.09), (0.0, 0.0, 1.0),
        [(0.0, 0.065), (0.085, 0.062), (0.092, 0.042), (0.095, 0.0)],
        AM_METAL, sides=16,
    )
    add_ellipsoid_mesh(bm, mat_layer, (-0.92, 1.39, 0.186), (0.036, 0.036, 0.012), AM_GLOW, segments=12, rings=8)
    sweep_tube(
        bm, mat_layer,
        [(-0.82, 1.48, 0.11), (-0.92, 1.34, 0.34), (-0.86, 1.23, 0.49), (-0.61, 1.23, 0.55)],
        0.031, 0.029, AM_DARK_GEAR, steps=22, sides=10, corrugation_amp=0.15, corrugation_freq=22.0,
    )

    # Tactical belt, pouches, copper harness latches, pressure gloves & segmented EVA overboots
    add_lathe(
        bm, mat_layer, (0.06, 1.35, -0.06), (1.0, 0.0, 0.0),
        [(0.0, 0.17), (0.01, 0.195), (0.10, 0.195), (0.11, 0.17)],
        AM_DARK_GEAR, sides=22,
    )
    add_box_beveled(bm, mat_layer, (0.11, 1.54, -0.06), (0.095, 0.042, 0.145), AM_METAL, bevel=0.008)
    add_box_beveled(bm, mat_layer, (0.11, 1.38, 0.165), (0.15, 0.15, 0.11), AM_METAL, bevel=0.012)
    add_box_beveled(bm, mat_layer, (0.11, 1.41, 0.222), (0.048, 0.046, 0.018), AM_COPPER, bevel=0.004)
    for s in (-1.0, 1.0):
        add_box_beveled(bm, mat_layer, (-0.46, 1.50, -0.06 + s * 0.185), (0.28, 0.034, 0.048), AM_COPPER, rot_euler=(s * 0.25, 0.0, 0.0), bevel=0.006)

    # Detached viewer-side pressure glove with 4 curled rigor-mortis fingers + thumb
    add_lathe(bm, mat_layer, (0.22, 1.28, 0.47), (1.0, -0.02, 0.12), [(0.0, 0.072), (0.07, 0.075)], AM_COPPER, sides=16)
    add_ellipsoid_mesh(bm, mat_layer, (0.38, 1.27, 0.49), (0.092, 0.056, 0.072), AM_DARK_GEAR, segments=16, rings=10)
    for i in range(4):
        fz = 0.435 + i * 0.034
        sweep_tube(
            bm, mat_layer,
            [(0.43, 1.27, fz), (0.51, 1.255, fz + 0.015), (0.55, 1.225, fz + 0.005)],
            0.016, 0.009, AM_DARK_GEAR, steps=7, sides=7,
        )
    sweep_tube(bm, mat_layer, [(0.39, 1.28, 0.42), (0.45, 1.25, 0.385)], 0.017, 0.010, AM_DARK_GEAR, steps=6, sides=7)

    # Rear-side pressure glove
    add_ellipsoid_mesh(bm, mat_layer, (0.22, 1.265, -0.47), (0.085, 0.052, 0.068), AM_DARK_GEAR, segments=14, rings=10)

    # Knee armour & 2 heavy segmented astro-recovery overboots (intact right leg + severed left leg)
    add_ellipsoid_mesh(bm, mat_layer, (0.64, 1.40, -0.205), (0.098, 0.068, 0.105), AM_METAL, segments=16, rings=10)
    # Boot 1: upright on intact rear leg (x ~ 0.94..1.21, z = -0.22)
    sweep_tube(bm, mat_layer, [(0.90, 1.30, -0.22), (1.13, 1.30, -0.22)], 0.094, 0.088, AM_DARK_GEAR, steps=10, sides=14, corrugation_amp=0.10, corrugation_freq=4.0)
    add_ellipsoid_mesh(bm, mat_layer, (1.13, 1.39, -0.22), (0.088, 0.175, 0.098), AM_DARK_GEAR, segments=18, rings=12)
    add_box_beveled(bm, mat_layer, (1.205, 1.385, -0.22), (0.044, 0.355, 0.182), AM_METAL, bevel=0.010)
    # Boot 2: fallen sideways on severed front leg (x ~ 0.98..1.28, z = +0.37)
    sweep_tube(bm, mat_layer, [(0.96, 1.295, 0.38), (1.18, 1.30, 0.37)], 0.086, 0.082, AM_DARK_GEAR, steps=10, sides=14, corrugation_amp=0.10, corrugation_freq=4.0)
    add_ellipsoid_mesh(bm, mat_layer, (1.20, 1.305, 0.34), (0.092, 0.095, 0.172), AM_DARK_GEAR, segments=18, rings=12)
    add_box_beveled(bm, mat_layer, (1.28, 1.305, 0.34), (0.042, 0.175, 0.325), AM_METAL, bevel=0.010)

    return finalize_bmesh_to_object(bm, "autopsy_remains")


def shade_autopsy(pos: np.ndarray, _norm: np.ndarray, ao: np.ndarray, curv: np.ndarray, mat: np.ndarray):
    px, py, pz = pos[:, :, 0], pos[:, :, 1], pos[:, :, 2]
    h, w = mat.shape
    rgb = np.zeros((h, w, 3), dtype=np.float32)
    height = np.full((h, w), 0.5, dtype=np.float32)
    glow = np.zeros((h, w), dtype=np.uint32)

    fbm = fbm3_np(px * 8.0, py * 8.0, pz * 8.0, 4)
    fine = fbm3_np(px * 34.0, py * 34.0, pz * 34.0, 3)
    weave = 0.5 + 0.5 * np.sin(px * 95.0) * np.sin(pz * 95.0)

    # Suit (blood-soaked near chest cavity x ~ -0.33, z ~ -0.06 and severed stumps!)
    m = mat == AM_SUIT
    c_suit = mix_col(np.array([0.085, 0.105, 0.062]), np.array([0.195, 0.225, 0.135]), 0.35 + 0.4 * fbm + 0.25 * smoothstep_np(-0.1, 0.5, curv))
    blood_stain = np.maximum(
        smoothstep_np(0.36, 0.14, np.hypot(px + 0.33, pz + 0.06)),
        smoothstep_np(0.22, 0.06, np.hypot(px - 0.56, pz - 0.11)),
    )
    c_suit = mix_col(c_suit, np.array([0.14, 0.012, 0.014]), blood_stain * (0.55 + 0.45 * fbm))
    rgb[m] = c_suit[m]
    height[m] = (0.45 + 0.20 * weave + 0.20 * fbm)[m]

    m = mat == AM_DARK_GEAR
    rgb[m] = mix_col(np.array([0.028, 0.032, 0.035]), np.array([0.11, 0.12, 0.125]), 0.3 + 0.5 * smoothstep_np(0.0, 0.5, curv) + 0.2 * fine)[m]
    height[m] = (0.45 + 0.30 * fine)[m]

    m = mat == AM_METAL
    rgb[m] = mix_col(np.array([0.09, 0.11, 0.115]), np.array([0.36, 0.39, 0.40]), 0.35 + 0.45 * smoothstep_np(0.0, 0.55, curv) + 0.2 * fine)[m]
    height[m] = (0.50 + 0.25 * fine)[m]

    m = mat == AM_COPPER
    rgb[m] = mix_col(np.array([0.22, 0.075, 0.025]), np.array([0.55, 0.24, 0.09]), 0.35 + 0.45 * smoothstep_np(0.0, 0.5, curv) + 0.2 * fbm)[m]
    height[m] = (0.52 + 0.22 * fine)[m]

    m = mat == AM_HELMET
    c_helm = mix_col(np.array([0.36, 0.34, 0.29]), np.array([0.66, 0.63, 0.55]), 0.45 + 0.35 * fbm + 0.2 * smoothstep_np(-0.1, 0.4, curv))
    rgb[m] = c_helm[m]
    height[m] = (0.55 + 0.18 * fine)[m]

    m = mat == AM_VISOR
    smear = smoothstep_np(0.35, 0.72, fbm)
    c_vis = mix_col(np.array([0.025, 0.032, 0.040]), np.array([0.22, 0.020, 0.018]), smear * 0.65)
    rgb[m] = c_vis[m]
    height[m] = (0.60 + 0.08 * fine)[m]

    m = mat == AM_FLESH
    fibers = ridged3_np(px * 18.0, py * 18.0, pz * 18.0, 3)
    rgb[m] = mix_col(np.array([0.14, 0.012, 0.016]), np.array([0.46, 0.085, 0.075]), fibers)[m]
    height[m] = (0.38 + 0.45 * fibers)[m]

    m = mat == AM_BLOOD
    rgb[m] = mix_col(np.array([0.09, 0.004, 0.006]), np.array([0.25, 0.014, 0.016]), fbm)[m]
    height[m] = (0.54 + 0.08 * fbm)[m]

    m = mat == AM_BONE
    c_bone = mix_col(np.array([0.32, 0.14, 0.11]), np.array([0.72, 0.68, 0.58]), smoothstep_np(1.47, 1.60, py) * 0.7 + 0.3 * smoothstep_np(0.0, 0.4, curv))
    rgb[m] = c_bone[m]
    height[m] = (0.56 + 0.22 * fine)[m]

    shade = np.clip(0.28 + 0.72 * ao, 0.16, 1.0) * np.clip(1.0 + 0.16 * curv, 0.78, 1.15)
    rgb *= shade[:, :, None]

    m = mat == AM_GLOW
    rgb[m] = np.array([1.0, 0.48, 0.10], dtype=np.float32)
    height[m] = 0.80
    glow[m] = np.uint32(1)
    return rgb, height, glow


# ---------------------------------------------------------------------------
# Bay 03 OBSERVER: `observer_housing.smdl` (static socket) & `observer_eye.smdl` (tracking eye)
# ---------------------------------------------------------------------------
OM_IRON = 0
OM_COPPER = 1
OM_DARK_TUBE = 2
OM_SPHINCTER = 3
OM_CHITIN_CLAW = 4
OM_AMBER_GLOW = 5
OM_IVORY_GLOW = 6

EM_SCLERA = 0
EM_VESSEL = 1
EM_LIMBUS = 2
EM_IRIS = 3
EM_PUPIL = 4
EM_SPEC_GLOW = 5


def build_observer_housing() -> bpy.types.Object:
    """Centered at `hub = {0, 2.08f, -0.16f}` in Bay 03 (`bay.at(hub)`)."""
    reset_scene()
    bm = bmesh.new()
    mat_layer = bm.faces.layers.int.new("mat_id")

    # Multi-stepped industrial containment iris bulkhead rings around Z axis
    add_lathe(
        bm, mat_layer, (0.0, 0.0, 0.0), (0.0, 0.0, 1.0),
        [(-0.68, 0.0), (-0.68, 1.77), (-0.51, 1.77), (-0.49, 1.62), (-0.49, 1.15), (-0.62, 0.95)],
        OM_IRON, sides=56,
    )
    add_lathe(
        bm, mat_layer, (0.0, 0.0, 0.0), (0.0, 0.0, 1.0),
        [(-0.52, 1.69), (-0.46, 1.69), (-0.45, 1.58), (-0.51, 1.58)],
        OM_COPPER, sides=56,
    )
    add_lathe(
        bm, mat_layer, (0.0, 0.0, 0.0), (0.0, 0.0, 1.0),
        [(-0.46, 1.575), (-0.425, 1.575), (-0.425, 1.525), (-0.46, 1.525)],
        OM_AMBER_GLOW, sides=56,
    )

    # 4 heavy corrugated biomechanical power/optic trunks snaking out to bay walls
    for s in (-1.0, 1.0):
        for sy in (-1.0, 1.0):
            sweep_tube(
                bm, mat_layer,
                [
                    (s * 1.30, sy * 0.84, -0.52),
                    (s * 1.95, sy * 0.95, 0.08),
                    (s * 2.12, sy * 1.62, 0.02),
                    (s * 2.02, sy * 2.20, -0.22),
                ],
                0.086, 0.105, OM_DARK_TUBE, steps=22, sides=12, corrugation_amp=0.15, corrugation_freq=18.0,
            )
            sweep_tube(
                bm, mat_layer,
                [
                    (s * 1.44, sy * 0.84, -0.58),
                    (s * 2.16, sy * 0.92, 0.02),
                    (s * 2.18, sy * 2.18, -0.30),
                ],
                0.044, 0.048, OM_COPPER, steps=18, sides=10, corrugation_amp=0.10, corrugation_freq=14.0,
            )

    # 32 radial anchor bolts + fleshy biomechanical sphincter tendons + 8 articulated hydraulic bone-claws!
    for i in range(32):
        a = (i / 32.0) * math.tau
        ca, sa = math.cos(a), math.sin(a)
        add_lathe(
            bm, mat_layer, (1.63 * ca, 1.63 * sa, -0.49), (0.0, 0.0, 1.0),
            [(0.0, 0.068), (0.15, 0.064), (0.165, 0.045), (0.165, 0.0)],
            OM_IRON, sides=10,
        )
        if i % 4 == 0:
            add_ellipsoid_mesh(bm, mat_layer, (1.63 * ca, 1.63 * sa, -0.32), (0.032, 0.032, 0.014), OM_IVORY_GLOW, segments=10, rings=6)

        # Twisted crimson/biomech muscular sphincter bundles embracing the eyeball (radius > 1.02 so zero z-fighting with eye!)
        spread = 0.20 + 0.10 * math.sin(i * 5.0)
        a_mid = a + spread
        a_tip = a + 0.08
        sweep_tube(
            bm, mat_layer,
            [
                (1.42 * ca, 1.42 * sa, -0.42),
                (1.26 * math.cos(a_mid), 1.21 * math.sin(a_mid), 0.16),
                (1.06 * math.cos(a_tip), 1.00 * math.sin(a_tip), 0.39),
                (0.95 * math.cos(a_tip), 0.89 * math.sin(a_tip), 0.44),
            ],
            0.115, 0.042, OM_SPHINCTER, steps=14, sides=9, corrugation_amp=0.09, corrugation_freq=7.0,
        )

        # 8 heavy hydraulic pistons & curved Giger bone-chitin retaining talons around the eye
        if i % 4 == 2:
            add_lathe(
                bm, mat_layer, (1.46 * ca, 1.46 * sa, -0.45), (0.0, 0.0, 1.0),
                [(0.0, 0.15), (0.56, 0.145), (0.59, 0.11), (0.59, 0.0)],
                OM_IRON, sides=14,
            )
            add_ellipsoid_mesh(bm, mat_layer, (1.46 * ca, 1.46 * sa, 0.155), (0.088, 0.088, 0.024), OM_AMBER_GLOW, segments=12, rings=6)
            sweep_tube(
                bm, mat_layer,
                [
                    (1.45 * ca, 1.45 * sa, 0.10),
                    (1.26 * ca, 1.24 * sa, 0.56),
                    (1.02 * ca, 0.96 * sa, 0.62),
                    (0.86 * ca, 0.81 * sa, 0.54),
                ],
                0.135, 0.026, OM_CHITIN_CLAW, steps=14, sides=10, flatten=0.62, ridge_sharpness=0.55,
            )

    return finalize_bmesh_to_object(bm, "observer_housing")


def shade_observer_housing(pos: np.ndarray, _norm: np.ndarray, ao: np.ndarray, curv: np.ndarray, mat: np.ndarray):
    px, py, pz = pos[:, :, 0], pos[:, :, 1], pos[:, :, 2]
    h, w = mat.shape
    rgb = np.zeros((h, w, 3), dtype=np.float32)
    height = np.full((h, w), 0.5, dtype=np.float32)
    glow = np.zeros((h, w), dtype=np.uint32)

    fbm = fbm3_np(px * 4.5, py * 4.5, pz * 4.5, 4)
    fine = fbm3_np(px * 22.0, py * 22.0, pz * 22.0, 3)
    sinew = ridged3_np(px * 7.5, py * 7.5, pz * 7.5, 3)

    m = mat == OM_IRON
    rgb[m] = mix_col(np.array([0.07, 0.088, 0.092]), np.array([0.28, 0.32, 0.33]), 0.32 + 0.45 * smoothstep_np(0.0, 0.55, curv) + 0.23 * fbm)[m]
    height[m] = (0.48 + 0.26 * fine)[m]

    m = mat == OM_COPPER
    rgb[m] = mix_col(np.array([0.20, 0.07, 0.024]), np.array([0.56, 0.23, 0.08]), 0.35 + 0.45 * smoothstep_np(0.0, 0.5, curv) + 0.2 * fbm)[m]
    height[m] = (0.52 + 0.24 * fine)[m]

    m = mat == OM_DARK_TUBE
    rings = 0.5 + 0.5 * np.sin((px * 12.0 + py * 16.0 + pz * 14.0) * 2.2)
    rgb[m] = mix_col(np.array([0.032, 0.038, 0.042]), np.array([0.19, 0.21, 0.22]), 0.25 + 0.5 * rings + 0.25 * smoothstep_np(0.0, 0.5, curv))[m]
    height[m] = (0.34 + 0.46 * rings)[m]

    m = mat == OM_SPHINCTER
    rgb[m] = mix_col(np.array([0.15, 0.022, 0.028]), np.array([0.48, 0.13, 0.12]), 0.25 + 0.55 * sinew + 0.25 * smoothstep_np(0.0, 0.5, curv))[m]
    height[m] = (0.38 + 0.46 * sinew + 0.10 * fine)[m]

    m = mat == OM_CHITIN_CLAW
    rgb[m] = mix_col(np.array([0.18, 0.16, 0.13]), np.array([0.62, 0.58, 0.48]), 0.38 + 0.48 * smoothstep_np(-0.05, 0.55, curv) + 0.14 * fbm)[m]
    height[m] = (0.54 + 0.24 * fine)[m]

    shade = np.clip(0.26 + 0.74 * ao, 0.15, 1.0) * np.clip(1.0 + 0.18 * curv, 0.76, 1.16)
    rgb *= shade[:, :, None]

    m = mat == OM_AMBER_GLOW
    rgb[m] = np.array([0.98, 0.42, 0.08], dtype=np.float32)
    height[m] = 0.80
    glow[m] = np.uint32(1)

    m = mat == OM_IVORY_GLOW
    rgb[m] = np.array([0.96, 0.92, 0.78], dtype=np.float32)
    height[m] = 0.80
    glow[m] = np.uint32(1)
    return rgb, height, glow


def build_observer_eye() -> bpy.types.Object:
    """Animated tracking biomechanical eyeball centered at `(0,0,0)` = `hub` (`scenery::watch`)."""
    reset_scene()
    bm = bmesh.new()
    mat_layer = bm.faces.layers.int.new("mat_id")

    # High-resolution sculpted oblate sclera (`1.00 x 0.91 x 0.85 m`) with concave iris bowl at +Z
    u_segs, v_segs = 64, 40
    rings = []
    for iv in range(v_segs + 1):
        theta = (iv / v_segs) * math.pi  # 0 at +Z front pole -> pi at -Z rear pole!
        st, ct = math.sin(theta), math.cos(theta)
        ring = []
        for iu in range(u_segs):
            phi = (iu / u_segs) * math.tau
            cp, sp = math.cos(phi), math.sin(phi)
            x = 0.99 * st * cp
            y = 0.91 * st * sp
            z = 0.85 * ct
            r_xy = math.hypot(x, y)
            # Carve realistic anatomical iris dish & slightly bulging corneal dome / vertical slit pupil
            if ct > 0.0 and r_xy < 0.62:
                u_iris = r_xy / 0.62
                # Raised limbus rim around r_xy ~ 0.58..0.62, recessed iris fibers inside, slit pupil at center
                dish = -0.055 * (1.0 - u_iris * u_iris)
                cornea_rim = 0.022 * math.exp(-(((u_iris - 0.94) / 0.06) ** 2))
                z += dish + cornea_rim
            ring.append(bm.verts.new((x, y, z)))
        rings.append(ring)

    for iv in range(v_segs):
        r0, r1 = rings[iv], rings[iv + 1]
        for iu in range(u_segs):
            iun = (iu + 1) % u_segs
            try:
                f = bm.faces.new((r0[iu], r1[iu], r1[iun], r0[iun]))
                c = f.calc_center_median()
                r_xy = math.hypot(c.x, c.y)
                # Vertical cat/reptilian abyssal slit pupil: (x / 0.145)^2 + (y / 0.47)^2 < 1
                slit = (c.x / 0.148) ** 2 + (c.y / 0.475) ** 2
                if c.z > 0.45 and slit < 1.0:
                    f[mat_layer] = EM_PUPIL
                elif c.z > 0.45 and r_xy < 0.555:
                    f[mat_layer] = EM_IRIS
                elif c.z > 0.40 and r_xy < 0.635:
                    f[mat_layer] = EM_LIMBUS
                else:
                    f[mat_layer] = EM_SCLERA
                f.smooth = True
            except ValueError:
                pass

    # 26 raised branching 3D episcleral blood vessels crawling forward over the sclera toward the limbus!
    for i in range(26):
        a0 = (i / 26.0) * math.tau + 0.07 * math.sin(i * 3.1)
        wig = 0.14 * math.sin(i * 2.7 + 0.5)
        pts = []
        for step in range(8):
            t = step / 7.0
            theta = 1.42 - t * 0.74  # from equator toward iris limbus
            ang = a0 + wig * math.sin(t * math.pi * 1.5)
            st, ct = math.sin(theta), math.cos(theta)
            pts.append((0.995 * st * math.cos(ang), 0.915 * st * math.sin(ang), 0.855 * ct))
        sweep_tube(bm, mat_layer, pts, 0.028, 0.005, EM_VESSEL, steps=14, sides=7)
        # Fine forked capillary branch
        if i % 2 == 0:
            b_pts = []
            for step in range(5):
                t = 0.45 + 0.52 * (step / 4.0)
                theta = 1.42 - t * 0.74
                ang = a0 + wig * math.sin(t * math.pi * 1.5) + 0.11 * ((step / 4.0) ** 1.2)
                st, ct = math.sin(theta), math.cos(theta)
                b_pts.append((0.995 * st * math.cos(ang), 0.915 * st * math.sin(ang), 0.855 * ct))
            sweep_tube(bm, mat_layer, b_pts, 0.014, 0.003, EM_VESSEL, steps=8, sides=6)

    # Biomechanical brass/copper optical calibrator lugs spaced around the cyber-limbus ring
    for i in range(12):
        ang = (i / 12.0) * math.tau
        ca, sa = math.cos(ang), math.sin(ang)
        sweep_tube(
            bm, mat_layer,
            [(0.64 * ca, 0.61 * sa, 0.61), (0.58 * ca, 0.55 * sa, 0.69)],
            0.026, 0.016, EM_LIMBUS, steps=5, sides=8,
        )

    # Crisp wet corneal catchlights (subtle self-luminous specular glints as in original Bay 03)
    add_ellipsoid_mesh(bm, mat_layer, (-0.095, 0.195, 0.835), (0.042, 0.042, 0.014), EM_SPEC_GLOW, segments=12, rings=8)
    add_ellipsoid_mesh(bm, mat_layer, (-0.165, 0.118, 0.822), (0.020, 0.020, 0.010), EM_SPEC_GLOW, segments=10, rings=6)

    return finalize_bmesh_to_object(bm, "observer_eye")


def shade_observer_eye(pos: np.ndarray, _norm: np.ndarray, ao: np.ndarray, curv: np.ndarray, mat: np.ndarray):
    px, py, pz = pos[:, :, 0], pos[:, :, 1], pos[:, :, 2]
    h, w = mat.shape
    rgb = np.zeros((h, w, 3), dtype=np.float32)
    height = np.full((h, w), 0.5, dtype=np.float32)
    glow = np.zeros((h, w), dtype=np.uint32)

    fbm = fbm3_np(px * 6.0, py * 6.0, pz * 6.0, 4)
    fine = fbm3_np(px * 28.0, py * 28.0, pz * 28.0, 3)
    capillaries = np.clip((ridged3_np(px * 13.0, py * 13.0, pz * 13.0, 3) - 0.36) * 2.8, 0.0, 1.0) ** 1.7

    # Sclera: yellowed/bruised wet organic sclera reddening toward the equator & limbus
    m = mat == EM_SCLERA
    r_xy = np.hypot(px, py)
    red_edge = smoothstep_np(0.56, 0.92, r_xy) * 0.55 + 0.55 * capillaries
    c_scl = mix_col(np.array([0.64, 0.60, 0.50]), np.array([0.34, 0.055, 0.045]), np.clip(red_edge, 0.0, 0.92))
    rgb[m] = c_scl[m]
    height[m] = (0.52 + 0.24 * capillaries + 0.08 * fine)[m]

    m = mat == EM_VESSEL
    rgb[m] = mix_col(np.array([0.18, 0.008, 0.012]), np.array([0.46, 0.042, 0.038]), 0.35 + 0.5 * smoothstep_np(0.0, 0.5, curv))[m]
    height[m] = (0.68 + 0.20 * fine)[m]

    m = mat == EM_LIMBUS
    rgb[m] = mix_col(np.array([0.045, 0.052, 0.055]), np.array([0.48, 0.20, 0.07]), 0.35 + 0.55 * smoothstep_np(0.0, 0.5, curv))[m]
    height[m] = (0.54 + 0.26 * fine)[m]

    # Intricate radial muscular iris crypts & fiery bioluminescent inner collarette!
    m = mat == EM_IRIS
    ang = np.arctan2(py, px)
    u_rad = np.clip(r_xy / 0.56, 0.0, 1.0)
    fibers = 0.5 + 0.5 * np.sin(ang * 76.0 + 3.5 * np.sin(u_rad * 9.0 + fbm * 4.0))
    crypts = 0.5 + 0.5 * np.cos(ang * 28.0 - fbm * 5.0)
    iris_tex = np.clip(0.55 * fibers + 0.45 * crypts, 0.0, 1.0)
    c_iris = mix_col(np.array([0.24, 0.025, 0.010]), np.array([0.96, 0.38, 0.06]), iris_tex * (1.0 - 0.35 * u_rad))
    # Bright golden-amber collarette ring around the vertical slit pupil!
    slit_d = np.sqrt((px / 0.16) ** 2 + (py / 0.49) ** 2)
    collarette = smoothstep_np(1.45, 1.02, slit_d)
    c_iris = mix_col(c_iris, np.array([1.0, 0.62, 0.12]), collarette * 0.75)
    rgb[m] = c_iris[m]
    height[m] = (0.36 + 0.48 * fibers + 0.12 * crypts)[m]

    m = mat == EM_PUPIL
    rgb[m] = np.array([0.012, 0.014, 0.018], dtype=np.float32)
    height[m] = 0.25

    shade = np.clip(0.32 + 0.68 * ao, 0.18, 1.0)
    rgb *= shade[:, :, None]

    # Re-boost luminous inner iris ring & corneal catchlights
    inner_glow = (mat == EM_IRIS) & (collarette > 0.42)
    glow[inner_glow] = np.uint32(1)

    m = mat == EM_SPEC_GLOW
    rgb[m] = np.array([0.98, 0.96, 0.88], dtype=np.float32)
    height[m] = 0.85
    glow[m] = np.uint32(1)
    return rgb, height, glow


def main() -> None:
    argv = sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else []
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=pathlib.Path, required=True)
    args = parser.parse_args(argv)

    rem = build_autopsy_remains()
    export_smdl_object(rem, args.output / "autopsy_remains.smdl", tex_size=512, shader_fn=shade_autopsy, max_ao_dist=0.45)

    obs_h = build_observer_housing()
    export_smdl_object(obs_h, args.output / "observer_housing.smdl", tex_size=384, shader_fn=shade_observer_housing, max_ao_dist=0.85)

    obs_e = build_observer_eye()
    export_smdl_object(obs_e, args.output / "observer_eye.smdl", tex_size=512, shader_fn=shade_observer_eye, max_ao_dist=0.55)


if __name__ == "__main__":
    main()
