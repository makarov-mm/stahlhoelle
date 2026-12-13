"""Sculpt, rig, UV-bake, and export the 8 beasts, flyers, swimmers, and colossal bosses (`.mdl` `SMD2`) in Blender 5.3+."""

from __future__ import annotations

import argparse
import math
import pathlib
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Euler, Matrix, Vector

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import smdl_baker as sb
from build_breach_specimens import ArticulatedRig, to_engine_coords
from build_humanoids import (
    MAT_ARMOR_PRI,
    MAT_ARMOR_SEC,
    MAT_BONE_HORN,
    MAT_BRASS_GOLD,
    MAT_CHROME_BLADE,
    MAT_CLOTH_UND,
    MAT_FLESH,
    MAT_GLOW_EYE,
    export_rigged_character,
    finalize_character,
    make_character_shader,
)
from build_weapons_and_items import add_beveled_box, add_cylinder, add_ellipsoid


def which_clip(f: int, clips: dict[str, tuple[int, int]]) -> tuple[str, int, int]:
    for cname, (first, count) in clips.items():
        if first <= f < first + count:
            return cname, f - first, count
    return "stand", 0, 1


# ---------------------------------------------------------------------------
# 1. CYBER-MASTIFF WAR-HOUND (`dog.mdl`, 86 frames)
# Clips: attack={0,8}, death={8,9}, pain={26,6}, run={48,12}, stand={69,9}, walk={78,8}
# ---------------------------------------------------------------------------
def build_dog(out_dir: pathlib.Path) -> None:
    sb.reset_scene()
    mb, mb_obj = sb.new_metaball("DogMeta", resolution=0.014)
    # Muscular quadrupedal hound (+Z forward, +Y up, paws on Y = 0, top of head/shoulders ~ 0.94m)
    sb.add_meta_ellipsoid(mb, (0.0, 0.58, 0.16), (0.16, 0.18, 0.24), stiffness=2.0)  # deep chest
    sb.add_meta_capsule(mb, (0.0, 0.58, 0.12), (0.0, 0.56, -0.34), 0.125, stiffness=2.0)  # waist
    sb.add_meta_ellipsoid(mb, (0.0, 0.57, -0.38), (0.14, 0.15, 0.18), stiffness=2.0)  # hindquarters
    sb.add_meta_capsule(mb, (0.0, 0.64, 0.26), (0.0, 0.76, 0.44), 0.105, stiffness=2.0)  # muscular neck
    sb.add_meta_ellipsoid(mb, (0.0, 0.78, 0.52), (0.11, 0.11, 0.15), stiffness=2.0)  # skull
    sb.add_meta_capsule(mb, (0.0, 0.76, 0.56), (0.0, 0.74, 0.74), 0.068, stiffness=2.1)  # upper snout
    sb.add_meta_capsule(mb, (0.0, 0.68, 0.52), (0.0, 0.66, 0.70), 0.052, stiffness=2.1)  # snapping lower jaw
    sb.add_meta_curve(mb, [(0.0, 0.60, -0.48), (0.0, 0.66, -0.70), (0.0, 0.76, -0.84)], 0.042, 0.014, segs=8)

    for s in (-1.0, 1.0):
        # Forelegs
        sb.add_meta_capsule(mb, (s * 0.13, 0.54, 0.20), (s * 0.14, 0.28, 0.18), 0.064, stiffness=2.0)
        sb.add_meta_capsule(mb, (s * 0.14, 0.28, 0.18), (s * 0.14, 0.04, 0.24), 0.048, stiffness=2.0)
        # Hindlegs
        sb.add_meta_capsule(mb, (s * 0.13, 0.55, -0.38), (s * 0.15, 0.30, -0.32), 0.072, stiffness=2.0)
        sb.add_meta_capsule(mb, (s * 0.15, 0.30, -0.32), (s * 0.14, 0.04, -0.40), 0.048, stiffness=2.0)

    obj = sb.remesh_metaball(
        mb, mb_obj, voxel_size=0.013, target_faces=1900,
        sculpt_fn=lambda c, _n: (0.003 * (sb.ridged3_np(c[:, 0] * 14.0, c[:, 1] * 14.0, c[:, 2] * 14.0) - 0.35)).astype(np.float32),
    )
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    ml = bm.faces.layers.int.new("mat_id")
    for f in bm.faces:
        f[ml] = MAT_FLESH

    # Titanium dorsal spine plates, spiked collar, cybernetic optic lens & chrome fangs/claws!
    for k in range(6):
        pz = 0.28 - k * 0.12
        add_beveled_box(bm, ml, (0.0, 0.74 - k * 0.012, pz), (0.15 - k * 0.01, 0.05, 0.10), MAT_ARMOR_PRI, bevel=0.008)
    add_cylinder(bm, ml, (0.0, 0.68, 0.33), (0.0, 0.74, 0.42), 0.135, 0.128, MAT_ARMOR_SEC, sides=14)
    for s in (-1.0, 1.0):
        add_cylinder(bm, ml, (s * 0.11, 0.76, 0.38), (s * 0.20, 0.85, 0.36), 0.022, 0.003, MAT_CHROME_BLADE, sides=7)
        add_cylinder(bm, ml, (s * 0.07, 0.87, 0.48), (s * 0.10, 0.96, 0.44), 0.028, 0.005, MAT_ARMOR_PRI, sides=8)
        for k in range(3):
            add_cylinder(bm, ml, (s * 0.042, 0.73, 0.72 - k * 0.05), (s * 0.040, 0.67, 0.72 - k * 0.05), 0.010, 0.002, MAT_CHROME_BLADE, sides=6)
    add_ellipsoid(bm, ml, (0.068, 0.81, 0.61), (0.026, 0.024, 0.026), MAT_GLOW_EYE, segments=10, rings=8)
    add_ellipsoid(bm, ml, (-0.062, 0.81, 0.61), (0.018, 0.016, 0.018), MAT_GLOW_EYE, segments=8, rings=6)

    obj = finalize_character(obj, bm, target_tris=2700)
    shader = make_character_shader(
        pri_lo=(0.11, 0.12, 0.13), pri_hi=(0.38, 0.41, 0.44),
        cloth_lo=(0.08, 0.06, 0.05), cloth_hi=(0.22, 0.16, 0.12),
        flesh_lo=(0.15, 0.07, 0.05), flesh_hi=(0.38, 0.22, 0.16),
        glow_col=(0.98, 0.14, 0.08),
    )
    clips = {"attack": (0, 8), "death": (8, 9), "pain": (26, 6), "run": (48, 12), "stand": (69, 9), "walk": (78, 8)}

    def make_anim(rp: np.ndarray):
        rig = ArticulatedRig(rp)
        rig.add_bone("body", None, (0.0, 0.58, -0.10), (0.0, 0.60, 0.22), 0.26, gain=1.1)
        rig.add_bone("head", "body", (0.0, 0.68, 0.34), (0.0, 0.78, 0.76), 0.22, gain=1.45)
        rig.add_bone("jaw", "head", (0.0, 0.68, 0.52), (0.0, 0.65, 0.72), 0.08, gain=2.2)
        rig.add_bone("tail", "body", (0.0, 0.60, -0.46), (0.0, 0.78, -0.86), 0.16, gain=1.5)
        for tag, s in (("L", 1.0), ("R", -1.0)):
            rig.add_bone(f"fleg_{tag}", "body", (s * 0.13, 0.54, 0.20), (s * 0.14, 0.02, 0.24), 0.16, gain=1.55)
            rig.add_bone(f"hleg_{tag}", "body", (s * 0.13, 0.55, -0.38), (s * 0.14, 0.02, -0.40), 0.17, gain=1.55)
        rig.finalize_weights()

        def deform(f: int, pos: np.ndarray, nrm: np.ndarray):
            cname, k, cnt = which_clip(f, clips)
            rot: dict[str, tuple[float, float, float]] = {}
            trn: dict[str, tuple[float, float, float]] = {}
            if cname == "stand":
                ph = (k / cnt) * math.tau
                b = math.sin(ph)
                trn["body"] = (0.0, 0.015 * b, 0.0)
                rot["head"] = (0.05 * b, 0.12 * math.sin(ph + 0.5), 0.0)
                rot["jaw"] = (0.12 * (0.5 + 0.5 * b), 0.0, 0.0)
                rot["tail"] = (0.10 * b, 0.25 * math.cos(ph), 0.0)
            elif cname == "walk":
                ph = (k / cnt) * math.tau
                s, c = math.sin(ph), math.cos(ph)
                trn["body"] = (0.0, 0.02 * abs(c), 0.0)
                rot["fleg_L"] = (-0.42 * s, 0.0, 0.0)
                rot["hleg_R"] = (-0.42 * s, 0.0, 0.0)
                rot["fleg_R"] = (0.42 * s, 0.0, 0.0)
                rot["hleg_L"] = (0.42 * s, 0.0, 0.0)
                rot["tail"] = (0.0, 0.24 * s, 0.0)
            elif cname == "run":  # Bounding gallop!
                ph = (k / cnt) * math.tau
                s, c = math.sin(ph), math.cos(ph)
                trn["body"] = (0.0, 0.08 * max(0.0, s), 0.0)
                rot["body"] = (-0.18 * c, 0.0, 0.0)
                rot["head"] = (0.15 * c, 0.0, 0.0)
                rot["fleg_L"] = (-0.72 * s, 0.0, 0.0)
                rot["fleg_R"] = (-0.72 * math.sin(ph + 0.35), 0.0, 0.0)
                rot["hleg_L"] = (0.76 * s, 0.0, 0.0)
                rot["hleg_R"] = (0.76 * math.sin(ph + 0.35), 0.0, 0.0)
                rot["tail"] = (-0.25, 0.20 * s, 0.0)
            elif cname == "attack":  # Lunging snap bite at step 3!
                u = k / max(1, cnt - 1)
                p = math.sin(min(1.0, u * 1.25) * math.pi)
                trn["body"] = (0.0, 0.14 * p, 0.24 * p)
                rot["body"] = (-0.24 * p, 0.0, 0.0)
                rot["head"] = (-0.18 * p, 0.0, 0.0)
                rot["jaw"] = (0.52 * math.sin(min(1.0, u * 1.8) * math.pi), 0.0, 0.0)
                rot["fleg_L"] = (-0.65 * p, 0.0, 0.0)
                rot["fleg_R"] = (-0.65 * p, 0.0, 0.0)
                rot["hleg_L"] = (0.55 * p, 0.0, 0.0)
                rot["hleg_R"] = (0.55 * p, 0.0, 0.0)
            elif cname == "pain":
                u = math.sin(((k + 1) / (cnt + 1)) * math.pi)
                rot["body"] = (0.22 * u, 0.16 * u, 0.12 * u)
                rot["head"] = (-0.38 * u, 0.25 * u, 0.0)
            elif cname == "death":
                u = k / max(1, cnt - 1)
                us = u * u * (3.0 - 2.0 * u)
                rot["body"] = (0.10 * us, 0.08 * us, 1.50 * us)
                rot["fleg_L"] = (-0.35 * us, 0.0, 0.20 * us)
                rot["hleg_L"] = (0.35 * us, 0.0, 0.20 * us)
            return rig.evaluate(pos, nrm, rot, trn, ground_clamp=True)

        return deform

    export_rigged_character(obj, out_dir / "dog.mdl", shader, 86, make_anim)


