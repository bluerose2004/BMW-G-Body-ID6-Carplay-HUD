// CPA_own: what stands beside the car (v4.4). Written by 상허니 for this project.
// The owner, 2026-12-23 20:37: "순정에서는 앞뒤 측정거리를 기준으로 옆면의 거리를 추정해서 표시하거든. 동일하게 할 수 있을까?"
//
// The car has a sensor looking sideways at each of its four ends (the outermost value of PDCRangeFront2 / Rear2: left1, right1) and
// none along the doors. So, as the factory does: what such a sensor saw is remembered as a point, the point is moved by what the car
// drove since, and the doors show the nearest remembered point beside them. How far and which way the car went comes from ONE value,
// the navigation's GPSExtendedInfo, once a second: its speed is in cm/s (driving.speedActual is in whole km/h and gave half of the
// true way when parking, all logs of 12-20 .. 12-23) and its heading agrees with the steering wheel in reverse (correlation 0.97).
// What it cannot know: something that came beside the doors without passing a sensor, and something that has left again.
// No floats, no division by a variable. Lengths in 1/16 mm, the car's frame: x ahead from the rear axle, y to the right.
#ifndef CPA_PIPSIDE_H
#define CPA_PIPSIDE_H
namespace pipside {
typedef unsigned u32;
const int U = 16;                       // units a mm
const int kHalf = 930 * U;              // half the car's width
const int kXFront = 3200 * U;           // the front side sensors, ahead of the rear axle (G30: wheelbase 2975 mm)
const int kXRear = -500 * U;            // the rear ones, behind it
const int kNear = 150 * U;              // a remembered point this close to a sensor is what the sensor sees now
const int kGap = 100 * U;               // the points of one passage are this far apart
const int kMid = 1350 * U;              // between the front and the rear door
const int kPts = 48;                    // points a side
const int kFar = 8000 * U;              // further than this from the axle: forgotten
const u32 kKeepMs = 120000;             // older than this: forgotten
const int kKeepMm = 15000;              // after this much driving: forgotten (the error grows with the way)
const int kMaxCmS = 830;                // 30 km/h: no parking any more, all forgotten

struct Point { int x, y; u32 t; int way; bool on; };
struct In {
  u32 now;
  int gear;              // 2 = R; anything else ahead, N and P as before
  int cmS;               // GPSExtendedInfo speed, -1 not known
  int headE4;            // its heading in 1/10000 degree, clockwise
  int front[2], rear[2]; // left, right: cm; 253 nothing, 254 off, 255 not known
};
struct Check { bool on; int side, end, said, seen; };   // a point that came to the other sensor: what we said, what it sees

struct Side {
  Point p[2][kPts];
  int next[2];
  u32 tLast, tVal;
  int cm, head, dHead;   // the last value; the turn of its last second
  int dir;               // +1 ahead, -1 back
  int thAhead;           // the turn already applied beyond the last heading, 1/65536 rad
  int way;               // mm driven, all together
  bool have;
  Check check;

  void forget() { for (int s = 0; s < 2; s++) for (int i = 0; i < kPts; i++) p[s][i].on = false; }
  static int ab(int v) { return v < 0 ? -v : v; }
  static int rad16(int e4) { return e4 * 1171 / 10240; }          // 1/10000 degree -> 1/65536 rad (e4 up to 45 degrees)

