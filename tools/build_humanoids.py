"""Sculpt, rig, UV-bake, and export all 8 humanoid / bipedal-arachnid `.mdl` (`SMD2`) characters in Blender 5.3+."""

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
from build_weapons_and_items import add_beveled_box, add_cylinder, add_ellipsoid

# Material IDs for characters (Built in local (+X viewer-right, +Y up, +Z forward), rotated to (+X fwd, +Y up, +Z right))
MAT_ARMOR_PRI = 0    # Primary armour plate (also Deathmatch shirt-tint mask on player.mdl!)
MAT_ARMOR_SEC = 1    # Secondary dark gunmetal / iron structural frame & joints
MAT_CLOTH_UND = 2    # Ribbed ballistic undersuit / cloth / leather
MAT_FLESH = 3        # Organic skin / exposed muscle / necrotic flesh
MAT_BONE_HORN = 4    # Bone, horns, teeth, skull & chitin
MAT_CHROME_BLADE = 5 # Brushed steel blade, chainsaw teeth, gun barrel
MAT_BRASS_GOLD = 6   # Forged gold / brass trim, buckles, ammo casings
MAT_GLOW_EYE = 7     # Emissive visor / eyes / chest core / muzzle flash


def make_character_shader(
    pri_lo: tuple[float, float, float],
    pri_hi: tuple[float, float, float],
    cloth_lo: tuple[float, float, float],
    cloth_hi: tuple[float, float, float],
    flesh_lo: tuple[float, float, float],
    flesh_hi: tuple[float, float, float],
    glow_col: tuple[float, float, float],
    metallic_pri: bool = True,
):
    def shader(pos: np.ndarray, norm: np.ndarray, ao: np.ndarray, curv: np.ndarray, mat: np.ndarray):
        px, py, pz = pos[:, :, 0], pos[:, :, 1], pos[:, :, 2]
        h, w = ao.shape

        fbm_m = sb.fbm3_np(px * 9.0, py * 9.0, pz * 9.0, octaves=4)
        fbm_f = sb.fbm3_np(px * 38.0, py * 38.0, pz * 38.0, octaves=3)
        ridge = sb.ridged3_np(px * 16.0, py * 16.0, pz * 16.0, octaves=3)
        weave = 0.5 + 0.5 * (np.sin(py * 120.0 + px * 40.0) * np.cos(pz * 120.0 - py * 35.0))

        rgb = np.zeros((h, w, 3), dtype=np.float32)
        height = np.full((h, w), 0.5, dtype=np.float32)
        glow = np.zeros((h, w), dtype=np.uint32)

        edge = sb.smoothstep_np(0.06, 0.52, curv) * (0.55 + 0.45 * fbm_f)

        # 0: Primary Armor / Carapace
        m = mat == MAT_ARMOR_PRI
        p0 = np.array(pri_lo, dtype=np.float32)
        p1 = np.array(pri_hi, dtype=np.float32)
        t = np.clip(0.24 + (0.24 * fbm_m if metallic_pri else 0.36 * ridge) + 0.58 * edge, 0.0, 1.0)
        rgb[m] = (p0[None, None, :] * (1.0 - t[:, :, None]) + p1[None, None, :] * t[:, :, None])[m]
        height[m] = (0.48 + 0.22 * t + 0.14 * fbm_f)[m]

        # 1: Dark Gunmetal Frame & Mechanical Joints
        m = mat == MAT_ARMOR_SEC
        s0 = np.array([0.07, 0.078, 0.088], dtype=np.float32)
        s1 = np.array([0.34, 0.37, 0.40], dtype=np.float32)
        t = np.clip(0.20 + 0.25 * fbm_m + 0.55 * edge, 0.0, 1.0)
        rgb[m] = (s0[None, None, :] * (1.0 - t[:, :, None]) + s1[None, None, :] * t[:, :, None])[m]
        height[m] = (0.44 + 0.24 * edge + 0.12 * fbm_f)[m]

        # 2: Undersuit / Cloth / Leather with bold tactical ribbing & panel contrast
        m = mat == MAT_CLOTH_UND
        c0 = np.array(cloth_lo, dtype=np.float32) * 0.75
        c1 = np.array(cloth_hi, dtype=np.float32) * 1.12
        ribs = 0.5 + 0.5 * np.sin(py * 72.0 + np.abs(px) * 24.0 + fbm_m * 2.5)
        t = np.clip(0.18 + 0.34 * ribs + 0.24 * weave + 0.34 * edge, 0.0, 1.0)
        rgb[m] = (c0[None, None, :] * (1.0 - t[:, :, None]) + c1[None, None, :] * t[:, :, None])[m]
        height[m] = (0.34 + 0.34 * ribs + 0.16 * weave + 0.08 * fbm_f)[m]

        # 3: Flesh / Muscle / Viscera with anatomical muscle-fiber striations & deep cavity shading
        m = mat == MAT_FLESH
        f0 = np.array(flesh_lo, dtype=np.float32) * 0.78
        f1 = np.array(flesh_hi, dtype=np.float32) * 1.12
        stri_m = 0.5 + 0.5 * np.sin(py * 54.0 + pz * 28.0 + ridge * 3.2)
        t = np.clip(0.20 + 0.42 * ridge + 0.22 * stri_m + 0.38 * sb.smoothstep_np(-0.05, 0.48, curv), 0.0, 1.0)
        rgb[m] = (f0[None, None, :] * (1.0 - t[:, :, None]) + f1[None, None, :] * t[:, :, None])[m]
        height[m] = (0.38 + 0.38 * ridge + 0.16 * stri_m)[m]

        # 4: Bone / Horns / Chitin
        m = mat == MAT_BONE_HORN
        b0 = np.array([0.16, 0.14, 0.11], dtype=np.float32)
        b1 = np.array([0.64, 0.59, 0.48], dtype=np.float32)
        stri = 0.5 + 0.5 * np.sin(py * 85.0 + fbm_m * 3.0)
        t = np.clip(0.32 + 0.28 * stri + 0.46 * sb.smoothstep_np(0.0, 0.50, curv), 0.0, 1.0)
        rgb[m] = (b0[None, None, :] * (1.0 - t[:, :, None]) + b1[None, None, :] * t[:, :, None])[m]
        height[m] = (0.48 + 0.28 * stri + 0.12 * fbm_f)[m]

        # 5: Chrome Steel Blade / Barrel
        m = mat == MAT_CHROME_BLADE
        ch0 = np.array([0.22, 0.24, 0.26], dtype=np.float32)
        ch1 = np.array([0.78, 0.81, 0.84], dtype=np.float32)
        t = np.clip(0.36 + 0.24 * fbm_f + 0.48 * sb.smoothstep_np(-0.05, 0.50, curv), 0.0, 1.0)
        rgb[m] = (ch0[None, None, :] * (1.0 - t[:, :, None]) + ch1[None, None, :] * t[:, :, None])[m]
        height[m] = (0.58 + 0.22 * fbm_f)[m]

        # 6: Brass / Gold Trim
        m = mat == MAT_BRASS_GOLD
        g0 = np.array([0.26, 0.16, 0.04], dtype=np.float32)
        g1 = np.array([0.84, 0.64, 0.20], dtype=np.float32)
        t = np.clip(0.32 + 0.26 * ridge + 0.48 * edge, 0.0, 1.0)
        rgb[m] = (g0[None, None, :] * (1.0 - t[:, :, None]) + g1[None, None, :] * t[:, :, None])[m]
        height[m] = (0.50 + 0.26 * ridge + 0.12 * fbm_f)[m]

        shade = np.clip(0.24 + 0.76 * ao, 0.12, 1.0) * np.clip(1.0 + 0.16 * curv, 0.78, 1.15)
        rgb *= shade[:, :, None]

        # 7: Emissive Visor / Eyes / Core
        m = mat == MAT_GLOW_EYE
        if np.any(m):
            pulse = 0.84 + 0.16 * fbm_f
            rgb[m] = (np.array(glow_col, dtype=np.float32)[None, None, :] * pulse[:, :, None])[m]
            height[m] = 0.84
            glow[m] = np.uint32(1)

        return rgb, height, glow

    return shader


