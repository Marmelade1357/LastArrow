"""
Baut aus dem vereinfachten Kobold (kobold_simple.bin) ein Skelett mit Skin-Gewichten und schreibt kobold.glb für den
Import als Skeletal Mesh (Editor-Befehl DDImportKoboldRig). Dazu: eine Keule in der rechten Hand.

Koordinaten intern wie in Unreal (X vorwärts, Y links, Z oben, Füße bei 0, Einheiten cm). Für glTF (Y oben, Meter) gilt
gltf = (ue.x, ue.z, ue.y) * 0.01 (so wie Unreals glTF-Import zurückrechnet, in Versuchen bestätigt).

Aufruf:  python -I make_rig.py
"""
import json
import math
import os
import struct

HERE = os.path.dirname(os.path.abspath(__file__))
SCALE = 0.01


def smooth(e0, e1, x):
    t = max(0.0, min(1.0, (x - e0) / (e1 - e0)))
    return t * t * (3.0 - 2.0 * t)


# ------------------------------------------------------------------ Mesh lesen
blob = open(os.path.join(HERE, 'kobold_simple.bin'), 'rb').read()
cur = 8 + 16
nv, nt = struct.unpack_from('<II', blob, cur)
cur += 8
verts = [list(struct.unpack_from('<fff', blob, cur + 12 * i)) for i in range(nv)]
cur += 12 * nv
tris = [list(struct.unpack_from('<III', blob, cur + 12 * i)) for i in range(nt)]
cur += 12 * nt
slots = list(blob[cur:cur + nt])
# kobold_simple.bin hat Unreal-Reihenfolge (für den statischen Import umgedreht): zurück auf "Normale nach außen"
tris = [[a, c, b] for a, b, c in tris]
print('Eingang:', nv, 'Ecken', nt, 'Dreiecke')