  // the car drove ds (units, + ahead) and turned dth (1/65536 rad, + right): every point moves the other way
  void move(int ds, int dth) {
    if (!ds && !dth) return;
    if (dth > 8000) dth = 8000;
    if (dth < -8000) dth = -8000;
    way += ab(ds) / U;
    for (int s = 0; s < 2; s++)
      for (int i = 0; i < kPts; i++) {
        Point &q = p[s][i];
        if (!q.on) continue;
        q.x -= ds;
        q.x += q.y * dth / 65536;        // 128000 x 8000 < 2^31
        q.y -= q.x * dth / 65536;
        if (ab(q.x) > kFar || ab(q.y) > kFar || way - q.way > kKeepMm) q.on = false;
      }
  }
  void see(int s, int end, int cmSeen, u32 now) {
    if (cmSeen >= 254 || cmSeen < 0) return;                       // the sensors are off: what is known stays
    const int xs = end ? kXRear : kXFront;
    int keep = -1;                                                 // the point this passage left here less than 10 cm ago
    bool told = false;
    for (int i = 0; i < kPts; i++) {
      Point &q = p[s][i];
      if (!q.on || ab(q.x - xs) > kNear) continue;
      const int gone = way - q.way;
      if (gone < 300) {                                            // just seen by this sensor: true, and on its way to the doors
        if (ab(q.x - xs) < kGap) keep = i;
        continue;
      }
      if (gone > 2500 && !told) {                                  // it came from the other end: the check for the log
        told = true;
        check.on = true; check.side = s; check.end = end; check.said = (ab(q.y) - kHalf) / (10 * U); check.seen = cmSeen;
      }
      q.on = false;                                                // what the sensor sees now counts
    }
    if (cmSeen >= 200) return;
    int y = kHalf + cmSeen * 10 * U;
    if (keep >= 0) {                                               // too close to the last one for a point of its own
      Point &q = p[s][keep];
      if (ab(q.x - xs) < 20 * U || y < ab(q.y)) q.y = s ? y : -y;  // standing: the newest; rolling: the nearest
      q.t = now;
      return;
    }
    Point &n = p[s][next[s]];
    next[s] = next[s] + 1 < kPts ? next[s] + 1 : 0;
    n.x = xs;
    n.y = s ? y : -y;
    n.t = now; n.way = way; n.on = true;
  }
  void step(const In &in) {
    check.on = false;
    u32 dt = tLast ? in.now - tLast : 0;
    tLast = in.now;
    if (dt > 1500) dt = 1500;
    if (in.gear == 2) dir = -1;
    else if (in.gear >= 4 || !dir) dir = 1;                        // N, P: rolling on as before
    if (in.cmS < 0 || in.cmS > kMaxCmS) { forget(); have = false; }
    else {
      const bool fresh = have && (in.cmS != cm || in.headE4 != head);
      if (!have) {
        have = true; cm = in.cmS; head = in.headE4; dHead = 0; thAhead = 0; tVal = in.now;
      } else if (fresh) {
        int age = (int)(in.now - tVal);
        if (age > 1200) age = 1200;                                // the value stood still before: the change is the last second's
        int d = in.headE4 - head;
        if (d > 1800000) d -= 3600000;
        if (d < -1800000) d += 3600000;
        if (ab(d) > 450000) d = 0;                                 // the navigation put itself right: no turn of the car
        // the way with the old speed is already in; the mean of old and new is nearer the truth
        const int fix = (in.cmS - cm) * age / 100 * (U / 2) * dir;  // cm/s x ms / 100 = mm; half of it
        move(fix, rad16(d) - thAhead);
        thAhead = 0;
        dHead = in.cmS ? d : 0;
        cm = in.cmS; head = in.headE4; tVal = in.now;
      }
      const u32 since = in.now - tVal;
      if (cm > 0 && since > 6000) { forget(); cm = 0; dHead = 0; } // moving, yet no new value: lost
      if (cm > 0 && dt) {
        const int ds = cm * (int)dt / 100 * U * dir;               // cm/s x ms / 100 = mm
        int want = rad16(dHead / 100 * (int)(since > 1000 ? 1000 : since) / 10);
        const int dth = want - thAhead;
        thAhead = want;
        move(ds, dth);
      }
    }
    for (int s = 0; s < 2; s++) {
      for (int i = 0; i < kPts; i++) if (p[s][i].on && in.now - p[s][i].t > kKeepMs) p[s][i].on = false;
      see(s, 0, in.front[s], in.now);
      see(s, 1, in.rear[s], in.now);
    }
  }
  // cm beside the front door (rear 0) or the rear door (rear 1), 253 nothing known
  int door(int s, int rear) const {
    const int lo = rear ? kXRear + kNear : kMid, hi = rear ? kMid : kXFront - kNear;
    int best = 253;
    for (int i = 0; i < kPts; i++) {
      const Point &q = p[s][i];
      if (!q.on || q.x < lo || q.x >= hi) continue;
      int d = ((s ? q.y : -q.y) - kHalf) / (10 * U);
      if (d < -40) continue;                                       // inside the car: a wrong point, not a near one
      if (d < 0) d = 0;
      if (d < 200 && d < best) best = d;
    }
    return best;
  }
};
}  // namespace pipside
#endif
