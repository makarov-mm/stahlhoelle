"""Build the 56-frame animated combat models for breached incubator specimens A-07 and A-08 (`SMD2` `.mdl`)."""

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
import specimens as sp


def _rot_mat(rx: float, ry: float, rz: float) -> np.ndarray:
    m = Euler((rx, ry, rz), "XYZ").to_matrix()
    return np.array(m, dtype=np.float32)


def _segment_weight(pts: np.ndarray, a: np.ndarray, b: np.ndarray, radius: float) -> np.ndarray:
    ab = b - a
    denom = max(float(np.dot(ab, ab)), 1e-8)
    t = np.clip(np.sum((pts - a[None, :]) * ab[None, :], axis=1) / denom, 0.0, 1.0)
    proj = a[None, :] + t[:, None] * ab[None, :]
    dist2 = np.sum((pts - proj) ** 2, axis=1)
    return np.exp(-dist2 / max(radius * radius, 1e-6)).astype(np.float32)


class ArticulatedRig:
    """Fast smooth hierarchical bone skinning in NumPy (transforms both positions and normals seamlessly)."""

    def __init__(self, rest_pos: np.ndarray) -> None:
        self.bones: list[dict] = []
        self.index_by_name: dict[str, int] = {}
        self.rest_pos = rest_pos
        self.weights: np.ndarray | None = None

    def add_bone(
        self,
        name: str,
        parent: str | None,
        pivot: tuple[float, float, float],
        tip: tuple[float, float, float],
        radius: float,
        gain: float = 1.0,
    ) -> None:
        p_idx = self.index_by_name[parent] if parent is not None else -1
        idx = len(self.bones)
        self.index_by_name[name] = idx
        self.bones.append({
            "name": name,
            "parent": p_idx,
            "pivot": np.array(pivot, dtype=np.float32),
            "tip": np.array(tip, dtype=np.float32),
            "radius": radius,
            "gain": gain,
        })

    def finalize_weights(self) -> None:
        raw = []
        for b in self.bones:
            w = _segment_weight(self.rest_pos, b["pivot"], b["tip"], b["radius"]) * b["gain"]
            raw.append(w)
        w_mat = np.stack(raw, axis=1)  # (N, B)
        # Sharpen slightly so limbs don't pull across the opposite leg/arm, while joints stay smooth
        w_mat = w_mat ** 1.65
        w_sum = np.maximum(np.sum(w_mat, axis=1, keepdims=True), 1e-8)
        self.weights = (w_mat / w_sum).astype(np.float32)

    def evaluate(
        self,
        pos: np.ndarray,
        nrm: np.ndarray,
        rotations: dict[str, tuple[float, float, float]],
        translations: dict[str, tuple[float, float, float]] | None = None,
        ground_clamp: bool = True,
    ) -> tuple[np.ndarray, np.ndarray]:
        assert self.weights is not None
        b_count = len(self.bones)
        world_m = [np.eye(4, dtype=np.float32) for _ in range(b_count)]
        world_r = [np.eye(3, dtype=np.float32) for _ in range(b_count)]

        for idx, b in enumerate(self.bones):
            rx, ry, rz = rotations.get(b["name"], (0.0, 0.0, 0.0))
            tx, ty, tz = (translations or {}).get(b["name"], (0.0, 0.0, 0.0))
            r_loc = _rot_mat(rx, ry, rz)
            piv = b["pivot"]
            # Local transform around bone's rest pivot: T(piv + t) * R * T(-piv)
            loc = np.eye(4, dtype=np.float32)
            loc[:3, :3] = r_loc
            loc[:3, 3] = piv + np.array([tx, ty, tz], dtype=np.float32) - (r_loc @ piv)

            p_idx = b["parent"]
            if p_idx >= 0:
                m = world_m[p_idx] @ loc
            else:
                m = loc
            world_m[idx] = m
            world_r[idx] = m[:3, :3]

        out_pos = np.zeros_like(pos, dtype=np.float32)
        out_nrm = np.zeros_like(nrm, dtype=np.float32)
        for idx in range(b_count):
            w = self.weights[:, idx : idx + 1]
            m = world_m[idx]
            r = world_r[idx]
            tp = (pos @ r.T) + m[:3, 3][None, :]
            tn = nrm @ r.T
            out_pos += w * tp
            out_nrm += w * tn

        if ground_clamp:
            min_y = float(out_pos[:, 1].min())
            if min_y < -0.015 or min_y > 0.025:
                out_pos[:, 1] -= min_y

        n_len = np.linalg.norm(out_nrm, axis=1, keepdims=True)
        out_nrm = np.where(n_len > 1e-8, out_nrm / np.maximum(n_len, 1e-8), nrm)
        return out_pos, out_nrm


def to_engine_coords(pos: np.ndarray, nrm: np.ndarray) -> tuple[np.ndarray, np.ndarray]:
    """Rotate (+X viewer-right, +Y up, +Z forward) -> (+X forward, +Y up, +Z right), det = +1."""
    ep = np.stack([pos[:, 2], pos[:, 1], -pos[:, 0]], axis=1)
    en = np.stack([nrm[:, 2], nrm[:, 1], -nrm[:, 0]], axis=1)
    return ep, en