# ---------------------------------------------------------------------------
# 2. RAZOR-CLAW FIEND RAVAGER (`fiend.mdl`, 69 frames)
# Clips: stand={0,13}, walk={13,8}, run={21,6}, pain={39,6}, death={45,9}, attack={54,15}
# ---------------------------------------------------------------------------
def build_fiend(out_dir: pathlib.Path) -> None:
    sb.reset_scene()
    mb, mb_obj = sb.new_metaball("FiendMeta", resolution=0.017)
    # Hunched digitigrade demon predator (~1.55m tall, massive shoulders, triple scythe claws)
    sb.add_meta_ellipsoid(mb, (0.0, 0.72, -0.14), (0.19, 0.15, 0.18), stiffness=2.0)  # pelvis
    sb.add_meta_ellipsoid(mb, (0.0, 1.06, 0.14), (0.28, 0.24, 0.24), rot_euler=(0.45, 0.0, 0.0), stiffness=2.0)  # huge chest
    sb.add_meta_ellipsoid(mb, (0.0, 1.24, 0.42), (0.16, 0.15, 0.20), stiffness=2.0)  # skull
    sb.add_meta_capsule(mb, (0.0, 1.12, 0.44), (0.0, 1.06, 0.62), 0.095, stiffness=2.1)  # fanged jaw
    sb.add_meta_curve(mb, [(0.0, 0.70, -0.26), (0.0, 0.56, -0.64), (0.0, 0.62, -1.04)], 0.10, 0.025, segs=12)

    wrist_pos = {}
    for tag, s in (("L", 1.0), ("R", -1.0)):
        # Digitigrade hindlegs
        sb.add_meta_capsule(mb, (s * 0.17, 0.70, -0.14), (s * 0.24, 0.42, 0.12), 0.11, stiffness=2.0)
        sb.add_meta_capsule(mb, (s * 0.24, 0.42, 0.12), (s * 0.20, 0.18, -0.18), 0.082, stiffness=2.0)
        sb.add_meta_capsule(mb, (s * 0.20, 0.18, -0.18), (s * 0.21, 0.05, 0.08), 0.068, stiffness=2.1)
        # Massive raptorial arms
        sh = (s * 0.32, 1.12, 0.14)
        el = (s * 0.46, 0.80, 0.04)
        wr = (s * 0.36, 0.68, 0.42)
        sb.add_meta_capsule(mb, (s * 0.16, 1.10, 0.14), sh, 0.11, stiffness=2.0)
        sb.add_meta_capsule(mb, sh, el, 0.105, stiffness=2.0)
        sb.add_meta_capsule(mb, el, wr, 0.092, stiffness=2.0)
        wrist_pos[tag] = wr

    obj = sb.remesh_metaball(
        mb, mb_obj, voxel_size=0.017, target_faces=2000,
        sculpt_fn=lambda c, _n: (0.004 * (sb.ridged3_np(c[:, 0] * 10.0, c[:, 1] * 10.0, c[:, 2] * 10.0) - 0.35)).astype(np.float32),
    )
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    ml = bm.faces.layers.int.new("mat_id")
    for f in bm.faces:
        f[ml] = MAT_FLESH

    # Swept ram horns, dorsal chitin spine plates, fangs & triple 42cm razor scythe-blades on each hand!
    for k in range(7):
        t = k / 6.0
        add_beveled_box(bm, ml, (0.0, 1.30 - t * 0.56, 0.16 - t * 0.46), (0.22 - t * 0.08, 0.07, 0.14), MAT_ARMOR_PRI, bevel=0.012)
    for tag, s in (("L", 1.0), ("R", -1.0)):
        add_cylinder(bm, ml, (s * 0.12, 1.32, 0.36), (s * 0.34, 1.44, 0.14), 0.065, 0.036, MAT_BONE_HORN, sides=10)
        add_cylinder(bm, ml, (s * 0.34, 1.44, 0.14), (s * 0.28, 1.26, 0.02), 0.036, 0.008, MAT_BONE_HORN, sides=8)
        add_ellipsoid(bm, ml, (s * 0.09, 1.28, 0.56), (0.022, 0.018, 0.022), MAT_GLOW_EYE, segments=8, rings=6)
        for fk in range(3):
            add_cylinder(bm, ml, (s * (0.025 + fk * 0.028), 1.18, 0.60 - fk * 0.03), (s * (0.022 + fk * 0.028), 1.09, 0.61 - fk * 0.03), 0.014, 0.002, MAT_CHROME_BLADE, sides=6)
        wx, wy, wz = wrist_pos[tag]
        for spread in (-0.055, 0.0, 0.055):
            add_cylinder(bm, ml, (wx + spread, wy, wz - 0.02), (wx + spread * 0.7 - s * 0.04, wy - 0.16, wz + 0.36), 0.026, 0.003, MAT_CHROME_BLADE, sides=7, scale_yz=(1.0, 0.45))

    obj = finalize_character(obj, bm, target_tris=3000)
    shader = make_character_shader(
        pri_lo=(0.14, 0.07, 0.04), pri_hi=(0.44, 0.25, 0.14),
        cloth_lo=(0.10, 0.05, 0.04), cloth_hi=(0.25, 0.14, 0.10),
        flesh_lo=(0.22, 0.08, 0.05), flesh_hi=(0.54, 0.26, 0.16),
        glow_col=(1.00, 0.52, 0.08),
    )
    clips = {"stand": (0, 13), "walk": (13, 8), "run": (21, 6), "pain": (39, 6), "death": (45, 9), "attack": (54, 15)}

    def make_anim(rp: np.ndarray):
        rig = ArticulatedRig(rp)
        rig.add_bone("pelvis", None, (0.0, 0.72, -0.14), (0.0, 0.90, 0.0), 0.28, gain=1.1)
        rig.add_bone("chest", "pelvis", (0.0, 0.88, 0.0), (0.0, 1.20, 0.24), 0.34, gain=1.25)
        rig.add_bone("head", "chest", (0.0, 1.20, 0.28), (0.0, 1.38, 0.62), 0.28, gain=1.45)
        rig.add_bone("tail", "pelvis", (0.0, 0.70, -0.26), (0.0, 0.62, -1.04), 0.24, gain=1.5)
        for tag, s in (("L", 1.0), ("R", -1.0)):
            rig.add_bone(f"arm_{tag}", "chest", (s * 0.32, 1.12, 0.14), (s * 0.36, 0.54, 0.76), 0.26, gain=1.55)
            rig.add_bone(f"leg_{tag}", "pelvis", (s * 0.17, 0.70, -0.14), (s * 0.21, 0.02, 0.08), 0.24, gain=1.55)
        rig.finalize_weights()

        def deform(f: int, pos: np.ndarray, nrm: np.ndarray):
            cname, k, cnt = which_clip(f, clips)
            rot: dict[str, tuple[float, float, float]] = {}
            trn: dict[str, tuple[float, float, float]] = {}
            if cname == "stand":
                ph = (k / cnt) * math.tau
                b = math.sin(ph)
                trn["pelvis"] = (0.0, 0.025 * b, 0.0)
                rot["chest"] = (0.06 * b, 0.08 * math.sin(ph + 0.6), 0.0)
                rot["arm_L"] = (0.08 * b, 0.0, -0.06 * b)
                rot["arm_R"] = (-0.08 * b, 0.0, 0.06 * b)
                rot["tail"] = (0.08 * b, 0.24 * math.cos(ph), 0.0)
            elif cname in ("walk", "run"):
                run = cname == "run"
                ph = (k / cnt) * math.tau
                s, c = math.sin(ph), math.cos(ph)
                la = 0.68 if run else 0.40
                trn["pelvis"] = (0.0, (0.09 if run else 0.03) * abs(s), 0.0)
                rot["chest"] = (0.18 if run else 0.06, 0.16 * s, 0.0)
                rot["leg_L"] = (-la * s, 0.0, 0.0)
                rot["leg_R"] = (la * s, 0.0, 0.0)
                rot["arm_L"] = (la * 0.8 * s, 0.0, 0.0)
                rot["arm_R"] = (-la * 0.8 * s, 0.0, 0.0)
                rot["tail"] = (-0.15, 0.28 * s, 0.0)
            elif cname == "attack":  # Pouncing dual scythe-rake (release at step 9 / 15)
                u = k / max(1, cnt - 1)
                if u < 0.45:
                    w = u / 0.45
                    trn["pelvis"] = (0.0, -0.08 * w, -0.12 * w)
                    rot["chest"] = (-0.34 * w, 0.0, 0.0)
                    rot["arm_L"] = (-0.95 * w, 0.35 * w, -0.45 * w)
                    rot["arm_R"] = (-0.95 * w, -0.35 * w, 0.45 * w)
                else:
                    w = math.sin(((u - 0.45) / 0.55) * math.pi)
                    trn["pelvis"] = (0.0, 0.16 * w, 0.32 * w)
                    rot["chest"] = (0.38 * w, 0.0, 0.0)
                    rot["arm_L"] = (0.75 * w, -0.42 * w, 0.25 * w)
                    rot["arm_R"] = (0.75 * w, 0.42 * w, -0.25 * w)
            elif cname == "pain":
                u = math.sin(((k + 1) / (cnt + 1)) * math.pi)
                rot["chest"] = (-0.35 * u, 0.22 * u, 0.12 * u)
                rot["arm_L"] = (-0.50 * u, 0.0, -0.40 * u)
            elif cname == "death":
                u = k / max(1, cnt - 1)
                us = u * u * (3.0 - 2.0 * u)
                rot["pelvis"] = (0.15 * us, 0.10 * us, 1.48 * us)
                rot["arm_L"] = (0.35 * us, -0.30 * us, 0.35 * us)
                rot["arm_R"] = (0.40 * us, 0.30 * us, -0.35 * us)
                rot["leg_L"] = (-0.45 * us, 0.0, 0.0)
            return rig.evaluate(pos, nrm, rot, trn, ground_clamp=True)

        return deform

    export_rigged_character(obj, out_dir / "fiend.mdl", shader, 69, make_anim)


