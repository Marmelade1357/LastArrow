"""
Bereitet den Kobold aus reduced_color.3mf (Bambu Studio, 192k Dreiecke, Farben pro Dreieck) für Unreal vor.

Das Modell steht in T-Pose (Z oben, Blick nach -Y). Hier wird es
  1. in Unreal-Achsen gedreht (Blick +X, Z oben, Füße bei 0, 165 Einheiten hoch),
  2. nach Regionen in Teile zerlegt: Rumpf (mit Rock), Kopf (mit Ohren), Arm links, Bein links,
  3. an den Schnittkanten mit Deckeln geschlossen,
  4. die Teile um ihr Gelenk zentriert (Arm hängt schräg nach unten statt T-Pose),
  5. als Binärdatei (kobold_parts.bin) und kobold_meta.json geschrieben, die der Editor-Befehl DDBuildKobold liest.

Aufruf:  python -I prepare_kobold.py
"""
import json
import math
import re
import struct
import zipfile

HERE = __file__.rsplit('\\', 1)[0].rsplit('/', 1)[0] if ('\\' in __file__ or '/' in __file__) else '.'
SRC = HERE + '/reduced_color.3mf'
TARGET_HEIGHT = 165.0
ARM_HANG_DEGREES = -70.0     # Drehung um die Vorwärtsachse: Arm zeigt schräg nach unten (linker Arm)

SLOT = {'4': 0, '4C': 0, '5C': 0, '7C': 0,      # Haut (wird getönt)
        '8': 1,                                    # Rock (rotbraun)
        '0C': 2, '8C': 2,                          # Schwarz: Arme, Beine, Pupillen
        '1C': 3,                                   # Weiß: Augen, Zähne
        '3C': 4,                                   # Zunge
        '2C': 5, '6C': 5}                          # Braun: Gürtel

z = zipfile.ZipFile(SRC)
text = z.read('3D/Objects/object_1.model').decode()
V = [tuple(map(float, m)) for m in re.findall(r'<vertex x="([^"]+)" y="([^"]+)" z="([^"]+)"', text)]
T = [(int(a), int(b), int(c), SLOT.get(p or '4', 0)) for a, b, c, p in re.findall(r'<triangle v1="(\d+)" v2="(\d+)" v3="(\d+)"(?: paint_color="([^"]*)")?', text)]

ZMIN = min(v[2] for v in V)
ZMAX = max(v[2] for v in V)
SCALE = TARGET_HEIGHT / (ZMAX - ZMIN)


def f(zm):
    return (zm - ZMIN) / (ZMAX - ZMIN)


def to_ue(v):
    # Modell: Blick -Y, X seitlich. Unreal: Blick +X, Y seitlich (Drehung um 90 Grad um Z, bleibt rechtshändig).
    return (-v[1] * SCALE, v[0] * SCALE, (v[2] - ZMIN) * SCALE)


def centroid(t):
    a, b, c, _ = t
    return tuple((V[a][i] + V[b][i] + V[c][i]) / 3.0 for i in range(3))


NECK_F = 0.61
HIP_F = 0.30
ARM_LO, ARM_HI = 0.52, 0.595
ARM_MIN_X = 13.0

parts = {'Torso': [], 'Head': [], 'Arm': [], 'Leg': []}
for t in T:
    c = centroid(t)
    fz = f(c[2])
    if fz < HIP_F and t[3] != 1:
        if c[0] > 0:
            parts['Leg'].append(t)          # linkes Bein (x > 0); das rechte wird gespiegelt benutzt
        continue                             # rechtes Bein wird verworfen
    if fz >= NECK_F:
        parts['Head'].append(t)
    elif ARM_LO <= fz < ARM_HI and abs(c[0]) > ARM_MIN_X:
        if c[0] > 0:
            parts['Arm'].append(t)
        # rechter Arm wird verworfen (gespiegelt benutzt)
    else:
        parts['Torso'].append(t)

# der Rumpf behält beide Schultern bis zum Armansatz, die Arme beginnen bei |x| > 13

def caps(tris):
    """Schließt offene Ränder mit einem Dreiecksfächer zum Mittelpunkt (Haut). Gibt neue Dreiecke und Eckpunkte zurück."""
    edges = {}
    edge_slot = {}
    for a, b, c, s in tris:
        for p, q in ((a, b), (b, c), (c, a)):
            edges[(p, q)] = edges.get((p, q), 0) + 1
            edge_slot[(p, q)] = s
    boundary = [(p, q) for (p, q) in edges if (q, p) not in edges]
    # Schleifen bilden
    nxt = {}
    for p, q in boundary:
        nxt.setdefault(p, []).append(q)
    used = set()
    loops = []
    for start in list(nxt):
        if start in used:
            continue
        loop = [start]
        used.add(start)
        cur = nxt[start][0]
        guard = 0
        while cur != start and guard < 200000:
            loop.append(cur)
            used.add(cur)
            cur = nxt.get(cur, [start])[0]
            guard += 1
        if len(loop) >= 3:
            loops.append(loop)
    extra_v = []
    extra_t = []
    base = len(V)
    for loop in loops:
        cx = sum(V[i][0] for i in loop) / len(loop)
        cy = sum(V[i][1] for i in loop) / len(loop)
        cz = sum(V[i][2] for i in loop) / len(loop)
        idx = base + len(extra_v)
        extra_v.append((cx, cy, cz))
        for k in range(len(loop)):
            a, b = loop[k], loop[(k + 1) % len(loop)]
            slot_votes = [edge_slot.get((a, b), 0)]
            extra_t.append((b, a, idx, slot_votes[0]))      # umgekehrte Kantenrichtung = nach außen, Farbe der Nachbarfläche
    return extra_t, extra_v, len(loops)

