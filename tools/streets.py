#!/usr/bin/env python3
"""CPA_own v4.3, 상허니: the streets of the mini map, put behind the road kinds in plugin/roadkind.bin (one file: installers of every version carry it).
Data: (c) OpenStreetMap contributors, Open Database License (ODbL) 1.0, https://www.openstreetmap.org/copyright. The part this script writes is a database
derived from it and is under the same licence. Input: an .osm.pbf with the ways that have a highway tag (used: Geofabrik's south-korea of 2026-12-27).
usage: streets.py roads.osm.pbf roadkind.bin.  Needs osmium, numpy, shapely.
Behind the road kinds' last square, at the next multiple of 4: 'STR1', n, then n+1 pairs (square, where it begins in the file), then the squares.
A square is 1/64 degree, its number is row << 16 | column. A link runs from one junction to the next and stands in the square of each of its two ends, each
time beginning at the end that lies there: u32: x 11 bits, y 11 bits (1/131072 degree from the square's corner), class 0..4, 5 a roundabout's ring, 3 bits, one way 2 bits (1: as it is
written, 2: against it), 5 bits how many steps follow, each i8 dx, i8 dy. Pieces of a street that only follow one another are one link."""
import osmium, collections, struct, sys, math, numpy as np, shapely
RANK=dict(motorway=0,motorway_link=1,trunk=0,trunk_link=1,primary=0,primary_link=1,secondary=1,secondary_link=1,tertiary=1,tertiary_link=2,unclassified=2,residential=2,living_street=3,service=4,road=3)
U=131072
def ways(f):
    for o in osmium.FileProcessor(f).with_locations():
        if o.is_way() and o.tags.get('highway') in RANK:
            p=[(n.location.lon_without_check(),n.location.lat_without_check(),n.ref) for n in o.nodes if n.location.valid()]
            if len(p)>1 and o.tags.get('service') not in ('parking_aisle','drive-through','emergency_access'):
                ring=o.tags.get('junction') in ('roundabout','circular')                # 상허니 (2027-01-02): class 5, always one way (half of them do not say so)
                yield (5 if ring else RANK[o.tags['highway']]),('-1' if o.tags.get('oneway')=='-1' else 'yes') if ring else o.tags.get('oneway'),p,0
def thin(p, tol):                                                        # Douglas and Peucker, on (u, v) with v in the same length
    if len(p) < 3: return p
    k = math.cos(math.radians(p[0][1] / U)); g = shapely.LineString([(u * k, v) for u, v in p]).simplify(tol / 0.8465); q = shapely.get_coordinates(g)
    i = 0; out = []
    for x, y in q:
        while abs(p[i][0] * k - x) > 1e-6 or abs(p[i][1] - y) > 1e-6: i += 1
        out.append(p[i]); 
    return out