# ---------------------------------------------------------------------------
# 3. COLOSSAL 3.3M SHAMBLER TITAN (`shambler.mdl`, 94 frames)
# Clips: stand={0,17}, walk={17,12}, run={29,6}, attack={65,12}, pain={77,6}, death={83,11}
# ---------------------------------------------------------------------------
def build_shambler(out_dir: pathlib.Path) -> None:
    sb.reset_scene()
    mb, mb_obj = sb.new_metaball("ShamblerMeta", resolution=0.026)
    # Towering 3.32m Yeti-Golem Apex Behemoth!
    sb.add_meta_ellipsoid(mb, (0.0, 1.45, -0.06), (0.42, 0.34, 0.34), stiffness=2.0)  # pelvis
    sb.add_meta_ellipsoid(mb, (0.0, 2.25, 0.06), (0.68, 0.56, 0.48), stiffness=2.0)   # massive gorilla torso
    sb.add_meta_ellipsoid(mb, (0.0, 2.86, 0.26), (0.38, 0.36, 0.40), stiffness=2.0)   # eyeless head
    sb.add_meta_ellipsoid(mb, (0.0, 2.78, 0.56), (0.26, 0.22, 0.22), stiffness=2.3, negative=True)  # gaping maw cavity!

    claws = []
    for tag, s in (("L", 1.0), ("R", -1.0)):
        # Pillar-like hindlegs on Y = 0
        sb.add_meta_capsule(mb, (s * 0.34, 1.40, -0.04), (s * 0.38, 0.72, 0.06), 0.24, stiffness=2.0)
        sb.add_meta_capsule(mb, (s * 0.38, 0.72, 0.06), (s * 0.38, 0.14, -0.02), 0.20, stiffness=2.0)
        sb.add_meta_ellipsoid(mb, (s * 0.39, 0.10, 0.12), (0.20, 0.10, 0.26), stiffness=2.1)
        # Colossal knuckle-dragging / claw-slashing ape arms
        sh = (s * 0.72, 2.42, 0.04)
        el = (s * 0.94, 1.72, 0.08)
        wr = (s * 0.78, 1.24, 0.48)
        sb.add_meta_capsule(mb, (s * 0.40, 2.38, 0.04), sh, 0.26, stiffness=2.0)
        sb.add_meta_capsule(mb, sh, el, 0.25, stiffness=2.0)
        sb.add_meta_capsule(mb, el, wr, 0.23, stiffness=2.0)
        sb.add_meta_ellipsoid(mb, wr, (0.18, 0.16, 0.20), stiffness=2.1)
        claws.append((s, wr))

    obj = sb.remesh_metaball(
        mb, mb_obj, voxel_size=0.028, target_faces=2200,
        sculpt_fn=lambda c, _n: (0.009 * (sb.ridged3_np(c[:, 0] * 7.0, c[:, 1] * 9.0, c[:, 2] * 7.0) - 0.35)).astype(np.float32),
    )
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    ml = bm.faces.layers.int.new("mat_id")
    for f in bm.faces:
        # Blood-stained lower forearms & maw vs pale yeti-bone hide!
        cent = f.calc_center_median()
        if (cent.y > 2.55 and cent.z > 0.34) or (abs(cent.x) > 0.58 and cent.y < 1.55 and cent.z > 0.22):
            f[ml] = MAT_FLESH
        else:
            f[ml] = MAT_ARMOR_PRI

    # Iron chest-chain harness, dorsal spine crags, ring of colossal fangs, wrist shackles & arc-glow claws!
    for s in (-1.0, 1.0):
        add_cylinder(bm, ml, (s * 0.56, 2.55, 0.22), (0.0, 2.02, 0.46), 0.055, 0.055, MAT_ARMOR_SEC, sides=10, rings=6, corrugate=0.22)
        add_cylinder(bm, ml, (s * 0.54, 2.52, -0.22), (0.0, 2.02, -0.38), 0.055, 0.055, MAT_ARMOR_SEC, sides=10, rings=6, corrugate=0.22)
    for k in range(5):
        add_cylinder(bm, ml, (0.0, 2.65 - k * 0.22, -0.34), (0.0, 2.75 - k * 0.22, -0.56), 0.075 - k * 0.008, 0.012, MAT_BONE_HORN, sides=7)
    for k in range(7):
        ang = (k / 6.0 - 0.5) * 2.2
        fx = math.sin(ang) * 0.24
        fz = 0.48 + math.cos(ang) * 0.14
        add_cylinder(bm, ml, (fx, 2.98, fz), (fx * 0.9, 2.81, fz + 0.02), 0.032, 0.005, MAT_BONE_HORN, sides=7)
        add_cylinder(bm, ml, (fx * 0.92, 2.58, fz), (fx * 0.85, 2.74, fz + 0.02), 0.030, 0.005, MAT_BONE_HORN, sides=7)
    for s, (wx, wy, wz) in claws:
        add_cylinder(bm, ml, (wx, wy + 0.08, wz - 0.08), (wx, wy + 0.16, wz - 0.12), 0.24, 0.24, MAT_ARMOR_SEC, sides=14)
        add_ellipsoid(bm, ml, (wx - s * 0.05, wy, wz + 0.14), (0.055, 0.055, 0.055), MAT_GLOW_EYE, segments=10, rings=8)
        for sp_x in (-0.10, -0.03, 0.04, 0.11):
            add_cylinder(bm, ml, (wx + sp_x, wy - 0.04, wz + 0.10), (wx + sp_x * 0.8 - s * 0.06, wy - 0.24, wz + 0.38), 0.042, 0.005, MAT_CHROME_BLADE, sides=7)
        # Dorsal Tesla-shackle lightning spires on shoulders (`Y` up to `3.32m`!)
        add_cylinder(bm, ml, (s * 0.48, 2.68, -0.10), (s * 0.62, 3.30, -0.24), 0.065, 0.022, MAT_ARMOR_SEC, sides=10)
        add_ellipsoid(bm, ml, (s * 0.62, 3.30, -0.24), (0.048, 0.048, 0.048), MAT_GLOW_EYE, segments=10, rings=8)

    obj = finalize_character(obj, bm, target_tris=3300)
    shader = make_character_shader(
        pri_lo=(0.32, 0.30, 0.26), pri_hi=(0.74, 0.71, 0.64),
        cloth_lo=(0.14, 0.12, 0.10), cloth_hi=(0.30, 0.26, 0.22),
        flesh_lo=(0.24, 0.025, 0.025), flesh_hi=(0.56, 0.09, 0.08),
        glow_col=(0.28, 0.88, 1.00),
        metallic_pri=False,
    )
    clips = {"stand": (0, 17), "walk": (17, 12), "run": (29, 6), "attack": (65, 12), "pain": (77, 6), "death": (83, 11)}

    def make_anim(rp: np.ndarray):
        rig = ArticulatedRig(rp)
        rig.add_bone("pelvis", None, (0.0, 1.45, -0.06), (0.0, 1.85, 0.0), 0.55, gain=1.1)
        rig.add_bone("chest", "pelvis", (0.0, 1.85, 0.0), (0.0, 2.70, 0.10), 0.72, gain=1.25)
        rig.add_bone("head", "chest", (0.0, 2.70, 0.16), (0.0, 3.15, 0.50), 0.48, gain=1.4)
        for tag, s in (("L", 1.0), ("R", -1.0)):
            rig.add_bone(f"arm_{tag}", "chest", (s * 0.72, 2.42, 0.04), (s * 0.78, 1.05, 0.75), 0.48, gain=1.55)
            rig.add_bone(f"leg_{tag}", "pelvis", (s * 0.34, 1.40, -0.04), (s * 0.39, 0.04, 0.12), 0.40, gain=1.55)
        rig.finalize_weights()

        def deform(f: int, pos: np.ndarray, nrm: np.ndarray):
            cname, k, cnt = which_clip(f, clips)
            rot: dict[str, tuple[float, float, float]] = {}
            trn: dict[str, tuple[float, float, float]] = {}
            if cname == "stand":
                ph = (k / cnt) * math.tau
                b = math.sin(ph)
                trn["pelvis"] = (0.0, 0.03 * b, 0.0)
                rot["chest"] = (0.05 * b, 0.06 * math.sin(ph + 0.5), 0.0)
                rot["arm_L"] = (0.06 * b, 0.0, -0.05 * b)
                rot["arm_R"] = (-0.06 * b, 0.0, 0.05 * b)
            elif cname in ("walk", "run"):
                run = cname == "run"
                ph = (k / cnt) * math.tau
                s, c = math.sin(ph), math.cos(ph)
                la = 0.52 if run else 0.32
                trn["pelvis"] = (0.05 * s, (0.08 if run else 0.04) * abs(c), 0.0)
                rot["chest"] = (0.14 if run else 0.06, 0.16 * s, -0.06 * s)
                rot["leg_L"] = (-la * s, 0.0, 0.0)
                rot["leg_R"] = (la * s, 0.0, 0.0)
                rot["arm_L"] = (la * 0.9 * s, 0.0, 0.0)
                rot["arm_R"] = (-la * 0.9 * s, 0.0, 0.0)
            elif cname == "attack":  # Overhead lightning-arc conjuration -> twin thunderbolt hurl at 5 & 8!
                u = k / max(1, cnt - 1)
                if u < 0.42:
                    w = u / 0.42
                    rot["chest"] = (-0.22 * w, 0.0, 0.0)
                    rot["arm_L"] = (-1.35 * w, 0.35 * w, -0.25 * w)
                    rot["arm_R"] = (-1.35 * w, -0.35 * w, 0.25 * w)
                else:
                    w = math.sin(((u - 0.42) / 0.58) * math.pi)
                    rot["chest"] = (0.28 * w, 0.0, 0.0)
                    rot["arm_L"] = (-0.45 * w, -0.45 * w, 0.15 * w)
                    rot["arm_R"] = (-0.45 * w, 0.45 * w, -0.15 * w)
            elif cname == "pain":
                u = math.sin(((k + 1) / (cnt + 1)) * math.pi)
                rot["chest"] = (-0.28 * u, 0.18 * u, 0.10 * u)
            elif cname == "death":
                u = k / max(1, cnt - 1)
                us = u * u * (3.0 - 2.0 * u)
                rot["pelvis"] = (-1.45 * us, 0.12 * us, 0.10 * us)
                rot["arm_L"] = (-0.65 * us, 0.0, -0.55 * us)
                rot["arm_R"] = (-0.65 * us, 0.0, 0.55 * us)
            return rig.evaluate(pos, nrm, rot, trn, ground_clamp=True)

        return deform

    export_rigged_character(obj, out_dir / "shambler.mdl", shader, 94, make_anim)


