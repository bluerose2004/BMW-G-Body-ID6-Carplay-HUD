// CPA_own v5.7 — when the PiP shows what: the screen, how long it stays, and what waits for what.
//
// One place for every timing rule, so the car and the simulator (the same file, built to WebAssembly) behave the same. Each rule
// names where it comes from: the owner's own wishes, the factory's behaviour (BMW owner's manuals, the car's own logs), or
// NEXTHUD 1.0 (Copyright (c) 2026 nanaisu - NBT-AAD, PolyForm Noncommercial), whose rules were found in G30 drives.
//
//   screen         enter                                         leave                                    source
//   REVERSE        gear R at once (v6.0: R alone; the PDC rule  gear not R for 0.6 s (R-N-D passes N);    factory PDC (CDS
//                                                                v4.0: not while PDCStatus 1 (shunting)
//                  sensors on (PDCStatus 1) and something         nothing within 90 cm, or 12 km/h          PDCStatus 1 while
//                  within 60 cm under 8 km/h                                                                 manoeuvring); NEXTHUD v3.37
//   (warning)      the factory nav's warning: the PiP posts       3 s after its end the PiP's route start   NEXTHUD G30-2.5,
//                  nothing, the factory's box shows               again (one at 0.3 s, one at 3 s)          FULL-slim7/8, v3.5
//   GUIDE          a CarPlay route (have + known) at once          8 s without one (the worker's gap)        rgkombi kGapMs 8 s
//   IDLE           driving, no route                              -                                         the owner (v5.5)
//   PARKED         P, or standing 2 min                           moving 5 km/h or more, or R               the owner (v5.5)
//
//   Lower screens wait: a screen stays at least 3 s before one lower in the list takes over (the owner, 2026-12-21: "화면 전환이
//   너무 자주"); a higher one (reverse, a route starting) comes at once.
//   The turn passed at 0 m: TMAP sends the next manoeuvre at the junction's entry; the turn stays (at 0 m) until 60 m are driven
//   or 12 s pass (NEXTHUD v3.68 / v3.76; the course test is left out: no course here).
//   The turn signal: shown while the lever is on (CDS controls.turnSignal) and 400 ms after, its blink starting lit when the
//   lever goes on, 380 ms of 700 (the cluster's beat). A comfort blink (about 1.6 s in the 2026-12-21 log) shows whole.
//   The song: on the parked and driving screens always; on the guidance screen 6 s after it changes (the factory's lists show
//   briefly when used, BMW owner's manual). A blank title in between (CarPlay sends one at each track) is no change.
//   Posting: on a change at most every 250 ms while a lamp blinks, 400 ms otherwise, and every 5 s anyway (NEXTHUD).
#pragma once