# ---------------------------------------------------------------------------
# Combat Rest-Pose Sculpt for Mature Xenomorph Chimera A-07 (feet on Y = 0, ~1.86m tall)
# ---------------------------------------------------------------------------
def build_a07_combat_mesh() -> bpy.types.Object:
    sb.reset_scene()
    mb, mb_obj = sb.new_metaball("A07CombatMeta", resolution=0.014)

    # Offset everything so soles stand cleanly on Y = 0.0, pelvis at Y = 0.92, chest at Y = 1.28, head dome up to 1.88
    # 1. Parabolic Xenomorph Dolichocephalic Cranial Dome (pitched aggressively forward for stalking combat)
    dome_pts = [
        (0.0, 1.44, 0.50),
        (0.0, 1.54, 0.34),
        (0.0, 1.66, 0.08),
        (0.0, 1.77, -0.22),
        (0.0, 1.86, -0.50),
    ]
    dome_chain = sb.catmull_rom_chain([Vector(p) for p in dome_pts], 14)
    for i in range(len(dome_chain) - 1):
        u = i / (len(dome_chain) - 1)
        r = 0.090 + 0.032 * math.sin(u * math.pi * 0.88) - 0.036 * (u ** 2.2)
        sb.add_meta_capsule(mb, tuple(dome_chain[i]), tuple(dome_chain[i + 1]), r, stiffness=2.0)

    # Snarling maxilla & lower mandible
    sb.add_meta_capsule(mb, (0.0, 1.42, 0.25), (0.0, 1.40, 0.51), 0.074, stiffness=2.1)
    sb.add_meta_capsule(mb, (0.0, 1.34, 0.19), (0.0, 1.27, 0.45), 0.056, stiffness=2.1)
    for s in (-1.0, 1.0):
        sb.add_meta_capsule(mb, (s * 0.084, 1.46, 0.38), (s * 0.110, 1.58, 0.05), 0.041, stiffness=2.1)
        sb.add_meta_capsule(mb, (s * 0.078, 1.42, 0.25), (s * 0.065, 1.30, 0.36), 0.033, stiffness=2.2)
        sb.add_meta_ellipsoid(mb, (s * 0.130, 1.62, -0.02), (0.036, 0.038, 0.15), rot_euler=(-0.44, 0.0, 0.0), stiffness=1.9, negative=True)
    sb.add_meta_ellipsoid(mb, (0.0, 1.34, 0.47), (0.060, 0.048, 0.11), stiffness=2.5, negative=True)

    # 2. Biomechanical Neck, Fused Exoskeletal Ribcage, Sternum, Gaunt Wasp-Waist & Pelvis
    sb.add_meta_capsule(mb, (0.0, 1.24, 0.04), (0.0, 1.46, 0.18), 0.080, stiffness=2.0)
    for s in (-1.0, 1.0):
        sb.add_meta_capsule(mb, (s * 0.076, 1.25, 0.10), (s * 0.066, 1.44, 0.21), 0.036, stiffness=2.1)
        sb.add_meta_capsule(mb, (s * 0.128, 1.24, -0.02), (s * 0.062, 1.50, 0.00), 0.044, stiffness=2.0)

    sb.add_meta_ellipsoid(mb, (0.0, 1.12, 0.05), (0.172, 0.195, 0.132), rot_euler=(0.20, 0.0, 0.0), stiffness=2.0)
    sb.add_meta_capsule(mb, (0.0, 1.29, 0.18), (0.0, 0.94, 0.17), 0.029, stiffness=2.2)
    for i in range(7):
        ry = 1.26 - i * 0.048
        rw = 0.210 - i * 0.012
        fz = 0.195 - i * 0.008
        for s in (-1.0, 1.0):
            sb.add_meta_curve(
                mb,
                [
                    (s * 0.03, ry + 0.015, -0.07),
                    (s * rw, ry - 0.005, 0.04),
                    (s * (rw * 0.72), ry - 0.024, fz * 0.88),
                    (s * 0.02, ry - 0.015, fz),
                ],
                0.021 - i * 0.0008, 0.016, segs=5, stiffness=2.15,
            )

    sb.add_meta_capsule(mb, (0.0, 1.32, -0.06), (0.0, 0.62, -0.08), 0.054, stiffness=2.1)
    sb.add_meta_capsule(mb, (0.0, 0.98, 0.01), (0.0, 0.66, -0.03), 0.094, stiffness=2.0)
    sb.add_meta_ellipsoid(mb, (0.0, 0.86, 0.14), (0.090, 0.100, 0.065), stiffness=2.1, negative=True)
    sb.add_meta_ellipsoid(mb, (0.0, 0.65, -0.04), (0.130, 0.095, 0.105), stiffness=2.0)
    for s in (-1.0, 1.0):
        sb.add_meta_capsule(mb, (s * 0.082, 0.70, -0.01), (s * 0.140, 0.63, 0.05), 0.038, stiffness=2.1)
    # Torn belly umbilical port
    sb.add_meta_capsule(mb, (0.0, 0.88, 0.07), (-0.04, 0.84, 0.155), 0.044, stiffness=2.1)

    # 3. Raptorial Stalking Forelimbs & 4-Fingered Scythe Hands
    hand_tips: list[tuple[float, Vector, Vector]] = []
    for s in (-1.0, 1.0):
        sh = (s * 0.235, 1.22, 0.02)
        el = (s * 0.39, 0.94, -0.08)
        wr = (s * 0.30, 0.80, 0.32)
        palm = (s * 0.26, 0.75, 0.39)

        sb.add_meta_capsule(mb, (s * 0.10, 1.24, 0.05), sh, 0.060, stiffness=2.0)
        sb.add_meta_ellipsoid(mb, sh, (0.084, 0.080, 0.076), stiffness=2.0)
        sb.add_meta_capsule(mb, (s * 0.20, 1.28, 0.04), (s * 0.30, 1.16, 0.00), 0.038, stiffness=2.1)
        sb.add_meta_capsule(mb, sh, el, 0.058, stiffness=2.0)
        sb.add_meta_capsule(mb, el, (el[0] + s * 0.035, el[1] - 0.02, el[2] - 0.065), 0.026, stiffness=2.1)
        sb.add_meta_capsule(mb, el, wr, 0.049, stiffness=2.0)
        sb.add_meta_capsule(mb, wr, palm, 0.043, stiffness=2.0)
        sb.add_meta_ellipsoid(mb, palm, (0.052, 0.054, 0.038), stiffness=2.1)

        p_vec = Vector(palm)
        for idx, spread in enumerate((-0.042, -0.013, 0.013, 0.042)):
            knuckle = p_vec + Vector((spread * 0.85, -0.030, 0.032))
            pip = knuckle + Vector((spread * 0.45 - s * 0.020, -0.080 - 0.012 * (idx in (1, 2)), 0.074))
            dip = pip + Vector((-s * 0.038 + spread * 0.15, -0.068, 0.036))
            sb.add_meta_capsule(mb, tuple(p_vec), tuple(knuckle), 0.018, stiffness=2.1)
            sb.add_meta_capsule(mb, tuple(knuckle), tuple(pip), 0.0155, stiffness=2.1)
            sb.add_meta_capsule(mb, tuple(pip), tuple(dip), 0.013, stiffness=2.1)
            hand_tips.append((s, pip, dip))

        th_k = p_vec + Vector((-s * 0.044, 0.010, 0.020))
        th_d = th_k + Vector((-s * 0.054, -0.048, 0.056))
        sb.add_meta_capsule(mb, tuple(p_vec), tuple(th_k), 0.018, stiffness=2.1)
        sb.add_meta_capsule(mb, tuple(th_k), tuple(th_d), 0.014, stiffness=2.1)
        hand_tips.append((s, th_k, th_d))

    # 4. Grounded Digitigrade Hind Legs (feet planted cleanly on Y = 0.04 -> talons touch Y = 0.0!)
    foot_tips: list[tuple[Vector, Vector]] = []
    for s in (-1.0, 1.0):
        hip = (s * 0.130, 0.64, -0.03)
        knee = (s * 0.225, 0.38, 0.22)
        ank = (s * 0.175, 0.18, -0.14)
        foot = (s * 0.190, 0.045, 0.08)

        sb.add_meta_capsule(mb, (0.0, 0.65, -0.04), hip, 0.072, stiffness=2.0)
        sb.add_meta_capsule(mb, hip, knee, 0.078, stiffness=2.0)
        sb.add_meta_capsule(mb, (hip[0], hip[1] - 0.03, hip[2] - 0.03), (knee[0], knee[1] + 0.03, knee[2] - 0.04), 0.050, stiffness=2.1)
        sb.add_meta_capsule(mb, knee, ank, 0.055, stiffness=2.0)
        sb.add_meta_capsule(mb, ank, foot, 0.044, stiffness=2.0)
        sb.add_meta_ellipsoid(mb, foot, (0.052, 0.038, 0.068), stiffness=2.1)

        f_vec = Vector(foot)
        for spread in (-0.036, 0.0, 0.036):
            tk = f_vec + Vector((spread, -0.010, 0.046))
            td = tk + Vector((spread * 0.35, -0.020, 0.068))
            sb.add_meta_capsule(mb, tuple(f_vec), tuple(tk), 0.018, stiffness=2.1)
            sb.add_meta_capsule(mb, tuple(tk), tuple(td), 0.014, stiffness=2.1)
            foot_tips.append((tk, td))

    # 5. Sweeping Predatory Whip-Tail extending behind (-Z) & arching up like a scorpion blade!
    for cx0, cy0, cz0 in ((0.085, 1.24, -0.08), (0.068, 1.06, -0.07)):
        for s in (-1.0, 1.0):
            sb.add_meta_capsule(mb, (s * 0.03, cy0, -0.05), (s * cx0, cy0 + 0.04, cz0 - 0.05), 0.036, stiffness=2.1)

    tail_ctrl = [
        (0.0, 0.64, -0.08),
        (0.0, 0.48, -0.36),
        (0.0, 0.38, -0.68),
        (0.0, 0.46, -0.98),
        (0.0, 0.68, -1.18),
        (0.0, 0.96, -1.22),
    ]
    sb.add_meta_curve(mb, tail_ctrl, 0.066, 0.020, segs=22, stiffness=2.05)

    def sculpt_a07(coords: np.ndarray, _norms: np.ndarray) -> np.ndarray:
        x, y, z = coords[:, 0], coords[:, 1], coords[:, 2]
        dome_mask = sp.smoothstep_np(1.48, 1.62, y) * sp.smoothstep_np(0.40, 0.12, z)
        rib_striations = 0.0034 * np.sin((y - 0.90) * 58.0 + np.abs(x) * 20.0 + z * 14.0) * (1.0 - 0.88 * dome_mask)
        tendons = 0.0032 * (sp.ridged3_np(x * 8.5, (y - 0.90) * 8.5, z * 8.5, octaves=3) - 0.32) * (1.0 - 0.80 * dome_mask)
        skull_under = 0.0020 * np.cos(x * 52.0) * dome_mask
        return (rib_striations + tendons + skull_under).astype(np.float32)

    core_obj = sp.build_core_mesh_from_metaball(mb, mb_obj, voxel_size=0.012, target_faces=2450, sculpt_fn=sculpt_a07)

    bm = bmesh.new()
    bm.from_mesh(core_obj.data)
    mat_layer = bm.faces.layers.int.new("mat_id")
    for f in bm.faces:
        f[mat_layer] = sp.MAT_BODY

    # Lateral cranial ridges, Giger neck conduits & crimson sensor slits
    for s in (-1.0, 1.0):
        sp.sweep_biomech_tube(
            bm, mat_layer,
            [(s * 0.090, 1.56, 0.18), (s * 0.156, 1.70, -0.05), (s * 0.165, 1.83, -0.30), (s * 0.110, 1.93, -0.52)],
            0.026, 0.004, sp.MAT_EXO_CHITIN, steps=8, sides=6, flatten=0.52, ridge_sharpness=0.55,
        )
        sp.sweep_biomech_tube(
            bm, mat_layer,
            [(s * 0.095, 1.52, 0.04), (s * 0.198, 1.38, 0.09), (s * 0.218, 1.24, 0.16), (s * 0.125, 1.12, 0.16)],
            0.023, 0.018, sp.MAT_CONDUIT, steps=10, sides=7, corrugation_amp=0.16, corrugation_freq=14.0,
        )
        sp.sweep_biomech_tube(
            bm, mat_layer,
            [(s * 0.082, 1.47, 0.405), (s * 0.098, 1.49, 0.345)],
            0.0075, 0.004, sp.MAT_BIO_GLOW, steps=3, sides=6,
        )

    # 4 Dorsal Chimney Spires + Spine Fins
    for cx0, cy0, cz0, cx1, cy1, cz1, r0, r1 in (
        (0.075, 1.25, -0.07, 0.185, 1.56, -0.40, 0.038, 0.027),
        (0.060, 1.07, -0.06, 0.145, 1.29, -0.36, 0.031, 0.022),
    ):
        for s in (-1.0, 1.0):
            sp.sweep_biomech_tube(
                bm, mat_layer,
                [(s * cx0, cy0, cz0), (s * (cx0 + cx1) * 0.52, (cy0 + cy1) * 0.52, (cz0 + cz1) * 0.50), (s * cx1, cy1, cz1)],
                r0, r1, sp.MAT_CONDUIT, steps=8, sides=7, corrugation_amp=0.13, corrugation_freq=8.0,
            )
    for k in range(8):
        vy = 1.36 - k * 0.092
        vz = -0.06 - 0.03 * math.sin(k * 0.35)
        sp.sweep_biomech_tube(
            bm, mat_layer,
            [(0.0, vy, vz + 0.02), (0.0, vy + 0.028, vz - 0.085)],
            0.019, 0.003, sp.MAT_EXO_CHITIN, steps=3, sides=5, flatten=0.36,
        )

    # Fangs + Inner Pharyngeal Jaw Piston
    for s in (-1.0, 1.0):
        for k in range(4):
            u = k / 3.0
            tx = s * (0.015 + u * 0.050)
            tz = 0.515 - (u ** 1.5) * 0.085
            flen = 0.050 - u * 0.014
            sp.sweep_biomech_tube(
                bm, mat_layer,
                [(tx, 1.39, tz), (tx * 0.92, 1.39 - flen, tz - 0.004)],
                0.0085 - u * 0.002, 0.0012, sp.MAT_CHROME_TIP, steps=3, sides=5,
            )
            lflen = 0.040 - u * 0.011
            ltz = 0.465 - (u ** 1.5) * 0.075
            sp.sweep_biomech_tube(
                bm, mat_layer,
                [(tx * 0.88, 1.29, ltz), (tx * 0.84, 1.29 + lflen, ltz - 0.003)],
                0.0075 - u * 0.0018, 0.0012, sp.MAT_CHROME_TIP, steps=3, sides=5,
            )

    sp.sweep_biomech_tube(
        bm, mat_layer,
        [(0.0, 1.35, 0.28), (0.0, 1.345, 0.42), (0.0, 1.34, 0.535)],
        0.021, 0.017, sp.MAT_CONDUIT, steps=5, sides=6, corrugation_amp=0.14, corrugation_freq=7.0,
    )
    for s in (-1.0, 1.0):
        sp.sweep_biomech_tube(
            bm, mat_layer,
            [(s * 0.012, 1.34, 0.53), (s * 0.008, 1.34, 0.59)],
            0.006, 0.001, sp.MAT_CHROME_TIP, steps=3, sides=5,
        )

    # Talons on hands & feet
    for s, pip, dip in hand_tips:
        tang = (dip - pip).normalized()
        claw_tip = dip + tang * 0.062 + Vector((-s * 0.028, -0.036, -0.004))
        sp.sweep_biomech_tube(
            bm, mat_layer,
            [tuple(dip - tang * 0.010), tuple((dip + claw_tip) * 0.5 + Vector((0, 0.006, 0.006))), tuple(claw_tip)],
            0.012, 0.0014, sp.MAT_CHROME_TIP, steps=4, sides=5, flatten=0.65,
        )
    for tk, td in foot_tips:
        tang = (td - tk).normalized()
        c_tip = td + tang * 0.052 + Vector((0.0, -0.014, 0.006))
        sp.sweep_biomech_tube(
            bm, mat_layer,
            [tuple(td - tang * 0.010), tuple(c_tip)],
            0.0125, 0.0015, sp.MAT_CHROME_TIP, steps=3, sides=5, flatten=0.65,
        )

    # Tail chevron blades + lethal scorpion spear-blade tip
    tail_pts = sb.catmull_rom_chain([Vector(p) for p in tail_ctrl], 12)
    for k in range(2, len(tail_pts) - 1):
        p = tail_pts[k]
        tang = (tail_pts[k + 1] - tail_pts[k - 1]).normalized()
        fin_dir = (Vector((0.0, 1.0, 0.0)) - tang * tang.y).normalized()
        sc = 1.0 - 0.48 * (k / len(tail_pts))
        sp.sweep_biomech_tube(
            bm, mat_layer,
            [tuple(p - fin_dir * 0.010), tuple(p + fin_dir * (0.068 * sc) - tang * 0.025)],
            0.016 * sc, 0.002, sp.MAT_EXO_CHITIN, steps=3, sides=5, flatten=0.30,
        )
    sp.sweep_biomech_tube(
        bm, mat_layer,
        [(0.0, 0.90, -1.21), (0.0, 1.06, -1.20), (0.0, 1.24, -1.08)],
        0.028, 0.0016, sp.MAT_CHROME_TIP, steps=6, sides=6, flatten=0.22, ridge_sharpness=0.85,
    )

    # Torn, severed life-support dorsal hose stumps & snapped belly umbilical stump (glowing ruptured tip!)
    for s in (-1.0, 1.0):
        sp.sweep_biomech_tube(
            bm, mat_layer,
            [(s * 0.095, 1.33, -0.05), (s * 0.24, 1.44, -0.24), (s * 0.29, 1.38, -0.36)],
            0.026, 0.020, sp.MAT_CONDUIT, steps=6, sides=6, corrugation_amp=0.14, corrugation_freq=8.0,
        )
        sp.sweep_biomech_tube(
            bm, mat_layer,
            [(s * 0.105, 1.34, -0.06), (s * 0.135, 1.38, -0.11)],
            0.032, 0.030, sp.MAT_BIO_GLOW, steps=3, sides=7,
        )
    sp.sweep_biomech_tube(
        bm, mat_layer,
        [(0.0, 0.88, 0.05), (-0.05, 0.82, 0.16), (-0.11, 0.70, 0.19)],
        0.036, 0.022, sp.MAT_UMBILICAL, steps=6, sides=6, corrugation_amp=0.11, corrugation_freq=7.0,
    )

    bmesh.ops.triangulate(bm, faces=bm.faces[:])
    bm.to_mesh(core_obj.data)
    bm.free()
    core_obj.data.update()

    # Clamp exact rest-pose soles to Y = 0.0
    me = core_obj.data
    coords = np.empty(len(me.vertices) * 3, dtype=np.float32)
    me.vertices.foreach_get("co", coords)
    coords = coords.reshape((-1, 3))
    coords[:, 1] -= float(coords[:, 1].min())
    me.vertices.foreach_set("co", coords.ravel())
    me.update()
    return core_obj


def make_a07_shader():
    def shader(pos: np.ndarray, norm: np.ndarray, ao: np.ndarray, curv: np.ndarray, mat: np.ndarray):
        px, py_raw, pz = pos[:, :, 0], pos[:, :, 1], pos[:, :, 2]
        # Shift Y back by -0.88 so the exact 3D procedural Giger rib/dome height thresholds from specimens.py align 1:1!
        py = py_raw - 0.88
        ny = norm[:, :, 1]
        h, w = ao.shape

        fbm_med = sp.fbm3_np(px * 7.5, py * 7.5, pz * 7.5, octaves=4)
        fbm_fine = sp.fbm3_np(px * 34.0, py * 34.0, pz * 34.0, octaves=3)
        capillaries = np.clip((sp.ridged3_np(px * 13.0, py * 13.0, pz * 13.0, octaves=3) - 0.38) * 3.0, 0.0, 1.0) ** 1.8
        giger_ribs = 0.5 + 0.5 * np.sin(py * 64.0 + np.abs(px) * 22.0 + pz * 15.0 + fbm_med * 2.8)

        rgb = np.zeros((h, w, 3), dtype=np.float32)
        height = np.full((h, w), 0.5, dtype=np.float32)
        glow = np.zeros((h, w), dtype=np.uint32)

        dome_w = sp.smoothstep_np(0.56 + 0.05 * fbm_med, 0.70, py) * sp.smoothstep_np(-0.35, 0.15, ny + 0.35)
        c_deep = np.array([0.032, 0.036, 0.040], dtype=np.float32)
        c_viscera = np.array([0.155, 0.026, 0.030], dtype=np.float32)
        c_chitin = np.array([0.150, 0.165, 0.158], dtype=np.float32)
        c_bone = np.array([0.46, 0.43, 0.35], dtype=np.float32)

        visc_w = np.clip((0.55 - ao) * 1.8 + 0.45 * capillaries * sp.smoothstep_np(0.30, -0.25, curv), 0.0, 0.85)
        base_body = c_deep[None, None, :] * (1.0 - visc_w[:, :, None]) + c_viscera[None, None, :] * visc_w[:, :, None]
        mid_w = np.clip(0.35 + 0.35 * giger_ribs + 0.25 * fbm_med, 0.0, 1.0) * sp.smoothstep_np(0.15, 0.75, ao)
        base_body = base_body * (1.0 - mid_w[:, :, None]) + c_chitin[None, None, :] * mid_w[:, :, None]
        bone_w = np.clip(sp.smoothstep_np(0.04, 0.52, curv) * (0.65 + 0.35 * fbm_med) * sp.smoothstep_np(0.25, 0.85, ao), 0.0, 0.92)
        base_body = base_body * (1.0 - bone_w[:, :, None]) + c_bone[None, None, :] * bone_w[:, :, None]

        skull_ghost = (
            sp.smoothstep_np(0.05, 0.42, pz)
            * (0.55 + 0.45 * np.cos(px * 42.0))
            * (1.0 - 0.65 * sp.smoothstep_np(0.04, 0.11, np.hypot(np.abs(px) - 0.058, py - 0.66)))
        )
        c_dome_dark = np.array([0.055, 0.068, 0.072], dtype=np.float32)
        c_dome_skull = np.array([0.44, 0.42, 0.36], dtype=np.float32)
        t_skull = np.clip(0.18 + 0.62 * skull_ghost + 0.22 * sp.smoothstep_np(0.05, 0.45, curv), 0.0, 0.92)
        dome_col = c_dome_dark[None, None, :] * (1.0 - t_skull[:, :, None]) + c_dome_skull[None, None, :] * t_skull[:, :, None]

        body_col = base_body * (1.0 - dome_w[:, :, None]) + dome_col * dome_w[:, :, None]
        body_h = (0.44 + 0.24 * giger_ribs + 0.18 * capillaries + 0.12 * fbm_fine) * (1.0 - 0.7 * dome_w) + (0.58 + 0.12 * skull_ghost) * (0.7 * dome_w)

        m = mat == sp.MAT_BODY
        rgb[m] = body_col[m]
        height[m] = body_h[m]

        m = mat == sp.MAT_EXO_CHITIN
        exo_lo = np.array([0.07, 0.078, 0.076], dtype=np.float32)
        exo_hi = np.array([0.48, 0.45, 0.37], dtype=np.float32)
        t_exo = np.clip(0.28 + 0.32 * fbm_med + 0.52 * sp.smoothstep_np(-0.05, 0.55, curv), 0.0, 1.0)
        rgb[m] = (exo_lo[None, None, :] * (1.0 - t_exo[:, :, None]) + exo_hi[None, None, :] * t_exo[:, :, None])[m]
        height[m] = (0.48 + 0.30 * t_exo + 0.12 * fbm_fine)[m]

        m = mat == sp.MAT_CONDUIT
        rings = 0.5 + 0.5 * np.sin((px * 18.0 + py * 46.0 + pz * 28.0) * 2.4)
        cond_lo = np.array([0.038, 0.045, 0.050], dtype=np.float32)
        cond_hi = np.array([0.26, 0.29, 0.30], dtype=np.float32)
        t_cond = np.clip(0.22 + 0.48 * rings + 0.35 * sp.smoothstep_np(0.0, 0.5, curv), 0.0, 1.0)
        rgb[m] = (cond_lo[None, None, :] * (1.0 - t_cond[:, :, None]) + cond_hi[None, None, :] * t_cond[:, :, None])[m]
        height[m] = (0.32 + 0.50 * rings + 0.08 * fbm_fine)[m]

        m = mat == sp.MAT_CHROME_TIP
        tip_lo = np.array([0.18, 0.18, 0.17], dtype=np.float32)
        tip_hi = np.array([0.76, 0.76, 0.72], dtype=np.float32)
        t_tip = np.clip(0.45 + 0.25 * fbm_fine + 0.38 * sp.smoothstep_np(0.0, 0.55, curv), 0.0, 1.0)
        rgb[m] = (tip_lo[None, None, :] * (1.0 - t_tip[:, :, None]) + tip_hi[None, None, :] * t_tip[:, :, None])[m]
        height[m] = (0.60 + 0.24 * fbm_fine)[m]

        m = mat == sp.MAT_UMBILICAL
        umb_lo = np.array([0.085, 0.018, 0.024], dtype=np.float32)
        umb_hi = np.array([0.32, 0.072, 0.088], dtype=np.float32)
        t_umb = np.clip(0.28 + 0.48 * capillaries + 0.28 * sp.smoothstep_np(0.0, 0.5, curv), 0.0, 1.0)
        rgb[m] = (umb_lo[None, None, :] * (1.0 - t_umb[:, :, None]) + umb_hi[None, None, :] * t_umb[:, :, None])[m]
        height[m] = (0.42 + 0.38 * capillaries + 0.10 * fbm_fine)[m]

        cavity_shade = np.clip(0.26 + 0.74 * ao, 0.14, 1.0) * np.clip(1.0 + 0.18 * curv, 0.76, 1.15)
        rgb *= cavity_shade[:, :, None]

        m = mat == sp.MAT_BIO_GLOW
        rgb[m] = np.array([0.95, 0.12, 0.07], dtype=np.float32)
        height[m] = 0.82
        glow[m] = np.uint32(1)
        return rgb, height, glow

    return shader


