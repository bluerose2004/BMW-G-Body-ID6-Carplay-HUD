#!/usr/bin/env python3
"""roadfix.py <kr-roads.osm.pbf> <roadkind.bin>: corrects the road kinds where the standard node-link data is out of date, by OpenStreetMap ((c) OpenStreetMap contributors, ODbL 1.0).
상허니 (2026-12-31, 13:54): the 솔빛 overpass in Daejeon was pulled down for an underpass; the node-link data of 2026-12 still has the overpass, and the HUD drew it.
Elevated there and a tunnel in OSM (no bridge): an underpass, with what leads into and out of it. Underpass or tunnel there and a bridge in OSM (no tunnel): a plain road, as every bridge.
The size stays, only the bytes of the kind and of what comes next change. To run after roadkind.py (before or after streets.py)."""
import sys, struct, collections, numpy as np, osmium
from scipy.spatial import cKDTree
PLAIN, OVER, UNDER, TUNNEL = 0, 1, 2, 3; UP, DOWN, BR, UIN, UOUT, TIN, TOUT = range(1, 8)
F = sys.argv[2]; D = bytearray(open(F, 'rb').read()); assert D[:4] == b'RKD2'
n = struct.unpack('<I', D[4:8])[0]; ix = struct.unpack('<%dI' % ((n + 1) * 2), D[8:8 + (n + 1) * 8])
R = collections.defaultdict(list)                       # link -> [(offset, points)]
for k in range(n):
    key, o, end = ix[2 * k], ix[2 * k + 1], ix[2 * k + 3]; ty, tx = key >> 16, key & 0xffff
    while o + 11 <= end:
        m = D[o + 1]; x, y = struct.unpack('<hh', D[o + 7:o + 11]); P = [(x, y)]
        for a in np.frombuffer(bytes(D[o + 11:o + 11 + (m - 1) * 2]), np.int8).reshape(-1, 2).tolist(): x += a[0]; y += a[1]; P.append((x, y))
        R[D[o + 2] | D[o + 3] << 8 | D[o + 4] << 16].append((o, [((tx / 64 + a / 131072) * 111320 * np.cos(np.radians(36)), (ty / 64 + b / 131072) * 111000) for a, b in P])); o += 11 + (m - 1) * 2
kind = lambda i: D[R[i][0][0]] & 7
def samp(P):
    p = np.array(P, float); d = np.diff(p, axis=0); l = np.hypot(*d.T); o = [q + v * t / L for q, v, L in zip(p, d, l) if L > .5 for t in np.arange(0, L, 6)]
    return np.array(o).reshape(-1, 2), np.array([np.arctan2(v[1], v[0]) for v, L in zip(d, l) if L > .5 for _ in np.arange(0, L, 6)])
W = {1: [], 2: []}
class H(osmium.SimpleHandler):
    def way(s, w):
        t = w.tags; h = t.get('highway')
        if not h or h in ('footway', 'path', 'steps', 'cycleway', 'pedestrian', 'service', 'track'): return
        for k, v in ((2, 'tunnel'), (1, 'bridge')):
            if t.get(v) not in (None, 'no') and len(w.nodes) > 1: W[k].append(samp([(a.lon * 111320 * np.cos(np.radians(36)), a.lat * 111000) for a in w.nodes]))
H().apply_file(sys.argv[1], locations=True)
T = {k: (cKDTree(np.concatenate([a for a, _ in v])), np.concatenate([b for _, b in v])) for k, v in W.items()}
def share(i, k):
    s = [samp(P) for _, P in R[i]]; o = np.concatenate([a for a, _ in s]); a = np.concatenate([b for _, b in s])
    if len(o) < 5: return None
    d, j = T[k][0].query(o, k=6, distance_upper_bound=14); g = np.isfinite(d); return float((g & (np.abs(np.sin(T[k][1][np.where(g, j, 0)] - a[:, None])) < .3)).any(1).mean())
head, tail = {}, {}
for i, v in R.items():
    for o, P in v:
        if D[o] & 8: head[i] = P[0]
        if D[o] & 16: tail[i] = P[-1]
ti = list(tail); TT = cKDTree([tail[i] for i in ti]); length = lambda i: sum(np.hypot(*np.diff(np.array(P), axis=0).T).sum() for _, P in R[i])
def before(i): return [ti[j] for j in TT.query_ball_point(head[i], 3)] if i in head else []
def put(i, k=None, ev=None, side=None, far=None):
    for o, _ in R[i]:
        if k is not None: D[o] = D[o] & ~7 | k
        if side is not None: D[o] = D[o] & ~0x60 | side << 5
        if ev is not None: D[o + 5] = ev
        if far is not None: D[o + 6] = far
def lead(i, was, now, gone):                             # the links before i that tell of it: was -> now; gone: metres to the thing from i's own beginning
    seen, todo = {i}, [(b, gone) for b in before(i)]
    while todo:
        b, m = todo.pop()
        if b in seen or D[R[b][0][0] + 5] != was: continue
        seen.add(b)
        if now and m <= 300: put(b, ev=now, far=int(m / 2))
        else: put(b, ev=0, side=0, far=0)
        todo += [(c, m + length(b)) for c in before(b)]
over = [i for i in R if kind(i) == OVER]; low = [i for i in R if kind(i) in (UNDER, TUNNEL)]
S = {i: (share(i, 1), share(i, 2)) for i in over + low}
new = [i for i in over if S[i][0] is not None and S[i][1] > .4 and S[i][0] < .2]
part = {b for i in new for b in before(i) if b not in new and kind(b) == OVER and S[b][0] is not None and S[b][0] < .2}   # what led up to it: on the ground now
flat = [i for i in low if S[i][0] is not None and S[i][0] > .6 and S[i][1] < .1]
for i in new: put(i, k=UNDER); e = D[R[i][0][0] + 5]; put(i, ev=UOUT if e == DOWN else 0, side=0)
for i in part: put(i, k=PLAIN, ev=UIN, side=0, far=0); lead(i, UP, UIN, length(i))
for i in new: lead(i, UP, UIN, 0)
for i in flat:
    k = kind(i); put(i, k=PLAIN, ev=0, side=0, far=0); lead(i, TIN if k == TUNNEL else UIN, 0, 0)
open(F, 'wb').write(D)
print('underpasses that were overpasses: %d (%s), their approaches %d; bridges that were tunnels or underpasses: %d' % (len(new), sorted(new), len(part), len(flat)))