namespace piprules {
// v2.4: how long ago t was. The CarPlay state is written by another process: one written between "now" being read and the file being read
// is a few ms NEWER than now, and now - t as unsigned was 49 days: "no state for 15 s", the HUD closed and opened again (car 2026-12-25
// 16:11:42, 16:16:23, 16:25:17, 17:21:37, 17:45:33, 17:45:43; the state was never late in those logs). Newer than now = 0 ms old.
inline unsigned ageMs(unsigned now, unsigned t) { return (int)(now - t) < 0 ? 0u : now - t; }


typedef unsigned int u32;

enum { R_PARKED = 0, R_IDLE, R_GUIDE, R_REVERSE };

const u32 kDwellMs = 3000, kGuideGapMs = 2000 /* v6.0b: the worker already holds 8 s */, kRevOutMs = 600, kFrontOutMs = 1500, kSigTailMs = 400, kTurnHoldMs = 12000, kTurnHoldMm = 60000,
          kSongGuideMs = 6000, kStillParkMs = 120000,
          kShuntMm = 20000;
const int kShuntKmh = 15;

// v2.5: when our route start goes again while the speed-limit test keeps our picture over the factory's warnings (pipon.h, the
// reasons there): twice after a warning comes and twice after it ends (0.3 s, then 2.7 s later), once after its words change, two
// such at least 5 s apart
struct Reclaim {
  bool was = false;
  char seen[48] = {};
  u32 tAt = 0, tDone = 0;
  int left = 0;
  static bool bareSpeed(const char *s) {  // "90km/h", "104 km/h " and nothing else
    while (*s == ' ') s++;
    int n = 0;
    while (*s >= '0' && *s <= '9') { s++; n++; }
    while (*s == ' ') s++;
    if (!n || s[0] != 'k' || s[1] != 'm' || s[2] != '/' || s[3] != 'h') return false;
    s += 4;
    while (*s == ' ') s++;
    return !*s;
  }
  // v5.7, 상허니 (2026-12-29 18:13 "차선 정보가 자꾸 사라졌다 나타나"): the warning went and came again within a second or two (log 18:22:10, 18:22:17): each
  // edge gave two route starts. Gone for less than 1.2 s it is the same warning; back again it gets one start, as for new words
  u32 tOff = 0;
  // v4.3, 상허니 (2026-12-31 14:33 "구간단속구간 진입 전부터 HUD 표기가 안나왔어"): inside a section check the car writes the average, bare ("97km/h"), and every new one takes the
  // HUD from us altogether, as a saved place does: the block in place did not bring it back, only the whole start, and that came once a minute (log 14:08:47 ..
  // 14:11:12: gone for 24, 48 and 37 s). sect: such a check is on; each change of its words, also there and back between two starts, gets a whole start
  bool sect = false, dirty = false;
  char last[48] = {};
  bool step(u32 now, bool on, const char *text, bool enabled, const char *&why) {
    if (on) {
      if (tOff && was && !left) { left = 1; tAt = tDone && now - tDone < 5000 ? tDone + 5000 : now + 300; why = "it came back"; }
      tOff = 0;
    } else if (was && enabled) {
      if (!tOff) tOff = now ? now : 1;
      if (now - tOff < 1200) { on = true; text = seen; }
      else tOff = 0;
    }
    if (!on) { dirty = false; if (!was && !left) sect = false; }   // the two starts after its end are whole ones too
    else if (bareSpeed(text)) sect = true;
    else for (const char *q = text; sect && *q; q++) if (*q >= '0' && *q <= '9') sect = false;   // "50 km/h구간": a limit again ("과속주의" comes in between)
    {
      bool other = false;
      for (u32 i = 0; i + 1 < sizeof last && !other; i++) { other = last[i] != text[i]; if (!last[i] || !text[i]) break; }
      if (other) { u32 i = 0; for (; text[i] && i + 1 < sizeof last; i++) last[i] = text[i]; last[i] = 0; dirty = sect; }
    }
    bool diff = false;
    for (u32 i = 0; i < sizeof seen && !diff; i++) { diff = seen[i] != text[i]; if (!seen[i] || !text[i]) break; }
    // v4.2: a section check's average ("90km/h") changes all the time: its changes give a new start every 15 s at most (as NEXTHUD's
    // rule for texts that flip), not every 5 s
    const u32 gap = sect ? 4000 : 5000;
    if (sect && dirty && on == was) diff = true;
    if (on != was) { left = 2; tAt = now + 300; why = on ? "it came" : "it ended"; }
    else if (on && diff && !left) { left = 1; tAt = tDone && now - tDone < gap ? tDone + gap : now + 300; why = "its words changed"; }
    if (on && (on != was || why || !diff)) {
      u32 i = 0;
      for (; text[i] && i + 1 < sizeof seen; i++) seen[i] = text[i];
      seen[i] = 0;
    }
    was = on;
    if (!enabled) { left = 0; why = nullptr; }
    if (!left || (int)(now - tAt) < 0) return false;
    left--;
    dirty = false;
    tAt = now + 2700;
    tDone = now;
    return true;
  }
};
// v5.8, 상허니 (2026-12-30 05:17 "순정방식으로 차선 그리는거 지금처럼 사용하고 싶어. 화면 깜빡이지 않게 해줘"): what a due Reclaim sends. The warning is written into
// maneuver 0's description alone, so that block with the lanes in it is enough (kPart, 10 frames in place); the whole route start (97 frames, the
// guidance built up anew, the row emptied) only as a safeguard behind it, once a minute at most and when nothing is under way
// v4.3, 상허니 (2026-12-31 17:23 "미니맵에 단속 카메라 위치를 아이콘으로 표시 가능해?"): how far on the camera is, metres. The factory's countdown comes in steps ("1.2 km",
// "830 m"); between them the way driven comes off, so that the sign stands still on the map. shown: as our picture says it, lead metres short of it
struct CamAt {
  int cm = -1, was = -1; u32 t = 0;
  static int read(const char *s, int &step) {
    int v = 0, d = 0, f = 0; bool any = false;
    for (; *s >= '0' && *s <= '9' && v < 100000; s++) { v = v * 10 + *s - '0'; any = true; }
    if (*s == '.' && s[1] >= '0' && s[1] <= '9') { d = s[1] - '0'; f = 1; s += 2; }
    while (*s == ' ') s++;
    if (!any) return -1;
    if (s[0] == 'k' && s[1] == 'm') { step = f ? 100 : 1000; return v * 1000 + d * 100; }
    if (s[0] == 'm' && !f) { step = 20; return v; }
    return -1;
  }
  int at(u32 now, const char *shown, int lead, int cmS) {
    int step = 0; const int m = shown ? read(shown, step) : -1;
    if (m < 0) { cm = was = -1; t = now; return -1; }
    const u32 dt = now - t; t = now;
    const int to = (m + lead) * 100;
    if (cm < 0 || dt > 3000) { cm = to; was = m; return cm / 100; }
    cm -= (int)((u32)(cmS > 0 ? cmS : 0) * dt / 1000u);
    if (m != was) { was = m; const int e = to - cm; cm += e > step * 100 || e < -step * 100 ? e : e / 3; }
    if (cm < to - step * 100) cm = to - step * 100;
    if (cm < 0) cm = 0;
    return cm / 100;
  }
};
// v4.3: the CarPlay arrows' mark is there although our picture has the HUD. The worker takes its mark away itself within a second; one that stays
// belongs to a session that ended: true once, two seconds on
struct LeftArrow {
  u32 tSeen = 0, tLook = 0;
  bool look(u32 now) { if (tLook && now - tLook < 1000) return false; tLook = now ? now : 1; return true; }   // once a second
  bool step(u32 now, bool there) {
    if (!there) { tSeen = 0; return false; }
    if (!tSeen) { tSeen = now ? now : 1; return false; }
    if (now - tSeen < 2000) return false;
    tSeen = 0;
    return true;
  }
};
struct Repair {
  enum { kNothing, kPart, kWhole };
  static const u32 kWholeGapMs = 60000, kAfterMs = 2700;
  u32 tWhole = 0, tPart = 0;
  bool owe = false;
  void whole(u32 now) { tWhole = now; owe = false; }
  int step(u32 now, bool go, bool more, bool all = false) {   // all (v4.3): the warning took the whole HUD (Reclaim::sect)
    if (go && all) { tPart = tWhole = now; owe = true; return kWhole; }
    if (go) { tPart = now; owe = true; return kPart; }
    if (owe && !more && now - tPart >= kAfterMs && now - tWhole >= kWholeGapMs) { whole(now); return kWhole; }
    return kNothing;
  }
};
// v6.1: the count of the factory navigation's registrations, as the watch gives it (rgkombi.cpp): one more -> true a second later, once in 15 s at most.
// The first number seen, and a smaller one (the watch began anew), are only taken down
// v4.3, 상허니 (2026-12-31 22:36 "자동복구만 반영"): the instruments and the head unit had lost each other for some seconds and the instruments began the HUD's
// picture anew: our connections stay, all we send is taken and nothing is seen. They tell it with one more newDisplaySink for the same HUD. That sign, and that the
// connection has to be opened anew, is NEXTHUD's finding (v2.0.3, https://github.com/G30-ID6/NEXTHUD, CopyLeftS); the rule here is our own:
// 2 s after the sign, never under a warning of the car; the next one 30 s later at the earliest, then 2 minutes, then 10 (a sign that keeps coming must not
// make the HUD blink), from the start again after half an hour without one. A sign within 5 s of a route start of ours may be the answer to it: only
// taken when the factory navigation registered anew as well (reg: its count) in the last 10 s
struct Anew {
  u32 tDue = 0, tDone = 0, tOwn = 0, tReg = 0; int n = 0, reg = -1; bool any = false;
  void own(u32 now) { tOwn = now ? now : 1; }
  void opened(u32 now) { own(now); tDue = 0; }
  bool told(u32 now) {                                               // the sign came; false: taken for the answer to our own start
    if (tOwn && now - tOwn < 5000 && !(tReg && now - tReg < 10000)) return false;
    if (any && now - tDone > 1800000u) n = 0;
    const u32 gap = n < 2 ? 30000u : n < 3 ? 120000u : 600000u;
    if (!tDue) { tDue = any && now - tDone + 2000 < gap ? tDone + gap : now + 2000; if (!tDue) tDue = 1; }
    return true;
  }
  bool step(u32 now, int count, bool warn) {                          // true: close and open now
    if (reg >= 0 && count > reg) tReg = now ? now : 1;
    reg = count;
    if (!tDue || warn || (int)(now - tDue) < 0) return false;
    tDue = 0; tDone = now; any = true; n++;
    return true;
  }
};
struct Retake {
  int seen = -1;
  u32 tDue = 0, tDone = 0;
  bool step(u32 now, int count) {
    if (seen >= 0 && count > seen && !tDue) tDue = tDone && now - tDone < 14000 ? tDone + 15000 : now + 1000;
    seen = count;
    if (!tDue || (int)(now - tDue) < 0) return false;
    tDue = 0; tDone = now;
    return true;
  }
};
// v6.1: a saved place ("집") comes the way a camera's text does, but it takes the HUD altogether (nexthud-aa, the same document): no digit in it and none of
// the words of a limit. The block in place is not enough then: the whole start
inline bool isPlace(const char *t) {
  static const char *const k[] = { "단속", "구간", "과속", "속도", "주의", "보호", "카메라", "경고", "공사", "사고", "위험", "peed", "amera" };
  if (!t || !t[0]) return false;
  for (const char *p = t; *p; p++) {
    if (*p >= '0' && *p <= '9') return false;
    for (u32 i = 0; i < sizeof k / sizeof k[0]; i++) {
      u32 j = 0;
      while (k[i][j] && p[j] == k[i][j]) j++;
      if (!k[i][j]) return false;
    }
  }
  return true;
}
struct In {
  u32 now;
  int gear;           // CDS: 1 P, 2 R, 3 N, 5..12 D
  int speed;          // km/h, -1 unknown
  int signal;         // 0 off, 1 left, 2 right, 3 hazard
  int pdcStatus;      // CDS sensors.PDCStatus: 1 on
  int pdcMinCm;       // the nearest sensor value (cm), 999 none
  int pdcFrontCm;     // v3.1: the nearest front sensor (cm), 999 none
  bool route;         // the iPhone guides now (have + known)
  int turn, dist;     // its manoeuvre and metres
  unsigned songKey;   // a hash of title + artist, 0 = no title
  bool noPark = false; // v4.5: the menu: no parking sensor screen
  int holdM = 0;           // v4.7: the turn passed is held this many metres (0: 60): moving over at speed takes longer
  bool turnDone = false;   // v3.0: the car's heading says the held turn is driven (the AR picture's ArMove): no need to hold it on
  bool sportFirst = false; // v5.4: SPORT, and the menu gives the sport gauge the HUD also while a route runs
  bool routeEnded;    // v6.0b: the iPhone ended the route: no gap, no dwell
};
struct Out {
  int screen;
  bool route;         // the guidance screen's turn and distance are valid
  int turn, dist;     // what to draw (held at 0 m after a turn passed)
  bool held;          // v4.7: it is held
  bool released = false; int releasedTurn = 0; u32 heldMs = 0, heldM = 0;   // v4.9: a turn passed is let go now
  int signal;         // what to draw: 0 none
  bool sigLit;
  bool songOnGuide;
  bool fast;          // a lamp blinks: post every 250 ms
};

struct Rules {
  int screen = R_PARKED;
  u32 tScreen = 0, tRoute = 0, tRevOff = 0, tStill = 0, tNearOff = 0;
  bool rev = false, near = false, haveRoute = false;
  int lastTurn = -1, lastDist = -1, rTurn = 0, rDist = 0;
  u32 tLast = 0;             // since when lastTurn is the step told
  u32 tWas = 0, stood = 0;   // v4.9: how long the car stood while a turn is held: waiting for people on the crossing is not the turn's end
  int relTurn = -1; u32 tRel = 0, mmRel = 0;   // v5.7: the last turn let go because it was driven
  bool holding = false; int holdTurn = 0, holdDist = 0; u32 tHold = 0, mmHold = 0, mm = 0, tMm = 0, mmRev = 0;
  int sigOn = 0; u32 tSigOn = 0, tSigOff = 0;
  unsigned songKey = 0; u32 tSong = 0;