def build_a07_rig(rest_pos: np.ndarray) -> ArticulatedRig:
    rig = ArticulatedRig(rest_pos)
    rig.add_bone("pelvis", None, (0.0, 0.65, -0.04), (0.0, 0.82, 0.0), 0.22, gain=1.1)
    rig.add_bone("chest", "pelvis", (0.0, 0.88, 0.01), (0.0, 1.28, 0.05), 0.26, gain=1.2)
    rig.add_bone("head", "chest", (0.0, 1.28, 0.08), (0.0, 1.82, -0.20), 0.34, gain=1.35)
    rig.add_bone("inner_jaw", "head", (0.0, 1.35, 0.32), (0.0, 1.34, 0.58), 0.065, gain=2.4)

    for tag, s in (("L", 1.0), ("R", -1.0)):
        rig.add_bone(f"arm_{tag}", "chest", (s * 0.23, 1.22, 0.02), (s * 0.39, 0.94, -0.08), 0.15, gain=1.35)
        rig.add_bone(f"forearm_{tag}", f"arm_{tag}", (s * 0.39, 0.94, -0.08), (s * 0.24, 0.62, 0.46), 0.16, gain=1.55)
        rig.add_bone(f"thigh_{tag}", "pelvis", (s * 0.13, 0.64, -0.03), (s * 0.225, 0.38, 0.22), 0.16, gain=1.45)
        rig.add_bone(f"shin_{tag}", f"thigh_{tag}", (s * 0.225, 0.38, 0.22), (s * 0.18, 0.04, 0.08), 0.16, gain=1.55)

    rig.add_bone("tail_0", "pelvis", (0.0, 0.64, -0.08), (0.0, 0.43, -0.52), 0.16, gain=1.4)
    rig.add_bone("tail_1", "tail_0", (0.0, 0.43, -0.52), (0.0, 0.44, -0.92), 0.16, gain=1.5)
    rig.add_bone("tail_2", "tail_1", (0.0, 0.44, -0.92), (0.0, 1.22, -1.16), 0.22, gain=1.6)
    rig.finalize_weights()
    return rig


def animate_xenomorph(rig: ArticulatedRig, mature: bool):
    amp = 1.0 if mature else 1.18

    def deform(frame: int, rest_pos: np.ndarray, rest_nrm: np.ndarray) -> tuple[np.ndarray, np.ndarray]:
        rot: dict[str, tuple[float, float, float]] = {}
        trn: dict[str, tuple[float, float, float]] = {}
        clamp_ground = True

        # Clip 0: Stand (0..7, 8 frames, looping)
        if frame < 8:
            ph = (frame / 8.0) * math.tau
            breath = math.sin(ph)
            sway = math.sin(ph + 0.7)
            trn["pelvis"] = (0.0, -0.025 * (1.0 - breath), 0.0)
            rot["pelvis"] = (0.04 * breath, 0.06 * sway, 0.0)
            rot["chest"] = (0.08 + 0.06 * breath, 0.08 * sway, 0.03 * math.cos(ph))
            rot["head"] = (-0.06 * breath, 0.16 * math.sin(ph), 0.05 * sway)
            rot["arm_L"] = (0.10 * breath, 0.08, -0.06 * breath)
            rot["arm_R"] = (-0.08 * breath, -0.08, 0.06 * breath)
            rot["forearm_L"] = (-0.16 - 0.10 * breath, 0.0, 0.0)
            rot["forearm_R"] = (-0.16 + 0.08 * breath, 0.0, 0.0)
            rot["tail_0"] = (0.06 * breath, 0.22 * math.sin(ph), 0.0)
            rot["tail_1"] = (0.08 * math.cos(ph), 0.28 * math.sin(ph - 0.9), 0.0)
            rot["tail_2"] = (0.12 * math.sin(ph), 0.32 * math.sin(ph - 1.8), 0.0)

        # Clip 1: Walk (8..17, 10 frames, looping)
        elif frame < 18:
            ph = ((frame - 8) / 10.0) * math.tau
            s = math.sin(ph)
            c = math.cos(ph)
            trn["pelvis"] = (0.03 * s, 0.035 * abs(c), 0.0)
            rot["pelvis"] = (0.08, -0.14 * s, 0.05 * s)
            rot["chest"] = (0.16 + 0.04 * c, 0.16 * s, -0.04 * s)
            rot["head"] = (-0.10, -0.08 * s, 0.03 * c)
            rot["thigh_L"] = (-0.42 * s * amp, 0.0, 0.0)
            rot["shin_L"] = (max(0.0, 0.48 * c) * amp, 0.0, 0.0)
            rot["thigh_R"] = (0.42 * s * amp, 0.0, 0.0)
            rot["shin_R"] = (max(0.0, -0.48 * c) * amp, 0.0, 0.0)
            rot["arm_L"] = (0.32 * s, 0.0, 0.0)
            rot["forearm_L"] = (-0.22, 0.0, 0.0)
            rot["arm_R"] = (-0.32 * s, 0.0, 0.0)
            rot["forearm_R"] = (-0.22, 0.0, 0.0)
            rot["tail_0"] = (-0.08, 0.26 * s, 0.0)
            rot["tail_1"] = (0.06 * c, 0.30 * math.sin(ph - 0.8), 0.0)
            rot["tail_2"] = (0.10 * s, 0.34 * math.sin(ph - 1.6), 0.0)

        # Clip 2: Run (18..25, 8 frames, looping predatory sprint)
        elif frame < 26:
            ph = ((frame - 18) / 8.0) * math.tau
            s = math.sin(ph)
            c = math.cos(ph)
            trn["pelvis"] = (0.0, 0.06 * abs(s), 0.04 * c)
            rot["pelvis"] = (0.26 + 0.06 * c, -0.18 * s, 0.06 * s)
            rot["chest"] = (0.30 + 0.08 * c, 0.20 * s, -0.05 * s)
            rot["head"] = (-0.34 - 0.05 * c, -0.10 * s, 0.0)
            rot["thigh_L"] = (-0.72 * s * amp, 0.0, 0.0)
            rot["shin_L"] = (0.58 * max(0.0, c) * amp, 0.0, 0.0)
            rot["thigh_R"] = (0.72 * s * amp, 0.0, 0.0)
            rot["shin_R"] = (0.58 * max(0.0, -c) * amp, 0.0, 0.0)
            rot["arm_L"] = (0.52 * s - 0.18, 0.10, -0.12)
            rot["forearm_L"] = (-0.35, 0.0, 0.0)
            rot["arm_R"] = (-0.52 * s - 0.18, -0.10, 0.12)
            rot["forearm_R"] = (-0.35, 0.0, 0.0)
            rot["tail_0"] = (-0.28, 0.24 * s, 0.0)
            rot["tail_1"] = (-0.18, 0.32 * math.sin(ph - 0.8), 0.0)
            rot["tail_2"] = (-0.24, 0.36 * math.sin(ph - 1.6), 0.0)

        # Clip 3: Attack (26..35, 10 frames, strike release at step 4 = frame 30)
        elif frame < 36:
            k = frame - 26
            if k <= 2:
                # Wind-up coil backward, arms raised high & wide, tail arching overhead
                u = k / 2.0
                trn["pelvis"] = (0.0, -0.05 * u, -0.10 * u)
                rot["pelvis"] = (-0.18 * u, 0.0, 0.0)
                rot["chest"] = (-0.24 * u, 0.0, 0.0)
                rot["head"] = (0.14 * u, 0.0, 0.0)
                rot["arm_L"] = (-0.85 * u, 0.35 * u, -0.45 * u)
                rot["arm_R"] = (-0.85 * u, -0.35 * u, 0.45 * u)
                rot["forearm_L"] = (-0.45 * u, 0.0, 0.0)
                rot["forearm_R"] = (-0.45 * u, 0.0, 0.0)
                rot["tail_0"] = (0.35 * u, 0.0, 0.0)
                rot["tail_1"] = (0.48 * u, 0.0, 0.0)
                rot["tail_2"] = (0.55 * u, 0.0, 0.0)
            elif k <= 5:
                # Explosive forward slash + inner pharyngeal jaw piston thrust + scorpion tail strike!
                u = (k - 2) / 3.0
                punch = math.sin(u * math.pi * 0.65)
                trn["pelvis"] = (0.0, 0.04 * punch, 0.26 * punch)
                rot["pelvis"] = (0.34 * punch, 0.0, 0.0)
                rot["chest"] = (0.38 * punch, 0.0, 0.0)
                rot["head"] = (-0.32 * punch, 0.0, 0.0)
                trn["inner_jaw"] = (0.0, 0.0, 0.22 * punch if mature else 0.10 * punch)
                rot["arm_L"] = (0.68 * punch - 0.20, -0.42 * punch, 0.28 * punch)
                rot["arm_R"] = (0.68 * punch - 0.20, 0.42 * punch, -0.28 * punch)
                rot["forearm_L"] = (-0.15, -0.30 * punch, 0.0)
                rot["forearm_R"] = (-0.15, 0.30 * punch, 0.0)
                rot["thigh_L"] = (-0.38 * punch, 0.0, 0.0)
                rot["thigh_R"] = (0.28 * punch, 0.0, 0.0)
                rot["tail_0"] = (0.55 * punch, 0.0, 0.0)
                rot["tail_1"] = (0.72 * punch, 0.0, 0.0)
                rot["tail_2"] = (0.85 * punch, 0.0, 0.0)
            else:
                # Recovery back to stalking stance
                u = 1.0 - (k - 5) / 4.0
                trn["pelvis"] = (0.0, 0.0, 0.18 * u)
                rot["pelvis"] = (0.22 * u, 0.0, 0.0)
                rot["chest"] = (0.24 * u, 0.0, 0.0)
                rot["head"] = (-0.18 * u, 0.0, 0.0)
                trn["inner_jaw"] = (0.0, 0.0, 0.08 * u if mature else 0.04 * u)
                rot["arm_L"] = (0.30 * u, -0.18 * u, 0.0)
                rot["arm_R"] = (0.30 * u, 0.18 * u, 0.0)
                rot["tail_0"] = (0.25 * u, 0.0, 0.0)
                rot["tail_1"] = (0.35 * u, 0.0, 0.0)

        # Clip 4: Pain (36..40, 5 frames, violent flinch/recoil)
        elif frame < 41:
            u = math.sin(((frame - 36 + 1) / 5.0) * math.pi)
            trn["pelvis"] = (0.0, -0.04 * u, -0.14 * u)
            rot["pelvis"] = (-0.28 * u, 0.18 * u, 0.08 * u)
            rot["chest"] = (-0.36 * u, -0.22 * u, 0.12 * u)
            rot["head"] = (-0.42 * u, 0.25 * u, -0.15 * u)
            rot["arm_L"] = (-0.65 * u, 0.45 * u, -0.55 * u)
            rot["arm_R"] = (-0.50 * u, -0.45 * u, 0.55 * u)
            rot["tail_0"] = (0.25 * u, -0.40 * u, 0.0)
            rot["tail_1"] = (0.35 * u, 0.45 * u, 0.0)

        # Clip 5: Death (41..49, 9 frames, agonized rear-up then curled arachnid collapse onto Y = 0)
        elif frame < 50:
            k = frame - 41
            if k <= 2:
                u = (k + 1) / 3.0
                rot["pelvis"] = (-0.25 * u, 0.12 * u, 0.10 * u)
                rot["chest"] = (-0.42 * u, -0.15 * u, 0.14 * u)
                rot["head"] = (-0.52 * u, 0.22 * u, 0.0)
                rot["arm_L"] = (-0.85 * u, 0.40 * u, -0.60 * u)
                rot["arm_R"] = (-0.75 * u, -0.40 * u, 0.60 * u)
                rot["tail_0"] = (0.40 * u, 0.25 * u, 0.0)
                rot["tail_1"] = (0.50 * u, -0.30 * u, 0.0)
            else:
                u = (k - 2) / 6.0
                u_s = u * u * (3.0 - 2.0 * u)
                rot["pelvis"] = (0.35 * u_s, 0.22 * u_s, 1.38 * u_s)
                rot["chest"] = (0.48 * u_s, 0.0, 0.15 * u_s)
                rot["head"] = (0.42 * u_s, -0.25 * u_s, 0.0)
                rot["arm_L"] = (0.55 * u_s, -0.45 * u_s, 0.35 * u_s)
                rot["forearm_L"] = (-0.65 * u_s, 0.0, 0.0)
                rot["arm_R"] = (0.62 * u_s, 0.45 * u_s, -0.35 * u_s)
                rot["forearm_R"] = (-0.72 * u_s, 0.0, 0.0)
                rot["thigh_L"] = (-0.85 * u_s, 0.0, 0.20 * u_s)
                rot["shin_L"] = (0.95 * u_s, 0.0, 0.0)
                rot["thigh_R"] = (-0.70 * u_s, 0.0, -0.15 * u_s)
                rot["shin_R"] = (0.88 * u_s, 0.0, 0.0)
                rot["tail_0"] = (0.65 * u_s, 0.45 * u_s, 0.0)
                rot["tail_1"] = (0.85 * u_s, 0.55 * u_s, 0.0)
                rot["tail_2"] = (0.75 * u_s, 0.45 * u_s, 0.0)

        # Clip 6: Capsule Breach Leap (50..55, 6 frames: fetal stasis -> glass-shattering pounce -> predator landing!)
        else:
            k = frame - 50
            if k == 0:
                # Curled fetal stasis inside capsule
                clamp_ground = False
                trn["pelvis"] = (0.0, 0.18, 0.0)
                rot["pelvis"] = (0.38, 0.0, 0.0)
                rot["chest"] = (0.45, 0.0, 0.0)
                rot["head"] = (0.48, 0.0, 0.0)
                rot["arm_L"] = (0.55, -0.35, 0.25)
                rot["forearm_L"] = (-0.75, 0.0, 0.0)
                rot["arm_R"] = (0.55, 0.35, -0.25)
                rot["forearm_R"] = (-0.75, 0.0, 0.0)
                rot["thigh_L"] = (-0.95, 0.0, 0.0)
                rot["shin_L"] = (1.10, 0.0, 0.0)
                rot["thigh_R"] = (-0.95, 0.0, 0.0)
                rot["shin_R"] = (1.10, 0.0, 0.0)
                rot["tail_0"] = (0.75, 0.40, 0.0)
                rot["tail_1"] = (0.90, 0.55, 0.0)
                rot["tail_2"] = (0.85, 0.50, 0.0)
            elif k <= 3:
                # Mid-air glass-shattering pounce: torso horizontal, arms/claws thrust forward, legs kicking back!
                clamp_ground = False
                u = k / 3.0
                trn["pelvis"] = (0.0, 0.15 * (1.0 - 0.5 * u), 0.12 * u)
                rot["pelvis"] = (0.52 * u, 0.0, 0.0)
                rot["chest"] = (0.36, 0.0, 0.0)
                rot["head"] = (-0.48 * u, 0.0, 0.0)
                trn["inner_jaw"] = (0.0, 0.0, 0.16 * u if mature else 0.08 * u)
                rot["arm_L"] = (-0.95 * u, 0.22 * u, -0.32 * u)
                rot["forearm_L"] = (-0.18, 0.0, 0.0)
                rot["arm_R"] = (-0.95 * u, -0.22 * u, 0.32 * u)
                rot["forearm_R"] = (-0.18, 0.0, 0.0)
                rot["thigh_L"] = (0.58 * u, 0.0, 0.0)
                rot["shin_L"] = (-0.35 * u, 0.0, 0.0)
                rot["thigh_R"] = (0.52 * u, 0.0, 0.0)
                rot["shin_R"] = (-0.30 * u, 0.0, 0.0)
                rot["tail_0"] = (-0.42 * u, 0.0, 0.0)
                rot["tail_1"] = (-0.32 * u, 0.0, 0.0)
                rot["tail_2"] = (-0.25 * u, 0.0, 0.0)
            else:
                # Heavy crouched 3-point predator landing impact on gallery walkway (frames 54..55)
                u = 1.0 - (k - 4) * 0.55
                trn["pelvis"] = (0.0, -0.10 * u, 0.05 * u)
                rot["pelvis"] = (0.28 * u, 0.0, 0.0)
                rot["chest"] = (0.34 * u, 0.0, 0.0)
                rot["head"] = (-0.36 * u, 0.0, 0.0)
                rot["arm_L"] = (0.35 * u, 0.18 * u, -0.22 * u)
                rot["arm_R"] = (0.35 * u, -0.18 * u, 0.22 * u)
                rot["thigh_L"] = (-0.45 * u, 0.0, 0.0)
                rot["shin_L"] = (0.52 * u, 0.0, 0.0)
                rot["thigh_R"] = (-0.38 * u, 0.0, 0.0)
                rot["shin_R"] = (0.45 * u, 0.0, 0.0)
                rot["tail_0"] = (0.32 * u, 0.0, 0.0)
                rot["tail_1"] = (0.45 * u, 0.0, 0.0)

        return rig.evaluate(rest_pos, rest_nrm, rot, trn, ground_clamp=clamp_ground)

    return deform