# ---------------------------------------------------------------------------
# 4. WINGED BIOMECHANICAL SCRAG / WIZARD (`wizard.mdl`, 54 frames)
# Clips: stand={0,15}, walk/run={15,14}, attack={29,13}, pain={42,4}, death={46,8}
# ---------------------------------------------------------------------------
def build_wizard(out_dir: pathlib.Path) -> None:
    sb.reset_scene()
    mb, mb_obj = sb.new_metaball("WizardMeta", resolution=0.015)
    # Airborne manta-wyvern horror (`Y ~ 1.10m` center while flying + Garrison hover +0.38m -> 1.5m eye level!)
    sb.add_meta_ellipsoid(mb, (0.0, 1.15, 0.18), (0.16, 0.16, 0.28), stiffness=2.0)
    sb.add_meta_ellipsoid(mb, (0.0, 1.24, 0.46), (0.13, 0.14, 0.18), stiffness=2.0)
    sb.add_meta_curve(mb, [(0.0, 1.10, -0.06), (0.0, 0.86, -0.38), (0.0, 0.52, -0.58), (0.0, 0.24, -0.44)], 0.11, 0.018, segs=14)
    # Ribbed bat/manta wings spanning X in [-0.84, +0.84]
    for s in (-1.0, 1.0):
        sb.add_meta_capsule(mb, (s * 0.12, 1.20, 0.18), (s * 0.52, 1.34, 0.06), 0.056, stiffness=2.0)
        sb.add_meta_capsule(mb, (s * 0.52, 1.34, 0.06), (s * 0.84, 1.22, -0.18), 0.038, stiffness=2.0)
        sb.add_meta_ellipsoid(mb, (s * 0.46, 1.22, -0.04), (0.34, 0.026, 0.24), rot_euler=(0.0, -s * 0.25, -s * 0.15), stiffness=2.1)

    obj = sb.remesh_metaball(
        mb, mb_obj, voxel_size=0.015, target_faces=1900,
        sculpt_fn=lambda c, _n: (0.003 * np.sin(c[:, 0] * 32.0 + c[:, 2] * 32.0)).astype(np.float32),
    )
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    ml = bm.faces.layers.int.new("mat_id")
    for f in bm.faces:
        f[ml] = MAT_FLESH

    # Glowing toxic-green acid sac, lamprey fangs, wing-claw spurs & tail stinger!
    add_ellipsoid(bm, ml, (0.0, 1.02, 0.24), (0.095, 0.085, 0.14), MAT_GLOW_EYE, segments=14, rings=10)
    for k in range(8):
        ang = (k / 8.0) * math.tau
        add_cylinder(bm, ml, (math.cos(ang) * 0.075, 1.22 + math.sin(ang) * 0.075, 0.61), (math.cos(ang) * 0.04, 1.22 + math.sin(ang) * 0.04, 0.70), 0.012, 0.002, MAT_CHROME_BLADE, sides=6)
    for s in (-1.0, 1.0):
        add_cylinder(bm, ml, (s * 0.52, 1.34, 0.06), (s * 0.56, 1.42, 0.20), 0.022, 0.003, MAT_BONE_HORN, sides=7)
        add_ellipsoid(bm, ml, (s * 0.085, 1.28, 0.56), (0.018, 0.018, 0.018), MAT_GLOW_EYE, segments=8, rings=6)
    add_cylinder(bm, ml, (0.0, 0.26, -0.45), (0.0, 0.16, -0.32), 0.024, 0.002, MAT_CHROME_BLADE, sides=7)

    bmesh.ops.triangulate(bm, faces=bm.faces[:])
    bm.to_mesh(obj.data)
    bm.free()
    obj.data.update()

    shader = make_character_shader(
        pri_lo=(0.14, 0.16, 0.11), pri_hi=(0.42, 0.46, 0.32),
        cloth_lo=(0.12, 0.14, 0.09), cloth_hi=(0.30, 0.34, 0.22),
        flesh_lo=(0.26, 0.24, 0.16), flesh_hi=(0.64, 0.59, 0.44),
        glow_col=(0.32, 0.98, 0.18),
    )
    clips = {"stand": (0, 15), "walk": (15, 14), "attack": (29, 13), "pain": (42, 4), "death": (46, 8)}

    def make_anim(rp: np.ndarray):
        rig = ArticulatedRig(rp)
        rig.add_bone("core", None, (0.0, 1.15, 0.18), (0.0, 1.26, 0.62), 0.30, gain=1.2)
        rig.add_bone("wing_L", "core", (0.14, 1.20, 0.14), (0.86, 1.24, -0.18), 0.36, gain=1.6)
        rig.add_bone("wing_R", "core", (-0.14, 1.20, 0.14), (-0.86, 1.24, -0.18), 0.36, gain=1.6)
        rig.add_bone("tail", "core", (0.0, 1.05, -0.08), (0.0, 0.18, -0.45), 0.34, gain=1.5)
        rig.finalize_weights()

        def deform(f: int, pos: np.ndarray, nrm: np.ndarray):
            cname, k, cnt = which_clip(f, clips)
            rot: dict[str, tuple[float, float, float]] = {}
            trn: dict[str, tuple[float, float, float]] = {}
            on_ground = False
            if cname in ("stand", "walk"):
                ph = (k / cnt) * math.tau
                flap = math.sin(ph) * (0.58 if cname == "walk" else 0.42)
                trn["core"] = (0.0, -0.06 * math.sin(ph), 0.0)
                rot["wing_L"] = (0.0, 0.0, flap)
                rot["wing_R"] = (0.0, 0.0, -flap)
                rot["tail"] = (0.18 * math.cos(ph), 0.25 * math.sin(ph), 0.0)
            elif cname == "attack":  # Tail curls forward + acid-spit pulse at 5 & 9
                u = k / max(1, cnt - 1)
                spit = math.sin(u * math.tau * 1.5)
                rot["core"] = (0.18 * abs(spit), 0.0, 0.0)
                rot["wing_L"] = (0.0, -0.25 * abs(spit), 0.38 * spit)
                rot["wing_R"] = (0.0, 0.25 * abs(spit), -0.38 * spit)
                rot["tail"] = (0.65 * math.sin(u * math.pi), 0.0, 0.0)
            elif cname == "pain":
                u = math.sin(((k + 1) / (cnt + 1)) * math.pi)
                rot["core"] = (-0.38 * u, 0.25 * u, 0.20 * u)
            elif cname == "death":  # Spirals down and flattens onto Y = 0!
                u = k / max(1, cnt - 1)
                us = u * u * (3.0 - 2.0 * u)
                trn["core"] = (0.0, -0.95 * us, 0.0)
                rot["core"] = (0.35 * us, 0.45 * us, 0.25 * us)
                rot["wing_L"] = (0.0, 0.0, -0.45 * us)
                rot["wing_R"] = (0.0, 0.0, 0.45 * us)
                on_ground = u > 0.85
            return rig.evaluate(pos, nrm, rot, trn, ground_clamp=on_ground)

        return deform

    export_rigged_character(obj, out_dir / "wizard.mdl", shader, 54, make_anim)


