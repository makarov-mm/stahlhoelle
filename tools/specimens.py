"""Generate the biomechanical incubator specimens (specimen_a07.smdl, specimen_a08.smdl) in Blender 5.3+."""

from __future__ import annotations

import argparse
import math
import pathlib
import struct
import sys

import bmesh
import bpy
import mathutils
import numpy as np
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

# At stiffness=2.0 and threshold=0.6, a Blender MetaBall quartic element has surface radius 0.6725 * R.
SURFACE_TO_META = 1.0 / 0.6725


# ---------------------------------------------------------------------------
# Pure-Python LZ4 raw block encoder (matches SceneryModels.cpp decompressLz4Block)
# ---------------------------------------------------------------------------
def lz4_compress_block(data: bytes) -> bytes:
    mv = memoryview(data)
    n = len(mv)
    if n == 0:
        return b""
    out = bytearray()
    ht = {}
    anchor = 0
    pos = 0
    limit = n - 12

    def emit_len(extra: int) -> None:
        while extra >= 255:
            out.append(255)
            extra -= 255
        out.append(extra)

    while pos < limit:
        key = bytes(mv[pos : pos + 4])
        ref = ht.get(key, -1)
        ht[key] = pos
        if ref >= 0 and 0 < pos - ref <= 65535 and mv[ref : ref + 4] == mv[pos : pos + 4]:
            lit_len = pos - anchor
            m_len = 4
            max_m = n - 5 - pos
            while m_len < max_m and mv[ref + m_len] == mv[pos + m_len]:
                m_len += 1

            lit_tok = min(lit_len, 15)
            mat_tok = min(m_len - 4, 15)
            out.append((lit_tok << 4) | mat_tok)
            if lit_len >= 15:
                emit_len(lit_len - 15)
            if lit_len:
                out.extend(mv[anchor:pos])

            offset = pos - ref
            out.append(offset & 0xFF)
            out.append((offset >> 8) & 0xFF)
            if m_len - 4 >= 15:
                emit_len(m_len - 4 - 15)

            step = max(1, m_len // 4)
            for k in range(pos + 1, min(pos + m_len, limit), step):
                ht[bytes(mv[k : k + 4])] = k
            pos += m_len
            anchor = pos
        else:
            pos += 1

    lit_len = n - anchor
    lit_tok = min(lit_len, 15)
    out.append(lit_tok << 4)
    if lit_len >= 15:
        emit_len(lit_len - 15)
    if lit_len:
        out.extend(mv[anchor:n])
    return bytes(out)


# ---------------------------------------------------------------------------
# Material tags used during 3D anatomical / biomechanical texture baking
# ---------------------------------------------------------------------------
MAT_BODY = 0        # Fused biomechanical Giger body (dome, ribs, muscles, limbs, fingers)
MAT_EXO_CHITIN = 1  # Sharp dorsal spines, vertebral tail segments & cranial horn-crests
MAT_CONDUIT = 2     # Corrugated Giger hoses, dorsal chimneys & pharyngeal piston
MAT_CHROME_TIP = 3  # Metallic-ivory fangs, pharyngeal teeth, talon tips & tail spear-blade
MAT_UMBILICAL = 4   # Arterial / placental life-support umbilical bio-cable
MAT_BIO_GLOW = 5    # Embedded bioluminescent neural/sensor nodes (emissive bit 31)


# ---------------------------------------------------------------------------
# 3D deterministic noise & math helpers in NumPy
# ---------------------------------------------------------------------------
def smoothstep_np(edge0, edge1, x: np.ndarray) -> np.ndarray:
    denom = edge1 - edge0
    t = np.clip((x - edge0) / np.where(np.abs(denom) < 1e-6, 1e-6, denom), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def hash3_np(ix: np.ndarray, iy: np.ndarray, iz: np.ndarray) -> np.ndarray:
    h = (ix.astype(np.uint32) * np.uint32(1597334677)) ^ (
        iy.astype(np.uint32) * np.uint32(3812015801)
    ) ^ (iz.astype(np.uint32) * np.uint32(2798796415))
    h = ((h >> np.uint32(16)) ^ h) * np.uint32(0x45D9F3B)
    h = ((h >> np.uint32(16)) ^ h) * np.uint32(0x45D9F3B)
    h = (h >> np.uint32(16)) ^ h
    return (h & np.uint32(0xFFFFFF)).astype(np.float32) * (1.0 / 16777215.0)


def noise3_np(x: np.ndarray, y: np.ndarray, z: np.ndarray) -> np.ndarray:
    ix = np.floor(x).astype(np.int32)
    iy = np.floor(y).astype(np.int32)
    iz = np.floor(z).astype(np.int32)
    fx = x - ix
    fy = y - iy
    fz = z - iz
    ux = fx * fx * (3.0 - 2.0 * fx)
    uy = fy * fy * (3.0 - 2.0 * fy)
    uz = fz * fz * (3.0 - 2.0 * fz)

    c000 = hash3_np(ix, iy, iz)
    c100 = hash3_np(ix + 1, iy, iz)
    c010 = hash3_np(ix, iy + 1, iz)
    c110 = hash3_np(ix + 1, iy + 1, iz)
    c001 = hash3_np(ix, iy, iz + 1)
    c101 = hash3_np(ix + 1, iy, iz + 1)
    c011 = hash3_np(ix, iy + 1, iz + 1)
    c111 = hash3_np(ix + 1, iy + 1, iz + 1)

    x00 = c000 + ux * (c100 - c000)
    x10 = c010 + ux * (c110 - c010)
    x01 = c001 + ux * (c101 - c001)
    x11 = c011 + ux * (c111 - c011)
    y0 = x00 + uy * (x10 - x00)
    y1 = x01 + uy * (x11 - x01)
    return y0 + uz * (y1 - y0)


def fbm3_np(x: np.ndarray, y: np.ndarray, z: np.ndarray, octaves: int = 4) -> np.ndarray:
    val = np.zeros_like(x, dtype=np.float32)
    amp = 0.5
    freq = 1.0
    for _ in range(octaves):
        val += amp * noise3_np(x * freq, y * freq, z * freq)
        freq *= 2.07
        amp *= 0.5
    return val


def ridged3_np(x: np.ndarray, y: np.ndarray, z: np.ndarray, octaves: int = 3) -> np.ndarray:
    val = np.zeros_like(x, dtype=np.float32)
    amp = 0.55
    freq = 1.0
    norm = 0.0
    for _ in range(octaves):
        n = 1.0 - np.abs(2.0 * noise3_np(x * freq, y * freq, z * freq) - 1.0)
        val += amp * (n * n * n)
        norm += amp
        freq *= 2.15
        amp *= 0.5
    return val / max(1e-6, norm)


# ---------------------------------------------------------------------------
# Procedural geometry builders in Stahlhölle local coordinates (+X right, +Y up, +Z viewer)
# ---------------------------------------------------------------------------
def reset_scene() -> None:
    bpy.ops.wm.read_factory_settings(use_empty=True)


def catmull_rom_chain(pts: list[Vector], steps: int) -> list[Vector]:
    if len(pts) < 2:
        return list(pts)
    ext = [pts[0] * 2.0 - pts[1], *pts, pts[-1] * 2.0 - pts[-2]]
    result = []
    segs = len(pts) - 1
    for i in range(steps + 1):
        u = (i / steps) * segs
        seg = min(int(u), segs - 1)
        t = u - seg
        t2 = t * t
        t3 = t2 * t
        p0, p1, p2, p3 = ext[seg], ext[seg + 1], ext[seg + 2], ext[seg + 3]
        p = 0.5 * (
            (2.0 * p1)
            + (-p0 + p2) * t
            + (2.0 * p0 - 5.0 * p1 + 4.0 * p2 - p3) * t2
            + (-p0 + 3.0 * p1 - 3.0 * p2 + p3) * t3
        )
        result.append(p)
    return result


def add_meta_capsule(
    mb: bpy.types.MetaBall,
    a: tuple[float, float, float],
    b: tuple[float, float, float],
    surface_radius: float,
    stiffness: float = 2.0,
    negative: bool = False,
) -> None:
    va = Vector(a)
    vb = Vector(b)
    mid = (va + vb) * 0.5
    diff = vb - va
    length = diff.length
    el = mb.elements.new(type="CAPSULE")
    el.co = mid
    el.radius = surface_radius * SURFACE_TO_META
    el.size_x = max(0.002, length * 0.5)
    el.stiffness = stiffness
    el.use_negative = negative
    if length > 1e-5:
        el.rotation = Vector((1.0, 0.0, 0.0)).rotation_difference(diff.normalized())


def add_meta_curve(
    mb: bpy.types.MetaBall,
    pts: list[tuple[float, float, float]],
    r_start: float,
    r_end: float,
    segs: int = 8,
    stiffness: float = 2.0,
) -> list[Vector]:
    chain = catmull_rom_chain([Vector(p) for p in pts], segs)
    for i in range(len(chain) - 1):
        t = (i + 0.5) / (len(chain) - 1)
        r = r_start + (r_end - r_start) * t
        add_meta_capsule(mb, tuple(chain[i]), tuple(chain[i + 1]), r, stiffness=stiffness)
    return chain


def add_meta_ellipsoid(
    mb: bpy.types.MetaBall,
    center: tuple[float, float, float],
    surface_radii: tuple[float, float, float],
    rot_euler: tuple[float, float, float] = (0.0, 0.0, 0.0),
    stiffness: float = 2.0,
    negative: bool = False,
) -> None:
    el = mb.elements.new(type="ELLIPSOID")
    el.co = Vector(center)
    el.radius = SURFACE_TO_META
    el.size_x, el.size_y, el.size_z = surface_radii
    el.stiffness = stiffness
    el.use_negative = negative
    if any(abs(a) > 1e-5 for a in rot_euler):
        el.rotation = mathutils.Euler(rot_euler, "XYZ").to_quaternion()


def sweep_biomech_tube(
    bm: bmesh.types.BMesh,
    mat_layer,
    control_pts: list[tuple[float, float, float]],
    r_start: float,
    r_end: float,
    mat_id: int,
    *,
    steps: int = 20,
    sides: int = 10,
    corrugation_amp: float = 0.0,
    corrugation_freq: float = 0.0,
    flatten: float = 1.0,
    up_hint: tuple[float, float, float] = (0.0, 1.0, 0.0),
    cap_start: bool = True,
    cap_end: bool = True,
    ridge_sharpness: float = 0.0,
) -> None:
    pts = catmull_rom_chain([Vector(p) for p in control_pts], steps)
    n_pts = len(pts)
    tangents: list[Vector] = []
    for i in range(n_pts):
        if i == 0:
            t = pts[1] - pts[0]
        elif i == n_pts - 1:
            t = pts[-1] - pts[-2]
        else:
            t = pts[i + 1] - pts[i - 1]
        tangents.append(t.normalized() if t.length > 1e-7 else Vector((0.0, 1.0, 0.0)))

    up = Vector(up_hint).normalized()
    if abs(tangents[0].dot(up)) > 0.94:
        up = Vector((1.0, 0.0, 0.0))
    n_vec = (up - tangents[0] * tangents[0].dot(up)).normalized()
    b_vec = tangents[0].cross(n_vec).normalized()

    rings: list[list[bmesh.types.BMVert]] = []
    for i, p in enumerate(pts):
        if i > 0:
            q = tangents[i - 1].rotation_difference(tangents[i])
            n_vec = (q @ n_vec).normalized()
            b_vec = tangents[i].cross(n_vec).normalized()

        t_frac = i / max(1, n_pts - 1)
        base_r = r_start + (r_end - r_start) * (t_frac ** 0.85)
        if corrugation_amp != 0.0:
            base_r *= 1.0 + corrugation_amp * math.sin(t_frac * corrugation_freq * math.tau)

        ring: list[bmesh.types.BMVert] = []
        for j in range(sides):
            ang = (j / sides) * math.tau
            ca, sa = math.cos(ang), math.sin(ang)
            r_mod = 1.0 + ridge_sharpness * (max(0.0, ca) ** 3)
            offset = n_vec * (ca * base_r * r_mod) + b_vec * (sa * base_r * flatten)
            ring.append(bm.verts.new(p + offset))
        rings.append(ring)

    for i in range(n_pts - 1):
        r0, r1 = rings[i], rings[i + 1]
        for j in range(sides):
            jn = (j + 1) % sides
            try:
                f = bm.faces.new((r0[j], r0[jn], r1[jn], r1[j]))
                f[mat_layer] = mat_id
                f.smooth = True
            except ValueError:
                pass

    if cap_start and r_start > 1e-4:
        c0 = bm.verts.new(pts[0] - tangents[0] * (r_start * 0.25))
        for j in range(sides):
            jn = (j + 1) % sides
            try:
                f = bm.faces.new((c0, rings[0][jn], rings[0][j]))
                f[mat_layer] = mat_id
                f.smooth = True
            except ValueError:
                pass

    if cap_end and r_end > 1e-4:
        c1 = bm.verts.new(pts[-1] + tangents[-1] * (r_end * 0.45))
        for j in range(sides):
            jn = (j + 1) % sides
            try:
                f = bm.faces.new((c1, rings[-1][j], rings[-1][jn]))
                f[mat_layer] = mat_id
                f.smooth = True
            except ValueError:
                pass


def build_core_mesh_from_metaball(
    mb_data: bpy.types.MetaBall,
    mb_obj: bpy.types.Object,
    voxel_size: float,
    target_faces: int,
    sculpt_fn,
) -> bpy.types.Object:
    depsgraph = bpy.context.evaluated_depsgraph_get()
    eval_obj = mb_obj.evaluated_get(depsgraph)
    mesh_data = bpy.data.meshes.new_from_object(eval_obj)
    core_obj = bpy.data.objects.new("CoreBody", mesh_data)
    bpy.context.collection.objects.link(core_obj)

    bpy.data.objects.remove(mb_obj, do_unlink=True)
    bpy.data.metaballs.remove(mb_data)

    remesh = core_obj.modifiers.new("VoxelRemesh", "REMESH")
    remesh.mode = "VOXEL"
    remesh.voxel_size = voxel_size
    remesh.adaptivity = 0.0
    remesh.use_smooth_shade = True

    bpy.context.view_layer.objects.active = core_obj
    core_obj.select_set(True)
    bpy.ops.object.modifier_apply(modifier=remesh.name)

    me = core_obj.data
    n_verts = len(me.vertices)
    coords = np.empty(n_verts * 3, dtype=np.float32)
    norms = np.empty(n_verts * 3, dtype=np.float32)
    me.vertices.foreach_get("co", coords)
    me.vertices.foreach_get("normal", norms)
    coords = coords.reshape((-1, 3))
    norms = norms.reshape((-1, 3))

    disp = sculpt_fn(coords, norms)
    coords = coords + norms * disp[:, None]
    me.vertices.foreach_set("co", coords.ravel())
    me.update()

    smooth = core_obj.modifiers.new("Polish", "LAPLACIANSMOOTH")
    smooth.iterations = 2
    smooth.lambda_factor = 0.20
    bpy.ops.object.modifier_apply(modifier=smooth.name)

    curr_faces = len(core_obj.data.polygons)
    if curr_faces > target_faces:
        dec = core_obj.modifiers.new("Decimate", "DECIMATE")
        dec.decimate_type = "COLLAPSE"
        dec.ratio = max(0.08, target_faces / float(curr_faces))
        bpy.ops.object.modifier_apply(modifier=dec.name)

    for poly in core_obj.data.polygons:
        poly.use_smooth = True
    return core_obj


# ---------------------------------------------------------------------------
# Specimen A-07: Mature Biomechanical Xenomorph Chimera (H.R. Giger / Alien)
# ---------------------------------------------------------------------------
def build_specimen_a07() -> bpy.types.Object:
    reset_scene()
    mb = bpy.data.metaballs.new("A07Meta")
    mb.resolution = 0.013
    mb.threshold = 0.6
    mb_obj = bpy.data.objects.new("A07MetaObj", mb)
    bpy.context.collection.objects.link(mb_obj)

    # 1. Sleek Continuous Parabolic Xenomorph Dolichocephalic Dome (12 overlapping curve stations = zero bumps!)
    dome_pts = [
        (0.0, 0.58, 0.45),
        (0.0, 0.68, 0.30),
        (0.0, 0.80, 0.06),
        (0.0, 0.93, -0.22),
        (0.0, 1.03, -0.47),
    ]
    dome_chain = catmull_rom_chain([Vector(p) for p in dome_pts], 14)
    for i in range(len(dome_chain) - 1):
        u = i / (len(dome_chain) - 1)
        # Sleek torpedo profile: fuller mid-cranium, tapering cleanly to occipital point
        r = 0.088 + 0.032 * math.sin(u * math.pi * 0.88) - 0.036 * (u ** 2.2)
        add_meta_capsule(mb, tuple(dome_chain[i]), tuple(dome_chain[i + 1]), r, stiffness=2.0)

    # Snarling maxilla, dropped lower mandible & taut masseter jaw-cables
    add_meta_capsule(mb, (0.0, 0.56, 0.22), (0.0, 0.55, 0.46), 0.072, stiffness=2.1)
    add_meta_capsule(mb, (0.0, 0.48, 0.16), (0.0, 0.42, 0.40), 0.056, stiffness=2.1)
    for s in (-1.0, 1.0):
        # Biomechanical cheek tubes & jaw hinge tendons
        add_meta_capsule(mb, (s * 0.082, 0.60, 0.34), (s * 0.108, 0.72, 0.02), 0.040, stiffness=2.1)
        add_meta_capsule(mb, (s * 0.076, 0.56, 0.22), (s * 0.064, 0.44, 0.32), 0.033, stiffness=2.2)
        # Negative carve: lateral Giger cranial flutes & open snarling maw
        add_meta_ellipsoid(mb, (s * 0.128, 0.76, -0.04), (0.036, 0.038, 0.15), rot_euler=(-0.44, 0.0, 0.0), stiffness=1.9, negative=True)
    add_meta_ellipsoid(mb, (0.0, 0.49, 0.42), (0.058, 0.046, 0.10), stiffness=2.5, negative=True)

    # 2. Biomechanical Neck, Fused Exoskeletal Ribcage, Sternum Keel, Sunken Waist & Pelvis
    # Fusing the ribs and sternum INTO the Metaball manifold stretches continuous Giger membrane across them!
    add_meta_capsule(mb, (0.0, 0.34, 0.00), (0.0, 0.60, 0.12), 0.078, stiffness=2.0)
    for s in (-1.0, 1.0):
        add_meta_capsule(mb, (s * 0.075, 0.35, 0.06), (s * 0.065, 0.58, 0.16), 0.036, stiffness=2.1)
        add_meta_capsule(mb, (s * 0.125, 0.34, -0.05), (s * 0.060, 0.64, -0.04), 0.044, stiffness=2.0)

    # Core thorax + central sternum keel + 7 pairs of fused biomechanical ribs
    add_meta_ellipsoid(mb, (0.0, 0.20, 0.01), (0.165, 0.19, 0.125), rot_euler=(0.14, 0.0, 0.0), stiffness=2.0)
    add_meta_capsule(mb, (0.0, 0.38, 0.14), (0.0, 0.03, 0.15), 0.028, stiffness=2.2)  # sternum keel
    for i in range(7):
        ry = 0.35 - i * 0.050
        rw = 0.205 - i * 0.012
        fz = 0.168 - i * 0.008
        for s in (-1.0, 1.0):
            add_meta_curve(
                mb,
                [
                    (s * 0.03, ry + 0.015, -0.10),
                    (s * rw, ry - 0.005, 0.01),
                    (s * (rw * 0.72), ry - 0.025, fz * 0.85),
                    (s * 0.02, ry - 0.015, fz),
                ],
                0.021 - i * 0.0008, 0.016, segs=6, stiffness=2.15,
            )

    # Gaunt wasp-waist, sunken sub-rib hollow, dorsal spine column & bony iliac pelvis
    add_meta_capsule(mb, (0.0, 0.42, -0.09), (0.0, -0.34, -0.09), 0.052, stiffness=2.1)  # continuous spine
    add_meta_capsule(mb, (0.0, 0.08, -0.02), (0.0, -0.28, -0.04), 0.092, stiffness=2.0)
    add_meta_ellipsoid(mb, (0.0, -0.06, 0.13), (0.092, 0.105, 0.068), stiffness=2.1, negative=True)
    add_meta_ellipsoid(mb, (0.0, -0.30, -0.05), (0.125, 0.095, 0.102), stiffness=2.0)
    for s in (-1.0, 1.0):
        add_meta_capsule(mb, (s * 0.08, -0.24, -0.02), (s * 0.135, -0.31, 0.04), 0.038, stiffness=2.1)  # iliac crests

    # Fused biomechanical umbilical belly-port collar (so the umbilical conduit grows seamlessly from the abdomen!)
    add_meta_capsule(mb, (0.0, -0.04, 0.05), (-0.06, -0.09, 0.145), 0.046, stiffness=2.1)

    # 3. Seamless Raptorial Arms, Biomechanical Shoulder Ridges & Articulated 4-Fingered Hands
    hand_tips: list[tuple[float, Vector, Vector]] = []
    for s in (-1.0, 1.0):
        ay = 0.05 * s
        az = -0.03 * s
        sh = (s * 0.225, 0.31, -0.01)
        el = (s * 0.42, 0.05 + ay * 0.5, -0.13 + az)
        wr = (s * 0.33, -0.11 + ay, 0.27 - az)
        palm = (s * 0.285, -0.165 + ay, 0.335 - az)

        # Bridge clavicle/scapula -> deltoid pauldron -> upper arm -> forearm -> wrist -> palm (100% connected!)
        add_meta_capsule(mb, (s * 0.10, 0.33, 0.02), sh, 0.058, stiffness=2.0)
        add_meta_ellipsoid(mb, sh, (0.082, 0.078, 0.075), stiffness=2.0)
        # Ridged Giger deltoid crest
        add_meta_capsule(mb, (s * 0.20, 0.37, 0.01), (s * 0.29, 0.25, -0.03), 0.038, stiffness=2.1)
        add_meta_capsule(mb, sh, el, 0.056, stiffness=2.0)
        # Elbow olecranon spur
        add_meta_capsule(mb, el, (el[0] + s * 0.035, el[1] - 0.02, el[2] - 0.065), 0.026, stiffness=2.1)
        # Twin-bone biomechanical forearm
        add_meta_capsule(mb, el, wr, 0.048, stiffness=2.0)
        add_meta_capsule(mb, (el[0] - s * 0.01, el[1] - 0.028, el[2] - 0.02), (wr[0], wr[1] - 0.022, wr[2] - 0.018), 0.032, stiffness=2.1)
        add_meta_capsule(mb, wr, palm, 0.042, stiffness=2.0)
        add_meta_ellipsoid(mb, palm, (0.052, 0.054, 0.036), stiffness=2.1)

        # Articulated bony metacarpals & finger phalanges (4 fingers + opposable thumb) fused into the palm!
        p_vec = Vector(palm)
        for idx, spread in enumerate((-0.042, -0.013, 0.013, 0.042)):
            knuckle = p_vec + Vector((spread * 0.82, -0.032, 0.026))
            pip = knuckle + Vector((spread * 0.45 - s * 0.022, -0.085 - 0.014 * (idx in (1, 2)), 0.068))
            dip = pip + Vector((-s * 0.042 + spread * 0.15, -0.072, 0.032))
            add_meta_capsule(mb, tuple(p_vec), tuple(knuckle), 0.017, stiffness=2.1)
            add_meta_capsule(mb, tuple(knuckle), tuple(pip), 0.015, stiffness=2.1)
            add_meta_capsule(mb, tuple(pip), tuple(dip), 0.0125, stiffness=2.1)
            hand_tips.append((s, pip, dip))

        th_k = p_vec + Vector((-s * 0.042, 0.010, 0.018))
        th_d = th_k + Vector((-s * 0.055, -0.052, 0.052))
        add_meta_capsule(mb, tuple(p_vec), tuple(th_k), 0.017, stiffness=2.1)
        add_meta_capsule(mb, tuple(th_k), tuple(th_d), 0.013, stiffness=2.1)
        hand_tips.append((s, th_k, th_d))

    # 4. Seamless Double-Jointed Digitigrade Hind Legs & Fused Toe Phalanges
    foot_tips: list[tuple[Vector, Vector]] = []
    for s in (-1.0, 1.0):
        dy = 0.07 * s
        hip = (s * 0.115, -0.31, -0.05)
        knee = (s * 0.24, -0.62 + dy, 0.24)
        ank = (s * 0.16, -0.97 + dy, -0.16)
        foot = (s * 0.195, -1.16 + dy, 0.10)

        add_meta_capsule(mb, (0.0, -0.30, -0.05), hip, 0.068, stiffness=2.0)
        add_meta_capsule(mb, hip, knee, 0.074, stiffness=2.0)
        add_meta_capsule(mb, (hip[0], hip[1] - 0.04, hip[2] - 0.03), (knee[0], knee[1] + 0.04, knee[2] - 0.04), 0.048, stiffness=2.1)
        add_meta_capsule(mb, knee, ank, 0.052, stiffness=2.0)
        add_meta_capsule(mb, ank, foot, 0.040, stiffness=2.0)
        add_meta_ellipsoid(mb, foot, (0.046, 0.035, 0.056), stiffness=2.1)

        f_vec = Vector(foot)
        for spread in (-0.032, 0.0, 0.032):
            tk = f_vec + Vector((spread, -0.012, 0.038))
            td = tk + Vector((spread * 0.35, -0.038, 0.062))
            add_meta_capsule(mb, tuple(f_vec), tuple(tk), 0.016, stiffness=2.1)
            add_meta_capsule(mb, tuple(tk), tuple(td), 0.013, stiffness=2.1)
            foot_tips.append((tk, td))

    # Fused dorsal chimney sockets & entire coiled biomechanical whip-tail shaft (100% seamless pelvis-to-tail fusion!)
    for cx0, cy0, cz0 in ((0.085, 0.34, -0.11), (0.068, 0.16, -0.10)):
        for s in (-1.0, 1.0):
            add_meta_capsule(mb, (s * 0.03, cy0, -0.07), (s * cx0, cy0 + 0.04, cz0 - 0.05), 0.036, stiffness=2.1)
    tail_ctrl = [
        (0.0, -0.30, -0.07),
        (0.05, -0.64, -0.34),
        (0.24, -0.98, -0.38),
        (0.40, -1.24, -0.12),
        (0.34, -1.35, 0.24),
        (0.04, -1.32, 0.42),
        (-0.22, -1.20, 0.34),
        (-0.28, -1.03, 0.17),
    ]
    add_meta_curve(mb, tail_ctrl, 0.062, 0.018, segs=26, stiffness=2.05)

    def sculpt_a07(coords: np.ndarray, _norms: np.ndarray) -> np.ndarray:
        x, y, z = coords[:, 0], coords[:, 1], coords[:, 2]
        # Keep top elongated dome glass-sleek while sculpting Giger biomech striations on neck, limbs & torso
        dome_mask = smoothstep_np(0.64, 0.78, y) * smoothstep_np(0.36, 0.10, z)
        rib_striations = 0.0034 * np.sin(y * 58.0 + np.abs(x) * 20.0 + z * 14.0) * (1.0 - 0.88 * dome_mask)
        tendons = 0.0032 * (ridged3_np(x * 8.5, y * 8.5, z * 8.5, octaves=3) - 0.32) * (1.0 - 0.80 * dome_mask)
        # Subtle inner-skull orbital/nasal relief faintly pressed under the front of the translucent dome
        skull_under = 0.0020 * np.cos(x * 52.0) * dome_mask
        return (rib_striations + tendons + skull_under).astype(np.float32)

    core_obj = build_core_mesh_from_metaball(mb, mb_obj, voxel_size=0.0078, target_faces=14500, sculpt_fn=sculpt_a07)

    bm = bmesh.new()
    bm.from_mesh(core_obj.data)
    mat_layer = bm.faces.layers.int.new("mat_id")
    for f in bm.faces:
        f[mat_layer] = MAT_BODY

    # 5. Crisp Biomechanical Add-ons (embedded deeply into the fused sockets so ZERO parts ever float!)
    # Sleek swept-back lateral cranial ridges & Giger corrugated neck-to-chest conduits
    for s in (-1.0, 1.0):
        sweep_biomech_tube(
            bm, mat_layer,
            [
                (s * 0.088, 0.70, 0.14),
                (s * 0.155, 0.84, -0.08),
                (s * 0.165, 0.99, -0.32),
                (s * 0.110, 1.11, -0.52),
            ],
            0.026, 0.003, MAT_EXO_CHITIN, steps=16, sides=9, flatten=0.52, ridge_sharpness=0.55,
        )
        sweep_biomech_tube(
            bm, mat_layer,
            [
                (s * 0.095, 0.66, 0.00),
                (s * 0.195, 0.50, 0.05),
                (s * 0.215, 0.35, 0.12),
                (s * 0.125, 0.21, 0.13),
            ],
            0.023, 0.018, MAT_CONDUIT, steps=22, sides=10, corrugation_amp=0.17, corrugation_freq=15.0,
        )
        # Deeply embedded crimson bio-sensor slit tucked right inside the supraorbital cheek groove
        sweep_biomech_tube(
            bm, mat_layer,
            [(s * 0.080, 0.615, 0.365), (s * 0.096, 0.635, 0.305)],
            0.0065, 0.0035, MAT_BIO_GLOW, steps=5, sides=7,
        )

    # 4 Signature Xenomorph Dorsal Chimney Spires + Dorsal Spine Fins
    chimneys = [
        (0.075, 0.35, -0.10, 0.185, 0.65, -0.42, 0.036, 0.026),
        (0.060, 0.17, -0.09, 0.145, 0.38, -0.38, 0.030, 0.021),
    ]
    for cx0, cy0, cz0, cx1, cy1, cz1, r0, r1 in chimneys:
        for s in (-1.0, 1.0):
            sweep_biomech_tube(
                bm, mat_layer,
                [(s * cx0, cy0, cz0), (s * (cx0 + cx1) * 0.52, (cy0 + cy1) * 0.52, (cz0 + cz1) * 0.50), (s * cx1, cy1, cz1)],
                r0, r1, MAT_CONDUIT, steps=16, sides=10, corrugation_amp=0.13, corrugation_freq=9.0,
            )
    for k in range(10):
        vy = 0.48 - k * 0.078
        vz = -0.08 - 0.03 * math.sin(k * 0.3)
        sweep_biomech_tube(
            bm, mat_layer,
            [(0.0, vy, vz + 0.02), (0.0, vy + 0.016, vz - 0.045), (0.0, vy + 0.034, vz - 0.090)],
            0.019, 0.0025, MAT_EXO_CHITIN, steps=6, sides=7, flatten=0.36,
        )

    # Chrome-Ivory Curved Fangs & Extending Inner Pharyngeal Jaw!
    for s in (-1.0, 1.0):
        for k in range(5):
            u = k / 4.0
            tx = s * (0.014 + u * 0.052)
            tz = 0.468 - (u ** 1.5) * 0.085
            flen = 0.048 - u * 0.015
            sweep_biomech_tube(
                bm, mat_layer,
                [(tx, 0.535, tz), (tx * 0.96, 0.535 - flen * 0.55, tz + 0.010), (tx * 0.90, 0.535 - flen, tz - 0.005)],
                0.0085 - u * 0.002, 0.001, MAT_CHROME_TIP, steps=6, sides=7,
            )
            lflen = 0.038 - u * 0.012
            ltz = 0.418 - (u ** 1.5) * 0.075
            sweep_biomech_tube(
                bm, mat_layer,
                [(tx * 0.88, 0.435, ltz), (tx * 0.86, 0.435 + lflen * 0.55, ltz + 0.008), (tx * 0.82, 0.435 + lflen, ltz - 0.004)],
                0.0075 - u * 0.0018, 0.001, MAT_CHROME_TIP, steps=6, sides=7,
            )

    sweep_biomech_tube(
        bm, mat_layer,
        [(0.0, 0.495, 0.25), (0.0, 0.488, 0.38), (0.0, 0.482, 0.485)],
        0.020, 0.016, MAT_CONDUIT, steps=10, sides=9, corrugation_amp=0.14, corrugation_freq=8.0,
    )
    for s in (-1.0, 1.0):
        for dy in (-0.009, 0.009):
            sweep_biomech_tube(
                bm, mat_layer,
                [(s * 0.012, 0.482 + dy, 0.48), (s * 0.016, 0.482 + dy * 0.7, 0.512), (s * 0.008, 0.482 + dy * 0.3, 0.532)],
                0.005, 0.0009, MAT_CHROME_TIP, steps=5, sides=6,
            )

    # Curved Razor Talon Tips emerging cleanly out of every fused finger & toe phalanx!
    for s, pip, dip in hand_tips:
        tang = (dip - pip).normalized()
        claw_mid = dip + tang * 0.034 + Vector((-s * 0.014, -0.016, 0.004))
        claw_tip = claw_mid + tang * 0.028 + Vector((-s * 0.018, -0.024, -0.008))
        sweep_biomech_tube(
            bm, mat_layer,
            [tuple(dip - tang * 0.010), tuple(claw_mid), tuple(claw_tip)],
            0.0115, 0.0012, MAT_CHROME_TIP, steps=7, sides=7, flatten=0.65,
        )

    for tk, td in foot_tips:
        tang = (td - tk).normalized()
        c_mid = td + tang * 0.032 + Vector((0.0, -0.016, 0.006))
        c_tip = c_mid + tang * 0.026 + Vector((0.0, -0.026, -0.010))
        sweep_biomech_tube(
            bm, mat_layer,
            [tuple(td - tang * 0.010), tuple(c_mid), tuple(c_tip)],
            0.012, 0.0013, MAT_CHROME_TIP, steps=7, sides=7, flatten=0.65,
        )

    for s in (-1.0, 1.0):
        dy = 0.07 * s
        knee = Vector((s * 0.24, -0.62 + dy, 0.24))
        sweep_biomech_tube(
            bm, mat_layer,
            [tuple(knee + Vector((0, -0.01, 0.01))), tuple(knee + Vector((s * 0.012, 0.025, 0.075))), tuple(knee + Vector((s * 0.016, 0.060, 0.110)))],
            0.019, 0.002, MAT_EXO_CHITIN, steps=6, sides=7, flatten=0.52,
        )

    # Dorsal Vertebral Chevron Blades along the fused Whip Tail + Barbed Spear Tip
    tail_pts = catmull_rom_chain([Vector(p) for p in tail_ctrl], 22)
    for k in range(2, len(tail_pts) - 1):
        p = tail_pts[k]
        tang = (tail_pts[k + 1] - tail_pts[k - 1]).normalized()
        out = Vector((p.x, 0.0, p.z))
        out = out.normalized() if out.length > 1e-4 else Vector((0.0, 0.0, -1.0))
        fin_dir = (out - tang * tang.dot(out)).normalized()
        sc = 1.0 - 0.52 * (k / len(tail_pts))
        sweep_biomech_tube(
            bm, mat_layer,
            [tuple(p - fin_dir * 0.012), tuple(p + fin_dir * (0.038 * sc) + tang * 0.012), tuple(p + fin_dir * (0.074 * sc) + tang * 0.032)],
            0.017 * sc, 0.0018, MAT_EXO_CHITIN, steps=5, sides=6, flatten=0.30,
        )
    sweep_biomech_tube(
        bm, mat_layer,
        [(-0.26, -1.09, 0.23), (-0.28, -1.03, 0.17), (-0.25, -0.90, 0.13), (-0.17, -0.78, 0.18), (-0.10, -0.69, 0.25)],
        0.024, 0.0015, MAT_CHROME_TIP, steps=12, sides=8, flatten=0.22, ridge_sharpness=0.85,
    )

    # Top Dorsal Life-Support Conduits (y -> +1.52) & Ventral Umbilical Conduit (emerging from fused belly port!)
    for s in (-1.0, 1.0):
        sweep_biomech_tube(
            bm, mat_layer,
            [
                (s * 0.095, 0.44, -0.08),
                (s * 0.30, 0.72, -0.40),
                (s * 0.28, 1.12, -0.32),
                (s * 0.21, 1.52, -0.18),
            ],
            0.028, 0.034, MAT_CONDUIT, steps=24, sides=10, corrugation_amp=0.14, corrugation_freq=20.0,
        )
        sweep_biomech_tube(
            bm, mat_layer,
            [(s * 0.105, 0.45, -0.09), (s * 0.135, 0.49, -0.14)],
            0.033, 0.031, MAT_BIO_GLOW, steps=4, sides=10,
        )

    sweep_biomech_tube(
        bm, mat_layer,
        [
            (0.0, -0.03, 0.02),
            (-0.06, -0.09, 0.13),
            (-0.20, -0.23, 0.25),
            (-0.42, -0.58, 0.18),
            (-0.40, -1.08, -0.06),
            (-0.26, -1.60, -0.14),
        ],
        0.038, 0.032, MAT_UMBILICAL, steps=30, sides=10, corrugation_amp=0.11, corrugation_freq=18.0,
    )

    bmesh.ops.triangulate(bm, faces=bm.faces[:])
    bm.to_mesh(core_obj.data)
    bm.free()
    core_obj.data.update()
    return core_obj


# ---------------------------------------------------------------------------
# Specimen A-08: Curled Embryonic / Chestburster-Stage Xenomorph Chimera
# ---------------------------------------------------------------------------
def build_specimen_a08() -> bpy.types.Object:
    reset_scene()
    mb = bpy.data.metaballs.new("A08Meta")
    mb.resolution = 0.011
    mb.threshold = 0.6
    mb_obj = bpy.data.objects.new("A08MetaObj", mb)
    bpy.context.collection.objects.link(mb_obj)

    # 1. Smooth Continuous Bulbous-Elongated Embryonic Xenomorph Dome (bowed down toward chest)
    dome_pts = [
        (0.0, 0.24, 0.30),
        (0.0, 0.38, 0.21),
        (0.0, 0.52, 0.02),
        (0.0, 0.65, -0.21),
        (0.0, 0.74, -0.41),
    ]
    dome_chain = catmull_rom_chain([Vector(p) for p in dome_pts], 12)
    for i in range(len(dome_chain) - 1):
        u = i / (len(dome_chain) - 1)
        r = 0.082 + 0.052 * math.sin(u * math.pi * 0.75) - 0.035 * (u ** 2.0)
        add_meta_capsule(mb, tuple(dome_chain[i]), tuple(dome_chain[i + 1]), r, stiffness=2.0)

    # Embryonic snout, tucked lower mandible & shallow lateral ocular hollows (NO floating sensors!)
    add_meta_capsule(mb, (0.0, 0.28, 0.16), (0.0, 0.19, 0.31), 0.064, stiffness=2.1)
    add_meta_capsule(mb, (0.0, 0.21, 0.12), (0.0, 0.13, 0.25), 0.048, stiffness=2.1)
    for s in (-1.0, 1.0):
        add_meta_ellipsoid(mb, (s * 0.105, 0.31, 0.25), (0.028, 0.032, 0.036), stiffness=2.1, negative=True)
    add_meta_ellipsoid(mb, (0.0, 0.16, 0.29), (0.042, 0.028, 0.065), stiffness=2.4, negative=True)

    # 2. Tightly Curled C-Shaped Spine, Fused Developing Ribs & Swollen Nutrient Bio-Sac Belly
    add_meta_curve(
        mb,
        [(0.0, 0.32, 0.02), (0.0, 0.14, -0.11), (0.0, -0.10, -0.14), (0.0, -0.30, -0.06), (0.0, -0.42, 0.08)],
        0.082, 0.066, segs=10, stiffness=2.0,
    )
    add_meta_ellipsoid(mb, (0.0, -0.11, 0.03), (0.115, 0.140, 0.110), stiffness=2.0)

    # 6 pairs of fused embryonic ribs under stretched fetal skin
    for i in range(6):
        ry = 0.17 - i * 0.045
        rw = 0.138 - i * 0.006
        for s in (-1.0, 1.0):
            add_meta_curve(
                mb,
                [
                    (s * 0.02, ry + 0.015, -0.14),
                    (s * rw, ry - 0.005, -0.03),
                    (s * (rw * 0.74), ry - 0.022, 0.09),
                    (s * 0.025, ry - 0.015, 0.125 - i * 0.005),
                ],
                0.014, 0.010, segs=5, stiffness=2.15,
            )

    # Fused placental umbilical navel mound
    umb_hub = Vector((-0.03, -0.16, 0.145))
    add_meta_ellipsoid(mb, (-0.02, -0.14, 0.11), (0.055, 0.058, 0.048), stiffness=2.1)

    # 3. Seamless Clasping Embryonic Forelimbs & Articulated Finger Buds
    a08_claws: list[tuple[Vector, Vector]] = []
    for s in (-1.0, 1.0):
        sh = (s * 0.135, 0.14, -0.07)
        el = (s * 0.225, -0.04, -0.01)
        wr = (s * 0.125, 0.04 + 0.025 * s, 0.20)
        palm = (s * 0.095, 0.045 + 0.025 * s, 0.235)
        add_meta_capsule(mb, (s * 0.06, 0.15, -0.08), sh, 0.048, stiffness=2.0)
        add_meta_capsule(mb, sh, el, 0.040, stiffness=2.0)
        add_meta_capsule(mb, el, wr, 0.033, stiffness=2.0)
        add_meta_capsule(mb, wr, palm, 0.029, stiffness=2.0)
        p_vec = Vector(palm)
        for spread in (-0.022, -0.007, 0.008, 0.022):
            fk = p_vec + Vector((spread * 0.7, 0.006 + spread * 0.2, 0.022))
            fd = fk + Vector((-s * 0.032, -0.012, 0.034))
            add_meta_capsule(mb, tuple(p_vec), tuple(fk), 0.011, stiffness=2.1)
            add_meta_capsule(mb, tuple(fk), tuple(fd), 0.0085, stiffness=2.1)
            a08_claws.append((fk, fd))

    # 4. Seamless Drawn-Up Fetal Hind-Limbs & Coiled Larval Tail Base
    for s in (-1.0, 1.0):
        hip = (s * 0.09, -0.34, 0.02)
        knee = (s * 0.19, -0.15 + 0.025 * s, 0.20)
        ank = (s * 0.135, -0.41 + 0.025 * s, 0.13)
        foot = (s * 0.105, -0.45 + 0.025 * s, 0.25)
        add_meta_capsule(mb, (0.0, -0.33, 0.00), hip, 0.050, stiffness=2.0)
        add_meta_capsule(mb, hip, knee, 0.048, stiffness=2.0)
        add_meta_capsule(mb, knee, ank, 0.036, stiffness=2.0)
        add_meta_capsule(mb, ank, foot, 0.029, stiffness=2.0)
        f_vec = Vector(foot)
        for spread in (-0.018, 0.0, 0.018):
            tk = f_vec + Vector((spread, -0.008, 0.024))
            td = tk + Vector((spread * 0.25, -0.028, 0.036))
            add_meta_capsule(mb, tuple(f_vec), tuple(tk), 0.0105, stiffness=2.1)
            add_meta_capsule(mb, tuple(tk), tuple(td), 0.0085, stiffness=2.1)
            a08_claws.append((tk, td))

    # Fuse the entire coiled 1.5-turn Chestburster larval tail seamlessly into the embryonic spine & pelvis!
    larval_tail = [
        (0.0, -0.36, -0.01),
        (0.05, -0.53, 0.09),
        (0.21, -0.67, 0.08),
        (0.28, -0.71, -0.12),
        (0.16, -0.69, -0.28),
        (-0.08, -0.64, -0.26),
        (-0.21, -0.56, -0.06),
        (-0.15, -0.49, 0.15),
        (-0.03, -0.45, 0.22),
    ]
    add_meta_curve(mb, larval_tail, 0.056, 0.012, segs=24, stiffness=2.05)

    def sculpt_a08(coords: np.ndarray, _norms: np.ndarray) -> np.ndarray:
        x, y, z = coords[:, 0], coords[:, 1], coords[:, 2]
        head_mask = smoothstep_np(0.22, 0.38, y)
        suture = -0.0042 * np.exp(-((x / 0.016) ** 2)) * head_mask
        vessels = 0.0028 * (ridged3_np(x * 10.5, y * 10.5, z * 10.5, octaves=3) - 0.30)
        somites = 0.0026 * np.sin((y * 1.1 + z * 0.45) * 64.0) * (1.0 - 0.78 * head_mask)
        return (suture + vessels + somites).astype(np.float32)

    core_obj = build_core_mesh_from_metaball(mb, mb_obj, voxel_size=0.0068, target_faces=13000, sculpt_fn=sculpt_a08)

    bm = bmesh.new()
    bm.from_mesh(core_obj.data)
    mat_layer = bm.faces.layers.int.new("mat_id")
    for f in bm.faces:
        f[mat_layer] = MAT_BODY

    # 5. Emerging Dorsal Spine Buds & Sharp Larval Tail Tip Spike
    for k in range(11):
        vy = 0.26 - k * 0.054
        vz = -0.12 - 0.06 * math.sin(k * 0.28)
        sweep_biomech_tube(
            bm, mat_layer,
            [(0.0, vy, vz + 0.02), (0.0, vy + 0.015, vz - 0.052)],
            0.014, 0.002, MAT_EXO_CHITIN, steps=5, sides=6, flatten=0.35,
        )

    sweep_biomech_tube(
        bm, mat_layer,
        [(-0.11, -0.47, 0.19), (-0.03, -0.45, 0.22), (0.05, -0.42, 0.21)],
        0.013, 0.0012, MAT_CHROME_TIP, steps=8, sides=7, flatten=0.35,
    )

    # Needle-sharp embryonic claw tips, budding fangs & deeply embedded ocular neural nodes
    for fk, fd in a08_claws:
        tang = (fd - fk).normalized()
        sweep_biomech_tube(
            bm, mat_layer,
            [tuple(fd - tang * 0.007), tuple(fd + tang * 0.018 + Vector((0, -0.008, 0.004))), tuple(fd + tang * 0.032 + Vector((0, -0.018, -0.004)))],
            0.0075, 0.0009, MAT_CHROME_TIP, steps=5, sides=6,
        )

    for s in (-1.0, 1.0):
        for k in range(3):
            tx = s * (0.012 + k * 0.017)
            tz = 0.295 - k * 0.024
            sweep_biomech_tube(bm, mat_layer, [(tx, 0.20, tz), (tx * 0.92, 0.168, tz + 0.005)], 0.0055, 0.0008, MAT_CHROME_TIP, steps=4, sides=6)
        # Embedded directly into the lateral orbital pit wall at x = +-0.078 (never floating!)
        sweep_biomech_tube(
            bm, mat_layer,
            [(s * 0.072, 0.305, 0.235), (s * 0.084, 0.325, 0.195)],
            0.006, 0.0035, MAT_BIO_GLOW, steps=4, sides=7,
        )

    # Branched Placental Umbilical Cord fused into the navel mound + Dorsal Cranial Catheters
    for k in range(5):
        ang = k * (math.tau / 5.0) + 0.3
        root = Vector((-0.02 + 0.055 * math.cos(ang), -0.13 + 0.062 * math.sin(ang), 0.105))
        sweep_biomech_tube(
            bm, mat_layer,
            [tuple(root), tuple((root + umb_hub) * 0.5 + Vector((0.0, -0.008, 0.018))), tuple(umb_hub)],
            0.013, 0.020, MAT_UMBILICAL, steps=7, sides=7,
        )
    base_spine = catmull_rom_chain(
        [
            umb_hub,
            Vector((-0.16, -0.44, 0.24)),
            Vector((-0.31, -0.86, 0.12)),
            Vector((-0.28, -1.26, -0.06)),
            Vector((-0.21, -1.60, -0.12)),
        ],
        28,
    )
    for strand, phase in ((0, 0.0), (1, math.pi)):
        pts_u = []
        for idx, p in enumerate(base_spine):
            t_u = idx / (len(base_spine) - 1)
            twist = t_u * 5.5 * math.tau + phase
            r_tw = 0.015 * (1.0 - 0.25 * t_u) * min(1.0, idx / 3.0)
            pts_u.append((p.x + r_tw * math.cos(twist), p.y, p.z + r_tw * math.sin(twist)))
        sweep_biomech_tube(
            bm, mat_layer, pts_u,
            0.022 if strand == 0 else 0.017, 0.019 if strand == 0 else 0.015,
            MAT_UMBILICAL, steps=28, sides=9, corrugation_amp=0.08, corrugation_freq=16.0,
        )

    for s in (-1.0, 1.0):
        sweep_biomech_tube(
            bm, mat_layer,
            [
                (s * 0.065, 0.54, -0.08),
                (s * 0.23, 0.88, -0.32),
                (s * 0.20, 1.22, -0.22),
                (s * 0.15, 1.52, -0.14),
            ],
            0.017, 0.022, MAT_CONDUIT, steps=20, sides=9, corrugation_amp=0.12, corrugation_freq=18.0,
        )

    rot_y = Matrix.Rotation(math.radians(26.0), 4, "Y")
    bmesh.ops.transform(bm, matrix=rot_y, verts=bm.verts[:])

    bmesh.ops.triangulate(bm, faces=bm.faces[:])
    bm.to_mesh(core_obj.data)
    bm.free()
    core_obj.data.update()
    return core_obj


# ---------------------------------------------------------------------------
# UV Unwrapping, Ray-Traced AO + Curvature + Seamless 3D Giger Skin Baking
# ---------------------------------------------------------------------------
def unwrap_mesh(obj: bpy.types.Object) -> None:
    bpy.context.view_layer.objects.active = obj
    obj.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(66.0), island_margin=0.010, scale_to_bounds=False)
    bpy.ops.uv.pack_islands(rotate=True, scale=True, margin=0.008)
    bpy.ops.object.mode_set(mode="OBJECT")


def compute_vertex_ao_and_curvature(bm: bmesh.types.BMesh) -> tuple[np.ndarray, np.ndarray]:
    bm.verts.ensure_lookup_table()
    bm.faces.ensure_lookup_table()
    bm.normal_update()
    bvh = BVHTree.FromBMesh(bm, epsilon=1e-5)

    n_verts = len(bm.verts)
    ao = np.ones(n_verts, dtype=np.float32)
    curv = np.zeros(n_verts, dtype=np.float32)

    n_rays = 28
    local_dirs = []
    golden = math.pi * (3.0 - math.sqrt(5.0))
    for k in range(n_rays):
        z = (k + 0.5) / n_rays
        r = math.sqrt(max(0.0, 1.0 - z * z))
        phi = k * golden
        local_dirs.append(Vector((r * math.cos(phi), r * math.sin(phi), z)))

    max_dist = 0.42
    for i, v in enumerate(bm.verts):
        n = v.normal
        if n.length_squared < 1e-10:
            n = Vector((0.0, 1.0, 0.0))
        up = Vector((0.0, 1.0, 0.0)) if abs(n.y) < 0.9 else Vector((1.0, 0.0, 0.0))
        t1 = n.cross(up).normalized()
        t2 = n.cross(t1).normalized()

        origin = v.co + n * 0.0022
        occ = 0.0
        for ld in local_dirs:
            d = t1 * ld.x + t2 * ld.y + n * ld.z
            hit_loc, _hit_norm, _hit_idx, hit_dist = bvh.ray_cast(origin, d, max_dist)
            if hit_loc is not None:
                occ += 1.0 - (hit_dist / max_dist) ** 0.75
        ao[i] = max(0.06, 1.0 - (occ / n_rays) * 0.94)

        if v.link_edges:
            acc = 0.0
            for e in v.link_edges:
                other = e.other_vert(v)
                diff = other.co - v.co
                elen = diff.length
                if elen > 1e-6:
                    acc += -n.dot(diff) / elen
            curv[i] = max(-1.0, min(1.0, (acc / len(v.link_edges)) * 2.6))

    return ao, curv


def bake_biomech_skin(
    bm: bmesh.types.BMesh,
    mat_layer,
    uv_layer,
    vert_ao: np.ndarray,
    vert_curv: np.ndarray,
    tex_size: int,
    mature: bool,
) -> np.ndarray:
    w = h = tex_size
    pos_buf = np.zeros((h, w, 3), dtype=np.float32)
    norm_buf = np.zeros((h, w, 3), dtype=np.float32)
    ao_buf = np.ones((h, w), dtype=np.float32)
    curv_buf = np.zeros((h, w), dtype=np.float32)
    mat_buf = np.zeros((h, w), dtype=np.int32)
    valid = np.zeros((h, w), dtype=bool)

    bm.faces.ensure_lookup_table()
    for f in bm.faces:
        if len(f.loops) != 3:
            continue
        l0, l1, l2 = f.loops[0], f.loops[1], f.loops[2]
        uv0, uv1, uv2 = l0[uv_layer].uv, l1[uv_layer].uv, l2[uv_layer].uv

        x0, y0 = uv0.x * w - 0.5, uv0.y * h - 0.5
        x1, y1 = uv1.x * w - 0.5, uv1.y * h - 0.5
        x2, y2 = uv2.x * w - 0.5, uv2.y * h - 0.5

        ix0 = max(0, int(math.floor(min(x0, x1, x2))) - 1)
        ix1 = min(w - 1, int(math.ceil(max(x0, x1, x2))) + 1)
        iy0 = max(0, int(math.floor(min(y0, y1, y2))) - 1)
        iy1 = min(h - 1, int(math.ceil(max(y0, y1, y2))) + 1)
        if ix0 > ix1 or iy0 > iy1:
            continue

        v0, v1, v2 = l0.vert, l1.vert, l2.vert
        p0, p1, p2 = np.array(v0.co, dtype=np.float32), np.array(v1.co, dtype=np.float32), np.array(v2.co, dtype=np.float32)
        n0, n1, n2 = np.array(v0.normal, dtype=np.float32), np.array(v1.normal, dtype=np.float32), np.array(v2.normal, dtype=np.float32)

        # Always seed the 3 UV corners + centroid so sub-texel micro-islands never go unbaked
        for b0, b1, b2, sx, sy in (
            (1.0 / 3.0, 1.0 / 3.0, 1.0 / 3.0, (x0 + x1 + x2) / 3.0, (y0 + y1 + y2) / 3.0),
            (1.0, 0.0, 0.0, x0, y0),
            (0.0, 1.0, 0.0, x1, y1),
            (0.0, 0.0, 1.0, x2, y2),
        ):
            px_i = max(0, min(w - 1, int(round(sx))))
            py_i = max(0, min(h - 1, int(round(sy))))
            if not valid[py_i, px_i]:
                pos_buf[py_i, px_i] = b0 * p0 + b1 * p1 + b2 * p2
                norm_buf[py_i, px_i] = b0 * n0 + b1 * n1 + b2 * n2
                ao_buf[py_i, px_i] = b0 * vert_ao[v0.index] + b1 * vert_ao[v1.index] + b2 * vert_ao[v2.index]
                curv_buf[py_i, px_i] = b0 * vert_curv[v0.index] + b1 * vert_curv[v1.index] + b2 * vert_curv[v2.index]
                mat_buf[py_i, px_i] = f[mat_layer]
                valid[py_i, px_i] = True

        denom = (y1 - y2) * (x0 - x2) + (x2 - x1) * (y0 - y2)
        if abs(denom) < 1e-8:
            continue
        inv_d = 1.0 / denom

        gx = np.arange(ix0, ix1 + 1, dtype=np.float32)[None, :]
        gy = np.arange(iy0, iy1 + 1, dtype=np.float32)[:, None]
        w0 = ((y1 - y2) * (gx - x2) + (x2 - x1) * (gy - y2)) * inv_d
        w1 = ((y2 - y0) * (gx - x2) + (x0 - x2) * (gy - y2)) * inv_d
        w2 = 1.0 - w0 - w1

        inside = (w0 >= -0.06) & (w1 >= -0.06) & (w2 >= -0.06)
        if not np.any(inside):
            continue

        cw0 = np.clip(w0, 0.0, 1.0)
        cw1 = np.clip(w1, 0.0, 1.0)
        cw2 = np.clip(w2, 0.0, 1.0)
        csum = np.maximum(1e-6, cw0 + cw1 + cw2)
        cw0 /= csum
        cw1 /= csum
        cw2 /= csum

        sub_valid = valid[iy0 : iy1 + 1, ix0 : ix1 + 1]
        strict_inside = (w0 >= 0.0) & (w1 >= 0.0) & (w2 >= 0.0)
        write_mask = strict_inside | (inside & ~sub_valid)
        if not np.any(write_mask):
            continue

        p_interp = cw0[:, :, None] * p0 + cw1[:, :, None] * p1 + cw2[:, :, None] * p2
        n_interp = cw0[:, :, None] * n0 + cw1[:, :, None] * n1 + cw2[:, :, None] * n2
        ao_interp = cw0 * vert_ao[v0.index] + cw1 * vert_ao[v1.index] + cw2 * vert_ao[v2.index]
        cv_interp = cw0 * vert_curv[v0.index] + cw1 * vert_curv[v1.index] + cw2 * vert_curv[v2.index]

        pos_buf[iy0 : iy1 + 1, ix0 : ix1 + 1][write_mask] = p_interp[write_mask]
        norm_buf[iy0 : iy1 + 1, ix0 : ix1 + 1][write_mask] = n_interp[write_mask]
        ao_buf[iy0 : iy1 + 1, ix0 : ix1 + 1][write_mask] = ao_interp[write_mask]
        curv_buf[iy0 : iy1 + 1, ix0 : ix1 + 1][write_mask] = cv_interp[write_mask]
        mat_buf[iy0 : iy1 + 1, ix0 : ix1 + 1][write_mask] = f[mat_layer]
        sub_valid[write_mask] = True

    px, py, pz = pos_buf[:, :, 0], pos_buf[:, :, 1], pos_buf[:, :, 2]
    ny = norm_buf[:, :, 1]

    fbm_med = fbm3_np(px * 7.5, py * 7.5, pz * 7.5, octaves=4)
    fbm_fine = fbm3_np(px * 34.0, py * 34.0, pz * 34.0, octaves=3)
    # Sharp thin branching capillaries (power-sharpened ridged FBM, ZERO blurry camo spots!)
    capillaries = np.clip((ridged3_np(px * 13.0, py * 13.0, pz * 13.0, octaves=3) - 0.38) * 3.0, 0.0, 1.0) ** 1.8
    giger_ribs = 0.5 + 0.5 * np.sin(py * 64.0 + np.abs(px) * 22.0 + pz * 15.0 + fbm_med * 2.8)

    rgb = np.zeros((h, w, 3), dtype=np.float32)
    height = np.full((h, w), 0.5, dtype=np.float32)
    glow = np.zeros((h, w), dtype=np.uint32)

    # --- Unified H.R. Giger Biomechanical Body Shader (MAT_BODY) ---
    # Smooth 3D blend into the sleek cranial dome (zero jagged polygon edges!)
    if mature:
        dome_w = smoothstep_np(0.61 + 0.05 * fbm_med, 0.74, py) * smoothstep_np(-0.35, 0.15, ny + 0.35)
        # Biomechanical obsidian-chitin base + weathered bone-parchment on convex rib/muscle crests + oxblood deep membrane
        c_deep = np.array([0.032, 0.036, 0.040], dtype=np.float32)
        c_viscera = np.array([0.155, 0.026, 0.030], dtype=np.float32)
        c_chitin = np.array([0.145, 0.158, 0.152], dtype=np.float32)
        c_bone = np.array([0.44, 0.41, 0.34], dtype=np.float32)

        # Recessed abdominal / throat / joint crevices show subtle wet dark oxblood viscera
        visc_w = np.clip((0.55 - ao_buf) * 1.8 + 0.45 * capillaries * smoothstep_np(0.30, -0.25, curv_buf), 0.0, 0.85)
        base_body = c_deep[None, None, :] * (1.0 - visc_w[:, :, None]) + c_viscera[None, None, :] * visc_w[:, :, None]

        # Midtone biomechanical armour & ribbed musculature
        mid_w = np.clip(0.35 + 0.35 * giger_ribs + 0.25 * fbm_med, 0.0, 1.0) * smoothstep_np(0.15, 0.75, ao_buf)
        base_body = base_body * (1.0 - mid_w[:, :, None]) + c_chitin[None, None, :] * mid_w[:, :, None]

        # Convex bone-chitin ridges (ribs, sternum, spine, knuckles, cheekbones) catch pale Giger bone highlights!
        bone_w = np.clip(smoothstep_np(0.04, 0.52, curv_buf) * (0.65 + 0.35 * fbm_med) * smoothstep_np(0.25, 0.85, ao_buf), 0.0, 0.92)
        base_body = base_body * (1.0 - bone_w[:, :, None]) + c_bone[None, None, :] * bone_w[:, :, None]

        # Sleek smoked-translucent Big-Chap cranial carapace with ghostly pale inner human-alien skull near the front!
        skull_ghost = (
            smoothstep_np(0.05, 0.40, pz)
            * (0.55 + 0.45 * np.cos(px * 42.0))
            * (1.0 - 0.65 * smoothstep_np(0.04, 0.11, np.hypot(np.abs(px) - 0.058, py - 0.69)))
        )
        c_dome_dark = np.array([0.055, 0.068, 0.072], dtype=np.float32)
        c_dome_skull = np.array([0.42, 0.40, 0.34], dtype=np.float32)
        t_skull = np.clip(0.18 + 0.62 * skull_ghost + 0.22 * smoothstep_np(0.05, 0.45, curv_buf), 0.0, 0.92)
        dome_col = c_dome_dark[None, None, :] * (1.0 - t_skull[:, :, None]) + c_dome_skull[None, None, :] * t_skull[:, :, None]

        body_col = base_body * (1.0 - dome_w[:, :, None]) + dome_col * dome_w[:, :, None]
        body_h = (0.44 + 0.24 * giger_ribs + 0.18 * capillaries + 0.12 * fbm_fine) * (1.0 - 0.7 * dome_w) + (0.58 + 0.12 * skull_ghost) * (0.7 * dome_w)
    else:
        # A-08 Embryonic Chestburster Chimera: smooth translucent pale bone-flesh, dark crimson capillaries & plum-violet sinuses
        dome_w = smoothstep_np(0.24 + 0.04 * fbm_med, 0.37, py)
        sac_w = smoothstep_np(0.08, -0.06, py) * smoothstep_np(-0.34, -0.18, py) * smoothstep_np(-0.04, 0.08, pz)

        c_flesh_deep = np.array([0.13, 0.038, 0.068], dtype=np.float32)
        c_flesh_mid = np.array([0.36, 0.24, 0.26], dtype=np.float32)
        c_bone_pale = np.array([0.58, 0.51, 0.47], dtype=np.float32)
        c_vein = np.array([0.17, 0.018, 0.038], dtype=np.float32)

        t_mid = np.clip(0.38 + 0.35 * fbm_med + 0.22 * giger_ribs, 0.0, 1.0) * smoothstep_np(0.12, 0.72, ao_buf)
        base_body = c_flesh_deep[None, None, :] * (1.0 - t_mid[:, :, None]) + c_flesh_mid[None, None, :] * t_mid[:, :, None]

        # Emerging embryonic ribs, knuckles & brow ridges
        bone_w = np.clip(smoothstep_np(0.05, 0.50, curv_buf) * smoothstep_np(0.25, 0.85, ao_buf), 0.0, 0.88)
        base_body = base_body * (1.0 - bone_w[:, :, None]) + c_bone_pale[None, None, :] * bone_w[:, :, None]

        # Translucent embryonic dome with dark venous sinuses beneath pearlescent membrane
        c_dome_sinus = np.array([0.14, 0.055, 0.13], dtype=np.float32)
        c_dome_pearl = np.array([0.56, 0.49, 0.51], dtype=np.float32)
        t_pearl = np.clip(0.76 - 0.62 * capillaries + 0.16 * fbm_med, 0.12, 0.95)
        dome_col = c_dome_sinus[None, None, :] * (1.0 - t_pearl[:, :, None]) + c_dome_pearl[None, None, :] * t_pearl[:, :, None]

        body_col = base_body * (1.0 - dome_w[:, :, None]) + dome_col * dome_w[:, :, None]
        # Crisp branching subcutaneous blood capillaries across embryonic abdomen & limbs
        vein_strength = capillaries * (0.45 + 0.45 * sac_w) * (1.0 - 0.4 * bone_w)
        body_col = body_col * (1.0 - vein_strength[:, :, None]) + c_vein[None, None, :] * vein_strength[:, :, None]
        body_h = 0.46 + 0.20 * giger_ribs + 0.22 * vein_strength + 0.10 * fbm_fine

    m = mat_buf == MAT_BODY
    rgb[m] = body_col[m]
    height[m] = body_h[m]

    # 1. Exoskeletal Spines, Vertebral Tail & Cranial Crests (matched dark chitin -> weathered bone ridges!)
    m = mat_buf == MAT_EXO_CHITIN
    exo_lo = np.array([0.07, 0.078, 0.076] if mature else [0.18, 0.12, 0.14], dtype=np.float32)
    exo_hi = np.array([0.48, 0.45, 0.37] if mature else [0.58, 0.52, 0.47], dtype=np.float32)
    t_exo = np.clip(0.28 + 0.32 * fbm_med + 0.52 * smoothstep_np(-0.05, 0.55, curv_buf), 0.0, 1.0)
    rgb[m] = (exo_lo[None, None, :] * (1.0 - t_exo[:, :, None]) + exo_hi[None, None, :] * t_exo[:, :, None])[m]
    height[m] = (0.48 + 0.30 * t_exo + 0.12 * fbm_fine)[m]

    # 2. Corrugated Giger Biomechanical Conduits & Dorsal Chimneys (dark wet gunmetal-slate)
    m = mat_buf == MAT_CONDUIT
    rings = 0.5 + 0.5 * np.sin((px * 18.0 + py * 46.0 + pz * 28.0) * 2.4)
    cond_lo = np.array([0.038, 0.045, 0.050], dtype=np.float32)
    cond_hi = np.array([0.26, 0.29, 0.30], dtype=np.float32)
    t_cond = np.clip(0.22 + 0.48 * rings + 0.35 * smoothstep_np(0.0, 0.5, curv_buf), 0.0, 1.0)
    rgb[m] = (cond_lo[None, None, :] * (1.0 - t_cond[:, :, None]) + cond_hi[None, None, :] * t_cond[:, :, None])[m]
    height[m] = (0.32 + 0.50 * rings + 0.08 * fbm_fine)[m]

    # 3. Chrome-Ivory Fangs, Inner Jaw Teeth, Talon Tips & Tail Spear-Blade
    m = mat_buf == MAT_CHROME_TIP
    tip_lo = np.array([0.18, 0.18, 0.17], dtype=np.float32)
    tip_hi = np.array([0.74, 0.74, 0.70], dtype=np.float32)
    t_tip = np.clip(0.45 + 0.25 * fbm_fine + 0.38 * smoothstep_np(0.0, 0.55, curv_buf), 0.0, 1.0)
    rgb[m] = (tip_lo[None, None, :] * (1.0 - t_tip[:, :, None]) + tip_hi[None, None, :] * t_tip[:, :, None])[m]
    height[m] = (0.60 + 0.24 * fbm_fine)[m]

    # 4. Dark Arterial / Placental Umbilical Bio-Cable
    m = mat_buf == MAT_UMBILICAL
    umb_lo = np.array([0.085, 0.018, 0.024], dtype=np.float32)
    umb_hi = np.array([0.30, 0.068, 0.082], dtype=np.float32)
    t_umb = np.clip(0.28 + 0.48 * capillaries + 0.28 * smoothstep_np(0.0, 0.5, curv_buf), 0.0, 1.0)
    rgb[m] = (umb_lo[None, None, :] * (1.0 - t_umb[:, :, None]) + umb_hi[None, None, :] * t_umb[:, :, None])[m]
    height[m] = (0.42 + 0.38 * capillaries + 0.10 * fbm_fine)[m]

    # Physical multi-ray Ambient Occlusion & cavity self-shadowing
    cavity_shade = np.clip(0.26 + 0.74 * ao_buf, 0.14, 1.0) * np.clip(1.0 + 0.18 * curv_buf, 0.76, 1.15)
    rgb *= cavity_shade[:, :, None]

    # 5. Bioluminescent Neural / Optic Sensor Slits (fullbright bit 31 = 1)
    m = mat_buf == MAT_BIO_GLOW
    rgb[m] = np.array([0.95, 0.11, 0.07] if mature else [0.96, 0.38, 0.14], dtype=np.float32)
    height[m] = 0.82
    glow[m] = np.uint32(1)

    # Seam gutter dilation across all remaining empty texels so 4x4 B-spline taps in hit.glsl are 100% seam-free
    for _ in range(16):
        empty = ~valid
        if not np.any(empty):
            break
        acc_rgb = np.zeros_like(rgb)
        acc_h = np.zeros_like(height)
        acc_cnt = np.zeros((h, w), dtype=np.float32)
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                if dx == 0 and dy == 0:
                    continue
                s_valid = np.roll(np.roll(valid, dy, axis=0), dx, axis=1)
                s_rgb = np.roll(np.roll(rgb, dy, axis=0), dx, axis=1)
                s_h = np.roll(np.roll(height, dy, axis=0), dx, axis=1)
                mask = empty & s_valid
                acc_rgb[mask] += s_rgb[mask]
                acc_h[mask] += s_h[mask]
                acc_cnt[mask] += 1.0
        fill = empty & (acc_cnt > 0.0)
        rgb[fill] = acc_rgb[fill] / acc_cnt[fill, None]
        height[fill] = acc_h[fill] / acc_cnt[fill]
        valid[fill] = True

    if not np.all(valid):
        rgb[~valid] = np.array([0.08, 0.08, 0.08], dtype=np.float32)
        height[~valid] = 0.5

    srgb = np.clip(np.power(np.clip(rgb, 0.0, 1.0), 1.0 / 2.2) * 255.0 + 0.5, 0.0, 255.0).astype(np.uint32)
    h7 = np.clip(height * 127.0 + 0.5, 0.0, 127.0).astype(np.uint32)
    packed = srgb[:, :, 0] | (srgb[:, :, 1] << np.uint32(8)) | (srgb[:, :, 2] << np.uint32(16)) | (h7 << np.uint32(24)) | (glow << np.uint32(31))
    return packed.ravel()


# ---------------------------------------------------------------------------
# Export `.smdl` (`SMD1`) binary file
# ---------------------------------------------------------------------------
def export_smdl(obj: bpy.types.Object, out_path: pathlib.Path, tex_size: int, mature: bool) -> tuple[bytes, int, int]:
    unwrap_mesh(obj)

    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bmesh.ops.triangulate(bm, faces=bm.faces[:])
    bm.verts.ensure_lookup_table()
    bm.faces.ensure_lookup_table()
    bm.normal_update()

    mat_layer = bm.faces.layers.int.get("mat_id")
    uv_layer = bm.loops.layers.uv.active
    if mat_layer is None or uv_layer is None:
        raise RuntimeError("Missing mat_id or active UV layer")

    vert_ao, vert_curv = compute_vertex_ao_and_curvature(bm)
    texels = bake_biomech_skin(bm, mat_layer, uv_layer, vert_ao, vert_curv, tex_size=tex_size, mature=mature)

    vert_map: dict[tuple[int, int, int], int] = {}
    positions: list[tuple[float, float, float]] = []
    normals: list[tuple[float, float, float]] = []
    uvs: list[tuple[int, int]] = []
    indices: list[int] = []

    for f in bm.faces:
        tri: list[int] = []
        p_co = [l.vert.co.copy() for l in f.loops]
        p_no = [l.vert.normal.copy() for l in f.loops]
        for l in f.loops:
            uv = l[uv_layer].uv
            qu = max(0, min(65535, int(round(uv.x * 65535.0))))
            qv = max(0, min(65535, int(round(uv.y * 65535.0))))
            key = (l.vert.index, qu, qv)
            idx = vert_map.get(key)
            if idx is None:
                idx = len(positions)
                vert_map[key] = idx
                co = l.vert.co
                no = l.vert.normal if l.vert.normal.length_squared >= 1e-10 else f.normal
                no = no.normalized()
                positions.append((float(co.x), float(co.y), float(co.z)))
                normals.append((float(no.x), float(no.y), float(no.z)))
                uvs.append((qu, qv))
            tri.append(idx)

        geom = (p_co[1] - p_co[0]).cross(p_co[2] - p_co[0])
        avg_n = p_no[0] + p_no[1] + p_no[2]
        if geom.dot(avg_n) < 0.0:
            tri[1], tri[2] = tri[2], tri[1]
        indices.extend(tri)

    bm.free()

    pos_arr = np.array(positions, dtype=np.float32)
    min_pt = pos_arr.min(axis=0)
    max_pt = pos_arr.max(axis=0)
    ext_pt = np.maximum(max_pt - min_pt, 1e-6)

    q_pos = np.clip(np.round((pos_arr - min_pt[None, :]) / ext_pt[None, :] * 65535.0), 0.0, 65535.0).astype(np.uint16)
    q_uv = np.array(uvs, dtype=np.uint16)
    norm_arr = np.array(normals, dtype=np.float32)
    norm_arr /= np.maximum(np.linalg.norm(norm_arr, axis=1, keepdims=True), 1e-8)
    q_norm = np.clip(np.round(norm_arr * 32767.0), -32767.0, 32767.0).astype(np.int16)

    v_count = len(positions)
    i_count = len(indices)

    vert_dtype = np.dtype([
        ("px", "<u2"), ("py", "<u2"), ("pz", "<u2"),
        ("u", "<u2"), ("v", "<u2"),
        ("nx", "<i2"), ("ny", "<i2"), ("nz", "<i2"),
    ])
    packed_verts = np.empty(v_count, dtype=vert_dtype)
    packed_verts["px"] = q_pos[:, 0]
    packed_verts["py"] = q_pos[:, 1]
    packed_verts["pz"] = q_pos[:, 2]
    packed_verts["u"] = q_uv[:, 0]
    packed_verts["v"] = q_uv[:, 1]
    packed_verts["nx"] = q_norm[:, 0]
    packed_verts["ny"] = q_norm[:, 1]
    packed_verts["nz"] = q_norm[:, 2]

    idx_arr = np.array(indices, dtype="<u2" if v_count <= 65535 else "<u4")
    tex_arr = texels.astype("<u4")

    raw_payload = packed_verts.tobytes() + idx_arr.tobytes() + tex_arr.tobytes()
    compressed = lz4_compress_block(raw_payload)
    use_compressed = len(compressed) < len(raw_payload)
    body = compressed if use_compressed else raw_payload
    comp_size = len(compressed) if use_compressed else 0

    header = struct.pack(
        "<4sIIIIffffffI",
        b"SMD1",
        v_count,
        i_count,
        tex_size,
        tex_size,
        float(min_pt[0]),
        float(min_pt[1]),
        float(min_pt[2]),
        float(ext_pt[0]),
        float(ext_pt[1]),
        float(ext_pt[2]),
        comp_size,
    )
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_bytes(header + body)
    print(
        f"Wrote {out_path.name}: {v_count} verts, {i_count // 3} tris, {tex_size}x{tex_size} skin, "
        f"{len(raw_payload) // 1024} KB -> {out_path.stat().st_size // 1024} KB "
        f"(bounds X[{min_pt[0]:.2f},{max_pt[0]:.2f}] Y[{min_pt[1]:.2f},{max_pt[1]:.2f}] Z[{min_pt[2]:.2f},{max_pt[2]:.2f}])"
    )
    return tex_arr.tobytes(), tex_size, v_count


# ---------------------------------------------------------------------------
# Multi-angle Cycles turnaround contact-sheet renderer (full body framing)
# ---------------------------------------------------------------------------
def render_preview(obj: bpy.types.Object, tex_bytes: bytes, tex_size: int, mature: bool, out_png: pathlib.Path) -> None:
    tex_u32 = np.frombuffer(tex_bytes, dtype="<u4").reshape((tex_size, tex_size))
    r = ((tex_u32 & 0xFF).astype(np.float32)) / 255.0
    g = (((tex_u32 >> 8) & 0xFF).astype(np.float32)) / 255.0
    b = (((tex_u32 >> 16) & 0xFF).astype(np.float32)) / 255.0
    h_map = (((tex_u32 >> 24) & 0x7F).astype(np.float32)) / 127.0
    rgba = np.stack([r, g, b, np.ones_like(r)], axis=-1)
    h_rgba = np.stack([h_map, h_map, h_map, np.ones_like(h_map)], axis=-1)

    img = bpy.data.images.new("BakedSkin", width=tex_size, height=tex_size, alpha=False)
    img.pixels.foreach_set(rgba.ravel())
    h_img = bpy.data.images.new("BakedHeight", width=tex_size, height=tex_size, alpha=False)
    h_img.colorspace_settings.name = "Non-Color"
    h_img.pixels.foreach_set(h_rgba.ravel())

    mat = bpy.data.materials.new("PreviewMat")
    nt = mat.node_tree
    nt.nodes.clear()
    out_node = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    bsdf.inputs["Roughness"].default_value = 0.24
    bsdf.inputs["Coat Weight"].default_value = 0.45  # wet bio-gel sheen
    bsdf.inputs["Coat Roughness"].default_value = 0.12

    tex_node = nt.nodes.new("ShaderNodeTexImage")
    tex_node.image = img
    h_node = nt.nodes.new("ShaderNodeTexImage")
    h_node.image = h_img
    bump_node = nt.nodes.new("ShaderNodeBump")
    bump_node.inputs["Strength"].default_value = 0.35
    bump_node.inputs["Distance"].default_value = 0.015

    nt.links.new(tex_node.outputs["Color"], bsdf.inputs["Base Color"])
    nt.links.new(h_node.outputs["Color"], bump_node.inputs["Height"])
    nt.links.new(bump_node.outputs["Normal"], bsdf.inputs["Normal"])
    nt.links.new(bsdf.outputs["BSDF"], out_node.inputs["Surface"])
    obj.data.materials.clear()
    obj.data.materials.append(mat)

    rot_x90 = Matrix.Rotation(math.radians(90.0), 4, "X")
    copies = [obj]
    offsets = [-1.55, 0.0, 1.55] if mature else [-1.25, 0.0, 1.25]
    yaws = [0.0, -38.0, -84.0]
    for _ in range(1, 3):
        dup = obj.copy()
        dup.data = obj.data
        bpy.context.collection.objects.link(dup)
        copies.append(dup)
    for k, c_obj in enumerate(copies):
        c_obj.matrix_world = (
            Matrix.Translation((offsets[k], 0.0, 0.0))
            @ Matrix.Rotation(math.radians(yaws[k]), 4, "Z")
            @ rot_x90
        )

    def add_light(name: str, loc: tuple[float, float, float], color: tuple[float, float, float], energy: float, size: float) -> None:
        ld = bpy.data.lights.new(name, type="AREA")
        ld.color = color
        ld.energy = energy
        ld.size = size
        lo = bpy.data.objects.new(name, ld)
        bpy.context.collection.objects.link(lo)
        lo.location = loc
        lo.rotation_euler = (Vector((0.0, 0.0, -0.1)) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()

    if mature:
        add_light("PodTop", (0.0, -2.0, 2.3), (0.35, 1.0, 0.86), 340.0, 2.4)
        add_light("PodBottomRim", (0.0, 1.8, -1.9), (0.12, 1.0, 0.82), 300.0, 2.2)
    else:
        add_light("PodTop", (0.0, -2.0, 2.1), (0.68, 0.42, 1.0), 320.0, 2.4)
        add_light("PodBottomRim", (0.0, 1.8, -1.8), (0.55, 0.22, 1.0), 280.0, 2.2)
    add_light("GalleryFill", (-1.8, -3.8, 0.7), (1.0, 0.96, 0.90), 360.0, 3.2)

    world = bpy.data.worlds.new("DarkLab")
    bg = world.node_tree.nodes.get("Background")
    if bg:
        bg.inputs[0].default_value = (0.012, 0.022, 0.026, 1.0) if mature else (0.018, 0.012, 0.028, 1.0)
        bg.inputs[1].default_value = 1.0
    bpy.context.scene.world = world

    cam_data = bpy.data.cameras.new("Cam")
    cam_data.lens = 50.0
    cam_obj = bpy.data.objects.new("Cam", cam_data)
    bpy.context.collection.objects.link(cam_obj)
    z_center = -0.10 if mature else -0.12
    cam_obj.location = (0.0, -5.85 if mature else -4.95, z_center)
    cam_obj.rotation_euler = (Vector((0.0, 0.0, z_center)) - cam_obj.location).to_track_quat("-Z", "Y").to_euler()
    bpy.context.scene.camera = cam_obj

    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 32
    scene.cycles.use_denoising = False
    scene.render.resolution_x = 1500
    scene.render.resolution_y = 1000
    scene.render.filepath = str(out_png)
    out_png.parent.mkdir(parents=True, exist_ok=True)
    bpy.ops.render.render(write_still=True)


def main() -> None:
    argv = sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else []
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=pathlib.Path, required=True, help="Target models directory (assets/models)")
    parser.add_argument("--preview", type=pathlib.Path, default=None, help="Optional directory for PNG turnaround renders")
    parser.add_argument("--tex-size", type=int, default=512)
    args = parser.parse_args(argv)

    a07 = build_specimen_a07()
    tex07, ts07, _ = export_smdl(a07, args.output / "specimen_a07.smdl", tex_size=args.tex_size, mature=True)
    if args.preview:
        render_preview(a07, tex07, ts07, mature=True, out_png=args.preview / "preview_a07.png")

    a08 = build_specimen_a08()
    tex08, ts08, _ = export_smdl(a08, args.output / "specimen_a08.smdl", tex_size=args.tex_size, mature=False)
    if args.preview:
        render_preview(a08, tex08, ts08, mature=False, out_png=args.preview / "preview_a08.png")


if __name__ == "__main__":
    main()