# ---------------------------------------------------------------------------
# Combat Rest-Pose Sculpt for Juvenile / Larval Xenomorph Chimera A-08 (feet on Y = 0, ~1.06m tall)
# ---------------------------------------------------------------------------
def build_a08_combat_mesh() -> bpy.types.Object:
    sb.reset_scene()
    mb, mb_obj = sb.new_metaball("A08CombatMeta", resolution=0.011)

    # Agile low-slung juvenile Xenomorph / Chestburster predator (grounded on Y = 0, head up to Y = 1.04)
    dome_pts = [
        (0.0, 0.72, 0.38),
        (0.0, 0.84, 0.26),
        (0.0, 0.94, 0.06),
        (0.0, 1.02, -0.18),
        (0.0, 1.06, -0.38),
    ]
    dome_chain = sb.catmull_rom_chain([Vector(p) for p in dome_pts], 12)
    for i in range(len(dome_chain) - 1):
        u = i / (len(dome_chain) - 1)
        r = 0.076 + 0.048 * math.sin(u * math.pi * 0.75) - 0.032 * (u ** 2.0)
        sb.add_meta_capsule(mb, tuple(dome_chain[i]), tuple(dome_chain[i + 1]), r, stiffness=2.0)

    sb.add_meta_capsule(mb, (0.0, 0.74, 0.22), (0.0, 0.68, 0.40), 0.060, stiffness=2.1)
    sb.add_meta_capsule(mb, (0.0, 0.67, 0.18), (0.0, 0.61, 0.34), 0.045, stiffness=2.1)
    for s in (-1.0, 1.0):
        sb.add_meta_ellipsoid(mb, (s * 0.098, 0.78, 0.31), (0.026, 0.030, 0.034), stiffness=2.1, negative=True)
    sb.add_meta_ellipsoid(mb, (0.0, 0.64, 0.37), (0.042, 0.028, 0.065), stiffness=2.4, negative=True)

    # Spine, 6 pairs of embryonic ribs, vascular nutrient bio-sac belly & torn placental navel mound
    sb.add_meta_curve(
        mb,
        [(0.0, 0.76, 0.08), (0.0, 0.60, -0.04), (0.0, 0.44, -0.07), (0.0, 0.32, -0.05)],
        0.078, 0.064, segs=8, stiffness=2.0,
    )
    sb.add_meta_ellipsoid(mb, (0.0, 0.46, 0.05), (0.110, 0.130, 0.105), stiffness=2.0)
    for i in range(6):
        ry = 0.64 - i * 0.040
        rw = 0.132 - i * 0.006
        for s in (-1.0, 1.0):
            sb.add_meta_curve(
                mb,
                [
                    (s * 0.02, ry + 0.012, -0.08),
                    (s * rw, ry - 0.004, 0.02),
                    (s * (rw * 0.74), ry - 0.020, 0.12),
                    (s * 0.025, ry - 0.014, 0.145 - i * 0.005),
                ],
                0.014, 0.010, segs=4, stiffness=2.15,
            )
    sb.add_meta_ellipsoid(mb, (-0.02, 0.42, 0.12), (0.048, 0.050, 0.042), stiffness=2.1)

    # Clasping Raptorial Forelimbs
    a08_claws: list[tuple[Vector, Vector]] = []
    for s in (-1.0, 1.0):
        sh = (s * 0.135, 0.62, 0.00)
        el = (s * 0.23, 0.45, -0.04)
        wr = (s * 0.15, 0.42, 0.22)
        palm = (s * 0.12, 0.40, 0.27)
        sb.add_meta_capsule(mb, (s * 0.06, 0.63, -0.02), sh, 0.046, stiffness=2.0)
        sb.add_meta_capsule(mb, sh, el, 0.040, stiffness=2.0)
        sb.add_meta_capsule(mb, el, wr, 0.033, stiffness=2.0)
        sb.add_meta_capsule(mb, wr, palm, 0.029, stiffness=2.0)
        p_vec = Vector(palm)
        for spread in (-0.022, -0.007, 0.008, 0.022):
            fk = p_vec + Vector((spread * 0.75, -0.010, 0.026))
            fd = fk + Vector((-s * 0.028, -0.022, 0.036))
            sb.add_meta_capsule(mb, tuple(p_vec), tuple(fk), 0.0115, stiffness=2.1)
            sb.add_meta_capsule(mb, tuple(fk), tuple(fd), 0.009, stiffness=2.1)
            a08_claws.append((fk, fd))

    # Agile Crouched Digitigrade Hind-Limbs planted on Y = 0.03
    for s in (-1.0, 1.0):
        hip = (s * 0.095, 0.32, -0.03)
        knee = (s * 0.185, 0.22, 0.14)
        ank = (s * 0.145, 0.10, -0.09)
        foot = (s * 0.155, 0.032, 0.06)
        sb.add_meta_capsule(mb, (0.0, 0.33, -0.04), hip, 0.052, stiffness=2.0)
        sb.add_meta_capsule(mb, hip, knee, 0.050, stiffness=2.0)
        sb.add_meta_capsule(mb, knee, ank, 0.038, stiffness=2.0)
        sb.add_meta_capsule(mb, ank, foot, 0.032, stiffness=2.0)
        f_vec = Vector(foot)
        for spread in (-0.022, 0.0, 0.022):
            tk = f_vec + Vector((spread, -0.008, 0.032))
            td = tk + Vector((spread * 0.25, -0.014, 0.042))
            sb.add_meta_capsule(mb, tuple(f_vec), tuple(tk), 0.012, stiffness=2.1)
            sb.add_meta_capsule(mb, tuple(tk), tuple(td), 0.0095, stiffness=2.1)
            a08_claws.append((tk, td))

    # Muscular Serpentine Chestburster Whip-Tail sweeping behind (-Z)
    larval_tail = [
        (0.0, 0.31, -0.06),
        (0.0, 0.18, -0.28),
        (0.0, 0.11, -0.54),
        (0.0, 0.16, -0.78),
        (0.0, 0.32, -0.94),
        (0.0, 0.50, -0.96),
    ]
    sb.add_meta_curve(mb, larval_tail, 0.058, 0.013, segs=20, stiffness=2.05)

    def sculpt_a08(coords: np.ndarray, _norms: np.ndarray) -> np.ndarray:
        x, y, z = coords[:, 0], coords[:, 1], coords[:, 2]
        head_mask = sp.smoothstep_np(0.70, 0.84, y)
        suture = -0.0042 * np.exp(-((x / 0.016) ** 2)) * head_mask
        vessels = 0.0028 * (sp.ridged3_np(x * 10.5, (y - 0.55) * 10.5, z * 10.5, octaves=3) - 0.30)
        somites = 0.0026 * np.sin(((y - 0.55) * 1.1 + z * 0.45) * 64.0) * (1.0 - 0.78 * head_mask)
        return (suture + vessels + somites).astype(np.float32)

    core_obj = sp.build_core_mesh_from_metaball(mb, mb_obj, voxel_size=0.0095, target_faces=2250, sculpt_fn=sculpt_a08)

    bm = bmesh.new()
    bm.from_mesh(core_obj.data)
    mat_layer = bm.faces.layers.int.new("mat_id")
    for f in bm.faces:
        f[mat_layer] = sp.MAT_BODY

    # Emerging dorsal spine buds & tail needle spike
    for k in range(9):
        vy = 0.72 - k * 0.050
        vz = -0.06 - 0.04 * math.sin(k * 0.3)
        sp.sweep_biomech_tube(
            bm, mat_layer,
            [(0.0, vy, vz + 0.015), (0.0, vy + 0.018, vz - 0.050)],
            0.014, 0.002, sp.MAT_EXO_CHITIN, steps=3, sides=5, flatten=0.35,
        )
    sp.sweep_biomech_tube(
        bm, mat_layer,
        [(0.0, 0.46, -0.96), (0.0, 0.62, -0.90)],
        0.015, 0.0014, sp.MAT_CHROME_TIP, steps=5, sides=6, flatten=0.35,
    )

    for fk, fd in a08_claws:
        tang = (fd - fk).normalized()
        sp.sweep_biomech_tube(
            bm, mat_layer,
            [tuple(fd - tang * 0.006), tuple(fd + tang * 0.032 + Vector((0, -0.010, 0.0)))],
            0.008, 0.001, sp.MAT_CHROME_TIP, steps=3, sides=5,
        )
    for s in (-1.0, 1.0):
        for k in range(3):
            tx = s * (0.012 + k * 0.016)
            tz = 0.385 - k * 0.024
            sp.sweep_biomech_tube(bm, mat_layer, [(tx, 0.68, tz), (tx * 0.92, 0.646, tz + 0.004)], 0.0055, 0.0009, sp.MAT_CHROME_TIP, steps=3, sides=5)
        sp.sweep_biomech_tube(
            bm, mat_layer,
            [(s * 0.070, 0.775, 0.295), (s * 0.082, 0.795, 0.255)],
            0.0065, 0.0038, sp.MAT_BIO_GLOW, steps=3, sides=6,
        )
        # Torn dorsal cranial catheter stumps
        sp.sweep_biomech_tube(
            bm, mat_layer,
            [(s * 0.062, 0.96, -0.06), (s * 0.16, 1.06, -0.22)],
            0.016, 0.012, sp.MAT_CONDUIT, steps=5, sides=6, corrugation_amp=0.12, corrugation_freq=8.0,
        )

    # Torn placental umbilical stump
    sp.sweep_biomech_tube(
        bm, mat_layer,
        [(-0.02, 0.42, 0.12), (-0.07, 0.35, 0.19), (-0.11, 0.25, 0.18)],
        0.022, 0.013, sp.MAT_UMBILICAL, steps=5, sides=6, corrugation_amp=0.09, corrugation_freq=6.0,
    )

    bmesh.ops.triangulate(bm, faces=bm.faces[:])
    bm.to_mesh(core_obj.data)
    bm.free()
    core_obj.data.update()

    me = core_obj.data
    coords = np.empty(len(me.vertices) * 3, dtype=np.float32)
    me.vertices.foreach_get("co", coords)
    coords = coords.reshape((-1, 3))
    coords[:, 1] -= float(coords[:, 1].min())
    me.vertices.foreach_set("co", coords.ravel())
    me.update()
    return core_obj