# ---------------------------------------------------------------------------
# 5. VOLATILE ABYSSAL TARSPAWN (`tarbaby.mdl`, 61 frames)
# Clips: stand={0,1}, walk={0,12}, run={25,12}, attack={50,6}, pain={56,4}, death={60,1}
# ---------------------------------------------------------------------------
def build_tarbaby(out_dir: pathlib.Path) -> None:
    sb.reset_scene()
    mb, mb_obj = sb.new_metaball("TarbabyMeta", resolution=0.014)
    sb.add_meta_ellipsoid(mb, (0.0, 0.42, 0.0), (0.42, 0.38, 0.44), stiffness=2.0)
    sb.add_meta_ellipsoid(mb, (0.0, 0.72, -0.04), (0.28, 0.28, 0.28), stiffness=2.0)
    sb.add_meta_ellipsoid(mb, (0.0, 0.50, 0.36), (0.14, 0.20, 0.16), stiffness=2.4, negative=True)  # vertical fanged maw!
    for k in range(7):
        ang = (k / 7.0) * math.tau
        rx, rz = math.cos(ang), math.sin(ang)
        sb.add_meta_curve(
            mb,
            [(rx * 0.30, 0.16, rz * 0.30), (rx * 0.48, 0.08, rz * 0.48), (rx * 0.56, 0.14, rz * 0.56)],
            0.085, 0.025, segs=6,
        )

    obj = sb.remesh_metaball(
        mb, mb_obj, voxel_size=0.014, target_faces=2000,
        sculpt_fn=lambda c, _n: (0.012 * (sb.fbm3_np(c[:, 0] * 11.0, c[:, 1] * 11.0, c[:, 2] * 11.0) - 0.45)).astype(np.float32),
    )
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    ml = bm.faces.layers.int.new("mat_id")
    for f in bm.faces:
        f[ml] = MAT_ARMOR_PRI

    # Glowing volatile molten-violet pustules & jagged maw fangs!
    for px, py, pz, pr in (
        (0.24, 0.64, 0.14, 0.065), (-0.22, 0.58, 0.18, 0.058),
        (0.05, 0.86, 0.08, 0.072), (-0.18, 0.72, -0.22, 0.068),
        (0.26, 0.46, -0.20, 0.062), (0.0, 0.50, 0.26, 0.075),
    ):
        add_ellipsoid(bm, ml, (px, py, pz), (pr, pr, pr), MAT_GLOW_EYE, segments=12, rings=8)
    for k in range(5):
        fy = 0.36 + k * 0.07
        for s in (-1.0, 1.0):
            add_cylinder(bm, ml, (s * 0.12, fy, 0.34), (s * 0.03, fy, 0.38), 0.016, 0.002, MAT_BONE_HORN, sides=6)

    obj = finalize_character(obj, bm, target_tris=2600)
    shader = make_character_shader(
        pri_lo=(0.03, 0.025, 0.045), pri_hi=(0.18, 0.12, 0.24),
        cloth_lo=(0.04, 0.03, 0.06), cloth_hi=(0.16, 0.10, 0.22),
        flesh_lo=(0.12, 0.04, 0.16), flesh_hi=(0.34, 0.12, 0.42),
        glow_col=(0.88, 0.24, 1.00),
    )
    clips = {"walk": (0, 12), "run": (25, 12), "attack": (50, 6), "pain": (56, 4), "death": (60, 1)}

    def deform(f: int, pos: np.ndarray, nrm: np.ndarray):
        cname, k, cnt = which_clip(f, clips)
        p = pos.copy()
        if cname == "walk":
            ph = (k / cnt) * math.tau
            sq = 1.0 + 0.14 * math.sin(ph)
            p[:, 1] *= sq
            p[:, 0] /= math.sqrt(sq)
            p[:, 2] = p[:, 2] / math.sqrt(sq) + 0.06 * math.sin(ph) * p[:, 1]
        elif cname == "run":  # Elastic bouncing hop!
            ph = (k / cnt) * math.tau
            hop = max(0.0, math.sin(ph))
            sq = 1.0 + 0.22 * math.sin(ph - 0.4)
            p[:, 1] = p[:, 1] * sq + 0.28 * hop
            p[:, 0] /= math.sqrt(sq)
            p[:, 2] /= math.sqrt(sq)
        elif cname == "attack":
            u = k / max(1, cnt - 1)
            lunge = math.sin(u * math.pi)
            p[:, 2] += 0.34 * lunge * np.clip(p[:, 1], 0.0, 1.2)
            p[:, 1] = p[:, 1] * (1.0 - 0.15 * lunge) + 0.22 * lunge
        elif cname == "pain":
            u = math.sin(((k + 1) / (cnt + 1)) * math.pi)
            p[:, 1] *= 1.0 - 0.24 * u
            p[:, 0] *= 1.0 + 0.16 * u
            p[:, 2] *= 1.0 + 0.16 * u
        elif cname == "death":
            p *= 1.22
            p[:, 1] -= float(p[:, 1].min())
        return p, None

    sb.export_smd2_animated(obj, out_dir / "tarbaby.mdl", 512, shader, frame_count=61, deform_fn=deform, coord_fn=to_engine_coords)