# ---------------------------------------------------------------------------
# Shared Humanoid Anatomy + Bespoke Armor/Weapon Sculpting Helper
# Local coordinates: +X = character's left (viewer's right), +Y = up, +Z = forward
# ---------------------------------------------------------------------------
def build_humanoid_core(
    name: str,
    *,
    height_scale: float = 1.0,
    bulk: float = 1.0,
    hunch: float = 0.0,
    head_r: tuple[float, float, float] = (0.105, 0.125, 0.115),
    arm_pose: str = "rifle",  # "rifle", "sword", "dual", "zombie"
    core_mat: int = MAT_CLOTH_UND,
    target_core_faces: int = 1500,
) -> tuple[bpy.types.Object, dict[str, tuple[float, float, float]]]:
    sb.reset_scene()
    mb, mb_obj = sb.new_metaball(name + "Meta", resolution=0.016)

    hs = height_scale
    # Key anatomical joints
    pelvis = (0.0, 0.88 * hs, -0.02)
    waist = (0.0, 1.04 * hs, 0.00 + hunch * 0.3)
    chest = (0.0, 1.26 * hs, 0.02 + hunch * 0.7)
    neck = (0.0, 1.44 * hs, 0.03 + hunch * 0.9)
    head = (0.0, 1.58 * hs - hunch * 0.18, 0.05 + hunch * 1.15)

    sb.add_meta_ellipsoid(mb, pelvis, (0.155 * bulk, 0.115 * hs, 0.125 * bulk), stiffness=2.0)
    sb.add_meta_capsule(mb, pelvis, waist, 0.125 * bulk, stiffness=2.0)
    sb.add_meta_ellipsoid(mb, chest, (0.195 * bulk, 0.185 * hs, 0.145 * bulk), stiffness=2.0)
    sb.add_meta_capsule(mb, chest, neck, 0.076 * bulk, stiffness=2.0)
    sb.add_meta_ellipsoid(mb, head, head_r, stiffness=2.0)

    joints: dict[str, tuple[float, float, float]] = {
        "pelvis": pelvis, "waist": waist, "chest": chest, "neck": neck, "head": head,
    }

    # Muscular legs standing on Y = 0
    for tag, s in (("L", 1.0), ("R", -1.0)):
        hip = (s * 0.115 * bulk, 0.84 * hs, -0.01)
        knee = (s * 0.130 * bulk, 0.46 * hs, 0.04)
        ank = (s * 0.135 * bulk, 0.10 * hs, -0.02)
        toe = (s * 0.140 * bulk, 0.04 * hs, 0.13)
        sb.add_meta_capsule(mb, pelvis, hip, 0.088 * bulk, stiffness=2.0)
        sb.add_meta_capsule(mb, hip, knee, 0.092 * bulk, stiffness=2.0)
        sb.add_meta_capsule(mb, knee, ank, 0.072 * bulk, stiffness=2.0)
        sb.add_meta_capsule(mb, ank, toe, 0.056 * bulk, stiffness=2.1)
        joints[f"hip_{tag}"] = hip
        joints[f"knee_{tag}"] = knee
        joints[f"ank_{tag}"] = ank

    # Arms positioned by combat archetype
    for tag, s in (("L", 1.0), ("R", -1.0)):
        sh = (s * 0.235 * bulk, 1.34 * hs, 0.00 + hunch * 0.6)
        if arm_pose == "rifle":
            if tag == "R":  # trigger hand (-X = character's right!)
                el = (s * 0.28 * bulk, 1.08 * hs, 0.06)
                wr = (-0.08, 1.08 * hs, 0.28)
            else:           # foregrip hand (+X = character's left!)
                el = (s * 0.25 * bulk, 1.08 * hs, 0.14)
                wr = (0.04, 1.10 * hs, 0.44)
        elif arm_pose == "sword":
            if tag == "R":  # sword hand poised at right side forward
                el = (s * 0.31 * bulk, 1.10 * hs, 0.06)
                wr = (s * 0.24 * bulk, 1.04 * hs, 0.34)
            else:           # shield / off-hand guard
                el = (s * 0.30 * bulk, 1.12 * hs, 0.10)
                wr = (s * 0.18 * bulk, 1.14 * hs, 0.32)
        elif arm_pose == "dual":  # ogre chainsaw (L) + grenade cannon (R)
            el = (s * 0.33 * bulk, 1.08 * hs, 0.06)
            wr = (s * 0.28 * bulk, 1.00 * hs, 0.34)
        else:  # zombie reaching claws
            el = (s * 0.24 * bulk, 1.16 * hs, 0.18 + 0.04 * s)
            wr = (s * 0.18 * bulk, 1.12 * hs, 0.44 + 0.05 * s)

        sb.add_meta_capsule(mb, (s * 0.12 * bulk, 1.33 * hs, 0.01 + hunch * 0.6), sh, 0.075 * bulk, stiffness=2.0)
        sb.add_meta_capsule(mb, sh, el, 0.072 * bulk, stiffness=2.0)
        sb.add_meta_capsule(mb, el, wr, 0.060 * bulk, stiffness=2.0)
        sb.add_meta_ellipsoid(mb, wr, (0.048 * bulk, 0.048 * bulk, 0.056 * bulk), stiffness=2.1)
        joints[f"sh_{tag}"] = sh
        joints[f"el_{tag}"] = el
        joints[f"wr_{tag}"] = wr

    def sculpt_fn(c: np.ndarray, _n: np.ndarray) -> np.ndarray:
        folds = 0.003 * np.sin(c[:, 1] * 46.0 + np.abs(c[:, 0]) * 18.0)
        musc = 0.0025 * (sb.ridged3_np(c[:, 0] * 9.0, c[:, 1] * 9.0, c[:, 2] * 9.0, octaves=2) - 0.35)
        return (folds + musc).astype(np.float32)

    core_obj = sb.remesh_metaball(mb, mb_obj, voxel_size=0.015, target_faces=target_core_faces, sculpt_fn=sculpt_fn)
    bm = bmesh.new()
    bm.from_mesh(core_obj.data)
    ml = bm.faces.layers.int.new("mat_id")
    for f in bm.faces:
        f[ml] = core_mat
    bm.to_mesh(core_obj.data)
    bm.free()
    core_obj.data.update()
    return core_obj, joints


def finalize_character(core_obj: bpy.types.Object, bm: bmesh.types.BMesh, target_tris: int = 3100) -> bpy.types.Object:
    bmesh.ops.triangulate(bm, faces=bm.faces[:])
    bm.to_mesh(core_obj.data)
    bm.free()
    core_obj.data.update()

    if len(core_obj.data.polygons) > target_tris:
        bpy.context.view_layer.objects.active = core_obj
        core_obj.select_set(True)
        dec = core_obj.modifiers.new("Dec", "DECIMATE")
        dec.decimate_type = "COLLAPSE"
        dec.ratio = max(0.15, target_tris / float(len(core_obj.data.polygons)))
        bpy.ops.object.modifier_apply(modifier=dec.name)

    me = core_obj.data
    coords = np.empty(len(me.vertices) * 3, dtype=np.float32)
    me.vertices.foreach_get("co", coords)
    coords = coords.reshape((-1, 3))
    coords[:, 1] -= float(coords[:, 1].min())
    me.vertices.foreach_set("co", coords.ravel())
    me.update()
    return core_obj