def make_a08_shader():
    def shader(pos: np.ndarray, norm: np.ndarray, ao: np.ndarray, curv: np.ndarray, mat: np.ndarray):
        px, py_raw, pz = pos[:, :, 0], pos[:, :, 1], pos[:, :, 2]
        py = py_raw - 0.54
        h, w = ao.shape

        fbm_med = sp.fbm3_np(px * 7.5, py * 7.5, pz * 7.5, octaves=4)
        fbm_fine = sp.fbm3_np(px * 34.0, py * 34.0, pz * 34.0, octaves=3)
        capillaries = np.clip((sp.ridged3_np(px * 13.0, py * 13.0, pz * 13.0, octaves=3) - 0.38) * 3.0, 0.0, 1.0) ** 1.8
        giger_ribs = 0.5 + 0.5 * np.sin(py * 64.0 + np.abs(px) * 22.0 + pz * 15.0 + fbm_med * 2.8)

        rgb = np.zeros((h, w, 3), dtype=np.float32)
        height = np.full((h, w), 0.5, dtype=np.float32)
        glow = np.zeros((h, w), dtype=np.uint32)

        dome_w = sp.smoothstep_np(0.20 + 0.04 * fbm_med, 0.34, py)
        sac_w = sp.smoothstep_np(0.08, -0.06, py) * sp.smoothstep_np(-0.32, -0.16, py) * sp.smoothstep_np(-0.04, 0.08, pz)

        c_flesh_deep = np.array([0.13, 0.038, 0.068], dtype=np.float32)
        c_flesh_mid = np.array([0.38, 0.25, 0.27], dtype=np.float32)
        c_bone_pale = np.array([0.60, 0.53, 0.48], dtype=np.float32)
        c_vein = np.array([0.17, 0.018, 0.038], dtype=np.float32)

        t_mid = np.clip(0.38 + 0.35 * fbm_med + 0.22 * giger_ribs, 0.0, 1.0) * sp.smoothstep_np(0.12, 0.72, ao)
        base_body = c_flesh_deep[None, None, :] * (1.0 - t_mid[:, :, None]) + c_flesh_mid[None, None, :] * t_mid[:, :, None]
        bone_w = np.clip(sp.smoothstep_np(0.05, 0.50, curv) * sp.smoothstep_np(0.25, 0.85, ao), 0.0, 0.88)
        base_body = base_body * (1.0 - bone_w[:, :, None]) + c_bone_pale[None, None, :] * bone_w[:, :, None]

        c_dome_sinus = np.array([0.14, 0.055, 0.13], dtype=np.float32)
        c_dome_pearl = np.array([0.58, 0.50, 0.52], dtype=np.float32)
        t_pearl = np.clip(0.76 - 0.62 * capillaries + 0.16 * fbm_med, 0.12, 0.95)
        dome_col = c_dome_sinus[None, None, :] * (1.0 - t_pearl[:, :, None]) + c_dome_pearl[None, None, :] * t_pearl[:, :, None]

        body_col = base_body * (1.0 - dome_w[:, :, None]) + dome_col * dome_w[:, :, None]
        vein_strength = capillaries * (0.45 + 0.45 * sac_w) * (1.0 - 0.4 * bone_w)
        body_col = body_col * (1.0 - vein_strength[:, :, None]) + c_vein[None, None, :] * vein_strength[:, :, None]
        body_h = 0.46 + 0.20 * giger_ribs + 0.22 * vein_strength + 0.10 * fbm_fine

        m = mat == sp.MAT_BODY
        rgb[m] = body_col[m]
        height[m] = body_h[m]

        m = mat == sp.MAT_EXO_CHITIN
        exo_lo = np.array([0.18, 0.12, 0.14], dtype=np.float32)
        exo_hi = np.array([0.58, 0.52, 0.47], dtype=np.float32)
        t_exo = np.clip(0.28 + 0.32 * fbm_med + 0.52 * sp.smoothstep_np(-0.05, 0.55, curv), 0.0, 1.0)
        rgb[m] = (exo_lo[None, None, :] * (1.0 - t_exo[:, :, None]) + exo_hi[None, None, :] * t_exo[:, :, None])[m]
        height[m] = (0.48 + 0.30 * t_exo + 0.12 * fbm_fine)[m]

        m = mat == sp.MAT_CONDUIT
        rings = 0.5 + 0.5 * np.sin((px * 18.0 + py * 46.0 + pz * 28.0) * 2.4)
        cond_lo = np.array([0.038, 0.045, 0.050], dtype=np.float32)
        cond_hi = np.array([0.26, 0.29, 0.30], dtype=np.float32)
        t_cond = np.clip(0.22 + 0.48 * rings + 0.35 * sp.smoothstep_np(0.0, 0.5, curv), 0.0, 1.0)
        rgb[m] = (cond_lo[None, None, :] * (1.0 - t_cond[:, :, None]) + cond_hi[None, None, :] * t_cond[:, :, None])[m]
        height[m] = (0.32 + 0.50 * rings + 0.08 * fbm_fine)[m]

        m = mat == sp.MAT_CHROME_TIP
        tip_lo = np.array([0.20, 0.19, 0.18], dtype=np.float32)
        tip_hi = np.array([0.78, 0.77, 0.73], dtype=np.float32)
        t_tip = np.clip(0.45 + 0.25 * fbm_fine + 0.38 * sp.smoothstep_np(0.0, 0.55, curv), 0.0, 1.0)
        rgb[m] = (tip_lo[None, None, :] * (1.0 - t_tip[:, :, None]) + tip_hi[None, None, :] * t_tip[:, :, None])[m]
        height[m] = (0.60 + 0.24 * fbm_fine)[m]

        m = mat == sp.MAT_UMBILICAL
        umb_lo = np.array([0.085, 0.018, 0.024], dtype=np.float32)
        umb_hi = np.array([0.32, 0.072, 0.088], dtype=np.float32)
        t_umb = np.clip(0.28 + 0.48 * capillaries + 0.28 * sp.smoothstep_np(0.0, 0.5, curv), 0.0, 1.0)
        rgb[m] = (umb_lo[None, None, :] * (1.0 - t_umb[:, :, None]) + umb_hi[None, None, :] * t_umb[:, :, None])[m]
        height[m] = (0.42 + 0.38 * capillaries + 0.10 * fbm_fine)[m]

        cavity_shade = np.clip(0.26 + 0.74 * ao, 0.14, 1.0) * np.clip(1.0 + 0.18 * curv, 0.76, 1.15)
        rgb *= cavity_shade[:, :, None]

        m = mat == sp.MAT_BIO_GLOW
        rgb[m] = np.array([0.96, 0.38, 0.14], dtype=np.float32)
        height[m] = 0.82
        glow[m] = np.uint32(1)
        return rgb, height, glow

    return shader


def build_a08_rig(rest_pos: np.ndarray) -> ArticulatedRig:
    rig = ArticulatedRig(rest_pos)
    rig.add_bone("pelvis", None, (0.0, 0.32, -0.04), (0.0, 0.45, 0.02), 0.16, gain=1.1)
    rig.add_bone("chest", "pelvis", (0.0, 0.45, 0.02), (0.0, 0.70, 0.04), 0.18, gain=1.2)
    rig.add_bone("head", "chest", (0.0, 0.70, 0.06), (0.0, 1.04, -0.22), 0.24, gain=1.35)
    rig.add_bone("inner_jaw", "head", (0.0, 0.67, 0.24), (0.0, 0.66, 0.42), 0.045, gain=2.0)

    for tag, s in (("L", 1.0), ("R", -1.0)):
        rig.add_bone(f"arm_{tag}", "chest", (s * 0.135, 0.62, 0.00), (s * 0.23, 0.45, -0.04), 0.11, gain=1.35)
        rig.add_bone(f"forearm_{tag}", f"arm_{tag}", (s * 0.23, 0.45, -0.04), (s * 0.11, 0.36, 0.32), 0.12, gain=1.55)
        rig.add_bone(f"thigh_{tag}", "pelvis", (s * 0.095, 0.32, -0.03), (s * 0.185, 0.22, 0.14), 0.11, gain=1.45)
        rig.add_bone(f"shin_{tag}", f"thigh_{tag}", (s * 0.185, 0.22, 0.14), (s * 0.15, 0.02, 0.08), 0.12, gain=1.55)

    rig.add_bone("tail_0", "pelvis", (0.0, 0.31, -0.06), (0.0, 0.14, -0.44), 0.12, gain=1.4)
    rig.add_bone("tail_1", "tail_0", (0.0, 0.14, -0.44), (0.0, 0.16, -0.78), 0.12, gain=1.5)
    rig.add_bone("tail_2", "tail_1", (0.0, 0.16, -0.78), (0.0, 0.62, -0.94), 0.16, gain=1.6)
    rig.finalize_weights()
    return rig