# ---------------------------------------------------------------------------
# 6. ABYSSAL ARMORED ROTFISH (`fish.mdl`, 66 frames)
# Clips: attack={0,18}, death={18,21}, swim={39,18}, pain={57,9}; Y in [0.22, 1.20]
# ---------------------------------------------------------------------------
def build_fish(out_dir: pathlib.Path) -> None:
    sb.reset_scene()
    mb, mb_obj = sb.new_metaball("FishMeta", resolution=0.016)
    cy = 0.72
    sb.add_meta_ellipsoid(mb, (0.0, cy, 0.22), (0.20, 0.30, 0.52), stiffness=2.0)
    sb.add_meta_capsule(mb, (0.0, cy + 0.05, 0.54), (0.0, cy + 0.04, 0.82), 0.15, stiffness=2.0)  # armored snout
    sb.add_meta_capsule(mb, (0.0, cy - 0.11, 0.52), (0.0, cy - 0.06, 0.88), 0.12, stiffness=2.1)  # jutting underbite jaw!
    sb.add_meta_curve(mb, [(0.0, cy, -0.22), (0.0, cy, -0.72), (0.0, cy, -1.24)], 0.18, 0.045, segs=12)

    obj = sb.remesh_metaball(
        mb, mb_obj, voxel_size=0.016, target_faces=1700,
        sculpt_fn=lambda c, _n: (0.004 * np.sin(c[:, 2] * 48.0 + c[:, 1] * 24.0)).astype(np.float32),
    )
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    ml = bm.faces.layers.int.new("mat_id")
    for f in bm.faces:
        f[ml] = MAT_ARMOR_PRI

    # Spiny dorsal fin, caudal tail-fan, pectoral fins, angler bioluminescent lure & needle fangs!
    for k in range(7):
        fz = 0.30 - k * 0.14
        fh = 0.26 - abs(k - 2) * 0.032
        add_cylinder(bm, ml, (0.0, cy + 0.22 - k * 0.018, fz), (0.0, cy + 0.22 + fh, fz - 0.08), 0.022, 0.003, MAT_BONE_HORN, sides=6)
    # Forked caudal tail fin (`Z` back to `-1.58`)
    for s in (-1.0, 1.0):
        add_beveled_box(bm, ml, (0.0, cy + s * 0.18, -1.38), (0.022, 0.34, 0.34), MAT_CLOTH_UND, bevel=0.005, rot_euler=(-s * 0.45, 0.0, 0.0))
        add_beveled_box(bm, ml, (s * 0.26, cy - 0.12, 0.26), (0.28, 0.022, 0.20), MAT_CLOTH_UND, bevel=0.004, rot_euler=(0.2, -s * 0.4, -s * 0.35))
        add_ellipsoid(bm, ml, (s * 0.13, cy + 0.08, 0.72), (0.028, 0.030, 0.030), MAT_GLOW_EYE, segments=10, rings=8)
        for fk in range(5):
            tz = 0.88 - fk * 0.065
            add_cylinder(bm, ml, (s * 0.075, cy - 0.05, tz), (s * 0.065, cy + 0.05, tz + 0.01), 0.014, 0.002, MAT_CHROME_BLADE, sides=6)
    # Angler lurearching over snout!
    add_cylinder(bm, ml, (0.0, cy + 0.18, 0.62), (0.0, cy + 0.38, 0.86), 0.016, 0.008, MAT_BONE_HORN, sides=7)
    add_ellipsoid(bm, ml, (0.0, cy + 0.36, 0.90), (0.036, 0.036, 0.036), MAT_GLOW_EYE, segments=10, rings=8)

    bmesh.ops.triangulate(bm, faces=bm.faces[:])
    bm.to_mesh(obj.data)
    bm.free()
    obj.data.update()

    shader = make_character_shader(
        pri_lo=(0.08, 0.13, 0.12), pri_hi=(0.34, 0.46, 0.40),
        cloth_lo=(0.12, 0.18, 0.14), cloth_hi=(0.36, 0.48, 0.38),
        flesh_lo=(0.24, 0.10, 0.10), flesh_hi=(0.52, 0.26, 0.22),
        glow_col=(0.25, 0.98, 0.78),
    )
    clips = {"attack": (0, 18), "death": (18, 21), "swim": (39, 18), "pain": (57, 9)}

    def deform(f: int, pos: np.ndarray, nrm: np.ndarray):
        cname, k, cnt = which_clip(f, clips)
        p = pos.copy()
        if cname in ("swim", "attack"):
            freq = 2.0 if cname == "attack" else 1.0
            ph = (k / cnt) * math.tau * freq
            # Travelling lateral S-wave increasing cleanly from snout (+0.9) to tail (-1.6)!
            tail_w = np.clip((0.85 - p[:, 2]) / 2.4, 0.0, 1.0) ** 1.4
            amp = 0.28 if cname == "attack" else 0.19
            p[:, 0] += amp * tail_w * np.sin(ph - p[:, 2] * 2.6)
            if cname == "attack":
                lunge = math.sin((k / max(1, cnt - 1)) * math.pi * 2.0)
                p[:, 2] += 0.14 * abs(lunge)
        elif cname == "pain":
            u = math.sin(((k + 1) / (cnt + 1)) * math.pi)
            p[:, 0] += 0.22 * u * np.sin(p[:, 2] * 3.5)
        elif cname == "death":  # Rolls belly-up (`pi` around Z) while drifting slightly
            u = min(1.0, (k / max(1, cnt - 1)) * 1.15)
            us = u * u * (3.0 - 2.0 * u)
            ang = math.pi * us
            ca, sa = math.cos(ang), math.sin(ang)
            dy = p[:, 1] - cy
            px = p[:, 0].copy()
            p[:, 0] = ca * px - sa * dy
            p[:, 1] = cy + (sa * px + ca * dy) - 0.12 * us
        return p, None

    sb.export_smd2_animated(obj, out_dir / "fish.mdl", 512, shader, frame_count=66, deform_fn=deform, coord_fn=to_engine_coords)