full = open(os.path.join(HERE, 'kobold_full.bin'), 'rb').read()
fcur = 8 + 16
fnv, fnt = struct.unpack_from('<II', full, fcur)
fcur += 8
fverts = [struct.unpack_from('<fff', full, fcur + 12 * i) for i in range(fnv)]
fcur += 12 * fnv
ftris = [struct.unpack_from('<III', full, fcur + 12 * i) for i in range(fnt)]
fcur += 12 * fnt
fslots = list(full[fcur:fcur + fnt])
CELL = 1.5
grid = {}
for (a_, b_, c_), sl in zip(ftris, fslots):
    A_, B_, C_ = fverts[a_], fverts[b_], fverts[c_]
    cx, cy, cz = [(A_[k] + B_[k] + C_[k]) / 3.0 for k in range(3)]
    grid.setdefault((int(cx // CELL), int(cy // CELL), int(cz // CELL)), []).append((cx, cy, cz, sl))
changed = 0
for k, (a_, b_, c_) in enumerate(tris):
    A_, B_, C_ = verts[a_], verts[b_], verts[c_]
    cx, cy, cz = [(A_[m] + B_[m] + C_[m]) / 3.0 for m in range(3)]
    key = (int(cx // CELL), int(cy // CELL), int(cz // CELL))
    best = None
    for radius in (1, 2, 3, 4):
        for dx in range(-radius, radius + 1):
            for dy in range(-radius, radius + 1):
                for dz in range(-radius, radius + 1):
                    for ox, oy, oz, sl in grid.get((key[0] + dx, key[1] + dy, key[2] + dz), ()):
                        dd = (ox - cx) ** 2 + (oy - cy) ** 2 + (oz - cz) ** 2
                        if best is None or dd < best[0]:
                            best = (dd, sl)
        if best is not None:
            break
    if best is not None and best[1] != slots[k]:
        slots[k] = best[1]
        changed += 1
print('Farb-Slots aus dem Original neu zugeordnet:', changed, 'von', len(tris))


meta = json.load(open(os.path.join(HERE, 'kobold_meta.json')))


def mean(points):
    n = len(points)
    return [sum(p[i] for p in points) / n for i in range(3)]


# ------------------------------------------------------------------ Skelett aus den Messdaten
def slice_mean(cond):
    pts = [v for v in verts if cond(v)]
    return mean(pts) if pts else None

# Beine: linkes Bein = y > 0, nur Haut/Schwarz (Rock ausgenommen) unter der Hüfte
slot_of = {}
for t, s in zip(tris, slots):
    for vid in t:
        slot_of.setdefault(vid, s)
leg_pts = [(i, v) for i, v in enumerate(verts) if slot_of.get(i) != 1 and v[2] < 46 and v[1] > 3]
def around_leg(target):
    for extra in range(0, 20):
        sel = [v for i, v in leg_pts if abs(v[2] - target) <= 3.0 + extra]
        if sel:
            return mean(sel)
    raise RuntimeError('keine Beinpunkte')


knee = around_leg(27.0)
ankle = around_leg(6.5)
hip = meta['joint_leg_left']
arm_pts = [v for i, v in enumerate(verts) if v[1] > 20 and 80 <= v[2] <= 100 and slot_of.get(i) != 1 and v[0] < 10]
def around(points, axis, target, width=3.0):
    # Mittelwert der Punkte nahe der Zielposition; das Fenster wächst, bis Punkte da sind
    for extra in range(0, 30):
        sel = [p for p in points if abs(p[axis] - target) <= width + extra]
        if sel:
            return mean(sel)
    raise RuntimeError('keine Punkte nahe %s' % target)


elbow = around(arm_pts, 1, 43.0)
wrist = around(arm_pts, 1, 60.0)
shoulder = meta['joint_arm_left']
head_joint = meta['joint_head']
print('Knie', knee, 'Knöchel', ankle, 'Ellbogen', elbow, 'Handgelenk', wrist)

CX = -5.0     # Körperachse (aus den Messwerten des Rumpfs)
BONES = []    # (Name, Elternname, Position)

def add(name, parent, pos):
    BONES.append((name, parent, tuple(pos)))

add('root', None, (0.0, 0.0, 0.0))
add('pelvis', 'root', (CX, 0.0, 52.0))
add('spine', 'pelvis', (CX, 0.0, 68.0))
add('chest', 'spine', (CX, 0.0, 86.0))
add('neck', 'chest', (head_joint[0] - 0.5, head_joint[1], head_joint[2] - 3.0))
add('head', 'neck', head_joint)
for side, S in (('L', 1.0), ('R', -1.0)):
    add('ear_' + side, 'head', (head_joint[0] - 1.0, S * 34.0, head_joint[2] + 36.0))
    add('clav_' + side, 'chest', (CX, S * 8.0, shoulder[2]))
    add('upperarm_' + side, 'clav_' + side, (shoulder[0], S * shoulder[1], shoulder[2]))
    add('lowerarm_' + side, 'upperarm_' + side, (elbow[0], S * elbow[1], elbow[2]))
    add('hand_' + side, 'lowerarm_' + side, (wrist[0], S * wrist[1], wrist[2]))
    add('thigh_' + side, 'pelvis', (hip[0], S * hip[1], hip[2]))
    add('calf_' + side, 'thigh_' + side, (knee[0], S * knee[1], knee[2]))
    add('foot_' + side, 'calf_' + side, (ankle[0], S * ankle[1], ankle[2]))
add('skirt_F', 'pelvis', (CX + 12.0, 0.0, 50.0))
add('skirt_B', 'pelvis', (CX - 14.0, 0.0, 50.0))
add('skirt_L', 'pelvis', (CX, 16.0, 50.0))
add('skirt_R', 'pelvis', (CX, -16.0, 50.0))
INDEX = {b[0]: i for i, b in enumerate(BONES)}
print(len(BONES), 'Knochen')

# ------------------------------------------------------------------ Keule in der rechten Hand
club_verts = []
club_tris = []
club_slots = []
HAND_R = BONES[INDEX['hand_R']][2]
# Faust: Mittelpunkt der Handkugel (Hautpunkte jenseits des Handgelenks der linken Seite, gespiegelt)
_fist = [v for i, v in enumerate(verts) if slot_of.get(i, 0) == 0 and v[1] > wrist[1] + 2.0 and abs(v[2] - wrist[2]) < 12 and abs(v[0] - wrist[0]) < 14]
FIST = mean(_fist)
print('Faustmitte (links):', FIST)
FIST_R = [FIST[0], -FIST[1], FIST[2]]


def add_cylinder(x0, x1, cy, cz, radius, sides, slot):
    base = len(verts) + len(club_verts)
    for k in range(sides):
        a = 2 * math.pi * k / sides
        for x in (x0, x1):
            club_verts.append([x, cy + radius * math.cos(a), cz + radius * math.sin(a)])
    for k in range(sides):
        k2 = (k + 1) % sides
        a0, a1, b0, b1 = base + 2 * k, base + 2 * k + 1, base + 2 * k2, base + 2 * k2 + 1
        club_tris.append([a0, b0, a1]); club_tris.append([b0, b1, a1]); club_slots.extend([slot, slot])
    # Deckel
    c0 = len(verts) + len(club_verts); club_verts.append([x0, cy, cz])
    c1 = len(verts) + len(club_verts); club_verts.append([x1, cy, cz])
    for k in range(sides):
        k2 = (k + 1) % sides
        club_tris.append([c0, base + 2 * k2, base + 2 * k]); club_tris.append([c1, base + 2 * k + 1, base + 2 * k2 + 1]); club_slots.extend([slot, slot])


def add_ellipsoid(cx, cy, cz, rx, ry, rz, seg, rings, slot):
    base = len(verts) + len(club_verts)
    for r in range(rings + 1):
        phi = math.pi * r / rings
        for s in range(seg):
            th = 2 * math.pi * s / seg
            club_verts.append([cx + rx * math.cos(phi), cy + ry * math.sin(phi) * math.cos(th), cz + rz * math.sin(phi) * math.sin(th)])
    for r in range(rings):
        for s in range(seg):
            s2 = (s + 1) % seg
            i00, i01 = base + r * seg + s, base + r * seg + s2
            i10, i11 = base + (r + 1) * seg + s, base + (r + 1) * seg + s2
            club_tris.append([i00, i10, i01]); club_tris.append([i01, i10, i11]); club_slots.extend([slot, slot])


# Ellbogenkugeln: überdecken die Lücke zwischen Ober- und Unterarm, wenn der Arm beugt (sonst zeigt sich dort ein schwarzes Dreieck)
_near_elbow = [v for v in arm_pts if abs(v[1] - elbow[1]) < 3.0]
ARM_RADIUS = sum(math.hypot(v[0] - elbow[0], v[2] - elbow[2]) for v in _near_elbow) / max(1, len(_near_elbow))
_slot_counts = {}
for _i, _v in enumerate(verts):
    if _v[1] > 20 and 80 <= _v[2] <= 100 and abs(_v[1] - elbow[1]) < 3.0 and slot_of.get(_i) is not None:
        _slot_counts[slot_of[_i]] = _slot_counts.get(slot_of[_i], 0) + 1
ARM_SLOT = max(_slot_counts, key=_slot_counts.get) if _slot_counts else 0
ELBOW_BALL = ARM_RADIUS * 1.5
print('Arm-Radius am Ellbogen:', ARM_RADIUS, 'Slot', ARM_SLOT, 'Kugel', ELBOW_BALL)
CENTERS = {}
ELBOW_RANGES = []   # (Start, Ende, Seite) der Ellbogenkugel-Ecken in club_verts (absolute Indizes)
TUBE_RANGES = []    # (Start, Ende) der neuen Armröhren

# Die Armröhren der Vorlage sind beim Vereinfachen zu langen, dünnen Dreiecken zwischen Schulter und Hand zerfallen (Ursache des
# schwarzen "Dreiecks" beim Beugen). Diese Dreiecke fliegen raus, die Arme entstehen neu als saubere Röhren (Schulter-Ellbogen, Ellbogen-Hand).
_before = len(tris)
_keep = []
for _k, _t in enumerate(tris):
    _vs = [verts[_i] for _i in _t]
    _tube = slots[_k] == 2 and all(19.0 <= abs(_v[1]) <= 70.0 and 84.0 <= _v[2] <= 99.0 and -12.0 <= _v[0] <= 2.0 for _v in _vs)
    if not _tube:
        _keep.append(_k)
tris = [tris[_k] for _k in _keep]
slots = [slots[_k] for _k in _keep]
print('Armdreiecke entfernt:', _before - len(tris))

def add_tube(p0, p1, radius, sides, slot):
    axis = [p1[m] - p0[m] for m in range(3)]
    length = math.sqrt(sum(c * c for c in axis)) or 1.0
    axis = [c / length for c in axis]
    helper = [0.0, 0.0, 1.0] if abs(axis[2]) < 0.9 else [1.0, 0.0, 0.0]
    u = [axis[1] * helper[2] - axis[2] * helper[1], axis[2] * helper[0] - axis[0] * helper[2], axis[0] * helper[1] - axis[1] * helper[0]]
    ul = math.sqrt(sum(c * c for c in u)) or 1.0
    u = [c / ul for c in u]
    w = [axis[1] * u[2] - axis[2] * u[1], axis[2] * u[0] - axis[0] * u[2], axis[0] * u[1] - axis[1] * u[0]]
    base = len(verts) + len(club_verts)
    v0 = base
    for k in range(sides):
        a = 2 * math.pi * k / sides
        off = [radius * (math.cos(a) * u[m] + math.sin(a) * w[m]) for m in range(3)]
        club_verts.append([p0[m] + off[m] for m in range(3)])
        club_verts.append([p1[m] + off[m] for m in range(3)])
    for k in range(sides):
        k2 = (k + 1) % sides
        a0, a1, b0, b1 = base + 2 * k, base + 2 * k + 1, base + 2 * k2, base + 2 * k2 + 1
        club_tris.append([a0, b0, a1]); club_tris.append([b0, b1, a1]); club_slots.extend([slot, slot])
    TUBE_RANGES.append((v0, len(verts) + len(club_verts)))
    return len(club_tris) - 2 * sides, len(club_tris), p0, p1

# ---------------------------------------------------------------- Augen neu aufbauen
# Die Farb-Slots um Augen und Pupillen waren beim Vereinfachen durcheinandergeraten (rote und braune Flecken im Gesicht). Alle Dreiecke
# der Sonderfarben (schwarz, Zunge, braun, weiß) im Augenbereich fliegen raus; jedes Auge wird neu gebaut: weiße Kugel, auf der Außenseite
# eine kleine schwarze Scheibe (flacher Zylinder) als Pupille.
def _centroid(_k):
    _vs = [verts[_i] for _i in tris[_k]]
    return [sum(_v[_m] for _v in _vs) / 3.0 for _m in range(3)]

_white = [_centroid(_k) for _k in range(len(tris)) if slots[_k] == 3 and _centroid(_k)[1] > 0 and _centroid(_k)[2] >= 118.0]
EYE_C = [sum(_p[_m] for _p in _white) / len(_white) for _m in range(3)]
EYE_R = max(math.dist(EYE_C, _p) for _p in _white)
_pupil = [_centroid(_k) for _k in range(len(tris)) if slots[_k] == 2 and _centroid(_k)[1] > 0 and _centroid(_k)[2] >= 118.0 and math.dist(EYE_C, _centroid(_k)) < EYE_R * 1.3]
PUPIL_C = [sum(_p[_m] for _p in _pupil) / len(_pupil) for _m in range(3)]
_dir = [PUPIL_C[_m] - EYE_C[_m] for _m in range(3)]
_dl = math.sqrt(sum(_c * _c for _c in _dir))
EYE_DIR = [_c / _dl for _c in _dir]
_pv = set(_i for _k in range(len(tris)) if slots[_k] == 2 and _centroid(_k)[1] > 0 and math.dist(EYE_C, _centroid(_k)) < EYE_R * 1.3 and _centroid(_k)[2] >= 118.0 for _i in tris[_k])
PUPIL_R = max(math.sqrt(sum(((verts[_i][_m] - PUPIL_C[_m]) - EYE_DIR[_m] * sum((verts[_i][_n] - PUPIL_C[_n]) * EYE_DIR[_n] for _n in range(3))) ** 2 for _m in range(3))) for _i in _pv)
print('Auge: Mitte', [round(_c, 1) for _c in EYE_C], 'Radius', round(EYE_R, 1), 'Pupille Radius', round(PUPIL_R, 1), 'Richtung', [round(_c, 2) for _c in EYE_DIR])

_before_eye = len(tris)
_keep = []
for _k in range(len(tris)):
    _c = _centroid(_k)
    _mirror = [_c[0], abs(_c[1]), _c[2]]
    if slots[_k] in (2, 3, 4, 5) and _c[2] >= 112.0 and math.dist(EYE_C, _mirror) < EYE_R * 1.35:
        continue
    _keep.append(_k)
tris = [tris[_k] for _k in _keep]
slots = [slots[_k] for _k in _keep]
print('Augendreiecke entfernt:', _before_eye - len(tris))

HEAD_RANGES = []   # neue Teile am Kopf (Augen)
CHEST_RANGES = []  # neue Teile am Brustknochen (Schulterkappen)
EYE_ORIENT = []    # (Start, Ende, Mitte, Achse oder None)

def add_pupil_disc(center, axis, radius, thickness, sides, slot):
    helper = [0.0, 0.0, 1.0] if abs(axis[2]) < 0.9 else [1.0, 0.0, 0.0]
    u = [axis[1] * helper[2] - axis[2] * helper[1], axis[2] * helper[0] - axis[0] * helper[2], axis[0] * helper[1] - axis[1] * helper[0]]
    ul_ = math.sqrt(sum(c * c for c in u)); u = [c / ul_ for c in u]
    w = [axis[1] * u[2] - axis[2] * u[1], axis[2] * u[0] - axis[0] * u[2], axis[0] * u[1] - axis[1] * u[0]]
    g0 = len(club_tris)
    v0 = len(verts) + len(club_verts)
    bottom = [center[m] - axis[m] * thickness * 0.5 for m in range(3)]
    top = [center[m] + axis[m] * thickness * 0.5 for m in range(3)]
    base = len(verts) + len(club_verts)
    for k in range(sides):
        a = 2 * math.pi * k / sides
        off = [radius * (math.cos(a) * u[m] + math.sin(a) * w[m]) for m in range(3)]
        club_verts.append([bottom[m] + off[m] for m in range(3)])
        club_verts.append([top[m] + off[m] for m in range(3)])
    c0 = len(verts) + len(club_verts); club_verts.append(bottom)
    c1 = len(verts) + len(club_verts); club_verts.append(top)
    for k in range(sides):
        k2 = (k + 1) % sides
        a0, a1, b0, b1 = base + 2 * k, base + 2 * k + 1, base + 2 * k2, base + 2 * k2 + 1
        club_tris.append([a0, b0, a1]); club_tris.append([b0, b1, a1])
        club_tris.append([c0, b0, a0]); club_tris.append([c1, a1, b1])
        club_slots.extend([slot] * 4)
    HEAD_RANGES.append((v0, len(verts) + len(club_verts)))
    EYE_ORIENT.append((g0, len(club_tris), center, axis))

for _sy in (1.0, -1.0):
    _ec = [EYE_C[0], _sy * EYE_C[1], EYE_C[2]]
    _ed = [EYE_DIR[0], _sy * EYE_DIR[1], EYE_DIR[2]]
    _g0 = len(club_tris)
    _v0 = len(verts) + len(club_verts)
    add_ellipsoid(_ec[0], _ec[1], _ec[2], EYE_R, EYE_R, EYE_R, 20, 14, 3)
    HEAD_RANGES.append((_v0, len(verts) + len(club_verts)))
    EYE_ORIENT.append((_g0, len(club_tris), _ec, None))
    _pc = [_ec[m] + _ed[m] * (EYE_R - 0.4) for m in range(3)]
    add_pupil_disc(_pc, _ed, PUPIL_R * 1.25, 1.6, 20, 2)

# Schulterkappen: die Armröhre trat durch ein Loch im Rumpf aus; nach dem Entfernen der alten Röhre blieb es offen (man sah hindurch).
# Eine Hautkugel an der Schulter schließt es; sie hängt am Brustknochen, die Röhre kommt aus ihr heraus.
for _sy in (1.0, -1.0):
    _g0 = len(club_tris)
    _v0 = len(verts) + len(club_verts)
    _sc = [shoulder[0], _sy * 22.0, shoulder[2]]
    add_ellipsoid(_sc[0], _sc[1], _sc[2], 4.6, 4.6, 4.6, 14, 10, 0)
    CHEST_RANGES.append((_v0, len(verts) + len(club_verts)))
    EYE_ORIENT.append((_g0, len(club_tris), _sc, None))

TUBE_GROUPS = []
for _sy in (1.0, -1.0):
    _S = [shoulder[0], _sy * 20.0, shoulder[2]]
    _E = [elbow[0], _sy * elbow[1], elbow[2]]
    _W = [wrist[0], _sy * 69.0, wrist[2]]
    TUBE_GROUPS.append(add_tube(_S, _E, ARM_RADIUS * 1.25, 10, ARM_SLOT))
    TUBE_GROUPS.append(add_tube(_E, _W, ARM_RADIUS * 1.15, 10, ARM_SLOT))

GROUPS = []
if not os.environ.get('NO_CLUB'):     # NO_CLUB=1: ohne Keule (Waffen sind eigene Teile, siehe DDKoboldProps)
    g0 = len(club_tris)
    add_cylinder(FIST_R[0] - 14.0, FIST_R[0] + 40.0, FIST_R[1], FIST_R[2], 1.9, 10, 5)
    GROUPS.append((g0, len(club_tris), 'cyl'))
    g0 = len(club_tris)
    add_ellipsoid(FIST_R[0] + 48.0, FIST_R[1], FIST_R[2], 10.0, 7.0, 7.0, 12, 9, 5)
    GROUPS.append((g0, len(club_tris), 'ell'))

for _side, _sy in (('L', 1.0), ('R', -1.0)):
    g0 = len(club_tris)
    v0 = len(verts) + len(club_verts)
    add_ellipsoid(elbow[0], _sy * elbow[1], elbow[2], ELBOW_BALL, ELBOW_BALL, ELBOW_BALL, 12, 8, ARM_SLOT)
    GROUPS.append((g0, len(club_tris), 'elbow' + _side))
    CENTERS['elbow' + _side] = [elbow[0], _sy * elbow[1], elbow[2]]
    ELBOW_RANGES.append((v0, len(verts) + len(club_verts), _side))

# Ausrichtung der Keulendreiecke prüfen: Normale muss vom Schwerpunkt wegzeigen (sonst Reihenfolge drehen)
def tri_normal(a, b, c, vs):
    ux, uy, uz = b[0] - a[0], b[1] - a[1], b[2] - a[2]
    vx, vy, vz = c[0] - a[0], c[1] - a[1], c[2] - a[2]
    return [uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx]

all_verts = verts + club_verts
for g0, g1, ec_, ax_ in EYE_ORIENT:
    for k in range(g0, g1):
        t = club_tris[k]
        a_, b_, c_ = (all_verts[t[0]], all_verts[t[1]], all_verts[t[2]])
        n = tri_normal(a_, b_, c_, all_verts)
        mid = [(a_[m] + b_[m] + c_[m]) / 3 for m in range(3)]
        if ax_ is None:
            outward = [mid[m] - ec_[m] for m in range(3)]
        else:
            rel = [mid[m] - ec_[m] for m in range(3)]
            along = sum(rel[m] * ax_[m] for m in range(3))
            if abs(abs(along) - 0.8) < 0.05:   # Deckel (Dicke 1,6: halbe Dicke 0,8)
                outward = [ax_[m] * (1.0 if along > 0 else -1.0) for m in range(3)]
            else:
                outward = [rel[m] - ax_[m] * along for m in range(3)]
        if sum(n[m] * outward[m] for m in range(3)) < 0:
            club_tris[k] = [t[0], t[2], t[1]]
for g0, g1, p0_, p1_ in TUBE_GROUPS:
    axis_ = [p1_[m] - p0_[m] for m in range(3)]
    al_ = sum(c * c for c in axis_) or 1.0
    for k in range(g0, g1):
        t = club_tris[k]
        a_, b_, c_ = (all_verts[t[0]], all_verts[t[1]], all_verts[t[2]])
        n = tri_normal(a_, b_, c_, all_verts)
        mid = [(a_[m] + b_[m] + c_[m]) / 3 for m in range(3)]
        proj = sum((mid[m] - p0_[m]) * axis_[m] for m in range(3)) / al_
        center = [p0_[m] + axis_[m] * proj for m in range(3)]
        if sum(n[m] * (mid[m] - center[m]) for m in range(3)) < 0:
            club_tris[k] = [t[0], t[2], t[1]]
for g0, g1, kind in GROUPS:
    for k in range(g0, g1):
        t = club_tris[k]
        a_, b_, c_ = (all_verts[t[0]], all_verts[t[1]], all_verts[t[2]])
        n = tri_normal(a_, b_, c_, all_verts)
        mid = [(a_[m] + b_[m] + c_[m]) / 3 for m in range(3)]
        if kind == 'cyl':
            center = [mid[0], FIST_R[1], FIST_R[2]]
            if abs(mid[1] - FIST_R[1]) < 1e-3 and abs(mid[2] - FIST_R[2]) < 1e-3:
                center = [(FIST_R[0] + 13.0), FIST_R[1], FIST_R[2]]     # Deckel: Mitte der Walze
        elif kind in CENTERS:
            center = CENTERS[kind]
        else:
            center = [FIST_R[0] + 48.0, FIST_R[1], FIST_R[2]]
        out_dir = [mid[m] - center[m] for m in range(3)]
        if kind == 'cyl' and abs(a_[0] - b_[0]) < 1e-6 and abs(a_[0] - c_[0]) < 1e-6:
            out_dir = [-1.0, 0.0, 0.0] if a_[0] < FIST_R[0] + 13.0 else [1.0, 0.0, 0.0]   # Deckel zeigen entlang der Achse nach außen
        if sum(n[m] * out_dir[m] for m in range(3)) < 0:
            club_tris[k] = [t[0], t[2], t[1]]
verts = all_verts
tris = tris + club_tris
slots = slots + club_slots
n_orig = nv
print('mit Keule:', len(verts), 'Ecken', len(tris), 'Dreiecke')

if os.environ.get('DBG_ARMS'):
    # Fehlersuche: Arme weiß einfärben, damit Verformungen sichtbar sind
    for _k, _t in enumerate(tris):
        _vs = [verts[_i] for _i in _t]
        _cy = sum(abs(_v[1]) for _v in _vs) / 3.0
        _cz = sum(_v[2] for _v in _vs) / 3.0
        if _cy >= 24.0 and 80.0 <= _cz <= 99.5 and slots[_k] != 1 and _k < len(slots):
            slots[_k] = 3

# ------------------------------------------------------------------ Gewichte
vertex_slot = {}
for t, s in zip(tris, slots):
    for vid in t:
        vertex_slot.setdefault(vid, s)


def compute(i, v):
    x, y, z = v
    ay = abs(y)
    side = 'L' if y >= 0 else 'R'
    slot = vertex_slot.get(i, 0)
    w = {}

    def put(name, value):
        if value > 1e-4:
            w[name] = w.get(name, 0.0) + value

    for lo, hi in CHEST_RANGES:
        if lo <= i < hi:
            put('chest', 1.0)
            return w
    for lo, hi in HEAD_RANGES:
        if lo <= i < hi:                  # Augen: gehören zum Kopf
            put('head', 1.0)
            return w
    for lo, hi in TUBE_RANGES:
        if lo <= i < hi:                  # neue Armröhre: Gewichte nach Lage wie beim Original-Arm
            ay_ = abs(y)
            side_ = 'L' if y >= 0 else 'R'
            wc_ = 1.0 - smooth(23, 32, ay_)
            put('chest', wc_)
            arm_ = 1.0 - wc_
            up_ = 1.0 - smooth(38, 46, ay_)
            hand_ = smooth(56, 62, ay_)
            put('upperarm_' + side_, arm_ * up_)
            put('lowerarm_' + side_, arm_ * (1.0 - up_) * (1.0 - hand_))
            put('hand_' + side_, arm_ * hand_)
            return w
    for lo, hi, ball_side in ELBOW_RANGES:
        if lo <= i < hi:                  # Ellbogenkugel: je zur Hälfte Ober- und Unterarm
            put('upperarm_' + ball_side, 0.5)
            put('lowerarm_' + ball_side, 0.5)
            return w
    if i >= n_orig:                       # Keule
        put('hand_R', 1.0)
        return w
    if slot == 1:                         # Rock
        h = max(0.0, min(1.0, (58.0 - z) / 36.0))
        hs = smooth(0.0, 0.55, h)
        dx, dy = x - CX, y
        norm = math.hypot(dx, dy) or 1.0
        dx, dy = dx / norm, dy / norm
        axes = {'skirt_F': (1, 0), 'skirt_B': (-1, 0), 'skirt_L': (0, 1), 'skirt_R': (0, -1)}
        ws = {k: max(0.0, dx * a[0] + dy * a[1]) ** 2 for k, a in axes.items()}
        total = sum(ws.values()) or 1.0
        for k, val in ws.items():
            put(k, hs * val / total)
        put('pelvis', 1.0 - hs)
        return w
    if ay >= 12 and 80 <= z <= 99.5:      # Arme und Schultern
        wc = 1.0 - smooth(23, 32, ay)   # der Schulterwulst des Rumpfs (bis |y| 24) bleibt am Brustknochen, erst die Armröhre geht mit
        put('chest', wc)
        arm = 1.0 - wc
        up = 1.0 - smooth(38, 46, ay)
        hand = smooth(56, 62, ay)
        low = (1.0 - up) * (1.0 - hand)
        put('upperarm_' + side, arm * up)
        put('lowerarm_' + side, arm * low)
        put('hand_' + side, arm * hand)
        return w
    if z >= 112 and ay >= 30:             # Ohren
        e = smooth(32, 46, ay)
        put('ear_' + side, e)
        put('head', 1.0 - e)
        return w
    if z >= 92 and ay < 12 + 20 * smooth(100, 110, z):   # Hals und Kopf
        s_head = smooth(100, 110, z)
        s_neck = smooth(92, 98, z) * (1.0 - s_head)
        put('head', s_head)
        put('neck', s_neck)
        put('chest', 1.0 - s_head - s_neck)
        return w
    if z >= 99.5:                          # Rest des Kopfes
        put('head', 1.0)
        return w
    if z < 52 and (ay <= 26 or z < 22):   # Beine und Füße (Zehen reichen bis |y| 31)
        pel = smooth(46, 54, z)
        thigh = smooth(32, 40, z)
        foot = 1.0 - smooth(8, 14, z)
        calf = max(0.0, 1.0 - thigh - foot)
        leg = 1.0 - pel
        put('pelvis', pel)
        put('thigh_' + side, leg * thigh)
        put('calf_' + side, leg * calf)
        put('foot_' + side, leg * foot)
        return w
    # Rumpf
    wp = 1.0 - smooth(50, 70, z)
    wc = smooth(62, 90, z)
    put('pelvis', wp)
    put('chest', wc)
    put('spine', max(0.0, 1.0 - wp - wc))
    return w


influences = []
for i, v in enumerate(verts):
    w = compute(i, v)
    items = sorted(w.items(), key=lambda kv: -kv[1])[:4]
    total = sum(val for _, val in items) or 1.0
    items = [(INDEX[name], val / total) for name, val in items]
    while len(items) < 4:
        items.append((0, 0.0))
    influences.append(items)
print('Gewichte berechnet')
if os.environ.get('DBG'):
    inv = {v: k for k, v in INDEX.items()}
    bad = 0
    for i, v in enumerate(verts):
        if i < n_orig and v[2] < 20:
            names = [inv[idx] for idx, val in influences[i] if val > 0.01]
            if not any(n.startswith('foot') or n.startswith('calf') for n in names):
                bad += 1
                if bad <= 15:
                    print('FUSS-OHNE-BEIN', i, [round(c, 1) for c in v], names)
    print('Fussvertices ohne Bein-Gewicht:', bad, 'max |y| bei z<14:', max(abs(v[1]) for v in verts[:n_orig] if v[2] < 14))


# ------------------------------------------------------------------ Normalen
normals = [[0.0, 0.0, 0.0] for _ in verts]
for t in tris:
    a, b, c = (verts[t[0]], verts[t[1]], verts[t[2]])
    n = tri_normal(a, b, c, verts)
    for vid in t:
        for k in range(3):
            normals[vid][k] += n[k]
for n in normals:
    length = math.sqrt(sum(c * c for c in n)) or 1.0
    for k in range(3):
        n[k] /= length

# ------------------------------------------------------------------ glTF
def g(p):
    return [p[0] * SCALE, p[2] * SCALE, p[1] * SCALE]


NORMAL_SIGN = 1.0   # Unreals Import rechnet die Beleuchtungsnormalen gegenüber dem Gewinde-Wechsel andersherum: Vorzeichen per Versuch


def gdir(p):
    return [NORMAL_SIGN * p[0], NORMAL_SIGN * p[2], NORMAL_SIGN * p[1]]

bin_data = bytearray()
buffer_views = []
accessors = []


def add_view(data, target=None):
    while len(bin_data) % 4:
        bin_data.append(0)
    offset = len(bin_data)
    bin_data.extend(data)
    view = {'buffer': 0, 'byteOffset': offset, 'byteLength': len(data)}
    if target:
        view['target'] = target
    buffer_views.append(view)
    return len(buffer_views) - 1


def add_accessor(view, component, count, kind, minmax=None):
    acc = {'bufferView': view, 'componentType': component, 'count': count, 'type': kind}
    if minmax:
        acc['min'], acc['max'] = minmax
    accessors.append(acc)
    return len(accessors) - 1

primitives = []
used_slots = sorted(set(slots))
for slot in used_slots:
    tri_ids = [k for k, s in enumerate(slots) if s == slot]
    remap = {}
    order = []
    for k in tri_ids:
        for vid in tris[k]:
            if vid not in remap:
                remap[vid] = len(order)
                order.append(vid)
    pos = b''.join(struct.pack('<fff', *g(verts[vid])) for vid in order)
    nor = b''.join(struct.pack('<fff', *gdir(normals[vid])) for vid in order)
    jnt = b''.join(struct.pack('<BBBB', *[inf[0] for inf in influences[vid]]) for vid in order)
    wgt = b''.join(struct.pack('<ffff', *[inf[1] for inf in influences[vid]]) for vid in order)
    # Unreals glTF-Import dreht die Reihenfolge nicht passend zur Achsvertauschung: Dreiecke umgekehrt schreiben, sonst sieht man ins Innere
    idx = b''.join(struct.pack('<III', remap[a], remap[c], remap[b]) for a, b, c in (tris[k] for k in tri_ids))
    gp = [g(verts[vid]) for vid in order]
    mn = [min(p[k] for p in gp) for k in range(3)]
    mx = [max(p[k] for p in gp) for k in range(3)]
    attributes = {
        'POSITION': add_accessor(add_view(pos, 34962), 5126, len(order), 'VEC3', (mn, mx)),
        'NORMAL': add_accessor(add_view(nor, 34962), 5126, len(order), 'VEC3'),
        'JOINTS_0': add_accessor(add_view(jnt, 34962), 5121, len(order), 'VEC4'),
        'WEIGHTS_0': add_accessor(add_view(wgt, 34962), 5126, len(order), 'VEC4'),
    }
    indices = add_accessor(add_view(idx, 34963), 5125, len(tri_ids) * 3, 'SCALAR')
    primitives.append({'attributes': attributes, 'indices': indices, 'material': slot, 'mode': 4})

names = ['Skin', 'Cloth', 'Black', 'White', 'Tongue', 'Brown']
materials = [{'name': 'KoboldSlot%d_%s' % (k, names[k]), 'pbrMetallicRoughness': {'baseColorFactor': [0.5, 0.5, 0.5, 1.0], 'metallicFactor': 0.0, 'roughnessFactor': 0.9}} for k in range(6)]

# Knoten: 0 = Mesh, 1.. = Knochen
nodes = [{'name': 'KoboldMesh', 'mesh': 0, 'skin': 0}]
bone_node = {}
for name, parent, pos in BONES:
    bone_node[name] = len(nodes)
    nodes.append({'name': name})
for name, parent, pos in BONES:
    node = nodes[bone_node[name]]
    if parent is None:
        node['translation'] = g(pos)
    else:
        pp = BONES[INDEX[parent]][2]
        node['translation'] = g([pos[k] - pp[k] for k in range(3)])
        nodes[bone_node[parent]].setdefault('children', []).append(bone_node[name])

ibm = bytearray()
for name, parent, pos in BONES:
    p = g(pos)
    # Spaltenweise 4x4: Rotation = Einheit, Verschiebung = -Position
    ibm += struct.pack('<16f', 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, -p[0], -p[1], -p[2], 1)
ibm_acc = add_accessor(add_view(bytes(ibm)), 5126, len(BONES), 'MAT4')

gltf = {
    'asset': {'version': '2.0', 'generator': 'DuckDefense make_rig.py'},
    'scene': 0,
    'scenes': [{'nodes': [0, bone_node['root']]}],
    'nodes': nodes,
    'meshes': [{'name': 'SK_Kobold', 'primitives': primitives}],
    'skins': [{'name': 'KoboldSkin', 'inverseBindMatrices': ibm_acc, 'joints': [bone_node[b[0]] for b in BONES], 'skeleton': bone_node['root']}],
    'materials': materials,
    'buffers': [{'byteLength': len(bin_data)}],
    'bufferViews': buffer_views,
    'accessors': accessors,
}
js = json.dumps(gltf, separators=(',', ':')).encode()
while len(js) % 4:
    js += b' '
while len(bin_data) % 4:
    bin_data.append(0)
total = 12 + 8 + len(js) + 8 + len(bin_data)
out = struct.pack('<III', 0x46546C67, 2, total) + struct.pack('<II', len(js), 0x4E4F534A) + js + struct.pack('<II', len(bin_data), 0x004E4942) + bytes(bin_data)
open(os.path.join(HERE, 'kobold.glb'), 'wb').write(out)
json.dump({'bones': [{'name': b[0], 'parent': b[1], 'pos': b[2]} for b in BONES]}, open(os.path.join(HERE, 'kobold_rig.json'), 'w'), indent=1)
print('kobold.glb geschrieben:', len(out), 'Byte,', len(primitives), 'Primitive')