# ---------------------------------------------------------------------------
# Combat Rest-Pose Sculpt for Quadruped "Runner" Xenomorph Chimera A-09
# (all 4 clawed paws on Y = 0, sleek wall/ceiling-climbing Alien-3 silhouette, ~0.83m tall)
# ---------------------------------------------------------------------------
def build_a09_combat_mesh() -> bpy.types.Object:
    sb.reset_scene()
    mb, mb_obj = sb.new_metaball("A09CombatMeta", resolution=0.0105)

    # 1. Eyeless Streamlined Dolichocephalic Runner Cranial Dome (glass-smooth continuous parabolic arc)
    dome_pts = [
        (0.0, 0.52, 0.57),
        (0.0, 0.63, 0.39),
        (0.0, 0.73, 0.15),
        (0.0, 0.80, -0.10),
        (0.0, 0.82, -0.32),
    ]
    dome_chain = sb.catmull_rom_chain([Vector(p) for p in dome_pts], 30)
    for i in range(len(dome_chain) - 1):
        u = i / (len(dome_chain) - 1)
        r = 0.072 + 0.028 * math.sin(u * math.pi * 0.86) - 0.032 * (u ** 2.1)
        sb.add_meta_capsule(mb, tuple(dome_chain[i]), tuple(dome_chain[i + 1]), r, stiffness=2.0)

    # Snarling maxilla, retracted armoured upper lip & hinged lower mandible
    sb.add_meta_capsule(mb, (0.0, 0.50, 0.33), (0.0, 0.49, 0.57), 0.064, stiffness=2.1)
    sb.add_meta_capsule(mb, (0.0, 0.43, 0.28), (0.0, 0.38, 0.51), 0.048, stiffness=2.1)
    for s in (-1.0, 1.0):
        sb.add_meta_capsule(mb, (s * 0.068, 0.54, 0.45), (s * 0.092, 0.65, 0.14), 0.035, stiffness=2.1)
        sb.add_meta_capsule(mb, (s * 0.064, 0.49, 0.33), (s * 0.052, 0.40, 0.44), 0.028, stiffness=2.2)
        # Carved Gigerian temporal/cheek hollows (eyeless biomechanical skull)
        sb.add_meta_ellipsoid(
            mb, (s * 0.108, 0.66, 0.10), (0.030, 0.032, 0.13),
            rot_euler=(-0.38, 0.0, 0.0), stiffness=1.95, negative=True,
        )
    # Oral cavity recess between upper and lower jaws
    sb.add_meta_ellipsoid(mb, (0.0, 0.44, 0.53), (0.050, 0.038, 0.095), stiffness=2.45, negative=True)

    # 2. Muscular Biomechanical Neck, Deep Quadruped Ribcage, Sinewy Tucked Waist & Pelvic Haunches
    sb.add_meta_curve(
        mb,
        [(0.0, 0.53, 0.34), (0.0, 0.52, 0.18), (0.0, 0.49, -0.04), (0.0, 0.47, -0.24), (0.0, 0.48, -0.38)],
        0.074, 0.062, segs=10, stiffness=2.0,
    )
    for s in (-1.0, 1.0):
        sb.add_meta_capsule(mb, (s * 0.064, 0.50, 0.28), (s * 0.095, 0.54, 0.10), 0.034, stiffness=2.1)

    # Deep feline/reptilian thorax + sternal keel + 7 pairs of external Giger ribs
    sb.add_meta_ellipsoid(mb, (0.0, 0.46, 0.08), (0.138, 0.148, 0.195), rot_euler=(0.12, 0.0, 0.0), stiffness=2.0)
    sb.add_meta_capsule(mb, (0.0, 0.35, 0.24), (0.0, 0.33, -0.06), 0.028, stiffness=2.2)
    for i in range(7):
        rz = 0.22 - i * 0.052
        rw = 0.168 - i * 0.009
        by = 0.33 + i * 0.010
        for s in (-1.0, 1.0):
            sb.add_meta_curve(
                mb,
                [
                    (s * 0.025, 0.58 - i * 0.006, rz - 0.02),
                    (s * rw, 0.46, rz),
                    (s * (rw * 0.72), by + 0.03, rz + 0.02),
                    (s * 0.02, by, rz + 0.03),
                ],
                0.018 - i * 0.0007, 0.013, segs=5, stiffness=2.15,
            )

    # Gaunt tucked predator abdomen & muscular pelvic girdle
    sb.add_meta_ellipsoid(mb, (0.0, 0.35, -0.22), (0.082, 0.072, 0.115), stiffness=2.1, negative=True)
    sb.add_meta_ellipsoid(mb, (0.0, 0.48, -0.36), (0.118, 0.096, 0.115), stiffness=2.0)
    for s in (-1.0, 1.0):
        sb.add_meta_capsule(mb, (s * 0.072, 0.52, -0.30), (s * 0.125, 0.48, -0.38), 0.036, stiffness=2.1)

    # 3. Four Articulated Quadrupedal Predator Limbs (Forelimbs & Digitigrade Hindlimbs planted on Y = 0.0)
    fore_claws: list[tuple[float, Vector, Vector]] = []
    hind_claws: list[tuple[float, Vector, Vector]] = []

    for s in (-1.0, 1.0):
        # Forelimb: high muscular scapula -> backward-angled elbow -> forward wrist -> 4-taloned climbing paw
        scap = (s * 0.125, 0.57, 0.14)
        sh = (s * 0.175, 0.47, 0.18)
        el = (s * 0.265, 0.30, 0.04)
        wr = (s * 0.235, 0.12, 0.26)
        paw = (s * 0.230, 0.038, 0.33)

        sb.add_meta_capsule(mb, (s * 0.055, 0.55, 0.13), scap, 0.052, stiffness=2.0)
        sb.add_meta_capsule(mb, scap, sh, 0.062, stiffness=2.0)
        sb.add_meta_capsule(mb, sh, el, 0.056, stiffness=2.0)
        # Olecranon elbow spur
        sb.add_meta_capsule(mb, el, (el[0] + s * 0.022, el[1] + 0.025, el[2] - 0.058), 0.024, stiffness=2.15)
        sb.add_meta_capsule(mb, el, wr, 0.044, stiffness=2.0)
        sb.add_meta_capsule(mb, wr, paw, 0.038, stiffness=2.0)
        sb.add_meta_ellipsoid(mb, paw, (0.050, 0.032, 0.058), stiffness=2.1)

        p_vec = Vector(paw)
        for spread in (-0.036, -0.012, 0.012, 0.036):
            fk = p_vec + Vector((spread * 1.05, -0.008, 0.042))
            fd = fk + Vector((spread * 0.45, -0.018, 0.056))
            sb.add_meta_capsule(mb, tuple(p_vec), tuple(fk), 0.015, stiffness=2.1)
            sb.add_meta_capsule(mb, tuple(fk), tuple(fd), 0.012, stiffness=2.1)
            fore_claws.append((s, fk, fd))

        # Inner climbing dewclaw
        dk = p_vec + Vector((-s * 0.042, 0.012, -0.010))
        dd = dk + Vector((-s * 0.028, -0.018, 0.036))
        sb.add_meta_capsule(mb, tuple(p_vec), tuple(dk), 0.013, stiffness=2.1)
        fore_claws.append((s, dk, dd))

        # Digitigrade Hindlimb: muscular hip -> forward stifle/knee -> high spring-loaded backward hock -> 3-taloned paw
        hip = (s * 0.125, 0.47, -0.36)
        knee = (s * 0.255, 0.31, -0.15)
        hock = (s * 0.235, 0.22, -0.50)
        hpaw = (s * 0.245, 0.038, -0.33)

        sb.add_meta_capsule(mb, (0.0, 0.48, -0.36), hip, 0.064, stiffness=2.0)
        sb.add_meta_capsule(mb, hip, knee, 0.068, stiffness=2.0)
        sb.add_meta_capsule(mb, (hip[0], hip[1] - 0.03, hip[2] - 0.03), (knee[0], knee[1] + 0.02, knee[2] - 0.05), 0.044, stiffness=2.1)
        sb.add_meta_capsule(mb, knee, hock, 0.048, stiffness=2.0)
        # Calcaneal hock tendon spur
        sb.add_meta_capsule(mb, hock, (hock[0] + s * 0.012, hock[1] + 0.036, hock[2] - 0.052), 0.022, stiffness=2.15)
        sb.add_meta_capsule(mb, hock, hpaw, 0.038, stiffness=2.0)
        sb.add_meta_ellipsoid(mb, hpaw, (0.048, 0.032, 0.062), stiffness=2.1)

        h_vec = Vector(hpaw)
        for spread in (-0.032, 0.0, 0.032):
            tk = h_vec + Vector((spread, -0.008, 0.044))
            td = tk + Vector((spread * 0.35, -0.018, 0.058))
            sb.add_meta_capsule(mb, tuple(h_vec), tuple(tk), 0.0155, stiffness=2.1)
            sb.add_meta_capsule(mb, tuple(tk), tuple(td), 0.0125, stiffness=2.1)
            hind_claws.append((s, tk, td))

    # 4. Sinuous Scorpion Whip-Tail extending behind (-Z)
    tail_ctrl = [
        (0.0, 0.48, -0.40),
        (0.0, 0.36, -0.64),
        (0.0, 0.29, -0.88),
        (0.0, 0.39, -1.08),
        (0.0, 0.60, -1.16),
        (0.0, 0.78, -1.10),
    ]
    sb.add_meta_curve(mb, tail_ctrl, 0.058, 0.017, segs=22, stiffness=2.05)

    def sculpt_a09(coords: np.ndarray, _norms: np.ndarray) -> np.ndarray:
        x, y, z = coords[:, 0], coords[:, 1], coords[:, 2]
        dome_mask = sp.smoothstep_np(0.55, 0.66, y) * sp.smoothstep_np(-0.38, 0.58, z)
        rib_striations = 0.0032 * np.sin(z * 56.0 + np.abs(x) * 22.0 + y * 18.0) * (1.0 - dome_mask)
        tendons = 0.0030 * (sp.ridged3_np(x * 9.5, y * 9.5, z * 9.5, octaves=3) - 0.32) * (1.0 - dome_mask)
        return (rib_striations + tendons).astype(np.float32)

    core_obj = sp.build_core_mesh_from_metaball(mb, mb_obj, voxel_size=0.010, target_faces=2500, sculpt_fn=sculpt_a09)

    bm = bmesh.new()
    bm.from_mesh(core_obj.data)
    mat_layer = bm.faces.layers.int.new("mat_id")
    for f in bm.faces:
        f[mat_layer] = sp.MAT_BODY

    # Lateral cranial chitin crests, Giger corrugated neck/shoulder conduits & subtle recessed bio-sensory slits
    for s in (-1.0, 1.0):
        sp.sweep_biomech_tube(
            bm, mat_layer,
            [(s * 0.072, 0.60, 0.34), (s * 0.118, 0.72, 0.12), (s * 0.122, 0.80, -0.12), (s * 0.082, 0.81, -0.34)],
            0.021, 0.004, sp.MAT_EXO_CHITIN, steps=8, sides=6, flatten=0.52, ridge_sharpness=0.58,
        )
        sp.sweep_biomech_tube(
            bm, mat_layer,
            [(s * 0.078, 0.58, 0.24), (s * 0.155, 0.51, 0.16), (s * 0.168, 0.45, 0.04), (s * 0.115, 0.44, -0.10)],
            0.019, 0.015, sp.MAT_CONDUIT, steps=10, sides=7, corrugation_amp=0.16, corrugation_freq=13.0,
        )
        # Aerodynamic swept-back Runner dorsal biomechanical vent-tubes hugged along the shoulders
        sp.sweep_biomech_tube(
            bm, mat_layer,
            [(s * 0.062, 0.57, 0.06), (s * 0.115, 0.67, -0.10), (s * 0.132, 0.72, -0.28)],
            0.026, 0.017, sp.MAT_CONDUIT, steps=7, sides=7, corrugation_amp=0.13, corrugation_freq=8.0,
        )
        # Subtle narrow crimson-amber sensory slit tucked deep above the upper fang line (NO big bug eyes!)
        sp.sweep_biomech_tube(
            bm, mat_layer,
            [(s * 0.066, 0.535, 0.48), (s * 0.080, 0.555, 0.42)],
            0.0052, 0.0030, sp.MAT_BIO_GLOW, steps=3, sides=6,
        )

    # Swept-back razor vertebral dorsal spines along thorax & lumbar spine
    for k in range(9):
        vz = 0.16 - k * 0.064
        vy = 0.58 - 0.010 * k + 0.012 * math.sin(k * 0.45)
        sp.sweep_biomech_tube(
            bm, mat_layer,
            [(0.0, vy - 0.01, vz + 0.015), (0.0, vy + 0.052 - k * 0.0025, vz - 0.068)],
            0.016, 0.0025, sp.MAT_EXO_CHITIN, steps=3, sides=5, flatten=0.34,
        )

    # Metallic-ivory fangs + extendable inner pharyngeal jaw piston
    for s in (-1.0, 1.0):
        for k in range(4):
            u = k / 3.0
            tx = s * (0.013 + u * 0.040)
            tz = 0.565 - (u ** 1.45) * 0.085
            flen = 0.044 - u * 0.012
            sp.sweep_biomech_tube(
                bm, mat_layer,
                [(tx, 0.48, tz), (tx * 0.92, 0.48 - flen, tz - 0.004)],
                0.0075 - u * 0.0016, 0.0011, sp.MAT_CHROME_TIP, steps=3, sides=5,
            )
            lflen = 0.034 - u * 0.009
            ltz = 0.515 - (u ** 1.45) * 0.075
            sp.sweep_biomech_tube(
                bm, mat_layer,
                [(tx * 0.88, 0.395, ltz), (tx * 0.84, 0.395 + lflen, ltz - 0.003)],
                0.0066 - u * 0.0015, 0.0011, sp.MAT_CHROME_TIP, steps=3, sides=5,
            )

    sp.sweep_biomech_tube(
        bm, mat_layer,
        [(0.0, 0.445, 0.36), (0.0, 0.442, 0.48), (0.0, 0.440, 0.58)],
        0.018, 0.014, sp.MAT_CONDUIT, steps=5, sides=6, corrugation_amp=0.14, corrugation_freq=7.0,
    )
    for s in (-1.0, 1.0):
        sp.sweep_biomech_tube(
            bm, mat_layer,
            [(s * 0.010, 0.440, 0.575), (s * 0.007, 0.438, 0.625)],
            0.0052, 0.0010, sp.MAT_CHROME_TIP, steps=3, sides=5,
        )

    # Hooked wall-climbing scythe talons on all 4 paws
    for s, fk, fd in fore_claws:
        tang = (fd - fk).normalized()
        c_tip = fd + tang * 0.048 + Vector((0.0, -0.016, 0.006))
        sp.sweep_biomech_tube(
            bm, mat_layer,
            [tuple(fd - tang * 0.008), tuple((fd + c_tip) * 0.5 + Vector((0.0, 0.005, 0.004))), tuple(c_tip)],
            0.0105, 0.0013, sp.MAT_CHROME_TIP, steps=4, sides=5, flatten=0.62,
        )
    for _s, tk, td in hind_claws:
        tang = (td - tk).normalized()
        c_tip = td + tang * 0.046 + Vector((0.0, -0.014, 0.006))
        sp.sweep_biomech_tube(
            bm, mat_layer,
            [tuple(td - tang * 0.008), tuple(c_tip)],
            0.0110, 0.0014, sp.MAT_CHROME_TIP, steps=3, sides=5, flatten=0.62,
        )

    # Segmented tail chevron blades + curved razor scorpion spear-tip
    tail_pts = sb.catmull_rom_chain([Vector(p) for p in tail_ctrl], 12)
    for k in range(2, len(tail_pts) - 1):
        p = tail_pts[k]
        tang = (tail_pts[k + 1] - tail_pts[k - 1]).normalized()
        fin_dir = (Vector((0.0, 1.0, 0.0)) - tang * tang.y)
        fin_dir = fin_dir.normalized() if fin_dir.length > 1e-4 else Vector((0.0, 1.0, 0.0))
        sc = 1.0 - 0.46 * (k / len(tail_pts))
        sp.sweep_biomech_tube(
            bm, mat_layer,
            [tuple(p - fin_dir * 0.008), tuple(p + fin_dir * (0.056 * sc) - tang * 0.022)],
            0.014 * sc, 0.002, sp.MAT_EXO_CHITIN, steps=3, sides=5, flatten=0.30,
        )
    sp.sweep_biomech_tube(
        bm, mat_layer,
        [(0.0, 0.74, -1.11), (0.0, 0.86, -1.04), (0.0, 0.96, -0.90)],
        0.024, 0.0015, sp.MAT_CHROME_TIP, steps=6, sides=6, flatten=0.22, ridge_sharpness=0.85,
    )

    bmesh.ops.triangulate(bm, faces=bm.faces[:])
    bm.to_mesh(core_obj.data)
    bm.free()
    core_obj.data.update()

    # Clamp exact rest-pose paws to Y = 0.0
    me = core_obj.data
    coords = np.empty(len(me.vertices) * 3, dtype=np.float32)
    me.vertices.foreach_get("co", coords)
    coords = coords.reshape((-1, 3))
    coords[:, 1] -= float(coords[:, 1].min())
    me.vertices.foreach_set("co", coords.ravel())
    me.update()
    return core_obj