# ---------------------------------------------------------------------------
# 7. COLOSSAL MAGMA TITAN CHTHON (`boss.mdl`, 90 frames, Y in [0.0, 8.3], * 0.67 = 5.5m)
# Clips: stand={17,12}, death={48,9}, attack={57,23}, pain={80,10}
# ---------------------------------------------------------------------------
def build_boss(out_dir: pathlib.Path) -> None:
    sb.reset_scene()
    mb, mb_obj = sb.new_metaball("ChthonMeta", resolution=0.065)
    # Churning lava skirt at Y=0..1.4 + colossal volcanic torso rising to Y=8.2!
    sb.add_meta_ellipsoid(mb, (0.0, 0.75, 0.0), (2.4, 0.85, 2.2), stiffness=2.0)
    sb.add_meta_capsule(mb, (0.0, 1.1, -0.2), (0.0, 4.8, 0.2), 1.35, stiffness=2.0)
    sb.add_meta_ellipsoid(mb, (0.0, 4.9, 0.25), (2.1, 1.6, 1.4), stiffness=2.0)
    sb.add_meta_ellipsoid(mb, (0.0, 6.8, 0.55), (1.05, 1.15, 1.10), stiffness=2.0)
    sb.add_meta_ellipsoid(mb, (0.0, 6.5, 1.35), (0.55, 0.45, 0.50), stiffness=2.3, negative=True)

    for tag, s in (("L", 1.0), ("R", -1.0)):
        sh = (s * 2.35, 5.4, 0.2)
        el = (s * 3.35, 4.1, 0.7)
        wr = (s * 2.75, 4.4, 2.2)
        sb.add_meta_capsule(mb, (s * 1.2, 5.3, 0.2), sh, 0.78, stiffness=2.0)
        sb.add_meta_capsule(mb, sh, el, 0.72, stiffness=2.0)
        sb.add_meta_capsule(mb, el, wr, 0.64, stiffness=2.0)
        sb.add_meta_ellipsoid(mb, wr, (0.52, 0.48, 0.56), stiffness=2.1)

    obj = sb.remesh_metaball(
        mb, mb_obj, voxel_size=0.075, target_faces=2400,
        sculpt_fn=lambda c, _n: (0.045 * (sb.ridged3_np(c[:, 0] * 1.8, c[:, 1] * 1.8, c[:, 2] * 1.8) - 0.35)).astype(np.float32),
    )
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    ml = bm.faces.layers.int.new("mat_id")
    for f in bm.faces:
        cent = f.calc_center_median()
        # Molten magma veins in deep recesses / lava pool base / roaring furnace maw!
        if cent.y < 0.85 or (cent.y > 6.1 and cent.y < 6.9 and cent.z > 0.95):
            f[ml] = MAT_GLOW_EYE
        else:
            f[ml] = MAT_ARMOR_PRI

    # Towering basalt crown horns, shoulder volcanic crags, molten chest core & giant claws!
    add_ellipsoid(bm, ml, (0.0, 4.9, 1.52), (0.52, 0.68, 0.24), MAT_GLOW_EYE, segments=14, rings=10)
    for s in (-1.0, 1.0):
        add_cylinder(bm, ml, (s * 0.72, 7.3, 0.4), (s * 1.65, 8.35, -0.2), 0.32, 0.04, MAT_BONE_HORN, sides=10)
        add_cylinder(bm, ml, (s * 2.2, 5.9, 0.1), (s * 2.9, 7.1, -0.3), 0.36, 0.05, MAT_ARMOR_SEC, sides=10)
        add_ellipsoid(bm, ml, (s * 0.44, 7.05, 1.38), (0.14, 0.11, 0.14), MAT_GLOW_EYE, segments=10, rings=8)
        for sp_x in (-0.32, 0.0, 0.32):
            add_cylinder(bm, ml, (s * 2.75 + sp_x, 4.35, 2.45), (s * 2.55 + sp_x * 0.8, 3.85, 3.35), 0.16, 0.02, MAT_BONE_HORN, sides=7)

    obj = finalize_character(obj, bm, target_tris=3600)

    def chthon_shader(pos: np.ndarray, norm: np.ndarray, ao: np.ndarray, curv: np.ndarray, mat: np.ndarray):
        base_fn = make_character_shader(
            pri_lo=(0.045, 0.032, 0.028), pri_hi=(0.24, 0.14, 0.10),
            cloth_lo=(0.12, 0.05, 0.03), cloth_hi=(0.36, 0.14, 0.06),
            flesh_lo=(0.32, 0.08, 0.03), flesh_hi=(0.75, 0.28, 0.08),
            glow_col=(1.00, 0.38, 0.05),
            metallic_pri=False,
        )
        rgb, height, glow = base_fn(pos, norm, ao, curv, mat)
        px, py, pz = pos[:, :, 0], pos[:, :, 1], pos[:, :, 2]
        # Branching incandescent magma cracks pulsing across Chthon's cracked obsidian skin & deep cavities!
        cracks = sb.ridged3_np(px * 2.4, py * 2.4, pz * 2.4, octaves=3)
        lava_vein = (mat == MAT_ARMOR_PRI) & ((cracks > 0.72) | ((ao < 0.42) & (cracks > 0.56)))
        if np.any(lava_vein):
            heat = np.clip((cracks - 0.56) * 3.2, 0.2, 1.0)
            c_lava = np.stack([np.ones_like(heat), 0.22 + 0.52 * heat, 0.03 + 0.12 * (heat ** 2)], axis=2)
            rgb[lava_vein] = c_lava[lava_vein]
            height[lava_vein] = 0.24
            glow[lava_vein] = np.uint32(1)
        return rgb, height, glow

    shader = chthon_shader
    clips = {"stand": (17, 12), "death": (48, 9), "attack": (57, 23), "pain": (80, 10)}

    def make_anim(rp: np.ndarray):
        rig = ArticulatedRig(rp)
        rig.add_bone("base", None, (0.0, 0.5, 0.0), (0.0, 2.4, 0.0), 2.4, gain=1.2)
        rig.add_bone("torso", "base", (0.0, 2.5, 0.0), (0.0, 6.0, 0.3), 2.2, gain=1.3)
        rig.add_bone("head", "torso", (0.0, 6.0, 0.4), (0.0, 8.3, 0.5), 1.5, gain=1.45)
        rig.add_bone("arm_L", "torso", (2.35, 5.4, 0.2), (2.75, 4.0, 3.2), 1.5, gain=1.6)
        rig.add_bone("arm_R", "torso", (-2.35, 5.4, 0.2), (-2.75, 4.0, 3.2), 1.5, gain=1.6)
        rig.finalize_weights()

        def deform(f: int, pos: np.ndarray, nrm: np.ndarray):
            cname, k, cnt = which_clip(f, clips)
            rot: dict[str, tuple[float, float, float]] = {}
            trn: dict[str, tuple[float, float, float]] = {}
            clamp = True
            if cname == "stand":
                ph = (k / cnt) * math.tau
                b = math.sin(ph)
                rot["torso"] = (0.06 * b, 0.10 * math.sin(ph + 0.7), 0.0)
                rot["head"] = (-0.05 * b, 0.14 * math.cos(ph), 0.0)
                rot["arm_L"] = (0.12 * b, 0.0, -0.08 * b)
                rot["arm_R"] = (-0.12 * b, 0.0, 0.08 * b)
            elif cname == "attack":  # Alternating colossal right-hand (step 7) & left-hand (step 17) lava-boulder hurls!
                u = k / max(1, cnt - 1)
                h1 = math.sin(np.clip(u / 0.5, 0.0, 1.0) * math.pi)
                h2 = math.sin(np.clip((u - 0.45) / 0.55, 0.0, 1.0) * math.pi)
                rot["torso"] = (0.18 * (h1 + h2), 0.28 * h1 - 0.28 * h2, 0.0)
                rot["arm_R"] = (-0.95 * math.sin(np.clip(u / 0.28, 0.0, 1.0) * math.pi) + 0.65 * h1, 0.25 * h1, 0.0)
                rot["arm_L"] = (-0.95 * math.sin(np.clip((u - 0.42) / 0.28, 0.0, 1.0) * math.pi) + 0.65 * h2, -0.25 * h2, 0.0)
            elif cname == "pain":
                u = math.sin(((k + 1) / (cnt + 1)) * math.pi)
                rot["torso"] = (-0.28 * u, 0.20 * u, 0.10 * u)
                rot["head"] = (-0.35 * u, 0.0, 0.0)
            elif cname == "death":  # Sinks roaring back into the molten pit!
                clamp = False
                u = k / max(1, cnt - 1)
                us = u * u * (3.0 - 2.0 * u)
                trn["base"] = (0.0, -4.8 * us, 0.0)
                rot["torso"] = (-0.42 * us, 0.25 * us, 0.0)
                rot["arm_L"] = (-0.85 * us, 0.0, -0.35 * us)
                rot["arm_R"] = (-0.85 * us, 0.0, 0.35 * us)
            return rig.evaluate(pos, nrm, rot, trn, ground_clamp=clamp)

        return deform

    export_rigged_character(obj, out_dir / "boss.mdl", shader, 90, make_anim)