  Out step(const In &in) {
    const u32 now = in.now ? in.now : 1;
    Out o;
    // the distance driven, from the car's speed (km/h -> mm per ms: x 1000000 / 3600000)
    if (tMm && in.speed > 0 && now - tMm < 2000) mm += (u32)in.speed * (now - tMm) * 5 / 18;
    tMm = now;
    if (!holding) stood = 0;
    else if (in.speed == 0 && now - tWas < 2000 && stood < 90000) stood += now - tWas;
    tWas = now;

    // reverse, and the parking sensors
    // v6.0 (the owner, 2026-12-21: "R을 넣었다가 D를 넣어도 R에서 전환이 안됨. 카메라가 꺼져야 돌아옴"): the parking-sensor rule
    // (PDC on, something within 90 cm) held the reverse screen in D as long as the camera stayed on. Reverse is the gear R alone
    (void)in.pdcMinCm;
    // v3.1 (the owner, 2026-12-22: "앞쪽 주차 센서도 나오게 해줘"): forward parking: not in R or P, the parking sensors on, at most
    // 10 km/h and something within 100 cm in FRONT shows the parking picture at once; it goes 1.5 s after that stops being so. Only
    // the front sensors count here, so backing up to a wall and then D does not hold the picture (the v6.0 fault)
    {
      const bool f = in.gear != 2 && in.gear != 1 && in.pdcStatus == 1 && in.speed >= 0 && in.speed <= 10 && in.pdcFrontCm < 100;
      if (f) { near = true; tNearOff = 0; }
      else if (near) {
        if (!tNearOff) tNearOff = now;
        if (now - tNearOff >= kFrontOutMs) near = false;
      }
      if (in.gear == 2 || in.gear == 1) near = false;
    }
    // v4.0 (the owner, 2026-12-23: "D로 넣을 때 센서 화면이 바로 꺼져 ... 카메라 켜짐 꺼짐으로 구분할 수는 없을까?"): shunting, R - D - R,
    // keeps the picture while the car's own parking display is on: CDS sensors.PDCStatus is 1 from R until the car ends it (all logs of
    // 12-20..23: on 0.1 s after R, on through the D in between, off by driving away at 7-30 km/h or with the ignition). Driving
    // off for good must not wait for that (the v6.0 fault, the owner 12-21: "카메라가 꺼져야 돌아옴"): 15 km/h or 20 m forward ends it,
    // and so does P. Only R starts it
    const bool shunt = rev && in.gear != 2 && in.gear != 1 && in.pdcStatus == 1 && in.speed < kShuntKmh && mm - mmRev < kShuntMm;
    if (in.gear == 2) { rev = true; tRevOff = 0; mmRev = mm; }
    else if (shunt && !tRevOff) {}
    else if (rev) {
      if (!tRevOff) tRevOff = now;
      if (now - tRevOff >= kRevOutMs) rev = false;
    }

    // the route, through gaps, and the turn passed at 0 m
    if (in.route) {
      if (!holding && haveRoute && lastDist >= 0 && lastDist <= 50 && in.dist > lastDist + (in.turn != lastTurn ? 30 : 80) /* v4.7: also two of a kind, one after the other */ &&
          lastTurn != 0 /* straight on needs no hold */ && now - tLast >= 400 /* 상허니 (the drive to 샛별 of 2026-12-31 played again, 13:45:08): the next step told for one picture with the metres of the one before, 6 m, then its own 433: a turn nobody has driven stood at 0 m for 27 s */ &&
          !(lastTurn == relTurn && now - tRel < 8000 && mm - mmRel < 40000) /* v5.7: told once more at 0 m just after it was driven (TMAP, 19:21:34) */) {
        holding = true; holdTurn = lastTurn; holdDist = in.dist; tHold = now; mmHold = mm;
      }
      // 상허니 (2027-01-02 13:03 "회전 후 직진 복귀하는데 시간 오래 걸렸어"; the log: no speed from the car, every turn held for 12 s): without the car's speed the phone's
      // own metres to the next step tell it: 30 m of them is the 10 m to the crossing and 20 m past it
      if (in.dist > holdDist) holdDist = in.dist;
      // 상허니 (2027-01-02 14:42): a roundabout is longer: 10 m to it, the ring as far as the way out lies, 10 m more
      const int ring = holdTurn == 14 ? 50 : holdTurn == 16 ? 75 : holdTurn == 15 ? 100 : 0;
      const bool byPhone = holding && in.speed < 0 && holdDist - in.dist >= (ring ? ring : 30);
      // 상허니 (2027-01-02 14:20 "경로안내 품질 높여"): in his logs the next turn stood within 150 m 26 times, 43 m once and again, and the one driven was held up to 60 m:
      // no longer than half the way to the next one (25 m at least); a slight one or a fork, which the wheel hardly shows, 40 m
      u32 most = in.holdM > 60 ? (u32)in.holdM * 1000u : kTurnHoldMm;
      if (holding) {
        if ((holdTurn == 3 || holdTurn == 4 || holdTurn == 8 || holdTurn == 9 || (holdTurn >= 11 && holdTurn <= 12) || holdTurn == 17 || holdTurn == 18) && most == kTurnHoldMm) most = 40000;
        if (ring && most == kTurnHoldMm) most = (u32)(ring + 30) * 1000u;   // the wheel says it sooner (pipon.h ringOver)
        if (holdDist > 0 && holdDist < 120 && !ring) { const u32 half = holdDist < 50 ? 25000u : (u32)holdDist * 500u; if (half < most) most = half; }
      }
      if (holding && (in.turnDone || byPhone || now - tHold - stood >= (ring && in.speed >= 0 ? 25000u : kTurnHoldMs) || mm - mmHold >= most)) { if (in.turnDone) { relTurn = holdTurn; tRel = now; mmRel = mm; } holding = false; o.released = true; o.releasedTurn = holdTurn; o.heldMs = now - tHold; o.heldM = (mm - mmHold) / 1000u; }
      tRoute = now;
      haveRoute = true;
      rTurn = holding ? holdTurn : in.turn;
      rDist = holding ? 0 : in.dist;
      // 상허니 (log of 2027-01-02 15:37:23): when a route begins TMAP says its first step 0.1 s before the metres to it, so 0 m and then 123 m looked like a turn
      // passed: its arrow stood at 0 m for 23 s. 0 m counts as "at the turn" only after the last 60 m to it
      if (!holding && !(in.dist == 0 && (lastDist < 0 || lastDist > 60))) { if (in.turn != lastTurn || lastDist < 0 || in.dist > lastDist + 80) tLast = now; lastTurn = in.turn; lastDist = in.dist; }
    } else if (haveRoute && (in.routeEnded || now - tRoute >= kGuideGapMs)) {
      haveRoute = false; holding = false; lastTurn = lastDist = -1;
    }

    // parked: P, or standing still 2 minutes; moving 5 km/h or R ends it
    if (in.speed >= 5 || in.gear == 2) tStill = 0;
    else if (in.speed == 0 && !tStill) tStill = now;
    bool parked = in.gear == 1 || (tStill && now - tStill >= kStillParkMs);

    // v4.5 (the owner, 2026-12-23 20:48: "설정에 주차 시 화면 표시를 켜고 끌 수 있게 해줘"): off, the screen that would be there without
    // it stays. rev and near go on being kept, so switching it on in R shows it at once
    int want = (rev || near) && !in.noPark ? R_REVERSE : haveRoute && !in.sportFirst ? R_GUIDE : parked ? R_PARKED : R_IDLE;
    if (want != screen) {
      bool up = want > screen || screen == R_REVERSE;  // reverse leaves by its own 1 s rule
      if (want == R_IDLE && screen == R_PARKED) up = true;  // moving off: at once
      if (up || in.routeEnded || now - tScreen >= kDwellMs) { screen = want; tScreen = now; }
    }
    if (!tScreen) tScreen = now;

    // the turn signal: the lever's state, a tail, the lamp's beat from the moment it went on
    if (in.signal > 0) {
      if (in.signal != sigOn) { sigOn = in.signal; tSigOn = now; }
      tSigOff = 0;
    } else if (sigOn) {
      if (!tSigOff) tSigOff = now;
      if (now - tSigOff >= kSigTailMs) sigOn = 0;
    }
    o.signal = sigOn;
    o.sigLit = sigOn && (now - tSigOn) % 700u < 380u;

    // the song
    if (in.songKey && in.songKey != songKey) { songKey = in.songKey; tSong = now; }
    o.songOnGuide = tSong && now - tSong < kSongGuideMs;

    o.screen = screen;
    o.route = haveRoute;
    o.turn = rTurn;
    o.dist = rDist; o.held = holding;
    o.fast = sigOn != 0;
    return o;
  }
};

// v4.4, 상허니 (2027-01-01 07:05): where the map's data comes from, for 5 s in the road's place, once after our start: from the first picture
// that shows it with the engine running (or 60 s after our start, the revs unknown)
struct Credit {
  enum { kMs = 5000, kWaitMs = 60000 };
  int st = 0;       // 0 not asked (no map file), 1 waits, 2 shown, 3 done
  u32 t = 0;
  void begin(u32 now) { if (!st) { st = 1; t = now; } }
  bool wants(u32 now, bool engine) {
    if (st == 2 && now - t >= kMs) st = 3;
    return st == 2 || (st == 1 && (engine || now - t >= kWaitMs));
  }
  bool shown(u32 now) { if (st != 1) return false; st = 2; t = now; return true; }   // a picture with it went out; true: the first one
};
}  // namespace piprules
