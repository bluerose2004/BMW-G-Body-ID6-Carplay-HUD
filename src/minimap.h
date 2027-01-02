// CPA_own v4.3, 상허니 (2026-12-31 09:14 "목적지 도착 200미터 전에는 미니맵을 띄우고 싶어. 순정처럼 말야", 09:38 "목적지 설정하면 자동으로 불러오게 해",
// 10:23 "4.3으로 만들어줘"): when the mini map is shown and what is on it. streets.h finds the way each second; here what it said second after second is
// put together (one second alone was wrong by 167 m once in 271, together 14 m at the most: eight arrivals of 25 to 30 December), and the car glides
// along the way between two places of the head unit's navigation. No place is written into a log. Our own code, whole numbers only.
#pragma once
#include "streets.h"
namespace minimap {
using streets::P; using streets::iabs; using streets::len; using streets::ang; using streets::dif;
typedef unsigned u32; typedef unsigned short u16; typedef unsigned char u8;
const int kVotes = 25, kRoadPts = 1400, kRoads = 420, kRing = 24, kArriveM = 300 /* 상허니 (2026-12-31 15:11 "목적지 도착전 미니맵은 300미터 전에서 나와야 할 것 같아"), 200 before */, kLeaveM = 350, kTurnM = 150;
struct Phone { bool route; int want, dist, nwant, nstep, rem; };      // want: degrees as in streets.h, 0 = no turn to be shown; metres; nstep -1: no step after it
// a roundabout as a want: its way out's angle and number in one; no angle but a number: the number alone counts (999)
const int kRound = 10000, kAlone = 1 << 24;
inline int roundabout(int angle, int exit) { return kRound + (!angle && exit > 0 ? 999 : angle < -180 ? 0 : angle > 180 ? 360 : angle + 180) + (exit > 0 && exit < 20 ? exit : 0) * 1000; }
inline streets::Turn turn(int d, int want) { const bool r = want >= kRound; const streets::Turn t = { d, r ? (want - kRound) % 1000 - 180 : want, r, r ? (want - kRound) / 1000 : 0 }; return t; }
// what is drawn: the way and the streets in 0.1 m round (olon, olat)
struct View {
  int n, spot, out, end, then; P p[streets::kPts]; int s[streets::kPts];          // spot: the turn, -1 none; out: where it is over (a roundabout's way out); end: how far the way goes (the destination, or past the turn)
  P rp[kRoadPts]; u16 rs[kRoads + 1]; int nr;                           // the streets, one after the other
  P rq[kRoadPts]; u8 rw[kRoads];                                        // v4.5: the place on the other carriageway over against it, x kAlone: none; rw: 1 one-way along its points, 2 against them, 0 both ways
  int olon, olat, cos16;
  P local(int lon, int lat) const { const P q = { (int)((long long)((lon - olon) * 1238 / 1024) * cos16 >> 16) / 10, (lat - olat) / 16 * 1233 / 640 }; return q; }
  P at(int d) const {
    if (d <= 0) return p[0]; if (d >= s[n - 1]) return p[n - 1];
    int a = 0, b = n - 1; while (b - a > 1) { const int m = (a + b) >> 1; if (s[m] <= d) a = m; else b = m; }
    const int g = s[b] - s[a]; if (g <= 0) return p[a];
    const P r = { p[a].x + (p[b].x - p[a].x) * (d - s[a]) / g, p[a].y + (p[b].y - p[a].y) * (d - s[a]) / g }; return r;
  }
  int near(P q, int lo, int hi, int &off) const {                       // where on the way a place is, between lo and hi; how far off it
    int bs = -1; off = 1 << 20;
    for (int i = 0; i + 1 < n; i++) {
      if (s[i + 1] < lo || s[i] > hi) continue;
      const int vx = p[i + 1].x - p[i].x, vy = p[i + 1].y - p[i].y, L = s[i + 1] - s[i], qx = q.x - p[i].x, qy = q.y - p[i].y; if (L <= 0 || iabs(qx) > 9000 || iabs(qy) > 9000) continue;
      int f = (qx * vx + qy * vy) / L; f = f < 0 ? 0 : f > L ? L : f; const int d = len(qx - vx * f / L, qy - vy * f / L);
      if (d < off) { off = d; bs = s[i] + f; }
    }
    return bs;
  }
};
// what the picture is told: the way or only the streets, the car on it, which way is up, how large
enum { FREE, AHEAD, TURN, END };
struct Scene { const View *v; int kind, s; P car; int head, zoom; bool line; int left, range, low; bool there; P pin; };   // there, pin (v4.3): the map stays up to the destination; the destination where only the streets are drawn
   // range: metres to be seen ahead by the speed; low: 0..256, how far down the car stands without a way
//   // line: there is a way; s: the car on it; left: metres to the destination
struct Votes {
  struct V { int lon, lat, w; } v[kVotes]; int n, at;
  void none() { n = at = 0; }
  void add(int lon, int lat, int w, bool fade) { if (fade) for (int i = 0; i < n; i++) v[i].w = v[i].w * 10 / 16;   // a turn: what was said from farther off counts less and less
    v[at] = { lon, lat, w }; at = (at + 1) % kVotes; if (n < kVotes) n++; }
  // the place most of them mean, within 30 m; false: not agreed upon
  bool agreed(const View &o, P &q) const {
    if (n < 2) return false;
    P l[kVotes]; int all = 0, bm = -1, bi = 0;
    for (int i = 0; i < n; i++) { l[i] = o.local(v[i].lon, v[i].lat); all += v[i].w; }
    for (int i = 0; i < n; i++) { int m = 0; for (int j = 0; j < n; j++) if (iabs(l[i].x - l[j].x) < 300 && iabs(l[i].y - l[j].y) < 300 && len(l[i].x - l[j].x, l[i].y - l[j].y) < 300) m += v[j].w; if (m > bm) { bm = m; bi = i; } }
    if (bm * 10 < all * 5) return false;
    int x[9], y[9], k = 0;                                              // the middle one of the newest nine
    for (int a = 0; a < n && k < 9; a++) { const int i = (at - 1 - a + 2 * kVotes) % kVotes; if (i >= n || len(l[i].x - l[bi].x, l[i].y - l[bi].y) >= 300) continue; int j = k; while (j > 0 && x[j - 1] > l[i].x) { x[j] = x[j - 1]; j--; } x[j] = l[i].x; j = k; while (j > 0 && y[j - 1] > l[i].y) { y[j] = y[j - 1]; j--; } y[j] = l[i].y; k++; }
    q.x = x[k / 2]; q.y = y[k / 2];
    return true;
  }
};
// one mini map: to the destination, or past the next turn
struct Side {
  View v; Votes votes; bool on; u32 tLost, tSolve, tOn; int mLon, mLat, dist, off; P pin; int sFix, sShow; u32 tShow, tKeep;
  void clear() { v.n = 0; votes.none(); on = false; tLost = 0; tSolve = 0; off = 0; dist = 0; sShow = sFix = 0; tShow = tKeep = 0; mLon = mLat = 0; }
};
struct Mini {
  streets::Map map; streets::Finder find; Side to, turn, ahead; View open; int oLon, oLat, oR, fx, fy, sx, sy, sure; int range16; u32 tRange; u32 tFree, tLoad; Scene scene;
  int rLon[kRing], rLat[kRing]; int nr; int lon, lat; u32 tFix; int solves, tries; int head, zoom; bool any; u32 tHead; bool atEnd; u32 tFar, tPast; int pLon, pLat; bool pin; u32 tStood, tNext; int lean;
  void clear() { to.clear(); turn.clear(); ahead.clear(); open.n = open.nr = 0; oLon = oLat = 0; tFree = tLoad = 0; sx = sy = 0; sure = 0; oR = 0; range16 = 0; tRange = 0; nr = 0; tFix = 0; lon = lat = 0; any = false; solves = tries = 0; atEnd = pin = false; tFar = tPast = tStood = tNext = 0; lean = 0; }
  bool begin(roadkind::Io io) { clear(); return map.begin(io); }
  // no directions and no map wanted: the next route begins afresh, not with the last one's destination
  void rest() { if (!atEnd && !to.v.n) return; to.clear(); turn.clear(); ahead.clear(); atEnd = pin = any = false; tFar = 0; }
  // a new place of the car
  void fix(int lo, int la, u32 now) {
    if (nr) {
      const int dx = iabs(lo - rLon[nr - 1]) / 100, dy = iabs(la - rLat[nr - 1]) / 83;       // about metres
      if (dx + dy > 400) { clear(); }                                    // somewhere else at once
      else if (dx * dx + dy * dy < 16) { lon = lo; lat = la; tFix = now ? now : 1; seen(to); seen(turn); seen(ahead); return; }
    }
    if (nr == kRing) { for (int i = 1; i < kRing; i++) { rLon[i - 1] = rLon[i]; rLat[i - 1] = rLat[i]; } nr--; }
    rLon[nr] = lo; rLat[nr] = la; nr++; lon = lo; lat = la; tFix = now ? now : 1; seen(to); seen(turn); seen(ahead);
  }
  void seen(Side &a) {
    if (!a.v.n) return;
    int o; const P q = a.v.local(lon, lat); int s = a.v.near(q, a.sFix - 300, a.sFix + 900, o);
    if (o > 250) { int o2; const int s2 = a.v.near(q, 0, 1 << 28, o2); if (o2 < o) { s = s2; o = o2; } }
    // 상허니 (log of 2027-01-02 18:26:59, 23 m before a turn): the car had left the way shown, the map went for half a second and came back with the right one. A
    // turn's map now stays 1.5 s (step) for the right one to take its place
    if (o > 250) { if (++a.off >= 3) { if (&a != &turn) a.clear(); else if (!a.tLost) a.tLost = tFix; } return; }   // not on this way (any more)
    a.off = 0; a.tLost = 0; a.sFix = s;
  }
  // the way driven, some 9 m apart, the newest last
  int track(P *t) const {
    P l[kRing]; int k = 0, d = 0, want = 0; P out[streets::kTrack]; int m = 0;
    for (int i = 0; i < nr; i++) l[k++] = map.local(rLon[i], rLat[i]);
    const P now = map.local(lon, lat); if (!k || l[k - 1].x != now.x || l[k - 1].y != now.y) { if (k < kRing) l[k++] = now; else l[k - 1] = now; }
    out[m++] = l[k - 1]; want = 90;
    for (int i = k - 1; i > 0 && m < streets::kTrack; i--) {
      const int L = len(l[i - 1].x - l[i].x, l[i - 1].y - l[i].y);
      while (d + L >= want && L > 0 && m < streets::kTrack) { const P q = { l[i].x + (l[i - 1].x - l[i].x) * (want - d) / L, l[i].y + (l[i - 1].y - l[i].y) * (want - d) / L }; out[m++] = q; want += 90; }
      d += L;
    }
    for (int i = 0; i < m; i++) t[i] = out[m - 1 - i];
    return m;
  }
  // the streets round the way (or, without one, round the car), for the picture
  void roads(View &o, int most = 4) {                                   // most: the smallest class of street still drawn
    o.nr = 0; int k = 0; o.rs[0] = 0;
    int x0 = 1 << 28, x1 = -x0, y0 = x0, y1 = -x0; if (!o.n) { x0 = y0 = -(oR * 10); x1 = y1 = oR * 10; } for (int i = 0; i < o.n; i++) { if (o.p[i].x < x0) x0 = o.p[i].x; if (o.p[i].x > x1) x1 = o.p[i].x; if (o.p[i].y < y0) y0 = o.p[i].y; if (o.p[i].y > y1) y1 = o.p[i].y; }
    for (int c = 0; c <= most; c++) for (int i = 0; i < map.nl; i++) {        // the larger ones first
      const streets::Map::Link &L = map.l[i]; if (map.cls(i * 2) != c || L.x1 < x0 - 1500 || L.x0 > x1 + 1500 || L.y1 < y0 - 1500 || L.y0 > y1 + 1500) continue;
      if (c == 4 && L.len < 250 && o.n) continue;
      const int m = (L.r[3] >> 3) + 1; if (o.nr >= kRoads || k + m > kRoadPts) return;
      map.points(i * 2, o.rp + k, m); for (int j = 0; j < m; j++) o.rq[k + j].x = kAlone;
      o.rw[o.nr] = (u8)(c <= 3 && !map.ring(i * 2) ? streets::Map::word(L.r) >> 25 & 3 : 0); k += m; o.rs[++o.nr] = (u16)k;
    }
    both(o);
  }
  // 상허니 (2027-01-02 19:05 "대도로 같은 경우 차선이 2개로 나타났어"): a wide road is two one-way streets on the map. To each point of one the place over against it on
  // the other, 4 to 26 m to its left and the other way round: pipdraw fills what lies between, so that it is one broad road
  static void both(View &o) {
    for (int i = 0; i < o.nr; i++) {
      if (!o.rw[i]) continue; const int a = o.rs[i], b = o.rs[i + 1], g = o.rw[i] == 1 ? 1 : -1;
      int x0 = 1 << 28, x1 = -x0, y0 = x0, y1 = -x0; for (int j = a; j < b; j++) { const P &q = o.rp[j]; if (q.x < x0) x0 = q.x; if (q.x > x1) x1 = q.x; if (q.y < y0) y0 = q.y; if (q.y > y1) y1 = q.y; }
      for (int z = 0; z < o.nr; z++) {
        if (z == i || !o.rw[z]) continue; const int h = o.rw[z] == 1 ? 1 : -1;
        for (int t = o.rs[z]; t + 1 < o.rs[z + 1]; t++) {
          const P &u = o.rp[t], &w = o.rp[t + 1]; if ((u.x < x0 - 320 && w.x < x0 - 320) || (u.x > x1 + 320 && w.x > x1 + 320) || (u.y < y0 - 320 && w.y < y0 - 320) || (u.y > y1 + 320 && w.y > y1 + 320)) continue;
          const int vx = w.x - u.x, vy = w.y - u.y, L = len(vx, vy); if (L < 20) continue;
          for (int j = a; j < b; j++) {
            const P &q = o.rp[j]; const int qx = q.x - u.x, qy = q.y - u.y; if (iabs(qx) > L + 320 || iabs(qy) > L + 320) continue;
            int f = (qx * vx + qy * vy) / L; if (f < -120 || f > L + 120) continue; f = f < 0 ? 0 : f > L ? L : f;
            const P e = { u.x + vx * f / L, u.y + vy * f / L }; const int ex = e.x - q.x, ey = e.y - q.y, d = len(ex, ey); if (d < 40 || d > 260) continue;
            const P &m = o.rp[j > a ? j - 1 : j], &n = o.rp[j > a ? j : j + 1]; const int dx = (n.x - m.x) * g, dy = (n.y - m.y) * g, M = len(dx, dy); if (M < 10) continue;
            if ((dx * vx + dy * vy) / M * h > -L * 15 / 16) continue;     // the other way round, within 20 degrees
            if ((dx * ey - dy * ex) / M < d * 3 / 4) continue;            // to the left
            P &old = o.rq[j]; if (old.x != kAlone && len(old.x - q.x, old.y - q.y) <= d) continue;
            old = e;
          }
        }
      }
    }
  }
  void solve(Side &a, const Phone &h, bool arrive, u32 now) {
    const bool ring = !arrive && h.want >= kRound; const int past = ring ? 170 : 40, goal = arrive ? h.rem * 10 : (h.rem > 0 && h.rem < h.dist + past ? h.rem : h.dist + past) * 10;   // a roundabout: round it and out of it
    if (goal < 100 || goal > (arrive ? 3900 : ring ? 5300 : 4000) || nr < 3) return;
    if (a.tSolve && (now - a.tSolve < 900 || (a.mLon == lon && a.mLat == lat))) return;
    a.tSolve = now ? now : 1; a.mLon = lon; a.mLat = lat;
    const int half = (goal > 2400 ? goal : 2400) + 1000;
    if (!map.around(lon, lat, half > 5600 ? 5600 : half)) return;
    P t[streets::kTrack]; const int m = track(t); if (m < 3 || len(t[m - 1].x - t[0].x, t[m - 1].y - t[0].y) < 150) return;
    streets::Turn u[2]; int k = 0;
    if (h.want && (!arrive || h.dist < h.rem - 3)) { u[k++] = minimap::turn(h.dist * 10, h.want); }
    if (h.nstep >= 0 && h.nwant && !(k && u[0].round) && (!arrive || h.dist + h.nstep < h.rem - 3)) { u[k++] = minimap::turn((h.dist + h.nstep) * 10, h.nwant); }
    find.most = 900; const streets::Found r = find.find(map, t, m, goal, u, k); solves++; tries += r.tries;
    if (!r.n || r.cost >= 1280) return;
    const streets::Line &w = find.best; const P e = w.at(r.t0 + goal); int elon, elat; map.raw(e, elon, elat);
    int mg = r.margin > 1024 ? 1024 : r.margin; if (r.capped && mg > 100) mg = 100;
    a.votes.add(elon, elat, (mg + 13) * 256 / (256 + r.cost) * (arrive ? 1 : 16) + 1, !arrive);
    // the turn on the map stays until it is driven, though the phone is on to its next step 10 m before
    if (a.v.n && !a.tLost && a.v.spot >= 0 && a.sFix > a.v.spot - 600 && a.sFix < a.v.out + 80 && now - a.tOn < 20000) { int o; if (r.spot < 0) return; int x, y; map.raw(w.at(r.spot), x, y); const P q = a.v.local(x, y), z = a.v.at(a.v.spot); o = len(q.x - z.x, q.y - z.y); if (o > 300) return; }
    static View f; f.olon = map.olon; f.olat = map.olat; f.cos16 = map.cos16; P pin;
    if (!a.votes.agreed(f, pin)) return;
    if (len(pin.x - e.x, pin.y - e.y) > 300) return;                     // this second it said something else: what is there stays
    f.n = w.n; for (int i = 0; i < w.n; i++) { f.p[i] = w.p[i]; f.s[i] = w.s[i]; }
    const bool round = r.out > r.spot; f.spot = r.spot < 0 ? -1 : round ? r.spot : corner(f, r.spot); f.out = round ? r.out : f.spot; f.end = r.t0 + goal; f.then = -1;
    if (arrive) { int o; const int s = f.near(pin, r.t0, 1 << 28, o); if (s >= 0 && o < 150) f.end = s; }
    else { const int o = round ? r.out + 700 : r.spot + 900; f.end = r.spot >= 0 && o < w.s[w.n - 1] ? o : w.s[w.n - 1];
      // 상허니 (2027-01-02 13:27 "미니맵 안내 품질 높여"): another turn soon after this one: the way goes on through it
      if (r.spot >= 0 && r.then > f.out + 100 && r.then - f.out <= 2000 && r.then + 150 < w.s[w.n - 1]) { f.then = corner(f, r.then); f.end = f.then + 700 < w.s[w.n - 1] ? f.then + 700 : w.s[w.n - 1]; } }
    roads(f);
    take(a, f, r.t0, now);
  }
  // 상허니 (2026-12-31 11:46 "미니맵 모드는 속도에 따라 배율이 다른가?", 11:47 "100km 이상이면 500m 까지 해서 적용"): how far ahead is to be seen: 100 m up to
  // 40 km/h, 150 at 60, 300 at 80, 600 from 100 on, evenly between them; it follows the speed with some 2.5 s, so that the map does not pump
  int see(int cmS, u32 now) {
    const int k = (cmS > 0 ? cmS : 0) * 36 / 1000, m = k <= 40 ? 100 : k <= 60 ? 100 + (k - 40) * 5 / 2 : k <= 80 ? 150 + (k - 60) * 15 / 2 : k < 100 ? 300 + (k - 80) * 15 : 600;   // 상허니 (17:22 "배율도 20% 더 많이 보이게", 17:23 "저속은 괜찮은데 고속은 너무 가까이 보였어"): 250 at 80 and 500 before
    const u32 dt = tRange ? now - tRange : 0; tRange = now ? now : 1;
    if (!range16 || dt > 5000) range16 = m * 16; else range16 += (m * 16 - range16) * (int)(dt > 2500 ? 2500 : dt) / 2500;
    return range16 / 16;
  }
  static int small(int r) { return r > 350 ? 2 : r > 200 ? 3 : 4; }     // the wider the view the fewer small streets
  // mini map mode: the next step is far or a plain way on: the road ahead as far as one can be sure of it, no turn on it
  void solveAhead(const Phone &h, u32 now) {
    Side &a = ahead; const int r0 = range16 / 16; int far = r0 > 220 ? r0 : 220;
    if (h.rem > 0 && h.rem < far) far = h.rem; bool cut = false; if (h.want && h.dist < far) { far = h.dist; cut = true; }       // not past the turn: that is the turn's own map
    if (a.v.n && a.v.spot >= 0 && a.sFix < a.v.spot + 80 && now - a.tOn < 20000 && (!cut || far < 40)) return;   // its bend stays until it is driven
    if (far < 40 || nr < 3 || (a.tSolve && (now - a.tSolve < 900 || (a.mLon == lon && a.mLat == lat)))) return;
    a.tSolve = now ? now : 1; a.mLon = lon; a.mLat = lat;
    if (!map.around(lon, lat, far > 570 ? 6900 : far > 220 ? far * 10 + 1200 : 3400, far > 220 && !(cut && far < 330) ? 3 : 4)) return;     // fast: no yards and car parks
    P t[streets::kTrack]; const int m = track(t); if (m < 3 || len(t[m - 1].x - t[0].x, t[m - 1].y - t[0].y) < 150) return;
    find.most = 350; int goal = 0; streets::Found r = { 0, 0, 0, 0, 0, 0, false, -1, -1, -1 };
    for (int k = far; ; k = k > 340 ? 340 : 220) {                      // as far as one can be sure of it
      goal = k * 10; r = find.find(map, t, m, goal, 0, 0); solves++; tries += r.tries;
      if ((r.n && r.cost < 512 && r.margin >= 160 && !r.capped) || k <= 220) break;
    }
    if (!r.n || r.cost >= (cut && far <= 200 ? 1024 : 512) || r.margin < (cut && far <= 200 ? 48 : 160) || r.capped) { if (a.v.n && a.v.end - a.sFix < 700) a.v.n = 0; return; }
    static View f; f.olon = map.olon; f.olat = map.olat; f.cos16 = map.cos16;
    const streets::Line &w = find.best; f.n = w.n; for (int i = 0; i < w.n; i++) { f.p[i] = w.p[i]; f.s[i] = w.s[i]; }
    f.spot = f.out = f.then = -1; f.end = r.t0 + goal < w.s[w.n - 1] ? r.t0 + goal : w.s[w.n - 1]; if (cut && goal == h.dist * 10) bend(f, minimap::turn(0, h.want).want); roads(f, small(r0)); take(a, f, r.t0, now);
  }
  // 상허니 (2027-01-02 07:31 "교차로 진입에서 끝나더라구"): the turn itself not found on the streets for certain: the way to it, and into the street there that leaves
  // as the phone says; where no street does so, a piece of way in that direction
  void bend(View &f, int want) {
    if (want > 180) return;
    const int c = f.end; int be = -1, bs = 0, bw = 640;
    if (iabs(want) <= 150) for (int e = 0; e < map.nl * 2; e++) {
      const streets::Map::Link &L = map.l[e >> 1]; const P q = f.at(c); if (L.x0 > q.x + 400 || L.x1 < q.x - 400 || L.y0 > q.y + 400 || L.y1 < q.y - 400 || map.wrong(e)) continue;
      P p[32]; const int m = map.points(e, p, 32); if (m < 2) continue;
      int o; const int s = f.near(p[0], c - 350, c + 350, o); if (s < 260 || o > 50) continue;
      int k = 1, d = 0; while (k + 1 < m && d + len(p[k].x - p[k - 1].x, p[k].y - p[k - 1].y) < 120) { d += len(p[k].x - p[k - 1].x, p[k].y - p[k - 1].y); k++; }
      const P a = f.at(s - 240), b = f.at(s - 20); const int v = dif(ang(p[k].x - p[0].x, p[k].y - p[0].y), ang(b.x - a.x, b.y - a.y)), x = iabs(dif(v, want * 16)) + iabs(s - c - 60);
      if (x < bw && (want > 0) == (v > 0) && iabs(v) > 200) { bw = x; be = e; bs = s; }
    }
    const int s = be >= 0 ? bs : c; if (s < 60) return; const P at = f.at(s), a = f.at(s - 200);
    int n = 0; while (n < f.n && f.s[n] < s) n++; if (n + 34 > streets::kPts) return;
    f.p[n] = at; f.s[n] = s; n++; int to = s + 450;
    if (be >= 0) { P p[32]; const int m = map.points(be, p, 32); for (int k = 1; k < m; k++) { const int d = len(p[k].x - f.p[n - 1].x, p[k].y - f.p[n - 1].y); if (d <= 0) continue; f.p[n] = p[k]; f.s[n] = f.s[n - 1] + d; n++; if (f.s[n - 1] >= to) break; } }
    else { const int h = ang(at.x - a.x, at.y - a.y) + want * 16; f.p[n] = { at.x + 300 * sin12(h) / 4096, at.y + 300 * sin12(h + 1440) / 4096 }; f.s[n] = s + 300; n++; }
    f.n = n; f.spot = f.out = s; f.end = f.s[n - 1] < to ? f.s[n - 1] : to;
  }
  static int corner(const View &f, int s) {                              // the turn's place: the point of the way near it where it bends the most
    int b = -1, bs = s; const int h0 = 200;
    for (int i = 1; i + 1 < f.n; i++) if (iabs(f.s[i] - s) < 300) { const P a = f.at(f.s[i] - h0), z = f.at(f.s[i] + h0); int d = iabs(dif(ang(z.x - f.p[i].x, z.y - f.p[i].y), ang(f.p[i].x - a.x, f.p[i].y - a.y))) - iabs(f.s[i] - s) / 2; if (d > b) { b = d; bs = f.s[i]; } }
    return bs;
  }
  void take(Side &a, const View &f, int t0, u32 now) {
    int o; const bool had = a.v.n > 0; P shown = { 0, 0 }; if (had) { int x, y; raw(a.v, a.v.at(a.sShow), x, y); shown = f.local(x, y); }
    if (&a == &turn) tNext = 0; a.v = f; a.tLost = 0; a.off = 0; a.sFix = t0; if (had) { const int s = a.v.near(shown, t0 - 400, t0 + 600, o); a.sShow = s >= 0 && o < 200 ? s : t0; } else a.sShow = t0;
    a.tOn = now;
  }
  static void raw(const View &o, P p, int &lo, int &la) { la = o.olat + p.y * 1024 / 123; lo = o.olon + p.x * 65536 / o.cos16 * 10240 / 1238; }
  // the car without a way: from its last place on by its speed, onto the street under it, the streets of some 170 m round it
  const Scene *roam(int cmS, int gps, u32 now, bool guided = false) {   // guided: the way on is only not known for a moment: the car keeps its place in the picture
    const int dx = iabs(lon - oLon) / 100, dy = iabs(lat - oLat) / 83;
    const int R = see(cmS, now), low = guided ? 256 : R <= 100 ? 0 : R >= 300 ? 256 : (R - 100) * 256 / 200;
    if ((!open.nr || dx + dy > (R > 180 ? R / 4 : 45) || R > oR * 5 / 4 || R * 2 < oR) && (!tLoad || now - tLoad > 900)) {
      tLoad = now ? now : 1;
      oR = R; const int half = R * 25 / 2 + 1050; if (!map.around(lon, lat, half > 6900 ? 6900 : half)) return 0;
      int ox = 0, oy = 0; const bool had = tFree != 0; if (had) raw(open, { fx, fy }, ox, oy);
      open.olon = map.olon; open.olat = map.olat; open.cos16 = map.cos16; open.n = 0; oLon = lon; oLat = lat; roads(open, small(R));
      if (had) { const P q = open.local(ox, oy); fx = q.x; fy = q.y; }
    }
    if (!open.nr && !oLon) return 0;
    const u32 dt = tFree && now - tFree < 1000 ? now - tFree : 0, age = now - tFix > 1200 ? 1200 : now - tFix; tFree = now ? now : 1;
    int up = head; bool own = false; const int v = cmS > 0 ? cmS : 0;   // own: by the car's heading now, not what stands already
    if (gps >= 0 && (v > 150 || !any)) own = true, up = gps > 2880 ? gps - 5760 : gps;
    else if (!any && nr > 1) own = true, up = ang((rLon[nr - 1] - rLon[0]) * 4 / 5, rLat[nr - 1] - rLat[0]);
    if (!any) lean = 0;
    turnTo(own ? up + lean / 64 : up, (65 + 31 * low / 256) * 4096 / R, dt);
    P q = open.local(lon, lat); const int on = (int)((u32)v * age / 10000u); q.x += (int)(sin12(head) * on >> 12); q.y += (int)(sin12(head + 1440) * on >> 12);
    // 상허니 (2027-01-02 19:05 "도로 방향이 좌측으로 조금 틀어지고 있어"; 716 places of his drives: the car's heading stands 0.8 degrees to the right of the way it drives,
    // in every direction): what is up is the street under the car, up to 10 degrees beside the heading, over 1.5 s
    int bd = 200, bx = 0, by = 0, to_ = 0;                                  // the street under the car: 13 m, the same way within 30 degrees; a one-way street 20 m, and never against it (19:05 "내가 반대 차선에서 움직이고 있었어")
    for (int i = 0; i < open.nr; i++) for (int j = open.rs[i]; j + 1 < open.rs[i + 1]; j++) {
      const P &a = open.rp[j], &b = open.rp[j + 1]; const int vx = b.x - a.x, vy = b.y - a.y, L = len(vx, vy), qx = q.x - a.x, qy = q.y - a.y;
      if (L <= 0 || iabs(qx) > L + 200 || iabs(qy) > L + 200) continue;
      int f = (qx * vx + qy * vy) / L; f = f < 0 ? 0 : f > L ? L : f; const int ex = vx * f / L - qx, ey = vy * f / L - qy, d = len(ex, ey); if (d >= bd) continue;
      const int w = open.rw[i], h = ang(vx, vy); if (!w && d >= 130) continue;
      int t = iabs(dif(h, head)); const bool back = t > 1440; if (w && back != (w == 2)) continue; if (back) t = 2880 - t; if (t > 480) continue;
      bd = d; bx = ex; by = ey; if (L >= 100) { const int g = dif(back ? h + 2880 : h, up); to_ = iabs(g) <= 160 ? g * 64 : 0; } else to_ = lean;
    }
    if (own) lean = dt ? lean + (to_ - lean) * (int)(dt > 1500 ? 1500 : dt) / 1500 : to_;
    const int k = dt ? (int)(dt > 600 ? 600 : dt) : 600; sx += (bx - sx) * k / 600; sy += (by - sy) * k / 600; q.x += sx; q.y += sy;
    const int gx = q.x - fx, gy = q.y - fy;
    if (!dt || iabs(gx) + iabs(gy) > 400) { fx = q.x; fy = q.y; }
    else { const int e = (int)((u32)v * dt / 10000u); fx += (int)(sin12(head) * e >> 12) ; fy += (int)(sin12(head + 1440) * e >> 12); fx += (q.x - fx) * (int)(dt > 700 ? 700 : dt) / 700; fy += (q.y - fy) * (int)(dt > 700 ? 700 : dt) / 700; }
    scene.there = false; scene.v = &open; scene.kind = FREE; scene.line = false; scene.s = 0; scene.car = { fx, fy }; scene.head = head; scene.zoom = zoom; scene.left = -1; scene.range = R; scene.low = low;
    return &scene;
  }
  static int sin12(int a) {                                               // x 4096, of 1/16 degree; 0.2 % exact
    while (a > 2880) a -= 5760; while (a < -2880) a += 5760; const int s = a < 0 ? -1 : 1; a = a * s; if (a > 1440) a = 2880 - a;
    const int x = a * 6434 / 1440, q = x * x >> 12; return s * (x - (x * q >> 12) / 6 + ((x * q >> 12) * q >> 12) / 120);
  }
  void turnTo(int up, int z, u32 dt) {
    if (!any || !dt) { head = up; zoom = z; any = true; return; }
    const int d = dif(up, head), most = (int)dt * 1280 / 1000; int g = d * (int)(dt > 350 ? 350 : dt) / 350; g = g > most ? most : g < -most ? -most : g;
    head += g; if (head > 2880) head -= 5760; if (head < -2880) head += 5760;
    zoom += (z - zoom) * (int)(dt > 900 ? 900 : dt) / 900;
  }
  // once a picture. arrive, turns: the menu's rows; all: the mini map mode (a map all the way, with or without a route); gps: 1/16 degree, -1 not known.
  // What is to be drawn, 0: no mini map
  const Scene *step(const Phone &h, bool arrive, bool turns, bool all, int cmS, int gps, u32 now) {
    if (!map.ok || (!all && (!h.route || (!arrive && !turns)))) { if (to.v.n || to.votes.n || turn.v.n || turn.votes.n || ahead.v.n) { to.clear(); turn.clear(); ahead.clear(); } any = false; tFree = 0; atEnd = pin = false; tFar = 0; return 0; }
    // 상허니 (2026-12-31 17:56 "목적지 근처에서 미니맵이 나오는게 AR모드로 왔다 갔다 3번 정도 했어"): in a housing estate TMAP found its way anew seven times in the last
    // minute (17:39: 285, 311, 252, 75, 113, 38, 81 m left), and each time it went over 300 m, or the navigation said no place for 4 s, the map went and came
    // back. Once it is there it stays until the route ends or is over 350 m again (18:19 "350m 이상 멀어지면 다시 원래 안내모드로"), for 2 s: TMAP says a wrong length for a moment
    if (!arrive || !h.route || !h.rem) { if (!h.route) atEnd = pin = false; tFar = 0; }
    else if (h.rem < kLeaveM) tFar = 0;
    else if (!tFar) tFar = now ? now : 1;
    else if (now - tFar > 2000) { atEnd = pin = false; to.clear(); }
    const bool stay = atEnd && arrive && !all;
    // 상허니 (log of 2027-01-01 09:52, 24 m before the turn at a red light; 01-02 07:31 "회전 정보를 표시하는게 너무 짧게 나왔다가 사라져"): the navigation says no
    // place while the car stands, and the turn's map went after 4 s (after a minute in mini map mode). A car that stands is where it was: the turn stays
    const bool stands = cmS >= 0 && cmS < 50; if (stands && turn.v.n) { turn.tOn = now; turn.tKeep = now; } if (stands && ahead.v.n && ahead.v.spot >= 0) ahead.tOn = now;
    // (log of 2027-01-02 15:50:45 and 15:38:08): the car sets off and the navigation's next place is not there yet: the map went for that moment
    if (stands && turn.v.n) tStood = now ? now : 1;
    if (turn.tLost && now - turn.tLost > 3000) turn.clear();
    const bool off = tStood && now - tStood < 4000;
    if (!tFix || now - tFix > (all || stay || ((stands || off) && turn.v.n) ? 600000u : 4000u)) { any = false; tFree = 0; return 0; }   // the navigation says no place (it says none while the car stands)
    if (!h.route) { if (to.v.n || turn.v.n || ahead.v.n || to.votes.n || turn.votes.n) { to.clear(); turn.clear(); ahead.clear(); } return roam(cmS, gps, now); }
    arrive = arrive || all; turns = turns || all;
    const int endM = all ? 300 : kArriveM, turnM = all ? 300 : kTurnM;      // 상허니 (2027-01-02 07:31 "회전 정보를 표시하는게 너무 짧게 나왔다가 사라져"): 260 before
    if (h.dist > turn.dist + 40) { turn.votes.none(); if (turn.v.n && turn.sFix < turn.v.spot - 400) turn.v.n = 0; if (turn.v.n && !tNext) tNext = now ? now : 1; }   // another step
    // (16:37 of the same drive): the next step said while the car stands: the map of the turn before stood for minutes: 8 s more, then it goes
    if (!turn.v.n) tNext = 0; else if (tNext && stands && now - tNext > 8000 && iabs(turn.v.spot - turn.sFix - h.dist * 10) > 800) { turn.clear(); turn.dist = h.dist; tNext = 0; }
    turn.dist = h.dist;
    if (h.rem > to.dist + 150) { if (stay) to.votes.none(); else to.clear(); } to.dist = h.rem;                 // another way or destination
    if (arrive && h.rem > 0 && h.rem <= kArriveM + 100) solve(to, h, true, now); else if (h.rem > kArriveM + 150 && !stay) to.v.n = 0;
    if (turns && h.want && h.dist <= turnM + (all ? 60 : 110)) solve(turn, h, false, now);
    if (turn.v.n && (turn.sFix > (all && turn.v.end - 150 > turn.v.out + 250 ? turn.v.end - 150 : turn.v.out + 250) || turn.v.spot < 0 || now - turn.tOn > 60000)) {           // driven
      if (h.want && h.dist > 15 && h.dist <= turnM && turn.v.spot >= 0 && now - turn.tOn < 5000) { if (!turn.tLost) turn.tLost = now ? now : 1; }   // not for the phone: another street was shown, the right one comes in a moment
      else turn.v.n = 0;
    }
    if (to.v.n && to.tOn == now) { raw(to.v, to.v.at(to.v.end), pLon, pLat); pin = true; }
    if (stay && to.v.n && tFix > to.tOn + 1500) {                         // not found again since: the car goes on along the way that is there while it is on it
      int o; const int s = to.v.near(to.v.local(lon, lat), to.sFix - 300, to.sFix + 900, o);
      if (s >= 0 && o < 180) { to.sFix = s; to.tKeep = now; }
    }
    if (stay && to.v.n && now - to.tOn > 6000 && now - to.tKeep > 4000 && tFix > to.tOn + 3000) to.v.n = 0;   // the car drives on and that way was not found again: the streets round it
    Side *a = to.v.n && arrive && (h.rem <= endM || stay) ? &to : turn.v.n && turns && (h.dist <= turnM + (turn.on ? 40 : 0) || turn.sFix > turn.v.spot - 500) ? &turn : 0;
    turn.on = a == &turn;                                                // 상허니 (the drive home from 샛별 on 2026-12-31, 16:43:21): TMAP said 161 m for 142 while the car stood: the map that is there stays up to 40 m more
    // the mini map mode, the turn is behind (15 m): the way on is looked for already now, so that the line does not end with the turn's own map
    if (!(turn.v.n && turn.v.spot >= 0 && turn.sFix > turn.v.out + 150)) tPast = 0; else if (!tPast) tPast = now ? now : 1;
    if (all && a == &turn && tPast) { solveAhead(h, now); if (ahead.v.n && ahead.tOn > tPast && ahead.v.end - ahead.sFix >= 250) a = &ahead; }
    if (all && !a) { solveAhead(h, now); if (ahead.v.n && ahead.v.end - ahead.sFix < 250) ahead.v.n = 0; if (ahead.v.n) a = &ahead; }
    if (!a && stay) {                                                    // the streets round the car, and the flag where the destination is
      if (!roam(cmS, gps, now)) return 0;
      scene.there = true; scene.left = h.rem; if (pin) scene.pin = open.local(pLon, pLat); else scene.pin = { 1 << 24, 0 };
      return &scene;
    }
    if (!a) { if (all) return roam(cmS, gps, now, true); any = false; return 0; }
    tFree = 0; if (a == &to) atEnd = true;
    const int R = all ? see(cmS, now) : 0;
    // the car: on from its last place by its speed, what a new place puts right spread over 0.8 s
    const u32 dt = a->tShow && now - a->tShow < 1000 ? now - a->tShow : 0, age = now - tFix > 1200 ? 1200 : now - tFix; a->tShow = now ? now : 1;
    const int v = cmS > 0 ? cmS : 0, aim = a->sFix + (int)((u32)v * age / 10000u);
    if (dt) { a->sShow += (int)((u32)v * dt / 10000u); const int e = aim - a->sShow; a->sShow += e > 300 || e < -300 ? e : e * (int)(dt > 800 ? 800 : dt) / 800; } else a->sShow = aim;
    // which way is up: along the way, a little ahead; it turns by 80 degrees a second at the most
    int x = 0, y = 0; for (int k = 40; k <= 120; k += 40) { const P f = a->v.at(a->sShow + k), b = a->v.at(a->sShow - k - 30); x += f.x - b.x; y += f.y - b.y; }
    const int up = ang(x, y), foc = (a != &ahead && a->v.then > a->sShow && a->v.out < a->sShow + 300 ? a->v.then : a != &ahead && a->v.spot >= 0 && a->v.out > a->sShow - 40 ? a->v.out : a == &ahead ? a->sShow + 1100 : a->v.end) - a->sShow;
    int see_ = foc > 0 ? foc : 0;
    if (a == &to) { const P c = a->v.at(a->sShow), e = a->v.at(a->v.end); const int l = len(e.x - c.x, e.y - c.y) - 40; if (l > see_) see_ = l; }   // v4.3: the destination in the picture from the first on, also behind a turn
    int z = 92 * 40960 / (see_ + 340); const int least = a == &to || all ? 1240 : 1720; z = z < least ? least : z > 4300 ? 4300 : z;      // px x 4096 a metre
    if (a == &ahead) z = 96 * 4096 / (R < 100 ? 100 : R);
    turnTo(up, z, dt);
    scene.v = &a->v; scene.kind = a == &to ? END : a == &turn ? TURN : AHEAD; scene.line = true; scene.s = a->sShow; scene.car = a->v.at(a->sShow); scene.head = head; scene.zoom = zoom; scene.left = h.rem; scene.range = R; scene.low = 256; scene.there = a == &to;
    return &scene;
  }
};
}  // namespace minimap