def make_a09_shader():
    """Alien-3 Runner coloration: smoked bronze-obsidian biomechanical carapace, oxblood sinew crevices & bone ridges."""
    def shader(pos: np.ndarray, norm: np.ndarray, ao: np.ndarray, curv: np.ndarray, mat: np.ndarray):
        px, py, pz = pos[:, :, 0], pos[:, :, 1], pos[:, :, 2]
        ny = norm[:, :, 1]
        h, w = ao.shape

        fbm_med = sp.fbm3_np(px * 8.0, py * 8.0, pz * 8.0, octaves=4)
        fbm_fine = sp.fbm3_np(px * 36.0, py * 36.0, pz * 36.0, octaves=3)
        capillaries = np.clip((sp.ridged3_np(px * 13.5, py * 13.5, pz * 13.5, octaves=3) - 0.38) * 3.0, 0.0, 1.0) ** 1.8
        giger_ribs = 0.5 + 0.5 * np.sin(pz * 60.0 + np.abs(px) * 24.0 + py * 18.0 + fbm_med * 2.6)

        rgb = np.zeros((h, w, 3), dtype=np.float32)
        height = np.full((h, w), 0.5, dtype=np.float32)
        glow = np.zeros((h, w), dtype=np.uint32)

        dome_w = (
            sp.smoothstep_np(0.55 + 0.04 * fbm_med, 0.68, py)
            * sp.smoothstep_np(-0.40, 0.05, pz + 0.15)
            * sp.smoothstep_np(-0.25, 0.25, ny + 0.25)
        )
        c_deep = np.array([0.018, 0.015, 0.016], dtype=np.float32)
        c_viscera = np.array([0.145, 0.026, 0.018], dtype=np.float32)
        c_chitin = np.array([0.098, 0.074, 0.056], dtype=np.float32)
        c_bone = np.array([0.35, 0.28, 0.21], dtype=np.float32)

        visc_w = np.clip((0.55 - ao) * 1.8 + 0.45 * capillaries * sp.smoothstep_np(0.30, -0.25, curv), 0.0, 0.85)
        base_body = c_deep[None, None, :] * (1.0 - visc_w[:, :, None]) + c_viscera[None, None, :] * visc_w[:, :, None]
        mid_w = np.clip(0.32 + 0.38 * giger_ribs + 0.24 * fbm_med, 0.0, 1.0) * sp.smoothstep_np(0.15, 0.78, ao)
        base_body = base_body * (1.0 - mid_w[:, :, None]) + c_chitin[None, None, :] * mid_w[:, :, None]
        bone_w = np.clip(sp.smoothstep_np(0.12, 0.56, curv) * (0.60 + 0.40 * fbm_med) * sp.smoothstep_np(0.30, 0.88, ao), 0.0, 0.86)
        base_body = base_body * (1.0 - bone_w[:, :, None]) + c_bone[None, None, :] * bone_w[:, :, None]

        # Sleek dark smoked-obsidian dome with faint ghostly inner elongated skull near the front
        skull_ghost = (
            sp.smoothstep_np(0.18, 0.50, pz)
            * (0.55 + 0.45 * np.cos(px * 46.0))
            * (1.0 - 0.70 * sp.smoothstep_np(0.035, 0.095, np.hypot(np.abs(px) - 0.048, py - 0.62)))
        )
        c_dome_dark = np.array([0.026, 0.022, 0.020], dtype=np.float32)
        c_dome_skull = np.array([0.28, 0.23, 0.17], dtype=np.float32)
        t_skull = np.clip(0.08 + 0.52 * skull_ghost + 0.18 * sp.smoothstep_np(0.10, 0.50, curv), 0.0, 0.82)
        dome_col = c_dome_dark[None, None, :] * (1.0 - t_skull[:, :, None]) + c_dome_skull[None, None, :] * t_skull[:, :, None]

        body_col = base_body * (1.0 - dome_w[:, :, None]) + dome_col * dome_w[:, :, None]
        body_h = (0.44 + 0.24 * giger_ribs + 0.18 * capillaries + 0.12 * fbm_fine) * (1.0 - 0.82 * dome_w) + (0.58 + 0.08 * skull_ghost) * (0.82 * dome_w)

        m = mat == sp.MAT_BODY
        rgb[m] = body_col[m]
        height[m] = body_h[m]

        m = mat == sp.MAT_EXO_CHITIN
        exo_lo = np.array([0.042, 0.034, 0.028], dtype=np.float32)
        exo_hi = np.array([0.38, 0.31, 0.23], dtype=np.float32)
        t_exo = np.clip(0.28 + 0.32 * fbm_med + 0.52 * sp.smoothstep_np(-0.05, 0.55, curv), 0.0, 1.0)
        rgb[m] = (exo_lo[None, None, :] * (1.0 - t_exo[:, :, None]) + exo_hi[None, None, :] * t_exo[:, :, None])[m]
        height[m] = (0.48 + 0.30 * t_exo + 0.12 * fbm_fine)[m]

        m = mat == sp.MAT_CONDUIT
        rings = 0.5 + 0.5 * np.sin((px * 20.0 + py * 36.0 + pz * 36.0) * 2.4)
        cond_lo = np.array([0.038, 0.042, 0.046], dtype=np.float32)
        cond_hi = np.array([0.27, 0.26, 0.24], dtype=np.float32)
        t_cond = np.clip(0.22 + 0.48 * rings + 0.35 * sp.smoothstep_np(0.0, 0.5, curv), 0.0, 1.0)
        rgb[m] = (cond_lo[None, None, :] * (1.0 - t_cond[:, :, None]) + cond_hi[None, None, :] * t_cond[:, :, None])[m]
        height[m] = (0.32 + 0.50 * rings + 0.08 * fbm_fine)[m]

        m = mat == sp.MAT_CHROME_TIP
        tip_lo = np.array([0.20, 0.19, 0.17], dtype=np.float32)
        tip_hi = np.array([0.80, 0.78, 0.73], dtype=np.float32)
        t_tip = np.clip(0.45 + 0.25 * fbm_fine + 0.38 * sp.smoothstep_np(0.0, 0.55, curv), 0.0, 1.0)
        rgb[m] = (tip_lo[None, None, :] * (1.0 - t_tip[:, :, None]) + tip_hi[None, None, :] * t_tip[:, :, None])[m]
        height[m] = (0.60 + 0.24 * fbm_fine)[m]

        m = mat == sp.MAT_UMBILICAL
        umb_lo = np.array([0.085, 0.018, 0.024], dtype=np.float32)
        umb_hi = np.array([0.32, 0.072, 0.088], dtype=np.float32)
        t_umb = np.clip(0.28 + 0.48 * capillaries + 0.28 * sp.smoothstep_np(0.0, 0.5, curv), 0.0, 1.0)
        rgb[m] = (umb_lo[None, None, :] * (1.0 - t_umb[:, :, None]) + umb_hi[None, None, :] * t_umb[:, :, None])[m]
        height[m] = (0.42 + 0.38 * capillaries + 0.10 * fbm_fine)[m]

        cavity_shade = np.clip(0.26 + 0.74 * ao, 0.14, 1.0) * np.clip(1.0 + 0.18 * curv, 0.76, 1.15)
        rgb *= cavity_shade[:, :, None]

        m = mat == sp.MAT_BIO_GLOW
        rgb[m] = np.array([0.96, 0.28, 0.08], dtype=np.float32)
        height[m] = 0.82
        glow[m] = np.uint32(1)
        return rgb, height, glow

    return shader


def build_a09_rig(rest_pos: np.ndarray) -> ArticulatedRig:
    rig = ArticulatedRig(rest_pos)
    rig.add_bone("pelvis", None, (0.0, 0.48, -0.34), (0.0, 0.48, -0.10), 0.16, gain=1.15)
    rig.add_bone("chest", "pelvis", (0.0, 0.48, -0.08), (0.0, 0.50, 0.24), 0.18, gain=1.25)
    rig.add_bone("head", "chest", (0.0, 0.52, 0.24), (0.0, 0.80, -0.22), 0.23, gain=1.40)
    rig.add_bone("inner_jaw", "head", (0.0, 0.44, 0.36), (0.0, 0.44, 0.62), 0.042, gain=2.3)

    for tag, s in (("L", 1.0), ("R", -1.0)):
        rig.add_bone(f"fore_up_{tag}", "chest", (s * 0.175, 0.47, 0.18), (s * 0.265, 0.30, 0.04), 0.12, gain=1.45)
        rig.add_bone(f"fore_lo_{tag}", f"fore_up_{tag}", (s * 0.265, 0.30, 0.04), (s * 0.230, 0.02, 0.36), 0.13, gain=1.60)
        rig.add_bone(f"hind_up_{tag}", "pelvis", (s * 0.125, 0.47, -0.36), (s * 0.255, 0.31, -0.15), 0.12, gain=1.45)
        rig.add_bone(f"hind_lo_{tag}", f"hind_up_{tag}", (s * 0.255, 0.31, -0.15), (s * 0.245, 0.02, -0.36), 0.14, gain=1.60)

    rig.add_bone("tail_0", "pelvis", (0.0, 0.48, -0.40), (0.0, 0.32, -0.76), 0.13, gain=1.45)
    rig.add_bone("tail_1", "tail_0", (0.0, 0.32, -0.76), (0.0, 0.39, -1.08), 0.13, gain=1.55)
    rig.add_bone("tail_2", "tail_1", (0.0, 0.39, -1.08), (0.0, 0.94, -0.92), 0.17, gain=1.65)
    rig.finalize_weights()
    return rig