def main(src, out, tol=3.0):
    tol = float(tol); L = {}; at = collections.defaultdict(list); n = 0       # the links: class, one way, points
    cnt = collections.Counter(); ends = collections.Counter()
    for r, ow, p, sv in ways(src):
        for m in {q[2] for q in p}: cnt[m] += 1
        cnt[p[0][2]] += 1; cnt[p[-1][2]] += 1; ends[p[0][2]] += 1; ends[p[-1][2]] += 1
    for r, ow, p, sv in ways(src):
        s = 0; w = 1 if ow in ('yes', '1', 'true') else 2 if ow == '-1' else 0
        for i in range(1, len(p)):
            if i < len(p) - 1 and cnt[p[i][2]] < 2: continue
            q = [(round(a[0] * U), round(a[1] * U)) for a in p[s:i + 1]]; s = i; g = [q[0]]
            for a in q[1:]:
                if a != g[-1]: g.append(a)
            if len(g) < 2: continue
            k = math.cos(math.radians(p[0][1])); ln = sum(math.hypot((b[0] - a[0]) * k, b[1] - a[1]) for a, b in zip(g, g[1:])) * .8465
            if r == 4 and ln < 8 and (g[0] == g[-1] or ends[p[i][2]] == 1 and cnt[p[i][2]] <= 2): continue
            L[n] = [r, w, g]; at[g[0]].append(n); at[g[-1]].append(n); n += 1
    print('links', n)
    for v in list(at):                                                   # one street after the other: one link
        e = at[v]
        if len(e) != 2 or e[0] == e[1]: continue
        a, b = L[e[0]], L[e[1]]
        if a[0] != b[0] or (a[1] == 0) != (b[1] == 0): continue
        ga, wa = (a[2], a[1]) if a[2][-1] == v else (a[2][::-1], (0, 2, 1)[a[1]])
        gb, wb = (b[2], b[1]) if b[2][0] == v else (b[2][::-1], (0, 2, 1)[b[1]])
        if wa != wb or ga[0] == gb[-1] or len(ga) + len(gb) > 60: continue
        L[e[0]] = [a[0], wa, ga + gb[1:]]; del L[e[1]]; at[v] = []; far = at[gb[-1]]; far[far.index(e[1])] = e[0]
    T = collections.defaultdict(list); links = steps = 0
    for r, w, g in L.values():
        q = [g[0]]
        for a in thin(g, 1.0 if r == 5 else tol)[1:]:
            b = q[-1]; m = max(1, math.ceil(max(abs(a[0] - b[0]), abs(a[1] - b[1])) / 127))
            for j in range(1, m + 1):
                c = (b[0] + (a[0] - b[0]) * j // m, b[1] + (a[1] - b[1]) * j // m)
                if c != q[-1]: q.append(c)
        # 상허니 (2026-12-31 17:17 "미니맵은 고속도로인데도 중간에 끊겼어"): a link is known only in the squares of its two ends; a motorway's went through a
        # whole square between them and was not there. A piece ends before it would touch a third square
        a = 0
        while a < len(q) - 1:
            t0 = (q[a][0] >> 11, q[a][1] >> 11); t1 = None; b = a + 1; good = b
            while b < len(q) and b - a <= 31:
                t = (q[b][0] >> 11, q[b][1] >> 11)
                if t != t0 and t1 is None: t1 = t
                elif t != t0 and t != t1: break
                if t1 is None or t == t1: good = b                       # its end lies in the second square, if it has one
                b += 1
            v = q[a:good + 1]; a = good; links += 1; steps += len(v) - 1; ks = {(v[0][1] >> 11, v[0][0] >> 11): (v, w), (v[-1][1] >> 11, v[-1][0] >> 11): (v[::-1], (0, 2, 1)[w])}
            ks[(v[0][1] >> 11, v[0][0] >> 11)] = (v, w)
            for key, (z, o) in ks.items():
                T[key].append(struct.pack('<I', z[0][0] - (key[1] << 11) | z[0][1] - (key[0] << 11) << 11 | r << 22 | o << 25 | len(z) - 1 << 27) + b''.join(struct.pack('bb', y[0] - x[0], y[1] - x[1]) for x, y in zip(z, z[1:])))
    b = open(out, 'rb').read(); n = struct.unpack('<I', b[4:8])[0]; end = struct.unpack('<I', b[8 + 8 * n + 4:8 + 8 * n + 8])[0]; assert b[:4] == b'RKD2' and end <= len(b)
    b = b[:end] + b'\0' * (-end % 4); keys = sorted(T); at = len(b) + 8 + 8 * (len(keys) + 1); idx = b''; body = []
    for y, x in keys: t = b''.join(T[(y, x)]); idx += struct.pack('<II', y << 16 | x, at); at += len(t); body.append(t)
    open(out, 'wb').write(b + b'STR2' + struct.pack('<I', len(keys)) + idx + struct.pack('<II', 0xffffffff, at) + b''.join(body))
    print('links', links, 'steps', steps, 'squares', len(keys), 'largest', max(map(len, body)), 'file', at)
if __name__=='__main__': main(*sys.argv[1:])
