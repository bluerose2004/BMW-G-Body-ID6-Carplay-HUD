// CPA_own v4.3, 상허니 (2026-12-31 09:14 "목적지 도착 200미터 전에는 미니맵을 띄우고 싶어. 순정처럼 말야", 10:16 "정확도를 높여봐"): the way ahead on a street map.
// The phone says how far its next step and the destination are and which way a step turns, never where: this finds the streets that this fits.
// Data: behind the road kinds in plugin/roadkind.bin, made by tools/streets.py from OpenStreetMap ((c) OpenStreetMap contributors, ODbL 1.0).
// How: every way through the map that runs along the last 90 m driven and goes on far enough is made (a tree of junctions), each gets a cost: how far
// from the way driven, how badly the phone's turns fit it (by angle and distance), junctions where it bends and the phone said nothing. The best one is told, with
// how much better it is than the best that ends elsewhere (margin). Our own code. Whole numbers only: lengths in 0.1 m, angles in 1/16 degree, costs x 256.
#pragma once
#include "roadkind.h"
namespace streets {
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned u32; typedef signed char s8;
struct P { int x, y; };
struct Turn { int d, want; bool round; int exit; };                  // 0.1 m from here on; degrees, + right; 35 = slightly, 180 = back; round: a roundabout,
//   // want: the way out against the way in, exit: the number of it, 0 = not told (상허니, 2027-01-02 07:31 "미니맵모드에서 회전과 회전교차로 방향 표시가 잘 안되")
const int kTiles = 4, kTile = 20480, kLinks = 3000, kNodes = 4096, kTree = 1600, kTrack = 11, kEnds = 160, kPts = 420, kStack = 700;
inline int iabs(int v) { return v < 0 ? -v : v; }
inline int len(int x, int y) { x = iabs(x); y = iabs(y); int s = 0; while (x > 30000 || y > 30000) { x >>= 1; y >>= 1; s++; } return roadkind::root((u32)(x * x) + (u32)(y * y)) << s; }
inline int ang(int x, int y) {                                       // 0 = north (+y), 90 = east (+x), 1/16 degree; 0.3 degree exact
  const int ax = iabs(x), ay = iabs(y); int lo = ax < ay ? ax : ay, hi = ax < ay ? ay : ax;
  if (!hi) return 0;
  while (hi > 200000) { hi >>= 1; lo >>= 1; }
  const int z = lo * 4096 / hi; int a = (z * 720 + (z * (4096 - z) >> 12) * 250) >> 12;
  if (ax > ay) a = 1440 - a;
  if (y < 0) a = 2880 - a;
  return x < 0 ? -a : a;
}
inline int dif(int a, int b) { int d = a - b; while (d > 2880) d -= 5760; while (d < -2880) d += 5760; return d; }
struct Par { int ta, td, bend, far, sig, rank, miss, wrong, unsaid, first, look, ok, shift; };
// first, wrong, inner (600), the 8 m (2027-01-02 19:33, 해솔: "주행 로그를 보고 오류가 없는지"): on roads of two carriageways the way lay on the other one 9.7 % of
// the time, since the head unit's place stands up to 15 m beside the road; now 0.7 %, and the way ahead is found more often. 230, 307, 102 and no metres before
const Par kPar = { 30, 120, 30, 450, 70, 154, 2304, 1200, 384, 1200, 3300, 768, 100 };
struct Map {
  roadkind::Io io; bool ok, tried; u32 dir, n, reads;                // dir: where the file's list of squares begins
  u32 key[kTiles]; u32 used[kTiles]; int tl[kTiles]; u32 tick; alignas(4) u8 buf[kTiles][kTile];
  // the streets round the car
  int olon, olat, ou, ov, sx, sy, cos16;                                  // the origin: raw and in the file's units; 0.1 m x 1024 a unit
  struct Link { const u8 *r; u16 a, b; int len; int x0, y0, x1, y1; } l[kLinks]; int nl; bool full;
  int nx[kNodes], ny[kNodes]; int head[kNodes]; int next[kLinks * 2]; int nn; u16 hash[8192];
  bool rd(void *p, u32 k) { u8 *q = (u8 *)p; while (k) { const long r = io.read_(io.fd, q, k); if (r <= 0) return false; q += r; k -= (u32)r; } return true; }
  bool at(u32 o) { return io.seek_(io.fd, (long)o, 0) == (long)o; }
  bool begin(roadkind::Io i) {
    io = i; ok = false; reads = 0; tick = 0; nl = 0; for (int t = 0; t < kTiles; t++) { key[t] = 0xffffffff; used[t] = 0; tl[t] = 0; }
    u32 h[2];
    if (io.fd < 0 || !at(0) || !rd(h, 8) || h[0] != 0x32444b52u || h[1] > (u32)roadkind::kMaxTiles) return false;
    u32 e[2]; if (!at(8 + h[1] * 8) || !rd(e, 8)) return false;
    const u32 s = (e[1] + 3) & ~3u;
    if (!at(s) || !rd(h, 8) || h[0] != 0x32525453u || !h[1] || h[1] > 60000) return false;      // no streets behind the road kinds: an older file
    dir = s + 8; n = h[1];
    return ok = true;
  }
  int tile(u32 k) {                                                  // its place in buf; -1: not to be read
    tick++;
    int o = 0; for (int t = 0; t < kTiles; t++) { if (key[t] == k) { used[t] = tick; return t; } if (used[t] < used[o]) o = t; }
    key[o] = 0xffffffff; tl[o] = 0;
    u32 a = 0, b = n, e[4];
    while (a < b) { const u32 m = (a + b) >> 1; if (!at(dir + m * 8) || !rd(e, 4)) return -1; if (e[0] < k) a = m + 1; else b = m; }
    if (!at(dir + a * 8) || !rd(e, 16)) { if (a < n) return -1; e[0] = 0xffffffff; }
    if (a < n && e[0] == k) {
      if (e[3] <= e[1] || e[3] - e[1] > (u32)kTile || !at(e[1]) || !rd(buf[o], e[3] - e[1])) return -1;
      tl[o] = (int)(e[3] - e[1]); reads++;
    }
    key[o] = k; used[o] = tick;
    return o;
  }
  int X(int u) const { return (u - ou) * sx / 1024; }
  int Y(int v) const { return (v - ov) * sy / 1024; }
  P local(int lon, int lat) const { const P p = { (int)((long long)((lon - olon) * 1238 / 1024) * cos16 >> 16) / 10, (lat - olat) / 16 * 1233 / 640 }; return p; }
  void raw(P p, int &lon, int &lat) const { lat = olat + p.y * 1024 / 123; lon = olon + p.x * 65536 / cos16 * 10240 / 1238; }
  void origin(int lon, int lat) {
    olon = lon / 1125 * 1125; olat = lat / 1125 * 1125; ou = lon / 1125 * 16; ov = lat / 1125 * 16;
    const int d = (lat - 304128000) / 9216;                            // thousandths of a degree from 33 on
    cos16 = 54963 - d * 623 / 1000 - d * (d / 100) / 1195; sy = 8668; sx = 8697 * (cos16 >> 4) >> 12;
  }
  int node(int u, int v) {
    u32 h = ((u32)u * 40503u ^ (u32)v * 30011u) >> 3 & 8191;
    for (; hash[h]; h = (h + 1) & 8191) { const int i = hash[h] - 1; if (nx[i] == u && ny[i] == v) return i; }
    if (nn >= kNodes) return -1;
    hash[h] = (u16)(nn + 1); nx[nn] = u; ny[nn] = v; head[nn] = -1; return nn++;
  }
  // the streets within half (0.1 m) of a place
  bool around(int lon, int lat, int half, int smallest = 4) {         // smallest: the last class of street taken
    if (!ok || lon < 1116000000 || lon > 1217000000 || lat < 304200000 || lat > 360000000) return false;
    origin(lon, lat); nl = nn = 0; full = false;
    for (int i = 0; i < 8192; i++) hash[i] = 0;
    const int du = half * 1024 / sx + 1, dv = half * 1024 / sy + 1;
    int t[kTiles], nt = 0;
    for (int ty = (ov - dv) >> 11; ty <= (ov + dv) >> 11; ty++) for (int tx = (ou - du) >> 11; tx <= (ou + du) >> 11; tx++) {
      if (nt >= kTiles) break;
      const u32 k = (u32)ty << 16 | (u32)tx; const int g = tile(k); if (g < 0) { ok = false; return false; }
      bool twice = false; for (int i = 0; i < nt; i++) twice = twice || t[i] == g; if (!twice) t[nt++] = g;
    }
    for (int i = 0; i < nt; i++) {
      const int tx = (int)(key[t[i]] & 0xffff) << 11, ty = (int)(key[t[i]] >> 16) << 11;
      for (int o = 0; o + 6 <= tl[t[i]];) {
        const u8 *r = buf[t[i]] + o; const u32 w = word(r); const int m = (int)(w >> 27) + 1; o += 4 + (m - 1) * 2;
        if (m < 2 || o > tl[t[i]]) break;
        if ((int)(w >> 22 & 7) > smallest && (w >> 22 & 7) != 5) continue;
        int u = tx + (int)(w & 2047), v = ty + (int)(w >> 11 & 2047); const int u0 = u, v0 = v; int a0 = u, a1 = u, b0 = v, b1 = v;
        const s8 *q = (const s8 *)(r + 4);
        for (int j = 0; j + 1 < m; j++) { u += q[j * 2]; v += q[j * 2 + 1]; if (u < a0) a0 = u; if (u > a1) a1 = u; if (v < b0) b0 = v; if (v > b1) b1 = v; }
        if (a1 < ou - du || a0 > ou + du || b1 < ov - dv || b0 > ov + dv) continue;
        const u32 kb = (u32)(v >> 11) << 16 | (u32)(u >> 11);              // it stands in the squares of both its ends: taken once, from the lower one
        if (kb != key[t[i]]) { bool other = false; for (int j = 0; j < nt; j++) other = other || key[t[j]] == kb; if (other && kb < key[t[i]]) continue; }
        if (nl >= kLinks) { full = true; break; }
        Link &L = l[nl]; const int a = node(u0, v0), b = node(u, v); if (a < 0 || b < 0) { full = true; break; }
        L.r = r; L.a = (u16)a; L.b = (u16)b; L.x0 = X(a0); L.x1 = X(a1); L.y0 = Y(b0); L.y1 = Y(b1);
        L.len = 0; int px = X(u0), py = Y(v0); u = u0; v = v0;
        for (int j = 0; j + 1 < m; j++) { u += q[j * 2]; v += q[j * 2 + 1]; const int x = X(u), y = Y(v); L.len += len(x - px, y - py); px = x; py = y; }
        next[nl * 2] = head[a]; head[a] = nl * 2; next[nl * 2 + 1] = head[b]; head[b] = nl * 2 + 1;
        nl++;
      }
    }
    return true;
  }
  static u32 word(const u8 *r) { return r[0] | (u32)r[1] << 8 | (u32)r[2] << 16 | (u32)r[3] << 24; }
  // a link's points, end to end (e & 1: the other way round); how many
  int points(int e, P *p, int most) const {
    const Link &L = l[e >> 1]; const int m = (L.r[3] >> 3) + 1; const s8 *q = (const s8 *)(L.r + 4);
    if (m > most) return 0;
    int u = nx[L.a], v = ny[L.a];
    for (int j = 0; j < m; j++) { const P w = { X(u), Y(v) }; p[e & 1 ? m - 1 - j : j] = w; if (j + 1 < m) { u += q[j * 2]; v += q[j * 2 + 1]; } }
    return m;
  }
  int cls(int e) const { const int c = word(l[e >> 1].r) >> 22 & 7; return c == 5 ? 2 : c; }
  bool ring(int e) const { return (word(l[e >> 1].r) >> 22 & 7) == 5; }      // of a roundabout
  bool wrong(int e) const { return (word(l[e >> 1].r) >> 25 & 3) == (e & 1 ? 1u : 2u); }
  bool one(int e) const { return (word(l[e >> 1].r) >> 25 & 3) == (e & 1 ? 2u : 1u) && !ring(e); }
  int from(int e) const { return e & 1 ? l[e >> 1].b : l[e >> 1].a; }
  int to(int e) const { return e & 1 ? l[e >> 1].a : l[e >> 1].b; }
};
// a way of points and how far along each is
struct Line {
  P p[kPts]; int s[kPts]; int n;
  P at(int d) const {
    if (d <= 0) return p[0]; if (d >= s[n - 1]) return p[n - 1];
    int a = 0, b = n - 1; while (b - a > 1) { const int m = (a + b) >> 1; if (s[m] <= d) a = m; else b = m; }
    const int g = s[b] - s[a]; if (g <= 0) return p[a];
    const P r = { p[a].x + (p[b].x - p[a].x) * (d - s[a]) / g, p[a].y + (p[b].y - p[a].y) * (d - s[a]) / g }; return r;
  }
  int head(int a, int b) const { const P u = at(a), v = at(b); return ang(v.x - u.x, v.y - u.y); }
};
struct Found { int n, cost, margin, t0, tries, ends; bool capped; int spot, out, then; };   // then: the second turn, -1 none.   // spot: where on the line the first turn is, -1 none; out: where it is over (a roundabout's way out)
//   // n 0: nothing; t0: where on the line the car is
struct Finder {
  struct Node { short edge, up; int s, cost; u8 d[kTrack]; } t[kTree]; int nt;
  short stack[kStack]; short end[kEnds]; Line w, best; P e[kEnds]; int c[kEnds];
  P startAt[24]; int startK[24]; int ns;
  int tl[kTrack]; int nk; int most;                            // most: how many pieces of street a search may look at (set by who asks)
  void lay(Node &a, const P *trk, const P *p, int m, int s0, bool own = false) const {   // the way driven beside this piece
    int s = s0;
    for (int i = 0; i + 1 < m; i++) {
      const int vx = p[i + 1].x - p[i].x, vy = p[i + 1].y - p[i].y, L = len(vx, vy); if (L <= 0) continue;
      for (int k = 0; k < nk; k++) {
        if (tl[k] < s - 250 || tl[k] > s + L + 250) continue;
        const int qx = trk[k].x - p[i].x, qy = trk[k].y - p[i].y; if (iabs(qx) > 6000 || iabs(qy) > 6000) continue;
        int f = (qx * vx + qy * vy) / L; f = f < 0 ? 0 : f > L ? L : f;
        if (iabs(s + f - tl[k]) >= 250) continue;
        int d = len(qx - vx * f / L, qy - vy * f / L) * 2 / 5; if (d > 255) d = 255;      // quarters of a metre
        if (own) { d -= 32;   // a one-way street driven the right way: 8 m nearer
          if (d < 0) d = 0; }
        if (d < a.d[k]) a.d[k] = (u8)d;
      }
      s += L;
    }
  }
  int along(const Node &a, const Par &q) const {                     // x 256
    int m = 0, k = 0;
    for (int i = 0; i < nk; i++) { if (tl[i] > a.s - 30) break; int z = a.d[i] * 25 * 256 / 10 / q.sig; if (z > 1280) z = 1280; m += z * z >> 8; k++; }
    return k ? m / k : 0;
  }
  int build(const Map &g, int i) {                                    // the tree's branch as a line
    short id[64]; int k = 0; for (int j = i; j >= 0 && k < 64; j = t[j].up) id[k++] = (short)j;
    w.n = 0;
    for (k--; k >= 0; k--) {
      P p[256]; const Node &a = t[id[k]]; int m = g.points(a.edge, p, 256), f = 0;
      if (a.up < 0) { f = startK[a.cost >> 24 & 31]; p[f] = startAt[a.cost >> 24 & 31]; }
      for (int j = w.n ? f + 1 : f; j < m; j++) {
        if (w.n >= kPts) return 0;
        w.p[w.n] = p[j]; w.s[w.n] = w.n ? w.s[w.n - 1] + len(p[j].x - w.p[w.n - 1].x, p[j].y - w.p[w.n - 1].y) : 0; w.n++;
      }
    }
    return w.n;
  }
  P back(const Map &g, int i, int d) const {                          // the place d before the end of a branch
    for (;;) {
      const Node &a = t[i]; P p[256]; const int m = g.points(a.edge, p, 256); int f = 0;
      if (a.up < 0) { f = startK[a.cost >> 24 & 31]; p[f] = startAt[a.cost >> 24 & 31]; }
      for (int j = m - 1; j > f; j--) {
        const int vx = p[j - 1].x - p[j].x, vy = p[j - 1].y - p[j].y, L = len(vx, vy);
        if (L >= d && L > 0) { const P r = { p[j].x + vx * d / L, p[j].y + vy * d / L }; return r; }
        d -= L;
      }
      if (a.up < 0) return p[f];
      i = a.up;
    }
  }
  static int cost(const Node &a) { return a.cost & 0xffffff; }
  Found once(const Map &g, const P *trk, int nTrk, int goal, const Turn *tu, int nTu, const Par &q) {
    Found r = { 0, 0, 0, 0, 0, 0, false, -1, -1, -1 };
    nk = nTrk; tl[0] = 0; for (int i = 1; i < nk; i++) tl[i] = tl[i - 1] + len(trk[i].x - trk[i - 1].x, trk[i].y - trk[i - 1].y);
    const int T0 = tl[nk - 1], total = T0 + goal, hd = ang(trk[nk > 3 ? 3 : nk - 1].x - trk[0].x, trk[nk > 3 ? 3 : nk - 1].y - trk[0].y);
    int D[3], ne = 0, sp = 0; for (int i = 0; i < nTu; i++) D[i] = T0 + tu[i].d + q.shift;
    nt = ns = 0;
    for (int i = 0; i < g.nl && ns < 24; i++) {
      const Map::Link &L = g.l[i]; if (L.x0 > trk[0].x + 300 || L.x1 < trk[0].x - 300 || L.y0 > trk[0].y + 300 || L.y1 < trk[0].y - 300) continue;
      for (int o = 0; o < 2 && ns < 24; o++) {
        P p[256]; const int m = g.points(i * 2 + o, p, 256); int bd = 280, bk = -1; P bp = { 0, 0 };
        for (int k = 0; k + 1 < m; k++) {
          const int vx = p[k + 1].x - p[k].x, vy = p[k + 1].y - p[k].y, l = len(vx, vy), qx = trk[0].x - p[k].x, qy = trk[0].y - p[k].y; if (l <= 0) continue;
          if (iabs(qx) > l + 300 || iabs(qy) > l + 300) continue;
          int f = (qx * vx + qy * vy) / l; f = f < 0 ? 0 : f > l ? l : f;
          const P z = { p[k].x + vx * f / l, p[k].y + vy * f / l }; const int d = len(trk[0].x - z.x, trk[0].y - z.y);
          if (d < bd && iabs(dif(ang(vx, vy), hd)) < 800) { bd = d; bk = k; bp = z; }
        }
        if (bk < 0 || nt >= kTree) continue;
        startAt[ns] = bp; startK[ns] = bk;
        Node &a = t[nt]; a.edge = (short)(i * 2 + o); a.up = -1; a.cost = (g.wrong(a.edge) ? q.first : 0) | ns << 24; for (int k = 0; k < kTrack; k++) a.d[k] = 255;
        ns++; p[bk] = bp; a.s = 0; for (int k = bk; k + 1 < m; k++) a.s += len(p[k + 1].x - p[k].x, p[k + 1].y - p[k].y);
        lay(a, trk, p + bk, m - bk, 0, g.one(a.edge)); stack[sp++] = (short)nt++;
      }
    }
    while (sp) {
      if (r.tries >= most) { r.capped = true; break; }
      const int i = stack[--sp]; r.tries++;
      const Node a = t[i]; const int tc = along(a, q);
      if (tc > 1536) continue;
      if (a.s >= total) { if (ne < kEnds) end[ne++] = (short)i; else r.capped = true; continue; }
      bool nearT = false, uturn = false; for (int k = 0; k < nTu; k++) if (a.s > D[k] - q.far - 150 && a.s < D[k] + q.far + (tu[k].round ? 1500 : 150)) { nearT = true; if (iabs(tu[k].want) > 150 && !tu[k].round) uturn = true; }
      const P z = back(g, i, 0), y = back(g, i, 120); const int h0 = ang(z.x - y.x, z.y - y.y);
      int e_[12], x_[12], m = 0, b = 9999;
      for (int e = g.head[g.to(a.edge)]; e >= 0 && m < 12; e = g.next[e]) {
        if (e == (a.edge ^ 1) && !uturn) continue;
        if (g.ring(e) && g.wrong(e)) continue;                        // nobody drives a roundabout the other way round
        bool been = false; for (int j = i; j >= 0 && !been; j = t[j].up) been = t[j].edge == e; if (been) continue;
        P p[256]; const int k = g.points(e, p, 256); if (k < 2) continue;
        int s = 0, j = 1; P f = p[k - 1];
        for (; j < k; j++) { const int L = len(p[j].x - p[j - 1].x, p[j].y - p[j - 1].y); if (s + L >= 120 && L > 0) { f.x = p[j - 1].x + (p[j].x - p[j - 1].x) * (120 - s) / L; f.y = p[j - 1].y + (p[j].y - p[j - 1].y) * (120 - s) / L; break; } s += L; }
        e_[m] = e; x_[m] = iabs(dif(ang(f.x - p[0].x, f.y - p[0].y), h0)); if (x_[m] < b) b = x_[m]; m++;
      }
      if (!m) { if (total - a.s < 250) { if (ne < kEnds) { t[i].cost += 256; end[ne++] = (short)i; } else r.capped = true; } continue; }
      for (int k = m - 1; k >= 0; k--) {
        const int e = e_[k], up = g.cls(e) - g.cls(a.edge); const bool odd = g.wrong(e) && !g.wrong(a.edge); int more;
        if (a.s < T0 - 50) more = g.wrong(e) ? 600 : 0;
        else {
          more = odd ? q.wrong : 0;
          if (!nearT) {
            if (x_[k] > b + 720 || x_[k] > 1600) continue;
            const int v = (x_[k] - b) * 16 / q.bend; more += (v * v >> 8) * 8 / 5 + (up > 0 ? up * q.rank : 0);      // ((deg) / bend)^2 x 1.6 x 256
          } else more += up > 0 ? up * q.rank * 35 / 100 : 0;
        }
        if (nt >= kTree || sp >= kStack) { r.capped = true; break; }
        Node &c_ = t[nt]; c_ = a; c_.edge = (short)e; c_.up = (short)i; c_.cost = cost(a) + more;
        if (a.s < T0 + 260) { P p[256]; const int j = g.points(e, p, 256); lay(c_, trk, p, j, a.s, g.one(e)); }
        c_.s = a.s + g.l[e >> 1].len; stack[sp++] = (short)nt++;
      }
    }
    int bc = 0x7fffffff;
    for (int i = 0; i < ne; i++) {
      c[i] = 0x7fffffff; const Node &a = t[end[i]];
      if (!build(g, end[i])) continue;
      const int last = w.s[w.n - 1], top = total < last ? total : last; int m = 0, used = T0 - 200, spot[3], np = 0, over = -1;
      for (int k = 0; k < nTu; k++) {
        if (D[k] > total - 60) break;
        int b = q.miss, bs = D[k]; const int want = tu[k].want * 16;
        if (tu[k].round) {                                             // onto the ring, out of it: the angle between the two, and which way out it is
          int in = -1, out = -1, exits = 0;
          for (int j = end[i]; j >= 0; j = t[j].up) {                  // from the end back: the ring nearest to where the phone says it is
            if (!g.ring(t[j].edge)) continue;
            int o1 = t[j].s, n1 = 0, s0 = o1;
            for (; j >= 0 && g.ring(t[j].edge); j = t[j].up) {
              bool way = false; for (int x = g.head[g.to(t[j].edge)]; x >= 0; x = g.next[x]) way = way || (!g.ring(x) && !g.wrong(x)); if (way) n1++;
              s0 = t[j].up >= 0 ? t[t[j].up].s : 0;
            }
            if (s0 > used && iabs(s0 - D[k]) < 600 && (in < 0 || iabs(s0 - D[k]) < iabs(in - D[k]))) { in = s0; out = o1; exits = n1; }
            if (j < 0) break;
          }
          if (in >= 0) {
            if (out + 200 > last) b = 1024;                            // still in it where the way ends
            else {
              int o = iabs(dif(dif(w.head(out + 60, out + 260 < last ? out + 260 : last), w.head(in - 260, in - 60)), want)) - 240; const bool told = tu[k].want < 800; if (o < 0 || !told) o = 0;
              int u = o * 16 / 40; if (u > 768) u = 768; const int f = (in - D[k]) * 256 / 300;
              b = (u * u >> 8) + (int)((u32)(f * f) >> 8); if (tu[k].exit > 0) { const int e1 = iabs(exits - tu[k].exit); b += (e1 > 2 ? 2 : e1) * (told ? 200 : 500); }
            }
            m += b; used = out; if (!np) over = out; spot[np++] = in; continue;
          }
          m += 256; if (tu[k].want > 800) { m += q.miss / 2; continue; }    // no ring there: a crossing with something in its middle
        }
        for (int s = D[k] - q.far > used + 60 ? D[k] - q.far : used + 60; s <= D[k] + q.far; s += 40) {
          if (s > last - 60) break;
          const int v = dif(w.head(s + 20, s + 220), w.head(s - 220, s - 20)); int o;
          if (iabs(tu[k].want) > 150) o = iabs(iabs(v) - 2880);
          else if (iabs(tu[k].want) == 35) { const int z = want < 0 ? -v : v; o = z < 240 ? (z < -240 ? 960 : (240 - z) * 2) : z > 1120 ? z - 1120 : 0; }
          else { o = iabs(v - want) - 400; if (o < 0) o = 0; }
          int u = o * 16 / q.ta; if (u > 768) u = 768; const int f = (s - D[k]) * 256 / q.td, x = (u * u >> 8) + (int)((u32)(f * f) >> 8);
          if (x < b) { b = x; bs = s; }
        }
        // 상허니 (2027-01-02 15:51 "신호대기로 정차하니 미니맵이 유턴 표시로 바뀌었음"): over a road of two carriageways a left turn has two bends some 15 m apart; taken at both
        // the way came back beside itself, and the angle was measured between the two. Seen from 35 m before to 35 m behind it is no turn about
        if (!tu[k].round && iabs(tu[k].want) < 130 && !(k + 1 < nTu && tu[k + 1].d - tu[k].d < 900)) {
          const int z0 = bs - 550 > 0 ? bs - 550 : 0, z1 = bs + 550 < last ? bs + 550 : last;
          if (bs - 300 - z0 > 60 && z1 - bs - 300 > 60) { const int v = dif(w.head(bs + 300, z1), w.head(z0, bs - 300)); if (iabs(v) > 2240 && iabs(iabs(v) - iabs(want)) > 800) m += 1536; }
        }
        m += b; used = bs; if (!np) over = bs; spot[np++] = bs;
      }
      for (int j = end[i]; t[j].up >= 0; j = t[j].up) {                   // junctions where it bends and nobody said so
        const int x = t[t[j].up].s; if (x <= T0 - 30 || x >= top - 100 || g.ring(t[j].edge) || g.ring(t[t[j].up].edge)) continue;
        const int v = dif(w.head(x + 10, x + 140), w.head(x - 140, x - 10)); if (iabs(v) <= 880) continue;
        bool said = false; for (int k = 0; k < np; k++) if (iabs(x - spot[k]) < 260 && ((tu[k].want > 0) == (v > 0) || iabs(tu[k].want) > 150)) said = true;
        if (!said) m += g.cls(t[j].edge) == 4 ? q.unsaid / 2 : q.unsaid;
      }
      c[i] = cost(a) + m + along(a, q) * 11 / 5; e[i] = w.at(total);
      if (c[i] < bc) { bc = c[i]; best = w; r.n = w.n; r.spot = np ? spot[0] : -1; r.then = np > 1 ? spot[1] : -1; r.out = over; }
    }
    if (!r.n) return r;
    r.cost = bc; r.t0 = T0; r.ends = ne; r.margin = 2304;
    const P z = best.at(total);
    for (int i = 0; i < ne; i++) if (c[i] != 0x7fffffff && len(e[i].x - z.x, e[i].y - z.y) > 250 && c[i] - bc < r.margin) r.margin = c[i] - bc;
    return r;
  }
  // trk: places driven, oldest first, some 9 m apart, the last is now
  Found find(const Map &g, const P *trk, int n, int goal, const Turn *tu, int nTu, const Par &q = kPar) {
    int far = goal; if (nTu > 1 && tu[1].d + 350 <= q.look && tu[1].d + 350 > goal) far = tu[1].d + 350;
    Found b = { 0, 0, 0, 0, 0, 0, false, -1, -1, -1 }; alignas(8) static Line keep; int tries = 0;
    for (int o = 0; o < 3; o++) {
      const int m = o == 0 ? n : o == 1 ? (n + 2) * 3 / 5 : (n + 2) / 3; if (m < 3 || (o && m >= n)) continue;
      for (int f = 0; f < (far > goal ? 2 : 1); f++) {
        Found r = once(g, trk + n - m, m, f || far == goal ? goal : far, tu, nTu, q); tries += r.tries;
        if (!r.n) continue;
        r.cost += o * 180 + (f ? 384 : 0);
        if (r.capped && tries >= most) { b = r; keep = best; b.tries = tries; best = keep; return b; }   // too many ways: no second look
        const bool good = r.cost < q.ok;
        if (!b.n || r.cost < b.cost) { b = r; keep = best; }
        if (good) { b.tries = tries; best = keep; return b; }
      }
    }
    b.tries = tries; if (b.n) best = keep;
    return b;
  }
};
}  // namespace streets