def make_biped_rig(rest_pos: np.ndarray, j: dict[str, tuple[float, float, float]], arm_mode: str = "rifle") -> ArticulatedRig:
    rig = ArticulatedRig(rest_pos)
    rig.add_bone("pelvis", None, j["pelvis"], j["waist"], 0.22, gain=1.1)
    rig.add_bone("chest", "pelvis", j["waist"], j["neck"], 0.26, gain=1.25)
    rig.add_bone("head", "chest", j["neck"], (j["head"][0], j["head"][1] + 0.16, j["head"][2]), 0.19, gain=1.45)

    if arm_mode == "rifle":
        # Fuse both hands + rifle to a single upper-body weapon mount bone so two-handed rifles never shear apart!
        rig.add_bone("arms_gun", "chest", (0.0, j["sh_R"][1] - 0.06, 0.04), (0.0, j["wr_L"][1], j["wr_L"][2] + 0.45), 0.30, gain=1.55)
    else:
        for tag in ("L", "R"):
            rig.add_bone(f"arm_{tag}", "chest", j[f"sh_{tag}"], j[f"el_{tag}"], 0.16, gain=1.40)
            tip_z = j[f"wr_{tag}"][2] + (0.55 if (arm_mode == "sword" and tag == "R") else 0.32)
            rig.add_bone(f"forearm_{tag}", f"arm_{tag}", j[f"el_{tag}"], (j[f"wr_{tag}"][0], j[f"wr_{tag}"][1], tip_z), 0.20, gain=1.60)

    for tag in ("L", "R"):
        rig.add_bone(f"thigh_{tag}", "pelvis", j[f"hip_{tag}"], j[f"knee_{tag}"], 0.16, gain=1.45)
        rig.add_bone(f"shin_{tag}", f"thigh_{tag}", j[f"knee_{tag}"], (j[f"ank_{tag}"][0], 0.02, j[f"ank_{tag}"][2] + 0.08), 0.16, gain=1.60)

    rig.finalize_weights()
    return rig


def make_biped_animator(
    rig: ArticulatedRig,
    clips: dict[str, tuple[int, int]],
    *,
    arm_mode: str = "rifle",
    attack_style: str = "shoot",  # "shoot", "slash", "lob", "throw"
    stride_scale: float = 1.0,
):
    def which_clip(f: int) -> tuple[str, int, int]:
        for cname, (first, count) in clips.items():
            if first <= f < first + count:
                return cname, f - first, count
        return "stand", 0, 1

    def deform(frame: int, rest_pos: np.ndarray, rest_nrm: np.ndarray):
        cname, k, count = which_clip(frame)
        rot: dict[str, tuple[float, float, float]] = {}
        trn: dict[str, tuple[float, float, float]] = {}

        if cname == "stand":
            ph = (k / max(1, count)) * math.tau
            b = math.sin(ph)
            trn["pelvis"] = (0.0, 0.012 * b, 0.0)
            rot["chest"] = (0.03 * b, 0.04 * math.sin(ph + 0.6), 0.0)
            rot["head"] = (-0.03 * b, 0.09 * math.sin(ph), 0.0)
            if arm_mode == "rifle":
                rot["arms_gun"] = (0.03 * b, 0.03 * math.sin(ph), 0.0)
            else:
                rot["arm_L"] = (0.05 * b, 0.0, 0.0)
                rot["arm_R"] = (-0.05 * b, 0.0, 0.0)

        elif cname in ("walk", "run"):
            run = cname == "run"
            ph = (k / max(1, count)) * math.tau
            s, c = math.sin(ph), math.cos(ph)
            leg_a = (0.62 if run else 0.36) * stride_scale
            lean = 0.16 if run else 0.06
            trn["pelvis"] = (0.02 * s, (0.048 if run else 0.024) * abs(c), 0.0)
            rot["pelvis"] = (lean * 0.5, -0.12 * s, 0.04 * s)
            rot["chest"] = (lean, 0.14 * s, -0.03 * s)
            rot["head"] = (-lean * 0.7, -0.08 * s, 0.0)
            rot["thigh_L"] = (-leg_a * s, 0.0, 0.0)
            rot["shin_L"] = (max(0.0, leg_a * 0.9 * c), 0.0, 0.0)
            rot["thigh_R"] = (leg_a * s, 0.0, 0.0)
            rot["shin_R"] = (max(0.0, -leg_a * 0.9 * c), 0.0, 0.0)
            if arm_mode == "rifle":
                rot["arms_gun"] = (-0.06 + 0.06 * abs(c), -0.10 * s, 0.03 * s)
            else:
                sw = 0.44 if run else 0.26
                rot["arm_L"] = (sw * s, 0.0, 0.0)
                rot["arm_R"] = (-sw * s, 0.0, 0.0)

        elif cname == "attack":
            u = k / max(1, count - 1)
            if attack_style == "shoot":
                # Aim level -> sharp recoil kick on strike frames -> recover
                kick = math.sin(min(1.0, max(0.0, (u - 0.18) / 0.45)) * math.pi)
                rot["chest"] = (-0.12 * kick, -0.10, 0.0)
                rot["head"] = (0.06 * kick, 0.08, 0.0)
                if arm_mode == "rifle":
                    rot["arms_gun"] = (-0.18 * kick, 0.0, 0.0)
                    trn["arms_gun"] = (0.0, 0.015 * kick, -0.055 * kick)
            elif attack_style == "slash":
                # Overhead/diagonal sword wind-up (u < 0.38) -> ferocious cleaving slash (0.38..0.72) -> recover
                if u < 0.38:
                    w = u / 0.38
                    rot["chest"] = (-0.18 * w, -0.32 * w, 0.0)
                    rot["arm_R"] = (-1.15 * w, -0.35 * w, 0.35 * w)
                    rot["forearm_R"] = (-0.35 * w, 0.0, 0.0)
                    rot["arm_L"] = (0.25 * w, 0.25 * w, 0.0)
                elif u < 0.75:
                    w = (u - 0.38) / 0.37
                    trn["pelvis"] = (0.0, -0.03 * w, 0.16 * math.sin(w * math.pi * 0.7))
                    rot["chest"] = (0.28 * w, 0.38 * w, 0.0)
                    rot["arm_R"] = (-1.15 + 1.95 * w, -0.35 + 0.75 * w, 0.35 - 0.55 * w)
                    rot["forearm_R"] = (-0.10, 0.0, 0.0)
                    rot["thigh_R"] = (-0.28 * w, 0.0, 0.0)
                else:
                    w = 1.0 - (u - 0.75) / 0.25
                    rot["chest"] = (0.22 * w, 0.28 * w, 0.0)
                    rot["arm_R"] = (0.65 * w, 0.30 * w, -0.15 * w)
            elif attack_style == "lob":  # Ogre right-arm grenade launch + left-arm chainsaw rev
                kick = math.sin(min(1.0, u / 0.65) * math.pi)
                rot["chest"] = (-0.14 * kick, 0.12 * kick, 0.0)
                rot["arm_R"] = (-0.38 * kick, 0.0, 0.0)
                rot["arm_L"] = (0.22 * math.sin(u * math.tau * 2.0), 0.15, 0.0)
            else:  # Zombie visceral throw
                if u < 0.55:
                    w = u / 0.55
                    rot["chest"] = (-0.25 * w, -0.28 * w, 0.0)
                    rot["arm_R"] = (-0.95 * w, -0.20 * w, 0.25 * w)
                else:
                    w = (u - 0.55) / 0.45
                    s_w = math.sin(min(1.0, w * 1.4) * math.pi * 0.5)
                    rot["chest"] = (0.32 * s_w, 0.30 * s_w, 0.0)
                    rot["arm_R"] = (-0.95 + 1.65 * s_w, 0.25 * s_w, 0.0)

        elif cname == "pain":
            u = math.sin(((k + 1) / (count + 1)) * math.pi)
            trn["pelvis"] = (0.0, -0.03 * u, -0.09 * u)
            rot["pelvis"] = (-0.16 * u, 0.12 * u, 0.0)
            rot["chest"] = (-0.30 * u, -0.20 * u, 0.12 * u)
            rot["head"] = (-0.34 * u, 0.22 * u, -0.12 * u)
            if arm_mode == "rifle":
                rot["arms_gun"] = (-0.28 * u, 0.18 * u, 0.0)
            else:
                rot["arm_L"] = (-0.42 * u, 0.25 * u, -0.35 * u)
                rot["arm_R"] = (-0.38 * u, -0.25 * u, 0.35 * u)

        elif cname == "death":
            u = k / max(1, count - 1)
            us = u * u * (3.0 - 2.0 * u)
            # Dramatic backward/sideways collapse flush onto Y = 0
            rot["pelvis"] = (-1.48 * us, 0.18 * us, 0.14 * us)
            rot["chest"] = (-0.16 * math.sin(u * math.pi), -0.10 * us, 0.0)
            rot["head"] = (0.28 * us, 0.24 * us, 0.0)
            rot["thigh_L"] = (0.22 * us, 0.0, -0.12 * us)
            rot["shin_L"] = (0.28 * us, 0.0, 0.0)
            rot["thigh_R"] = (0.12 * us, 0.0, 0.14 * us)
            rot["shin_R"] = (0.18 * us, 0.0, 0.0)
            if arm_mode == "rifle":
                rot["arms_gun"] = (-0.45 * us, 0.25 * us, 0.32 * us)
            else:
                rot["arm_L"] = (-0.55 * us, 0.35 * us, -0.65 * us)
                rot["arm_R"] = (-0.48 * us, -0.35 * us, 0.65 * us)

        return rig.evaluate(rest_pos, rest_nrm, rot, trn, ground_clamp=True)

    return deform