# ---------------------------------------------------------------------------
# 8. SHUB-NIGGURATH ELDRITCH OUTER-GOD (`oldone.mdl`, 67 frames, Y in [0.0, 7.2], * 0.70 = 5.0m)
# Clips: stand={0,24}, attack={46,15} (pain={46,8}), death={54,13}
# ---------------------------------------------------------------------------
def build_oldone(out_dir: pathlib.Path) -> None:
    sb.reset_scene()
    mb, mb_obj = sb.new_metaball("OldOneMeta", resolution=0.062)
    # Central eldritch spire + bulbous brood-sac + 6 gnarled root-buttresses + 6 writhing skyward tentacles!
    sb.add_meta_ellipsoid(mb, (0.0, 1.5, 0.0), (1.95, 1.45, 1.95), stiffness=2.0)
    sb.add_meta_ellipsoid(mb, (0.0, 3.6, 0.0), (1.45, 1.85, 1.45), stiffness=2.0)
    sb.add_meta_ellipsoid(mb, (0.0, 5.4, 0.0), (1.05, 1.15, 1.05), stiffness=2.0)
    sb.add_meta_ellipsoid(mb, (0.0, 3.6, 1.25), (0.55, 0.95, 0.55), stiffness=2.4, negative=True)  # central vertical maw!

    tent_bones = []
    for k in range(6):
        ang = (k / 6.0) * math.tau + 0.35
        ca, sa = math.cos(ang), math.sin(ang)
        # Base root buttress on Y = 0
        sb.add_meta_curve(
            mb,
            [(ca * 1.4, 1.1, sa * 1.4), (ca * 2.4, 0.45, sa * 2.4), (ca * 2.9, 0.18, sa * 2.9)],
            0.48, 0.16, segs=8,
        )
        # Upper writhing tentacle reaching Y = 7.1m!
        r0 = (ca * 0.95, 4.8, sa * 0.95)
        r1 = (ca * 2.15, 5.8 + 0.25 * (k % 2), sa * 2.15)
        r2 = (ca * 1.55, 7.15, sa * 1.55)
        sb.add_meta_curve(mb, [r0, r1, r2], 0.42, 0.09, segs=12)
        tent_bones.append((f"tent_{k}", r0, r2, ang))

    obj = sb.remesh_metaball(
        mb, mb_obj, voxel_size=0.072, target_faces=2600,
        sculpt_fn=lambda c, _n: (0.042 * (sb.ridged3_np(c[:, 0] * 2.0, c[:, 1] * 2.2, c[:, 2] * 2.0) - 0.34)).astype(np.float32),
    )
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    ml = bm.faces.layers.int.new("mat_id")
    for f in bm.faces:
        f[ml] = MAT_FLESH

    # Ring of colossal teeth around the central vertical maw, chitin spines & cluster of glowing eldritch eyes!
    add_ellipsoid(bm, ml, (0.0, 3.6, 0.95), (0.38, 0.78, 0.26), MAT_GLOW_EYE, segments=14, rings=10)
    for k in range(7):
        fy = 2.85 + k * 0.25
        for s in (-1.0, 1.0):
            add_cylinder(bm, ml, (s * 0.52, fy, 1.25), (s * 0.14, fy, 1.38), 0.09, 0.014, MAT_BONE_HORN, sides=7)
    for k in range(12):
        ang = (k / 12.0) * math.tau
        ey = 4.5 + 0.55 * math.sin(k * 2.1)
        er = 1.28
        add_ellipsoid(bm, ml, (math.cos(ang) * er, ey, math.sin(ang) * er), (0.15, 0.15, 0.15), MAT_GLOW_EYE, segments=10, rings=8)
        add_cylinder(
            bm, ml,
            (math.cos(ang) * 1.15, 2.3, math.sin(ang) * 1.15),
            (math.cos(ang) * 1.85, 2.9, math.sin(ang) * 1.85),
            0.16, 0.02, MAT_BONE_HORN, sides=7,
        )

    obj = finalize_character(obj, bm, target_tris=3800)
    shader = make_character_shader(
        pri_lo=(0.12, 0.04, 0.08), pri_hi=(0.38, 0.16, 0.26),
        cloth_lo=(0.08, 0.03, 0.06), cloth_hi=(0.24, 0.10, 0.18),
        flesh_lo=(0.16, 0.03, 0.06), flesh_hi=(0.48, 0.15, 0.20),
        glow_col=(0.96, 0.18, 0.52),
        metallic_pri=False,
    )

    def make_anim(rp: np.ndarray):
        rig = ArticulatedRig(rp)
        rig.add_bone("core", None, (0.0, 1.2, 0.0), (0.0, 5.5, 0.0), 2.5, gain=1.15)
        for tname, r0, r2, _ in tent_bones:
            rig.add_bone(tname, "core", r0, r2, 1.35, gain=1.65)
        rig.finalize_weights()

        def deform(f: int, pos: np.ndarray, nrm: np.ndarray):
            rot: dict[str, tuple[float, float, float]] = {}
            trn: dict[str, tuple[float, float, float]] = {}
            if f < 24:  # Stand {0, 24} hypnotic eldritch pulsation & tentacle writhe
                ph = (f / 24.0) * math.tau
                trn["core"] = (0.0, 0.08 * math.sin(ph), 0.0)
                rot["core"] = (0.04 * math.sin(ph), 0.08 * math.cos(ph), 0.0)
                for idx, (tname, _, _, ang) in enumerate(tent_bones):
                    tp = ph + idx * (math.tau / 6.0)
                    rot[tname] = (0.28 * math.sin(tp), 0.24 * math.cos(tp), 0.22 * math.sin(tp * 2.0))
            elif f < 54:  # Attack {46, 15} & Pain {46, 8}
                u = (f - 46) / 14.0 if f >= 46 else 0.0
                surge = math.sin(u * math.tau)
                rot["core"] = (0.16 * surge, 0.14 * math.cos(u * math.tau), 0.0)
                for idx, (tname, _, _, ang) in enumerate(tent_bones):
                    rot[tname] = (0.52 * math.sin(u * math.tau + idx), 0.0, 0.38 * math.cos(u * math.tau + idx))
            else:  # Death {54, 13} convulsive implosion before dissolving!
                u = (f - 54) / 12.0
                us = u * u * (3.0 - 2.0 * u)
                trn["core"] = (0.0, -2.4 * us, 0.0)
                rot["core"] = (0.25 * math.sin(u * 12.0), 0.85 * us, 0.0)
                for idx, (tname, _, _, _) in enumerate(tent_bones):
                    rot[tname] = (0.85 * us, 0.45 * us, (-1.0 if idx % 2 else 1.0) * 0.75 * us)
            return rig.evaluate(pos, nrm, rot, trn, ground_clamp=(f < 54))

        return deform

    export_rigged_character(obj, out_dir / "oldone.mdl", shader, 67, make_anim)


def main() -> None:
    argv = sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else []
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=pathlib.Path)
    args = parser.parse_args(argv)
    build_dog(args.output)
    build_fiend(args.output)
    build_shambler(args.output)
    build_wizard(args.output)
    build_tarbaby(args.output)
    build_fish(args.output)
    build_boss(args.output)
    build_oldone(args.output)


if __name__ == "__main__":
    main()
