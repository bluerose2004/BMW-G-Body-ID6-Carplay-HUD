// CPA_own v6.3, 상허니 — on what kind of road the car is: up on an elevated road, in an underpass, in a tunnel, on a ramp; every other road is a plain one
// (the owner, 2026-12-30: "전국도로지도 이용해서 안내 되는 도로의 종류에 맞게 그릴수 있게", "골목 교량 고속도로는 기존처럼 일반도로 모양을 유지").
// Data: plugin/roadkind.bin (2.6 MB), made by tools/roadkind.py from the standard node-link data of the Ministry of Land, Infrastructure and Transport
// (국토교통부 전국표준노드링크, its.go.kr, 2026-12-17): the four kinds, and of the other roads only what runs within 30 m of one of them, so that the
// road beside an underpass is told from the underpass. A square of 1/64 degree is some 4 KB at most and is read when the car comes into it.
// Where the car is: the head unit's own navigation says it 2.5 times a second (MOST 52/00 fkt 243, 1/9216000 degree), in tunnels too.
// The matching is the usual one of maps (a hidden Markov chain): each road near by has a score of how badly it fits so far, by how far off and how much
// turned; changing over costs little where one ends or the other begins, much in the middle. Our own code, whole numbers only.
#pragma once
namespace roadkind {
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned u32;
enum { PLAIN, OVER, UNDER, TUNNEL, RAMP };
// v6.4, 상허니 (06:54 "도로 유형을 모두 분석해서 고가도로 올라가는거 내려가는거 우측 내려가는길로 빠지는거 등 유형별로"): what the road does next. All 40,670 places where one
// of the four kinds begins, ends, parts or joins, in twelve ways; each link of the file says which comes next and how far on (300 m at most)
enum { E_NONE, E_UP, E_DOWN, E_BR, E_UIN, E_UOUT, E_TIN, E_TOUT, E_OFF, E_FORK, E_JOIN, E_IN };
//     up onto an elevated road, down off it, a way down leaves it; into an underpass, out of it; into a tunnel, out of it; a ramp leaves the road, a ramp
//     parts in two; the ramp joins the road (that comes from the side), a ramp comes in from the side. The side: 1 right, 2 left, of the other road
const int kMaxTiles = 8000, kTileMax = 6000, kCand = 24;
const u32 kNone = 0xffffff;
struct Cand { u32 id; int s; u8 kind; bool tail; u8 ev, side; int far; };
struct Io { int fd; long (*read_)(int, void *, unsigned long); long (*seek_)(int, long, int); };
inline int root(u32 v) { u32 r = 0, b = 1u << 30; while (b > v) b >>= 2; while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; } return (int)r; }
struct Map {
  Io io; bool ok, tried; u32 n, tile, len, reads;
  u32 idx[(kMaxTiles + 1) * 2]; u8 buf[kTileMax];
  Cand c[kCand]; int nc;
  int lon0, lat0, lon1, lat1; bool have0, have1;   // the last place matched, the one before it
  int kind, next, times;                           // what is told; what is about to be; how often in a row
  int ev, side, evM, evWas, evTimes, due;               // what comes next, the other road's side, metres to it (sure: twice in a row, clear of the others)
  int margin;                                      // how much better the best of this kind fits than the best of another
  bool all(void *p, u32 k) { u8 *q = (u8 *)p; while (k) { const long r = io.read_(io.fd, q, k); if (r <= 0) return false; q += r; k -= (u32)r; } return true; }
  bool begin(Io i) {   // the file's index into memory; false: no file, or not ours
    io = i; ok = false; tile = 0xffffffff; nc = 0; have0 = have1 = false; kind = next = PLAIN; times = 0; reads = 0; ev = side = evM = evWas = evTimes = 0; due = -1;
    u32 h[2];
    if (io.fd < 0 || !all(h, 8) || h[0] != 0x32444b52u || !h[1] || h[1] > (u32)kMaxTiles) return false;
    n = h[1];
    if (!all(idx, (n + 1) * 8)) return false;
    return ok = true;
  }
  bool load(u32 key) {
    tile = key; len = 0;
    u32 a = 0, b = n;
    while (a < b) { const u32 m = (a + b) >> 1; if (idx[m * 2] < key) a = m + 1; else b = m; }
    if (a >= n || idx[a * 2] != key) return true;   // nothing of the kind here
    const u32 at = idx[a * 2 + 1], end = idx[a * 2 + 3];
    if (end <= at || end - at > (u32)kTileMax || io.seek_(io.fd, (long)at, 0) != (long)at || !all(buf, end - at)) return false;
    reads++; len = end - at;
    return true;
  }
  void lost() { nc = 0; have0 = have1 = false; kind = next = PLAIN; times = 0; ev = evWas = evTimes = 0; due = -1; }
  // lon, lat: 1/9216000 degree. true: matched anew
  bool step(int lon, int lat) {
    if (!ok || lon < 1116000000 || lon > 1217000000 || lat < 300000000 || lat > 360000000) return false;
    const int tx = lon / 144000, ty = lat / 144000;                  // 144000 = 1/64 degree
    // 0.1 m x 1024 for 1/131072 degree: 8.49 up, across by the latitude (its cosine, straight from 33 to 39 degrees)
    const int sy = 8670, cs = 8387 - (ty - 2112) * 160 / 100, sx = sy * (cs / 10) / 1000;
    const auto X = [&](int l) { return (l - tx * 144000) * 16 / 125 * sx / (9 * 1024); };   // raw -> 0.1 m in this square (raw * 16 / 1125 = units of the file)
    const auto Y = [&](int l) { return (l - ty * 144000) * 16 / 125 * sy / (9 * 1024); };
    if (!have0) { lon0 = lon; lat0 = lat; have0 = true; return false; }
    const int px = X(lon), py = Y(lat);
    int dx = px - X(lon0), dy = py - Y(lat0);
    int go = dx > 3000 || dx < -3000 || dy > 3000 || dy < -3000 ? 100000 : root((u32)(dx * dx + dy * dy));
    if (go < 60) return false;                                       // under 6 m: the same place
    if (go > 2500) { lost(); lon0 = lon; lat0 = lat; have0 = true; return false; }   // a jump: begin anew
    if (go < 120 && have1) {                                         // the way it goes, over some 12 m
      const int ex = px - X(lon1), ey = py - Y(lat1), g = ex > 3000 || ex < -3000 || ey > 3000 || ey < -3000 ? 0 : root((u32)(ex * ex + ey * ey));
      if (g > go && g < 600) { dx = ex; dy = ey; go = g; }
    }
    lon1 = lon0; lat1 = lat0; have1 = true; lon0 = lon; lat0 = lat;
    const u32 key = (u32)ty << 16 | (u32)tx;
    if (key != tile && !load(key)) { ok = false; lost(); return false; }
    Cand w[kCand]; int nw = 0, least = 1 << 20, leastTail = 1 << 20;
    for (int i = 0; i < nc; i++) { if (c[i].s < least) least = c[i].s; if (c[i].tail && c[i].s < leastTail) leastTail = c[i].s; }
    if (!nc) least = 0;
    const auto add = [&](u32 id, int kind_, int cost, bool head, bool tail, u8 ev_, u8 side_, int far) {
      int s = least + (id == kNone ? 24 : nc ? 70 : 0);
      if (head && least + 6 < s) s = least + 6;
      if (leastTail + 6 < s) s = leastTail + 6;
      for (int i = 0; i < nc; i++) if (c[i].id == id && c[i].s < s) s = c[i].s;
      s += cost;
      for (int i = 0; i < nw; i++) if (w[i].id == id) { if (s < w[i].s) { w[i].s = s; w[i].tail = tail; w[i].ev = ev_; w[i].side = side_; w[i].far = far; } return; }
      int at = nw;
      if (nw == kCand) { at = 0; for (int i = 1; i < nw; i++) if (w[i].s > w[at].s) at = i; if (w[at].s <= s) return; } else nw++;
      w[at].id = id; w[at].s = s; w[at].kind = (u8)kind_; w[at].tail = tail; w[at].ev = ev_; w[at].side = side_; w[at].far = far;
    };
    add(kNone, PLAIN, 70, true, true, 0, 0, 0);                               // a road that is not in the file
    for (u32 o = 0; o + 11 <= len;) {
      const u8 *r = buf + o; const int m = r[1]; const u32 id = r[2] | (u32)r[3] << 8 | (u32)r[4] << 16;
      int ux = (short)(r[7] | r[8] << 8), uy = (short)(r[9] | r[10] << 8);
      const signed char *q = (const signed char *)(r + 11);
      o += 11 + (u32)(m - 1) * 2;
      if (m < 2 || o > len) break;
      int best = 1 << 20, bAlong = 0, along = 0; bool any = false;
      int ax = ux * sx / 1024, ay = uy * sy / 1024;
      for (int i = 0; i + 1 < m; i++) {
        ux += q[i * 2]; uy += q[i * 2 + 1];
        const int bx = ux * sx / 1024, by = uy * sy / 1024, vx = bx - ax, vy = by - ay, l = root((u32)(vx * vx + vy * vy));
        const int qx = px - ax, qy = py - ay;
        if (l > 0 && qx > -1400 && qx < 1400 && qy > -1400 && qy < 1400) {
          int t = (qx * vx + qy * vy) / l; t = t < 0 ? 0 : t > l ? l : t;   // 0.1 m along it
          const int ex = qx - vx * t / l, ey = qy - vy * t / l, d = root((u32)(ex * ex + ey * ey)), dot = (vx * dx + vy * dy) / l * 256 / go;
          if (d < 250 && dot > 205) { const int k = d * d / 225 + (256 - dot) * 2; if (k < best) { best = k; bAlong = along + t; any = true; } }
        }
        along += l; ax = bx; ay = by;
      }
      if (any) add(id, r[0] & 7, best, (r[0] & 8) && bAlong < 300, (r[0] & 16) && along - bAlong < 300, r[5], (u8)(r[0] >> 5 & 3), r[6] * 20 + along - bAlong);
    }
    int b = 0; for (int i = 1; i < nw; i++) if (w[i].s < w[b].s) b = i;
    int other = 400; for (int i = 0; i < nw; i++) if (w[i].kind != w[b].kind && w[i].s - w[b].s < other) other = w[i].s - w[b].s;
    margin = other;
    nc = 0; for (int i = 0; i < nw; i++) if (w[i].s - w[b].s < 400) { c[nc] = w[i]; c[nc].s -= w[b].s; if (nc != 0 && i == b) { const Cand x = c[0]; c[0] = c[nc]; c[nc] = x; } nc++; }
    int apart = 400; for (int i = 1; i < nc; i++) if (c[i].ev != c[0].ev && c[i].s < apart) apart = c[i].s;
    const int e = c[0].id != kNone && c[0].far < 3200 ? c[0].ev : 0;
    if (e != evWas) { evWas = e; evTimes = 0; } else if (evTimes < 9) evTimes++;
    ev = e && evTimes >= 1 && (apart >= 12 || ev == e) ? e : 0; side = c[0].side; evM = c[0].far / 10;
    const int k = c[0].kind;
    if (ev && evM < 45) due = ev == E_UP ? OVER : ev == E_UIN ? UNDER : ev == E_TIN ? TUNNEL : ev == E_DOWN || ev == E_UOUT || ev == E_TOUT || ev == E_JOIN ? PLAIN : due;
    else if (ev && evM > 60) due = -1;
    if (k == kind) { next = k; times = 0; }
    else { if (k != next) { next = k; times = 0; } ++times;   // where the file said that it would change here, the first clear sign is enough
      if (margin >= 20 && times >= 2 || due == k && margin >= 8) { kind = k; times = 0; due = -1; } }
    return true;
  }
};
}  // namespace roadkind