def add_armor_plates_and_rifle(
    bm: bmesh.types.BMesh,
    ml,
    j: dict[str, tuple[float, float, float]],
    *,
    hs: float = 1.0,
    bulk: float = 1.0,
    heavy_visor: bool = False,
    gas_mask: bool = False,
    twin_blaster: bool = False,
) -> None:
    cx, cy, cz = j["chest"]
    hx, hy, hz = j["head"]
    px_j, py_j, pz_j = j["pelvis"]
    # Sloped pectoral cuirass, dorsal reactor pack, tactical belt with ammo pouches & angular combat limbs!
    add_beveled_box(bm, ml, (cx, cy + 0.03, cz + 0.07 * bulk), (0.32 * bulk, 0.23 * hs, 0.16 * bulk), MAT_ARMOR_PRI, bevel=0.018)
    add_beveled_box(bm, ml, (cx, cy - 0.11, cz + 0.05 * bulk), (0.26 * bulk, 0.09 * hs, 0.15 * bulk), MAT_ARMOR_SEC, bevel=0.012)
    add_beveled_box(bm, ml, (cx, cy + 0.03, cz - 0.11 * bulk), (0.25 * bulk, 0.27 * hs, 0.12 * bulk), MAT_ARMOR_SEC, bevel=0.016)
    # Dorsal spine ribs on backpack
    for k in range(3):
        add_beveled_box(bm, ml, (cx, cy + 0.10 - k * 0.07, cz - 0.17 * bulk), (0.16 * bulk, 0.035, 0.04), MAT_ARMOR_PRI, bevel=0.006)
    # Utility waist belt & side ammo pouches
    add_beveled_box(bm, ml, (px_j, py_j + 0.05, pz_j + 0.01), (0.31 * bulk, 0.07, 0.24 * bulk), MAT_ARMOR_SEC, bevel=0.010)
    add_ellipsoid(bm, ml, (cx, cy + 0.04, cz + 0.16 * bulk), (0.042, 0.042, 0.022), MAT_GLOW_EYE, segments=12, rings=8)
    for tag, s in (("L", 1.0), ("R", -1.0)):
        sx, sy, sz = j[f"sh_{tag}"]
        # Angular sloped tactical shoulder spaulders (instead of round balls!)
        add_beveled_box(bm, ml, (sx + s * 0.025, sy + 0.03, sz), (0.14 * bulk, 0.09, 0.17 * bulk), MAT_ARMOR_PRI, bevel=0.016, rot_euler=(0.0, 0.0, -s * 0.42))
        add_beveled_box(bm, ml, (sx + s * 0.045, sy - 0.04, sz), (0.11 * bulk, 0.07, 0.14 * bulk), MAT_ARMOR_SEC, bevel=0.010, rot_euler=(0.0, 0.0, -s * 0.55))
        # Thigh armor plates, belt pouch, knee guards & full armored shin greaves!
        hip_x, hip_y, hip_z = j[f"hip_{tag}"]
        kx, ky, kz = j[f"knee_{tag}"]
        ax, ay, az = j[f"ank_{tag}"]
        add_beveled_box(bm, ml, (s * 0.165 * bulk, py_j + 0.05, pz_j + 0.04), (0.055, 0.09, 0.085), MAT_BRASS_GOLD, bevel=0.008)
        add_beveled_box(bm, ml, (hip_x + s * 0.03, (hip_y + ky) * 0.5 + 0.03, (hip_z + kz) * 0.5 + 0.03), (0.125 * bulk, 0.22, 0.14 * bulk), MAT_ARMOR_PRI, bevel=0.016)
        add_beveled_box(bm, ml, (kx, ky, kz + 0.055), (0.105 * bulk, 0.11, 0.07), MAT_ARMOR_SEC, bevel=0.012)
        add_beveled_box(bm, ml, (ax, (ky + ay) * 0.5, (kz + az) * 0.5 + 0.025), (0.115 * bulk, 0.26, 0.13 * bulk), MAT_ARMOR_PRI, bevel=0.016)
        add_beveled_box(bm, ml, (ax, 0.075, az + 0.055), (0.115 * bulk, 0.14, 0.22), MAT_ARMOR_SEC, bevel=0.016)

    # Angular combat helmet with brow ridge, cheek plates & glowing visor/optics
    add_ellipsoid(bm, ml, (hx, hy + 0.025, hz - 0.01), (0.116 * bulk, 0.130, 0.136), MAT_ARMOR_PRI, segments=16, rings=12)
    add_beveled_box(bm, ml, (hx, hy + 0.07, hz + 0.04), (0.17 * bulk, 0.045, 0.18), MAT_ARMOR_PRI, bevel=0.010, rot_euler=(0.18, 0.0, 0.0))
    for s in (-1.0, 1.0):
        add_beveled_box(bm, ml, (hx + s * 0.085 * bulk, hy - 0.02, hz + 0.04), (0.045, 0.085, 0.12), MAT_ARMOR_SEC, bevel=0.008)
    if gas_mask:
        add_beveled_box(bm, ml, (hx, hy - 0.03, hz + 0.09), (0.11, 0.08, 0.09), MAT_ARMOR_SEC, bevel=0.014)
        for s in (-1.0, 1.0):
            add_cylinder(bm, ml, (hx + s * 0.045, hy + 0.01, hz + 0.10), (hx + s * 0.045, hy + 0.01, hz + 0.125), 0.026, 0.024, MAT_GLOW_EYE, sides=12)
            add_cylinder(bm, ml, (hx + s * 0.055, hy - 0.06, hz + 0.09), (hx + s * 0.075, hy - 0.09, hz + 0.13), 0.028, 0.026, MAT_ARMOR_SEC, sides=10)
    elif heavy_visor:
        add_beveled_box(bm, ml, (hx, hy + 0.01, hz + 0.095), (0.17, 0.052, 0.08), MAT_GLOW_EYE, bevel=0.010)
        for s in (-1.0, 1.0):
            add_cylinder(bm, ml, (cx + s * 0.09, cy - 0.05, cz - 0.16), (cx + s * 0.09, cy + 0.18, cz - 0.16), 0.052, 0.048, MAT_BRASS_GOLD, sides=12)
    else:
        add_beveled_box(bm, ml, (hx, hy + 0.015, hz + 0.095), (0.155, 0.056, 0.075), MAT_GLOW_EYE, bevel=0.012)

    # Two-handed pulse rifle / shotgun running from right hip/trigger (`wr_R`) through left foregrip (`wr_L`) toward `+Z`!
    rx, ry, rz = j["wr_R"]
    lx, ly, lz = j["wr_L"]
    g_start = (rx * 0.5, ry + 0.02, rz - 0.12)
    g_end = (lx * 0.3, ly + 0.03, lz + 0.36)
    add_beveled_box(bm, ml, (0.0, ry + 0.025, (rz + lz) * 0.5), (0.068, 0.10, 0.36), MAT_ARMOR_SEC, bevel=0.010)
    if twin_blaster:
        for s in (-1.0, 1.0):
            add_cylinder(bm, ml, (s * 0.022, ly + 0.035, lz - 0.04), (s * 0.022, ly + 0.035, lz + 0.40), 0.019, 0.017, MAT_CHROME_BLADE, sides=10)
        add_cylinder(bm, ml, (0.0, ly + 0.055, lz - 0.06), (0.0, ly + 0.055, lz + 0.32), 0.012, 0.010, MAT_GLOW_EYE, sides=8)
    else:
        add_cylinder(bm, ml, g_start, g_end, 0.022, 0.020, MAT_CHROME_BLADE, sides=12)
        add_cylinder(bm, ml, (g_start[0], g_start[1] - 0.032, g_start[2] + 0.10), (g_end[0], g_end[1] - 0.032, g_end[2] - 0.08), 0.018, 0.018, MAT_ARMOR_SEC, sides=10)