all_v = list(V)
V_ORIG = list(V)
meta = {}
for name, tris in parts.items():
    extra_t, extra_v, n = caps(tris)
    all_v.extend(extra_v)
    V.extend(extra_v)
    parts[name] = tris + extra_t
    print(name, len(tris), 'Deckel', n)

# ---- Gelenke (im Unreal-Körperraum, Füße bei 0) ----
def mean(points):
    return tuple(sum(p[i] for p in points) / len(points) for i in range(3))

neck_pts = [V[i] for t in parts['Torso'] for i in t[:3] if abs(f(V[i][2]) - NECK_F) < 0.012 and abs(V[i][0]) < 10]
head_joint_m = mean(neck_pts)
head_joint_m = (head_joint_m[0], head_joint_m[1], ZMIN + NECK_F * (ZMAX - ZMIN))

arm_vs = [V[i] for t in parts['Arm'] for i in t[:3]]
xmin = min(v[0] for v in arm_vs)
arm_joint_m = mean([v for v in arm_vs if v[0] < xmin + 1.2])
arm_joint_m = (xmin, arm_joint_m[1], arm_joint_m[2])

leg_vs = [V[i] for t in parts['Leg'] for i in t[:3]]
zmax_leg = max(v[2] for v in leg_vs)
leg_top = mean([v for v in leg_vs if v[2] > zmax_leg - 1.5])
leg_joint_m = (leg_top[0], leg_top[1], zmax_leg)

skull = [V[i] for t in parts['Head'] for i in t[:3] if abs(V[i][0]) < 10]
sk_zmin = min(v[2] for v in skull)
sk_zmax = max(v[2] for v in skull)
head_center_m = (0.0, sum(v[1] for v in skull) / len(skull), (sk_zmin + sk_zmax) / 2.0)
head_radius = (sk_zmax - sk_zmin) / 2.0 * SCALE

J_head = to_ue(head_joint_m)
J_arm = to_ue(arm_joint_m)
J_leg = to_ue(leg_joint_m)
head_center = to_ue(head_center_m)

meta = {
    'height': TARGET_HEIGHT,
    'scale': SCALE,
    'joint_head': J_head,
    'joint_arm_left': J_arm,
    'joint_leg_left': J_leg,
    'head_center': head_center,
    'head_radius': head_radius,
    'arm_hang_degrees': ARM_HANG_DEGREES,
}
print(json.dumps(meta, indent=1))


def rot_x(p, degrees):
    r = math.radians(degrees)
    c, s = math.cos(r), math.sin(r)
    return (p[0], p[1] * c - p[2] * s, p[1] * s + p[2] * c)


def build_part(name, tris, origin):
    remap = {}
    verts = []
    out_t = []
    slots = []
    for a, b, c, s in tris:
        idx = []
        for vid in (a, b, c):
            if vid not in remap:
                remap[vid] = len(verts)
                p = to_ue(V[vid])
                p = (p[0] - origin[0], p[1] - origin[1], p[2] - origin[2])
                if name == 'Arm':
                    p = rot_x(p, ARM_HANG_DEGREES)
                verts.append(p)
            idx.append(remap[vid])
        # Unreal ist linkshändig: die Dreiecksreihenfolge der (rechtshändigen) Vorlage wird umgedreht, sonst sieht man ins Innere
        out_t.append((idx[0], idx[2], idx[1]))
        slots.append(s)
    return verts, out_t, slots


order = [('Torso', (0.0, 0.0, 0.0)), ('Head', J_head), ('Arm', J_arm), ('Leg', J_leg)]
blob = bytearray(b'KOB1' + struct.pack('<I', len(order)))
for name, origin in order:
    verts, tris, slots = build_part(name, parts[name], origin)
    blob += name.encode('ascii').ljust(16, b'\0')
    blob += struct.pack('<II', len(verts), len(tris))
    for v in verts:
        blob += struct.pack('<fff', *v)
    for t in tris:
        blob += struct.pack('<III', *t)
    blob += bytes(slots)
    print(name, 'Ecken', len(verts), 'Dreiecke', len(tris))

open(HERE + '/kobold_parts.bin', 'wb').write(bytes(blob))
open(HERE + '/kobold_meta.json', 'w', encoding='utf-8').write(json.dumps(meta, indent=1))
print('geschrieben:', len(blob), 'Byte')


# ---- Gesamtes Mesh in einem Stück für das Rig (Vereinfachung in Unreal, Skinning in make_rig.py) ----
def write_full():
    remap = {}
    verts = []
    tris = []
    slots = []
    for a, b, c, s in T:
        if a >= len(V_ORIG) or b >= len(V_ORIG) or c >= len(V_ORIG):
            continue
        idx = []
        for vid in (a, b, c):
            if vid not in remap:
                remap[vid] = len(verts)
                verts.append(to_ue(V_ORIG[vid]))
            idx.append(remap[vid])
        tris.append((idx[0], idx[2], idx[1]))     # Unreal-Reihenfolge wie bei den Teilen
        slots.append(s)
    blob = bytearray(b'KOB1' + struct.pack('<I', 1))
    blob += b'Full'.ljust(16, bytes([0])) + struct.pack('<II', len(verts), len(tris))
    for v in verts:
        blob += struct.pack('<fff', *v)
    for t in tris:
        blob += struct.pack('<III', *t)
    blob += bytes(slots)
    open(HERE + '/kobold_full.bin', 'wb').write(bytes(blob))
    print('kobold_full.bin:', len(verts), 'Ecken', len(tris), 'Dreiecke')

write_full()