def animate_a09(rig: ArticulatedRig):
    """56-frame quadruped Runner animation: Stand(8), Walk(10), Run(8), Attack(10), Pain(5), Death(9), Leap(6)."""
    def deform(frame: int, rest_pos: np.ndarray, rest_nrm: np.ndarray) -> tuple[np.ndarray, np.ndarray]:
        rot: dict[str, tuple[float, float, float]] = {}
        trn: dict[str, tuple[float, float, float]] = {}
        clamp_ground = True

        # Clip 0: Stand (0..7, 8 frames, low feline breathing crouch & predatory head/tail scan)
        if frame < 8:
            ph = (frame / 8.0) * math.tau
            breath = math.sin(ph)
            sway = math.sin(ph + 0.8)
            trn["pelvis"] = (0.0, -0.018 * (1.0 - breath), 0.0)
            rot["pelvis"] = (0.03 * breath, 0.05 * sway, 0.0)
            rot["chest"] = (0.04 * breath, 0.07 * sway, 0.02 * math.cos(ph))
            rot["head"] = (-0.05 * breath, 0.15 * math.sin(ph), 0.04 * sway)
            rot["fore_up_L"] = (0.04 * breath, 0.0, 0.0)
            rot["fore_up_R"] = (-0.04 * breath, 0.0, 0.0)
            rot["tail_0"] = (0.05 * breath, 0.24 * math.sin(ph), 0.0)
            rot["tail_1"] = (0.08 * math.cos(ph), 0.30 * math.sin(ph - 0.9), 0.0)
            rot["tail_2"] = (0.10 * math.sin(ph), 0.34 * math.sin(ph - 1.7), 0.0)

        # Clip 1: Walk (8..17, 10 frames, diagonal-gait salamander/panther prowl: LF+RH vs RF+LH)
        elif frame < 18:
            ph = ((frame - 8) / 10.0) * math.tau
            s = math.sin(ph)
            c = math.cos(ph)
            trn["pelvis"] = (0.025 * s, 0.018 * abs(c), 0.0)
            rot["pelvis"] = (0.03 * c, -0.13 * s, 0.04 * s)
            rot["chest"] = (-0.03 * c, 0.15 * s, -0.04 * s)
            rot["head"] = (0.02 * c, -0.10 * s, 0.02 * c)
            # Diagonal pair 1: Left Fore + Right Hind
            rot["fore_up_L"] = (-0.42 * s, 0.0, 0.0)
            rot["fore_lo_L"] = (0.36 * max(0.0, c), 0.0, 0.0)
            rot["hind_up_R"] = (-0.44 * s, 0.0, 0.0)
            rot["hind_lo_R"] = (-0.34 * max(0.0, c), 0.0, 0.0)
            # Diagonal pair 2: Right Fore + Left Hind (180 deg out of phase)
            rot["fore_up_R"] = (0.42 * s, 0.0, 0.0)
            rot["fore_lo_R"] = (0.36 * max(0.0, -c), 0.0, 0.0)
            rot["hind_up_L"] = (0.44 * s, 0.0, 0.0)
            rot["hind_lo_L"] = (-0.34 * max(0.0, -c), 0.0, 0.0)
            rot["tail_0"] = (-0.06, 0.24 * s, 0.0)
            rot["tail_1"] = (0.05 * c, 0.30 * math.sin(ph - 0.8), 0.0)
            rot["tail_2"] = (0.08 * s, 0.34 * math.sin(ph - 1.6), 0.0)

        # Clip 2: Run (18..25, 8 frames, high-speed surface-hugging rotary gallop for floor, walls & ceilings!)
        elif frame < 26:
            ph = ((frame - 18) / 8.0) * math.tau
            s = math.sin(ph)
            c = math.cos(ph)
            # Keep vertical pelvis bounce compact so paws cling tightly to walls & ceilings in Mode::Traverse
            trn["pelvis"] = (0.02 * c, 0.022 * abs(s), 0.03 * s)
            rot["pelvis"] = (0.14 * s, -0.14 * c, 0.05 * c)
            rot["chest"] = (-0.18 * s, 0.16 * c, -0.05 * c)
            rot["head"] = (0.06 * s - 0.06, -0.10 * c, 0.0)

            # Asymmetric feline gallop phases around the body
            for tag, p_off in (("L", 0.0), ("R", 2.35)):
                fa = ph + p_off
                ha = ph + p_off + math.pi
                rot[f"fore_up_{tag}"] = (-0.64 * math.sin(fa), 0.0, 0.0)
                rot[f"fore_lo_{tag}"] = (0.48 * max(0.0, math.cos(fa)), 0.0, 0.0)
                rot[f"hind_up_{tag}"] = (-0.66 * math.sin(ha), 0.0, 0.0)
                rot[f"hind_lo_{tag}"] = (-0.44 * max(0.0, math.cos(ha)), 0.0, 0.0)

            rot["tail_0"] = (-0.22 + 0.12 * s, 0.22 * c, 0.0)
            rot["tail_1"] = (-0.16 + 0.14 * c, 0.28 * math.sin(ph - 0.8), 0.0)
            rot["tail_2"] = (-0.18 + 0.12 * s, 0.32 * math.sin(ph - 1.5), 0.0)

        # Clip 3: Attack (26..35, 10 frames, rearing quadruped pounce + dual foreclaw rake + inner jaw + scorpion tail!)
        elif frame < 36:
            k = frame - 26
            if k <= 2:
                # Coil back onto haunches, raise foreclaws & arch scorpion tail overhead
                u = k / 2.0
                trn["pelvis"] = (0.0, -0.03 * u, -0.08 * u)
                rot["pelvis"] = (-0.28 * u, 0.0, 0.0)
                rot["chest"] = (-0.34 * u, 0.0, 0.0)
                rot["head"] = (0.24 * u, 0.0, 0.0)
                rot["fore_up_L"] = (-0.82 * u, 0.25 * u, -0.32 * u)
                rot["fore_up_R"] = (-0.82 * u, -0.25 * u, 0.32 * u)
                rot["fore_lo_L"] = (-0.35 * u, 0.0, 0.0)
                rot["fore_lo_R"] = (-0.35 * u, 0.0, 0.0)
                rot["tail_0"] = (0.38 * u, 0.0, 0.0)
                rot["tail_1"] = (0.52 * u, 0.0, 0.0)
                rot["tail_2"] = (0.58 * u, 0.0, 0.0)
            elif k <= 5:
                # Lunging bite + pharyngeal piston thrust + inward claw slash + scorpion tail whip!
                u = (k - 2) / 3.0
                punch = math.sin(u * math.pi * 0.65)
                trn["pelvis"] = (0.0, 0.03 * punch, 0.22 * punch)
                rot["pelvis"] = (0.16 * punch, 0.0, 0.0)
                rot["chest"] = (0.22 * punch, 0.0, 0.0)
                rot["head"] = (-0.20 * punch, 0.0, 0.0)
                trn["inner_jaw"] = (0.0, 0.0, 0.16 * punch)
                rot["fore_up_L"] = (-0.55 * punch, -0.32 * punch, 0.24 * punch)
                rot["fore_up_R"] = (-0.55 * punch, 0.32 * punch, -0.24 * punch)
                rot["fore_lo_L"] = (-0.22 * punch, -0.24 * punch, 0.0)
                rot["fore_lo_R"] = (-0.22 * punch, 0.24 * punch, 0.0)
                rot["hind_up_L"] = (0.38 * punch, 0.0, 0.0)
                rot["hind_up_R"] = (0.32 * punch, 0.0, 0.0)
                rot["tail_0"] = (0.58 * punch, 0.0, 0.0)
                rot["tail_1"] = (0.76 * punch, 0.0, 0.0)
                rot["tail_2"] = (0.82 * punch, 0.0, 0.0)
            else:
                u = 1.0 - (k - 5) / 4.0
                trn["pelvis"] = (0.0, 0.0, 0.14 * u)
                rot["chest"] = (0.12 * u, 0.0, 0.0)
                trn["inner_jaw"] = (0.0, 0.0, 0.06 * u)
                rot["fore_up_L"] = (-0.22 * u, 0.0, 0.0)
                rot["fore_up_R"] = (-0.22 * u, 0.0, 0.0)
                rot["tail_0"] = (0.28 * u, 0.0, 0.0)
                rot["tail_1"] = (0.36 * u, 0.0, 0.0)

        # Clip 4: Pain (36..40, 5 frames, violent flinch & buckled forelegs)
        elif frame < 41:
            u = math.sin(((frame - 36 + 1) / 5.0) * math.pi)
            trn["pelvis"] = (0.0, -0.06 * u, -0.10 * u)
            rot["pelvis"] = (-0.16 * u, 0.20 * u, 0.12 * u)
            rot["chest"] = (0.22 * u, -0.24 * u, 0.14 * u)
            rot["head"] = (-0.36 * u, 0.28 * u, -0.18 * u)
            rot["fore_up_L"] = (0.38 * u, 0.0, -0.28 * u)
            rot["fore_up_R"] = (0.28 * u, 0.0, 0.28 * u)
            rot["tail_0"] = (0.30 * u, -0.42 * u, 0.0)
            rot["tail_1"] = (0.38 * u, 0.46 * u, 0.0)

        # Clip 5: Death (41..49, 9 frames, writhe & sprawled belly/flank collapse flat onto Y = 0)
        elif frame < 50:
            k = frame - 41
            if k <= 2:
                u = (k + 1) / 3.0
                rot["pelvis"] = (-0.18 * u, 0.16 * u, 0.18 * u)
                rot["chest"] = (-0.24 * u, -0.18 * u, 0.16 * u)
                rot["head"] = (-0.32 * u, 0.22 * u, 0.0)
                rot["fore_up_L"] = (-0.42 * u, 0.20 * u, -0.45 * u)
                rot["fore_up_R"] = (-0.36 * u, -0.20 * u, 0.45 * u)
                rot["tail_0"] = (0.28 * u, 0.24 * u, 0.0)
            else:
                # Splay all 4 limbs ~83 deg outward onto the floor & roll scorpion tail 85 deg sideways onto Y = 0!
                u = (k - 2) / 6.0
                u_s = u * u * (3.0 - 2.0 * u)
                rot["pelvis"] = (-0.06 * u_s, 0.12 * u_s, 0.12 * u_s)
                rot["chest"] = (-0.08 * u_s, -0.14 * u_s, 0.14 * u_s)
                rot["head"] = (-0.42 * u_s, -0.18 * u_s, 0.92 * u_s)
                rot["fore_up_L"] = (-0.18 * u_s, 0.16 * u_s, 1.08 * u_s)
                rot["fore_lo_L"] = (0.28 * u_s, 0.0, 0.08 * u_s)
                rot["fore_up_R"] = (-0.16 * u_s, -0.16 * u_s, -1.18 * u_s)
                rot["fore_lo_R"] = (0.32 * u_s, 0.0, -0.08 * u_s)
                rot["hind_up_L"] = (0.18 * u_s, -0.14 * u_s, 1.08 * u_s)
                rot["hind_lo_L"] = (-0.28 * u_s, 0.0, 0.08 * u_s)
                rot["hind_up_R"] = (0.16 * u_s, 0.14 * u_s, -1.18 * u_s)
                rot["hind_lo_R"] = (-0.30 * u_s, 0.0, -0.08 * u_s)
                rot["tail_0"] = (-0.06 * u_s, 0.44 * u_s, 1.32 * u_s)
                rot["tail_1"] = (0.04 * u_s, 0.28 * u_s, 0.16 * u_s)
                rot["tail_2"] = (0.02 * u_s, 0.15 * u_s, 0.08 * u_s)

        # Clip 6: Capsule Breach Leap (50..55, 6 frames: coiled stasis -> 4-limbed mid-air pounce -> landing!)
        else:
            k = frame - 50
            if k == 0:
                clamp_ground = False
                trn["pelvis"] = (0.0, 0.16, 0.0)
                rot["pelvis"] = (0.45, 0.0, 0.0)
                rot["chest"] = (0.48, 0.0, 0.0)
                rot["head"] = (0.42, 0.0, 0.0)
                rot["fore_up_L"] = (0.55, 0.0, 0.22)
                rot["fore_lo_L"] = (0.68, 0.0, 0.0)
                rot["fore_up_R"] = (0.55, 0.0, -0.22)
                rot["fore_lo_R"] = (0.68, 0.0, 0.0)
                rot["hind_up_L"] = (-0.65, 0.0, 0.0)
                rot["hind_lo_L"] = (-0.72, 0.0, 0.0)
                rot["hind_up_R"] = (-0.65, 0.0, 0.0)
                rot["hind_lo_R"] = (-0.72, 0.0, 0.0)
                rot["tail_0"] = (0.68, 0.35, 0.0)
                rot["tail_1"] = (0.82, 0.45, 0.0)
            elif k <= 3:
                clamp_ground = False
                u = k / 3.0
                trn["pelvis"] = (0.0, 0.12 * (1.0 - 0.5 * u), 0.10 * u)
                rot["pelvis"] = (-0.16 * u, 0.0, 0.0)
                rot["chest"] = (-0.12 * u, 0.0, 0.0)
                rot["head"] = (0.10 * u, 0.0, 0.0)
                trn["inner_jaw"] = (0.0, 0.0, 0.12 * u)
                rot["fore_up_L"] = (-0.78 * u, 0.18 * u, -0.26 * u)
                rot["fore_up_R"] = (-0.78 * u, -0.18 * u, 0.26 * u)
                rot["hind_up_L"] = (0.58 * u, 0.0, -0.16 * u)
                rot["hind_up_R"] = (0.58 * u, 0.0, 0.16 * u)
                rot["tail_0"] = (-0.34 * u, 0.0, 0.0)
                rot["tail_1"] = (-0.24 * u, 0.0, 0.0)
            else:
                u = 1.0 - (k - 4) * 0.55
                trn["pelvis"] = (0.0, -0.07 * u, 0.04 * u)
                rot["chest"] = (0.14 * u, 0.0, 0.0)
                rot["fore_up_L"] = (-0.24 * u, 0.0, -0.18 * u)
                rot["fore_up_R"] = (-0.24 * u, 0.0, 0.18 * u)
                rot["hind_up_L"] = (-0.28 * u, 0.0, 0.0)
                rot["hind_up_R"] = (-0.28 * u, 0.0, 0.0)
                rot["tail_0"] = (0.28 * u, 0.0, 0.0)

        return rig.evaluate(rest_pos, rest_nrm, rot, trn, ground_clamp=clamp_ground)

    return deform


def build_a09_pod_mesh() -> bpy.types.Object:
    """Coiled suspended quadruped Runner A-09 floating inside incubator capsules (`specimen_a09.smdl`)."""
    obj = build_a09_combat_mesh()
    me = obj.data
    n_v = len(me.vertices)
    coords = np.empty(n_v * 3, dtype=np.float32)
    norms = np.empty(n_v * 3, dtype=np.float32)
    me.vertices.foreach_get("co", coords)
    me.vertices.foreach_get("normal", norms)
    coords = coords.reshape((-1, 3))
    norms = norms.reshape((-1, 3))

    rig = build_a09_rig(coords)
    rot = {
        "pelvis": (-1.12, 0.0, 0.0),
        "chest": (0.34, 0.0, 0.0),
        "head": (0.72, 0.0, 0.0),
        "fore_up_L": (0.48, -0.18, 0.22),
        "fore_lo_L": (0.62, 0.0, 0.0),
        "fore_up_R": (0.48, 0.18, -0.22),
        "fore_lo_R": (0.62, 0.0, 0.0),
        "hind_up_L": (-0.68, 0.0, 0.14),
        "hind_lo_L": (-0.64, 0.0, 0.0),
        "hind_up_R": (-0.68, 0.0, -0.14),
        "hind_lo_R": (-0.64, 0.0, 0.0),
        "tail_0": (0.62, 0.28, 0.0),
        "tail_1": (0.78, 0.42, 0.0),
        "tail_2": (0.64, 0.36, 0.0),
    }
    p_pos, _ = rig.evaluate(coords, norms, rot, ground_clamp=False)
    # Center nicely inside the 1.68 m diameter capsule around (0, 0.05, 0.04)
    center = 0.5 * (p_pos.min(axis=0) + p_pos.max(axis=0))
    p_pos[:, 0] -= center[0]
    p_pos[:, 1] -= center[1] - 0.06
    p_pos[:, 2] -= center[2] - 0.04
    me.vertices.foreach_set("co", p_pos.ravel())
    me.update()

    # Add suspended dorsal life-support hoses & placental umbilical cable inside the fluid column
    bm = bmesh.new()
    bm.from_mesh(me)
    mat_layer = bm.faces.layers.int.get("mat_id") or bm.faces.layers.int.new("mat_id")
    for s in (-1.0, 1.0):
        sp.sweep_biomech_tube(
            bm, mat_layer,
            [
                (s * 0.10, 0.32, -0.06),
                (s * 0.22, 0.62, -0.18),
                (s * 0.26, 1.02, -0.22),
                (s * 0.18, 1.42, -0.16),
            ],
            0.022, 0.028, sp.MAT_CONDUIT, steps=18, sides=8, corrugation_amp=0.14, corrugation_freq=16.0,
        )
    sp.sweep_biomech_tube(
        bm, mat_layer,
        [
            (0.0, -0.04, 0.08),
            (-0.08, -0.18, 0.20),
            (-0.26, -0.52, 0.16),
            (-0.30, -1.04, -0.04),
            (-0.20, -1.56, -0.12),
        ],
        0.032, 0.026, sp.MAT_UMBILICAL, steps=22, sides=8, corrugation_amp=0.11, corrugation_freq=15.0,
    )
    bmesh.ops.triangulate(bm, faces=bm.faces[:])
    bm.to_mesh(me)
    bm.free()
    me.update()
    return obj


def export_a09_specimen(out_dir: pathlib.Path) -> None:
    # 1. Animated 56-frame combat quadruped Runner (`specimen_a09_combat.mdl`)
    obj = build_a09_combat_mesh()
    sb.unwrap_object(obj)

    rig_holder: list[ArticulatedRig] = []
    anim_fn_holder = []

    def deform_wrapper(frame_idx: int, rest_pos: np.ndarray, rest_nrm: np.ndarray):
        if not rig_holder:
            rig = build_a09_rig(rest_pos)
            rig_holder.append(rig)
            anim_fn_holder.append(animate_a09(rig))
        return anim_fn_holder[0](frame_idx, rest_pos, rest_nrm)

    sb.export_smd2_animated(
        obj,
        out_dir / "specimen_a09_combat.mdl",
        tex_size=512,
        shader_fn=make_a09_shader(),
        frame_count=56,
        deform_fn=deform_wrapper,
        coord_fn=to_engine_coords,
        max_ao_dist=0.42,
        pre_unwrapped=True,
    )

    # 2. Matching coiled capsule scenery model (`specimen_a09.smdl`)
    pod_obj = build_a09_pod_mesh()
    sb.export_smdl_object(
        pod_obj,
        out_dir / "specimen_a09.smdl",
        tex_size=512,
        shader_fn=make_a09_shader(),
        max_ao_dist=0.45,
    )


def export_combat_specimen(out_dir: pathlib.Path, mature: bool) -> None:
    obj = build_a07_combat_mesh() if mature else build_a08_combat_mesh()
    sb.unwrap_object(obj)

    # Build rig on the exact split-UV vertex buffer via lazy initialization on frame 0
    rig_holder: list[ArticulatedRig] = []
    anim_fn_holder = []

    def deform_wrapper(frame_idx: int, rest_pos: np.ndarray, rest_nrm: np.ndarray):
        if not rig_holder:
            rig = build_a07_rig(rest_pos) if mature else build_a08_rig(rest_pos)
            rig_holder.append(rig)
            anim_fn_holder.append(animate_xenomorph(rig, mature=mature))
        return anim_fn_holder[0](frame_idx, rest_pos, rest_nrm)

    name = "specimen_a07_combat.mdl" if mature else "specimen_a08_combat.mdl"
    shader = make_a07_shader() if mature else make_a08_shader()
    sb.export_smd2_animated(
        obj,
        out_dir / name,
        tex_size=512,
        shader_fn=shader,
        frame_count=56,
        deform_fn=deform_wrapper,
        coord_fn=to_engine_coords,
        max_ao_dist=0.45,
        pre_unwrapped=True,
    )


def main() -> None:
    argv = sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else []
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=pathlib.Path)
    parser.add_argument("--only-a09", action="store_true", help="Only build specimen_a09_combat.mdl and specimen_a09.smdl")
    args = parser.parse_args(argv)
    if not args.only_a09:
        export_combat_specimen(args.output, mature=True)
        export_combat_specimen(args.output, mature=False)
    export_a09_specimen(args.output)


if __name__ == "__main__":
    main()