def export_rigged_character(
    obj: bpy.types.Object,
    out_path: pathlib.Path,
    shader_fn,
    frame_count: int,
    make_rig_and_anim,
    shirt_mat_ids: set[int] | None = None,
) -> None:
    sb.unwrap_object(obj)
    holder = []

    def deform_wrap(f_idx: int, rest_pos: np.ndarray, rest_nrm: np.ndarray):
        if not holder:
            holder.append(make_rig_and_anim(rest_pos))
        return holder[0](f_idx, rest_pos, rest_nrm)

    sb.export_smd2_animated(
        obj,
        out_path,
        tex_size=512,
        shader_fn=shader_fn,
        frame_count=frame_count,
        deform_fn=deform_wrap,
        coord_fn=to_engine_coords,
        shirt_mat_ids=shirt_mat_ids,
        max_ao_dist=0.45,
        pre_unwrapped=True,
    )


def build_all_humanoids(out_dir: pathlib.Path) -> None:
    # 1. PLAYER (`player.mdl`, 52 frames: run={6,6}, stand={12,5}, death={41,9}; shirt_mat_ids={MAT_ARMOR_PRI})
    obj, j = build_humanoid_core("Player", height_scale=1.0, bulk=1.02, arm_pose="rifle")
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    ml = bm.faces.layers.int.get("mat_id")
    add_armor_plates_and_rifle(bm, ml, j, hs=1.0, bulk=1.02)
    obj = finalize_character(obj, bm, target_tris=3100)
    p_shader = make_character_shader(
        pri_lo=(0.14, 0.18, 0.13), pri_hi=(0.44, 0.50, 0.38),
        cloth_lo=(0.06, 0.065, 0.07), cloth_hi=(0.18, 0.19, 0.21),
        flesh_lo=(0.24, 0.15, 0.12), flesh_hi=(0.56, 0.40, 0.33),
        glow_col=(0.18, 0.92, 0.88),
    )
    export_rigged_character(
        obj, out_dir / "player.mdl", p_shader, 52,
        lambda rp: make_biped_animator(
            make_biped_rig(rp, j, "rifle"),
            {"run": (6, 6), "stand": (12, 5), "death": (41, 9)},
            arm_mode="rifle",
        ),
        shirt_mat_ids={MAT_ARMOR_PRI},
    )

    # 2. SOLDIER / GRUNT (`soldier.mdl`, 114 frames: stand={0,8}, death={8,10}, pain={40,6}, run={73,8}, attack={81,9}, walk={90,24})
    obj, j = build_humanoid_core("Soldier", height_scale=0.98, bulk=0.98, arm_pose="rifle")
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    ml = bm.faces.layers.int.get("mat_id")
    add_armor_plates_and_rifle(bm, ml, j, hs=0.98, bulk=0.98, gas_mask=True)
    obj = finalize_character(obj, bm, target_tris=3000)
    s_shader = make_character_shader(
        pri_lo=(0.12, 0.14, 0.13), pri_hi=(0.35, 0.38, 0.34),
        cloth_lo=(0.08, 0.075, 0.065), cloth_hi=(0.24, 0.22, 0.19),
        flesh_lo=(0.22, 0.16, 0.14), flesh_hi=(0.48, 0.36, 0.30),
        glow_col=(0.98, 0.56, 0.12),
    )
    export_rigged_character(
        obj, out_dir / "soldier.mdl", s_shader, 114,
        lambda rp: make_biped_animator(
            make_biped_rig(rp, j, "rifle"),
            {"stand": (0, 8), "death": (8, 10), "pain": (40, 6), "run": (73, 8), "attack": (81, 9), "walk": (90, 24)},
            arm_mode="rifle", attack_style="shoot",
        ),
    )

    # 3. ENFORCER (`enforcer.mdl`, 70 frames: stand={0,7}, walk={7,16}, run={23,8}, attack={31,10}, death={41,14}, pain={66,4})
    obj, j = build_humanoid_core("Enforcer", height_scale=1.04, bulk=1.18, arm_pose="rifle")
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    ml = bm.faces.layers.int.get("mat_id")
    add_armor_plates_and_rifle(bm, ml, j, hs=1.04, bulk=1.18, heavy_visor=True, twin_blaster=True)
    obj = finalize_character(obj, bm, target_tris=3100)
    e_shader = make_character_shader(
        pri_lo=(0.09, 0.11, 0.14), pri_hi=(0.36, 0.42, 0.48),
        cloth_lo=(0.12, 0.09, 0.05), cloth_hi=(0.34, 0.26, 0.15),
        flesh_lo=(0.20, 0.15, 0.14), flesh_hi=(0.45, 0.35, 0.32),
        glow_col=(0.98, 0.16, 0.10),
    )
    export_rigged_character(
        obj, out_dir / "enforcer.mdl", e_shader, 70,
        lambda rp: make_biped_animator(
            make_biped_rig(rp, j, "rifle"),
            {"stand": (0, 7), "walk": (7, 16), "run": (23, 8), "attack": (31, 10), "death": (41, 14), "pain": (66, 4)},
            arm_mode="rifle", attack_style="shoot",
        ),
    )

    # 4. KNIGHT (`knight.mdl`, 86 frames: stand={0,9}, run={9,8}, pain={28,3}, attack={42,11}, walk={53,14}, death={76,10})
    obj, j = build_humanoid_core("Knight", height_scale=1.02, bulk=1.06, arm_pose="sword", core_mat=MAT_ARMOR_SEC)
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    ml = bm.faces.layers.int.get("mat_id")
    cx, cy, cz = j["chest"]
    hx, hy, hz = j["head"]
    add_beveled_box(bm, ml, (cx, cy + 0.02, cz + 0.06), (0.32, 0.28, 0.18), MAT_ARMOR_PRI, bevel=0.025)
    for tag, s in (("L", 1.0), ("R", -1.0)):
        sx, sy, sz = j[f"sh_{tag}"]
        add_beveled_box(bm, ml, (sx + s * 0.03, sy + 0.03, sz), (0.15, 0.10, 0.17), MAT_ARMOR_PRI, bevel=0.016, rot_euler=(0.0, 0.0, -s * 0.40))
        add_beveled_box(bm, ml, (s * 0.13, 0.72, 0.03), (0.12, 0.24, 0.15), MAT_ARMOR_PRI, bevel=0.014)
        add_beveled_box(bm, ml, (j[f"knee_{tag}"][0], j[f"knee_{tag}"][1], 0.08), (0.11, 0.13, 0.08), MAT_BRASS_GOLD, bevel=0.012)
        add_beveled_box(bm, ml, (j[f"ank_{tag}"][0], 0.26, 0.02), (0.11, 0.26, 0.13), MAT_ARMOR_PRI, bevel=0.014)
    # Gothic sallet helm + glowing ember visor slit + crest
    add_ellipsoid(bm, ml, (hx, hy + 0.03, hz), (0.12, 0.15, 0.14), MAT_ARMOR_PRI, segments=16, rings=12)
    add_beveled_box(bm, ml, (hx, hy + 0.01, hz + 0.115), (0.15, 0.024, 0.05), MAT_GLOW_EYE, bevel=0.004)
    add_beveled_box(bm, ml, (hx, hy + 0.14, hz - 0.02), (0.024, 0.09, 0.22), MAT_BRASS_GOLD, bevel=0.006)
    # Right-hand broadsword (`wr_R`) & left-arm spiked buckler (`wr_L`)
    rx, ry, rz = j["wr_R"]
    add_cylinder(bm, ml, (rx, ry, rz - 0.09), (rx, ry, rz + 0.09), 0.020, 0.020, MAT_BRASS_GOLD, sides=10)
    add_beveled_box(bm, ml, (rx, ry, rz + 0.10), (0.18, 0.028, 0.028), MAT_BRASS_GOLD, bevel=0.005)
    add_beveled_box(bm, ml, (rx, ry, rz + 0.44), (0.016, 0.068, 0.66), MAT_CHROME_BLADE, bevel=0.004)
    add_cylinder(bm, ml, (rx, ry, rz + 0.77), (rx, ry, rz + 0.88), 0.034, 0.003, MAT_CHROME_BLADE, sides=6, scale_yz=(1.0, 0.25))
    lx, ly, lz = j["wr_L"]
    add_beveled_box(bm, ml, (lx + 0.06, ly, lz + 0.05), (0.04, 0.36, 0.28), MAT_ARMOR_PRI, bevel=0.014)
    add_cylinder(bm, ml, (lx + 0.08, ly, lz + 0.05), (lx + 0.16, ly, lz + 0.05), 0.038, 0.004, MAT_BRASS_GOLD, sides=10)

    obj = finalize_character(obj, bm, target_tris=3000)
    k_shader = make_character_shader(
        pri_lo=(0.15, 0.16, 0.18), pri_hi=(0.56, 0.59, 0.63),
        cloth_lo=(0.14, 0.05, 0.04), cloth_hi=(0.34, 0.12, 0.09),
        flesh_lo=(0.18, 0.14, 0.12), flesh_hi=(0.38, 0.30, 0.26),
        glow_col=(0.98, 0.42, 0.08),
    )
    export_rigged_character(
        obj, out_dir / "knight.mdl", k_shader, 86,
        lambda rp: make_biped_animator(
            make_biped_rig(rp, j, "sword"),
            {"stand": (0, 9), "run": (9, 8), "pain": (28, 3), "attack": (42, 11), "walk": (53, 14), "death": (76, 10)},
            arm_mode="sword", attack_style="slash",
        ),
    )

    # 5. HELL KNIGHT (`hellknight.mdl`, 166 frames: stand={0,9}, walk={9,20}, run={29,8}, pain={37,5}, death={42,12}, attack={155,11})
    obj, j = build_humanoid_core("HellKnight", height_scale=1.12, bulk=1.18, arm_pose="sword", core_mat=MAT_ARMOR_SEC)
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    ml = bm.faces.layers.int.get("mat_id")
    cx, cy, cz = j["chest"]
    hx, hy, hz = j["head"]
    add_beveled_box(bm, ml, (cx, cy + 0.03, cz + 0.07), (0.37, 0.32, 0.21), MAT_ARMOR_PRI, bevel=0.026)
    # Glowing furnace ribs inside chestplate!
    for k in range(3):
        add_beveled_box(bm, ml, (cx, cy + 0.09 - k * 0.065, cz + 0.175), (0.20 - k * 0.02, 0.022, 0.02), MAT_GLOW_EYE, bevel=0.003)
    for tag, s in (("L", 1.0), ("R", -1.0)):
        sx, sy, sz = j[f"sh_{tag}"]
        add_beveled_box(bm, ml, (sx + s * 0.04, sy + 0.04, sz), (0.18, 0.11, 0.20), MAT_ARMOR_PRI, bevel=0.018, rot_euler=(0.0, 0.0, -s * 0.38))
        add_cylinder(bm, ml, (sx + s * 0.08, sy + 0.09, sz), (sx + s * 0.21, sy + 0.27, sz - 0.04), 0.038, 0.005, MAT_BONE_HORN, sides=10)
        add_beveled_box(bm, ml, (s * 0.15, 0.78, 0.02), (0.14, 0.28, 0.17), MAT_BRASS_GOLD, bevel=0.012)
        add_beveled_box(bm, ml, (j[f"ank_{tag}"][0], 0.28, 0.02), (0.125, 0.30, 0.14), MAT_ARMOR_PRI, bevel=0.014)
        # Swept demonic crown-horns on helmet
        add_cylinder(bm, ml, (hx + s * 0.09, hy + 0.08, hz), (hx + s * 0.24, hy + 0.22, hz - 0.08), 0.042, 0.022, MAT_BONE_HORN, sides=10)
        add_cylinder(bm, ml, (hx + s * 0.24, hy + 0.22, hz - 0.08), (hx + s * 0.19, hy + 0.36, hz + 0.06), 0.022, 0.004, MAT_BONE_HORN, sides=8)
    add_ellipsoid(bm, ml, (hx, hy + 0.03, hz), (0.13, 0.16, 0.15), MAT_ARMOR_PRI, segments=16, rings=12)
    add_beveled_box(bm, ml, (hx, hy + 0.015, hz + 0.125), (0.16, 0.030, 0.05), MAT_GLOW_EYE, bevel=0.004)
    # Runic molten-edged greatsword in right hand
    rx, ry, rz = j["wr_R"]
    add_cylinder(bm, ml, (rx, ry, rz - 0.12), (rx, ry, rz + 0.12), 0.024, 0.024, MAT_BRASS_GOLD, sides=10)
    add_beveled_box(bm, ml, (rx, ry, rz + 0.13), (0.24, 0.036, 0.036), MAT_BRASS_GOLD, bevel=0.006)
    add_beveled_box(bm, ml, (rx, ry, rz + 0.54), (0.020, 0.085, 0.80), MAT_CHROME_BLADE, bevel=0.004)
    add_cylinder(bm, ml, (rx, ry, rz + 0.22), (rx, ry, rz + 0.86), 0.013, 0.006, MAT_GLOW_EYE, sides=8)
    add_cylinder(bm, ml, (rx, ry, rz + 0.94), (rx, ry, rz + 1.08), 0.042, 0.004, MAT_CHROME_BLADE, sides=6, scale_yz=(1.0, 0.25))

    obj = finalize_character(obj, bm, target_tris=3100)
    hk_shader = make_character_shader(
        pri_lo=(0.06, 0.055, 0.065), pri_hi=(0.30, 0.27, 0.29),
        cloth_lo=(0.20, 0.035, 0.03), cloth_hi=(0.48, 0.09, 0.07),
        flesh_lo=(0.18, 0.10, 0.09), flesh_hi=(0.38, 0.22, 0.19),
        glow_col=(1.00, 0.34, 0.06),
    )
    export_rigged_character(
        obj, out_dir / "hellknight.mdl", hk_shader, 166,
        lambda rp: make_biped_animator(
            make_biped_rig(rp, j, "sword"),
            {"stand": (0, 9), "walk": (9, 20), "run": (29, 8), "pain": (37, 5), "death": (42, 12), "attack": (155, 11)},
            arm_mode="sword", attack_style="slash",
        ),
    )

    # 6. OGRE (`ogre.mdl`, 126 frames: stand={0,9}, walk={9,16}, run={25,8}, attack={61,6}, pain={67,5}, death={112,14})
    obj, j = build_humanoid_core("Ogre", height_scale=1.15, bulk=1.42, hunch=0.08, head_r=(0.14, 0.15, 0.15), arm_pose="dual", core_mat=MAT_FLESH)
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    ml = bm.faces.layers.int.get("mat_id")
    cx, cy, cz = j["chest"]
    hx, hy, hz = j["head"]
    # Foundry butcher leather apron, iron belly-plate, spiked pauldron & jaw rebreather tusks
    add_beveled_box(bm, ml, (cx, cy - 0.10, cz + 0.14), (0.42, 0.46, 0.14), MAT_CLOTH_UND, bevel=0.028)
    add_beveled_box(bm, ml, (cx, cy - 0.18, cz + 0.21), (0.32, 0.24, 0.08), MAT_ARMOR_PRI, bevel=0.016)
    sx, sy, sz = j["sh_L"]
    add_ellipsoid(bm, ml, (sx + 0.05, sy + 0.05, sz), (0.16, 0.13, 0.16), MAT_ARMOR_PRI, segments=14, rings=10)
    add_cylinder(bm, ml, (sx + 0.10, sy + 0.11, sz), (sx + 0.22, sy + 0.27, sz), 0.042, 0.005, MAT_CHROME_BLADE, sides=8)
    add_beveled_box(bm, ml, (hx, hy - 0.05, hz + 0.11), (0.19, 0.10, 0.12), MAT_ARMOR_SEC, bevel=0.014)
    for s in (-1.0, 1.0):
        add_cylinder(bm, ml, (hx + s * 0.07, hy - 0.05, hz + 0.14), (hx + s * 0.09, hy + 0.04, hz + 0.21), 0.024, 0.004, MAT_BONE_HORN, sides=8)
        add_ellipsoid(bm, ml, (hx + s * 0.052, hy + 0.03, hz + 0.13), (0.018, 0.014, 0.014), MAT_GLOW_EYE, segments=8, rings=6)
        ax, ay, az = j[f"ank_{tag}" if (tag := ("L" if s > 0 else "R")) else "ank_L"]
        add_beveled_box(bm, ml, (ax, 0.10, az + 0.06), (0.16, 0.20, 0.26), MAT_ARMOR_SEC, bevel=0.020)

    # Left-arm (`wr_L`) motorized industrial chainsaw!
    lx, ly, lz = j["wr_L"]
    add_beveled_box(bm, ml, (lx, ly, lz + 0.06), (0.15, 0.17, 0.26), MAT_BRASS_GOLD, bevel=0.016)
    add_beveled_box(bm, ml, (lx, ly, lz + 0.46), (0.024, 0.13, 0.62), MAT_CHROME_BLADE, bevel=0.006)
    for k in range(7):
        tz = lz + 0.20 + k * 0.08
        add_beveled_box(bm, ml, (lx, ly + 0.075, tz), (0.030, 0.034, 0.032), MAT_CHROME_BLADE, bevel=0.002)
        add_beveled_box(bm, ml, (lx, ly - 0.075, tz), (0.030, 0.034, 0.032), MAT_CHROME_BLADE, bevel=0.002)
    # Right-hand (`wr_R`) heavy drum grenade launcher!
    rx, ry, rz = j["wr_R"]
    add_cylinder(bm, ml, (rx, ry + 0.02, rz - 0.04), (rx, ry + 0.02, rz + 0.16), 0.088, 0.088, MAT_ARMOR_PRI, sides=16)
    add_cylinder(bm, ml, (rx, ry + 0.04, rz + 0.14), (rx, ry + 0.04, rz + 0.48), 0.048, 0.046, MAT_ARMOR_SEC, sides=14)

    obj = finalize_character(obj, bm, target_tris=3200)
    og_shader = make_character_shader(
        pri_lo=(0.12, 0.13, 0.11), pri_hi=(0.38, 0.40, 0.34),
        cloth_lo=(0.12, 0.06, 0.03), cloth_hi=(0.30, 0.16, 0.08),
        flesh_lo=(0.18, 0.16, 0.11), flesh_hi=(0.44, 0.40, 0.28),
        glow_col=(0.98, 0.32, 0.08),
    )
    export_rigged_character(
        obj, out_dir / "ogre.mdl", og_shader, 126,
        lambda rp: make_biped_animator(
            make_biped_rig(rp, j, "dual"),
            {"stand": (0, 9), "walk": (9, 16), "run": (25, 8), "attack": (61, 6), "pain": (67, 5), "death": (112, 14)},
            arm_mode="dual", attack_style="lob", stride_scale=0.85,
        ),
    )

    # 7. ZOMBIE (`zombie.mdl`, 172 frames: stand={0,15}, walk={15,19}, run={34,18}, attack={52,13}, pain={91,12}, death={162,10})
    obj, j = build_humanoid_core("Zombie", height_scale=0.96, bulk=0.80, hunch=0.14, head_r=(0.10, 0.12, 0.11), arm_pose="zombie", core_mat=MAT_FLESH)
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    ml = bm.faces.layers.int.get("mat_id")
    cx, cy, cz = j["chest"]
    hx, hy, hz = j["head"]
    # Exposed skeletal ribs, surgical dorsal spine cage, broken wrist shackles & glowing cyber-implant eye!
    for k in range(5):
        ry = cy + 0.09 - k * 0.048
        for s in (-1.0, 1.0):
            add_cylinder(bm, ml, (s * 0.03, ry, cz + 0.06), (s * 0.13, ry - 0.01, cz + 0.11), 0.015, 0.011, MAT_BONE_HORN, sides=7)
    for k in range(6):
        add_beveled_box(bm, ml, (0.0, cy + 0.14 - k * 0.075, cz - 0.10), (0.055, 0.042, 0.065), MAT_ARMOR_SEC, bevel=0.006)
    add_ellipsoid(bm, ml, (hx + 0.038, hy + 0.015, hz + 0.095), (0.022, 0.018, 0.018), MAT_GLOW_EYE, segments=10, rings=8)
    add_beveled_box(bm, ml, (hx - 0.035, hy - 0.04, hz + 0.08), (0.08, 0.06, 0.07), MAT_BONE_HORN, bevel=0.010)
    for tag in ("L", "R"):
        wx, wy, wz = j[f"wr_{tag}"]
        add_cylinder(bm, ml, (wx, wy, wz - 0.05), (wx, wy, wz - 0.01), 0.056, 0.056, MAT_ARMOR_SEC, sides=12)
    # Torn containment harness & pelvic restraint frame
    add_beveled_box(bm, ml, (0.0, j["pelvis"][1] + 0.03, j["pelvis"][2]), (0.25, 0.08, 0.21), MAT_ARMOR_SEC, bevel=0.012)
    for s in (-1.0, 1.0):
        add_beveled_box(bm, ml, (s * 0.11, 0.62, 0.01), (0.11, 0.26, 0.13), MAT_CLOTH_UND, bevel=0.016)

    obj = finalize_character(obj, bm, target_tris=2800)
    z_shader = make_character_shader(
        pri_lo=(0.12, 0.13, 0.14), pri_hi=(0.34, 0.36, 0.38),
        cloth_lo=(0.09, 0.10, 0.09), cloth_hi=(0.24, 0.25, 0.22),
        flesh_lo=(0.15, 0.035, 0.035), flesh_hi=(0.44, 0.24, 0.19),
        glow_col=(0.35, 0.98, 0.25),
    )
    export_rigged_character(
        obj, out_dir / "zombie.mdl", z_shader, 172,
        lambda rp: make_biped_animator(
            make_biped_rig(rp, j, "zombie"),
            {"stand": (0, 15), "walk": (15, 19), "run": (34, 18), "attack": (52, 13), "pain": (91, 12), "death": (162, 10)},
            arm_mode="zombie", attack_style="throw", stride_scale=0.72,
        ),
    )

    # 8. SHALRATH / VORE MATRIARCH (`shalrath.mdl`, 35 frames: attack={0,11}, pain={11,5}, death={16,7}, stand/walk/run={23,12})
    sb.reset_scene()
    mb, mb_obj = sb.new_metaball("ShalrathMeta", resolution=0.017)
    # Arachnid abdomen/pelvis at Y = 0.88 + gaunt Giger humanoid upper torso rising to Y = 2.08
    sb.add_meta_ellipsoid(mb, (0.0, 0.86, -0.18), (0.26, 0.22, 0.36), stiffness=2.0)
    sb.add_meta_capsule(mb, (0.0, 0.88, -0.02), (0.0, 1.48, 0.06), 0.13, stiffness=2.0)
    sb.add_meta_ellipsoid(mb, (0.0, 1.44, 0.06), (0.20, 0.20, 0.15), stiffness=2.0)
    sb.add_meta_ellipsoid(mb, (0.0, 1.82, 0.12), (0.14, 0.21, 0.16), stiffness=2.0)
    # 4 Articulated Scythe-Clawed Arachnid Legs touching Y = 0!
    leg_pivots = []
    for li, (sx, z_off, z_spread) in enumerate((
        (1.0, 0.06, 0.38), (-1.0, 0.06, 0.38),
        (1.0, -0.22, -0.44), (-1.0, -0.22, -0.44),
    )):
        root = (sx * 0.20, 0.86, z_off)
        knee = (sx * 0.56, 1.12, z_off + z_spread * 0.65)
        tip = (sx * 0.48, 0.03, z_off + z_spread)
        sb.add_meta_capsule(mb, root, knee, 0.072, stiffness=2.0)
        sb.add_meta_capsule(mb, knee, tip, 0.052, stiffness=2.0)
        leg_pivots.append((f"leg_{li}", root, tip))
    # Twin long raptorial conjuring arms
    for s in (-1.0, 1.0):
        sh = (s * 0.22, 1.54, 0.06)
        el = (s * 0.38, 1.30, 0.14)
        wr = (s * 0.22, 1.34, 0.46)
        sb.add_meta_capsule(mb, (s * 0.10, 1.52, 0.06), sh, 0.065, stiffness=2.0)
        sb.add_meta_capsule(mb, sh, el, 0.058, stiffness=2.0)
        sb.add_meta_capsule(mb, el, wr, 0.048, stiffness=2.0)

    sh_obj = sb.remesh_metaball(
        mb, mb_obj, voxel_size=0.017, target_faces=2200,
        sculpt_fn=lambda c, _n: (0.004 * np.sin(c[:, 1] * 48.0 + c[:, 2] * 24.0)).astype(np.float32),
    )
    bm = bmesh.new()
    bm.from_mesh(sh_obj.data)
    ml = bm.faces.layers.int.new("mat_id")
    for f in bm.faces:
        f[ml] = MAT_BONE_HORN
    # Crown horns, mandibles, dorsal chitin spines & glowing violet conjuration eyes/core!
    for s in (-1.0, 1.0):
        add_cylinder(bm, ml, (s * 0.10, 1.92, 0.08), (s * 0.28, 2.22, -0.10), 0.048, 0.006, MAT_ARMOR_PRI, sides=10)
        add_cylinder(bm, ml, (s * 0.07, 1.72, 0.22), (s * 0.04, 1.62, 0.36), 0.026, 0.004, MAT_CHROME_BLADE, sides=8)
        add_ellipsoid(bm, ml, (s * 0.055, 1.84, 0.25), (0.020, 0.026, 0.020), MAT_GLOW_EYE, segments=10, rings=8)
        add_cylinder(bm, ml, (s * 0.22, 1.34, 0.45), (s * 0.14, 1.30, 0.62), 0.024, 0.004, MAT_CHROME_BLADE, sides=8)
    add_ellipsoid(bm, ml, (0.0, 1.44, 0.19), (0.055, 0.075, 0.035), MAT_GLOW_EYE, segments=12, rings=8)
    sh_obj = finalize_character(sh_obj, bm, target_tris=3100)

    sh_shader = make_character_shader(
        pri_lo=(0.14, 0.08, 0.16), pri_hi=(0.44, 0.28, 0.48),
        cloth_lo=(0.10, 0.05, 0.12), cloth_hi=(0.28, 0.16, 0.30),
        flesh_lo=(0.22, 0.12, 0.20), flesh_hi=(0.52, 0.36, 0.46),
        glow_col=(0.82, 0.22, 0.98),
    )

    def make_shalrath_anim(rp: np.ndarray):
        rig = ArticulatedRig(rp)
        rig.add_bone("body", None, (0.0, 0.86, -0.10), (0.0, 1.25, 0.02), 0.34, gain=1.1)
        rig.add_bone("torso", "body", (0.0, 1.20, 0.04), (0.0, 2.15, 0.10), 0.32, gain=1.35)
        rig.add_bone("arm_L", "torso", (0.22, 1.54, 0.06), (0.20, 1.30, 0.62), 0.22, gain=1.6)
        rig.add_bone("arm_R", "torso", (-0.22, 1.54, 0.06), (-0.20, 1.30, 0.62), 0.22, gain=1.6)
        for lname, lroot, ltip in leg_pivots:
            rig.add_bone(lname, "body", lroot, ltip, 0.28, gain=1.55)
        rig.finalize_weights()

        def deform(f: int, pos: np.ndarray, nrm: np.ndarray):
            rot: dict[str, tuple[float, float, float]] = {}
            trn: dict[str, tuple[float, float, float]] = {}
            if f < 11:  # Attack {0, 11}, release at 7
                u = f / 10.0
                if u < 0.6:
                    w = u / 0.6
                    rot["torso"] = (-0.25 * w, 0.0, 0.0)
                    rot["arm_L"] = (-0.65 * w, 0.35 * w, -0.35 * w)
                    rot["arm_R"] = (-0.65 * w, -0.35 * w, 0.35 * w)
                else:
                    w = math.sin(((u - 0.6) / 0.4) * math.pi)
                    rot["torso"] = (0.32 * w, 0.0, 0.0)
                    rot["arm_L"] = (0.45 * w, -0.30 * w, 0.0)
                    rot["arm_R"] = (0.45 * w, 0.30 * w, 0.0)
            elif f < 16:  # Pain {11, 5}
                u = math.sin(((f - 11 + 1) / 6.0) * math.pi)
                rot["torso"] = (-0.36 * u, 0.20 * u, 0.10 * u)
                rot["arm_L"] = (-0.45 * u, 0.0, -0.40 * u)
                rot["arm_R"] = (-0.45 * u, 0.0, 0.40 * u)
            elif f < 23:  # Death {16, 7}
                u = (f - 16) / 6.0
                us = u * u * (3.0 - 2.0 * u)
                trn["body"] = (0.0, -0.52 * us, 0.0)
                rot["torso"] = (0.85 * us, 0.15 * us, 0.25 * us)
                for li in range(4):
                    s = 1.0 if (li % 2 == 0) else -1.0
                    rot[f"leg_{li}"] = (0.0, 0.0, -s * 0.72 * us)
            else:  # Walk/Run/Stand {23, 12} spider-gait!
                ph = ((f - 23) / 12.0) * math.tau
                s, c = math.sin(ph), math.cos(ph)
                trn["body"] = (0.0, 0.04 * abs(s), 0.0)
                rot["torso"] = (0.08 + 0.04 * c, 0.10 * s, 0.0)
                rot["leg_0"] = (0.32 * s, 0.18 * s, 0.0)
                rot["leg_3"] = (0.32 * s, -0.18 * s, 0.0)
                rot["leg_1"] = (-0.32 * s, -0.18 * s, 0.0)
                rot["leg_2"] = (-0.32 * s, 0.18 * s, 0.0)
                rot["arm_L"] = (0.14 * c, 0.0, 0.0)
                rot["arm_R"] = (-0.14 * c, 0.0, 0.0)
            return rig.evaluate(pos, nrm, rot, trn, ground_clamp=True)

        return deform

    export_rigged_character(sh_obj, out_dir / "shalrath.mdl", sh_shader, 35, make_shalrath_anim)


def main() -> None:
    argv = sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else []
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=pathlib.Path)
    args = parser.parse_args(argv)
    build_all_humanoids(args.output)


if __name__ == "__main__":
    main()
