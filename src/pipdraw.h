// CPA_own v5.2 — the PiP picture on the 277 x 160 HUD surface.
//
// Nothing here draws a curve or rasterizes a font. tools/pip_assets.py bakes every glyph (Inter / Pretendard, hinted, tabular
// digits), the car, the parking-sensor segments, the arrows and their glows into one atlas; this file only composites it.
// So the unit does a few thousand alpha blends a frame, and the simulator, which blits the same atlas, shows the same picture.
//
// Korean road names stay in the guidance graph's own text cell (the factory font). The few fixed Korean words the picture
// needs (도착, 다음, 구간단속, 분 ...) are baked.
//
// Five screens, highest priority first, one at a time; each field has exactly one owner (decide()).
#pragma once
#ifndef PIPART_HEADER
#define PIPART_HEADER "pipart.h"
#endif
#include PIPART_HEADER
#include "pipwords.h"
#include "minimap.h"

// Integer arithmetic only: the plugin's libraries pull no soft-float helpers from the unit's libc, and this must not either.
#ifdef PIPDRAW_HOST
#include <string.h>
#else
extern "C" { void *memset(void *, int, __SIZE_TYPE__); }
#endif

namespace pipdraw {

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;

enum { K = pipart::SCALE, W = 277 * K, H = 160 * K };

enum Turn { T_STRAIGHT = 0, T_RIGHT, T_LEFT, T_SLIGHT_R, T_SLIGHT_L, T_SHARP_R, T_SHARP_L, T_UTURN, T_FORK_R, T_EXIT_R, T_NONE,
            // v5.8 (the owner, 2026-12-21: "화살표 모양이 티맵과 다른 거"): TMAP's 분기점 (iAP2 49 / 50 / 13 / 14) is a fork, its arrival a pin
            T_FORK_L, T_EXIT_L, T_ARRIVE, T_ROUND_R, T_ROUND_L, T_ROUND_S,
            T_KEEP_L, T_KEEP_R,   // v5.8b: TMAP's 분기점 (the owner's photo 11:39): move over a little, then straight on
            T_COUNT };

// ---- what the car is doing, as the plugin already reads it -----------------------------------------------------------------------
struct Inputs {
  // CDS
  int gear;            // 1=P 2=R 3=N 4=D 5..12 = D1..D8, 15/0 = unknown
  int rpm;             // engine.RPMSpeed
  int speed;           // driving.speedActual, km/h
  int turnSignal;      // 0 off, 1 left, 2 right, 3 hazard
  int pdcRear[8];      // cm, left1..left4 right4..right1; 253 nothing there, 254 sensors off
  int pdcFront[8];
  bool pdcOn;
  int door[2][2];      // v4.4: beside the front and the rear door, [left, right], cm, worked out by pipside.h; 253 nothing known
  // the factory navigation (MOST 52)
  bool bmwRouting;     // 52/467 seen
  int bmwRemainM;      // 52/d10 metres to the destination
  bool idRoad;         // v4.5: AR mode without a route: drawArIdle (arBend, arPhase)
  int destSide;        // v4.4: the destination at the left -1, the right 1, 0 = not said
  char junc[64];       // v4.3: the junction's name as TMAP has it
  int jRoads, jKind; bool jBeside, jIc, jDown, jHeld; bool onBridge;   // onBridge (v4.5): the turn to come lies on the bridge the car is on   // v4.3: held while it is driven, when the phone is on to the next one
  int leftMin;         // v4.3: minutes to the destination, -1 = not known (until v4.2 the arrival's clock)
  int bmwLanes;        // 52/470 lane count, 0 = none
  u16 bmwLaneMask;     // bit per lane, 1 = take it
  int limitKmh;        // the posted limit, 0 = none (v2.3: the speed-limit test fills it from the factory warning)
  bool warning;        // the factory's camera warning is up
  int warnRemainM;     // metres left in the warned stretch, -1 unknown
  // CarPlay
  bool cpConnected, cpRouting;
  int cpTurn;          // Turn
  int cpRemainM;
  int cpLanes;
  u16 cpLaneMask;
  // v5.8: each lane's own directions as the iPhone sends them (TMAP: a lane for straight and right shows both), degrees, positive
  // = right; the one to drive in it (hl) drawn in red when the lane is to be taken; cpLaneNa 0 = not sent
  int cpLaneNa[8], cpLaneDir[8][3], cpLaneHl[8];
  int thenTurn;        // the manoeuvre after this one, T_NONE if none
  int thenM;
  // clock and trip (MOST e0)
  int clockH, clockM;
  int tripMin, tripKm;
  int dateMo, dateD, weekday;   // the unit's clock (MOST e0/515): month, day, 0 = Sunday .. 6, -1 unknown
  bool sigLit;         // the lamp's blink phase (on / off) while turnSignal is set
  // v5.3: the song now playing (CarPlay: the iPhone's NowPlaying; the factory's USB player not found yet), UTF-8
  char song[96], artist[96];
  // v6.0: under the arrow the road and the neighbourhood ("돌교동 / 돌교 · 가온동"); the route done, 0..1000 (-1 none)
  char road[96], dong[64];
  int progress, routeLeftM;   // routeLeftM: the route left (metres), 0 = not known
  bool songFresh;      // changed within the last few seconds: shown on the guidance screen too
  bool parked;         // v5.5: decided by the caller with its own timing (P, or standing long): the parked screen
  int forceScreen;     // v5.7: the screen piprules.h chose (its timing), -1 = by priority alone
  // v2.1 (the owner, 21:44): the outside temperature beside the clock (CDS sensors.temperatureExterior, tenths), the drive mode
  // beside the gear (CDS driving.mode35up; 0 = not known)
  int tempX10; bool tempKnown; int driveMode;
  bool lowIdle;        // v3.0: the same for the parked and the no-route screen, its own switch
  bool low;            // v2.5: the menu's "date and song at the bottom" (the directions screen)
  bool credit;               // v4.4: where the map's data comes from, in the road's place (kCredit)
  bool hideDate, hideRoad;   // v4.1: the date and the clock; the road and the neighbourhood
  bool hideNext, hideEta, hideBar, hideGear, hideGulls;   // v2.9: the same, the lists of the usual and of the AR mode
  bool turnSign;       // v3.5, 상허니: AR: this turn's arrow before its distance, its own menu row now
  bool lanesBelow;                     // v3.6, 상허니: the instrument draws the lanes under our picture (pipbelow.h): no row of ours
  bool smallTurn;                      // 상허니 (2026-12-31 05:34 "일반모드 경로안내 이번 화살표가 좀 큰거 같아 설정에서 70%수준으로 줄일 수 있는 옵션을 만들어줘")
  const minimap::Scene *map; bool mapMode;   // 상허니 (2026-12-31 10:23 v4.3): the mini map, 0 = none; mapMode (10:35 "안내모드에 미니맵 모드도 추가로"): it is the whole screen
  bool arLine;                         // 상허니 (2026-12-30 18:31 "도로명 노래제목이 하단에 흐르도록 선택할 수 있게 해줘. 번갈아 나오게")
  bool hideLanes, hideSong, hideRpm;   // v2.1: the menu's switches (off = not drawn)
  // v2.3: the speed-limit test: the factory warning merged in (on, its words without the number, the countdown, its bar %, -1 none)
  bool limitOn; char limitLabel[32], limitDist[16]; int limitBar;
  int camM;   // v4.3: how far on the camera is, metres; -1 none
  int limitAvg;        // v4.2: a section check (구간단속): the average speed so far as the factory sends it, 0 = none; limitKmh its limit, 0 = not known

  // v5.4: the sport gauge (drive mode SPORT, no route drawn): the values as they are, -1 = not known
  bool sport; int spRpm, spNm, spPs;
  int gMax, gMaxLat, gMaxLon;   // v2.6: the drive's highest G (hundredths) and where it was, 0 = none yet
  int arM;                      // v2.9: the distance the bend is drawn at, eased between the phone's steps (-1: as it is)
  int arFrom, arOff;            // v4.7: a way off to the side: from how many metres before it it opens, over how many after it is done (0: 90, 55)
  int arPast;                          // v3.3: metres driven since the turn stands at 0 m
  bool arReal; int arBend, arTurned;   // v3.0: drawn as the car really moves: the road's bend now (v4.2: how far it turns, 1/16 degree, +-1440, + right), how much of the turn is driven (0..256)
  bool ar; int arLeave; /* v3.5: what is left of the turn before, +-256: + right */ int passKind, passCm; /* v3.6: the structure the car is at after the phone's step went on, cm to it (- behind) */ int arPhase, arWave /* v3.5: cm of road from wave to wave, 0: 1700 */;         // v2.7: the directions as a road ahead (drawAr); its arrows' run, 0..255
  int mapJ; bool mapBeside, mapDown, intoIt;   // v6.4: what the map (roadkind.h) has at the turn's place
  bool plus;                    // v2.6: SPORT PLUS: the screen of its own (drawPlus)
  int zSt, zMs, zBest;          // v2.6: 0-100 km/h: 0 nothing, 1 standing, 2 running, 3 done, 4 done and the best; ms, 0 = none
  bool gOk; int gLat, gLon;   // v2.5: hundredths of a g: + turning right, + accelerating

  void clear() { memset(this, 0, sizeof *this); spRpm = spNm = spPs = -1; leftMin = -1; arM = -1; warnRemainM = -1; limitBar = -1; camM = -1; door[0][0] = door[0][1] = door[1][0] = door[1][1] = 253; thenTurn = T_NONE; cpTurn = T_STRAIGHT; weekday = -1; sigLit = true; forceScreen = -1; progress = -1; }
};

enum Screen { S_PARKED = 0, S_IDLE, S_GUIDE, S_WARNING, S_REVERSE };

// ---- who owns which field ------------------------------------------------------------------------------------------------------
//   turn, distance  the side that is routing; both -> CarPlay (the driver just set that destination)
//   lanes, arrival  the factory whenever it has them (Korean carriageways; a real hh:mm)
// v4.3 (the owner, 2026-12-26 18:27: "고가도로 옆길, 둑방길 사거리에서는 사거리 모양이 좀 보이게 하고 오거리도 오거리 모양이 ... 언더패스도 다리 아래로 가는
// 모양, 터널은 터널입구를 지나는 모양"): what the junction looks like. TMAP sends no angles of its roads (field 10 and 11 never came: 270
// manoeuvres of his drives), but its name ("나래 오거리 / 달빛교": the junction, then where to) and each lane's directions. The roads are
// those the lanes name and the way's own; a crossroads or a five-way junction by its name gets the ones missing: across it both ways and
// straight on, and for the fifth a slanting one, at the side away from the way (a guess: TMAP does not say where it lies)
enum JKind { J_NONE = 0, J_TUNNEL, J_UNDER, J_OVER, J_TOLL };   // v4.5: J_TOLL, a toll plaza
struct Junc { int roads, kind; bool beside, ic, down; };   // down: the way leaves a bridge at its side and goes down   // ic (v4.5): an interchange of motorways, by its name   // roads: bit i = the direction -90 + 45 i, 0 = not known; beside: the way goes past the structure, not on it
inline bool jHas(const char *s, const char *w) {  // in the name's first part
  for (; *s && *s != '/'; s++) { int i = 0; while (w[i] && s[i] == w[i]) i++; if (!w[i]) return true; }
  return false;
}
// v5.7: the step before led to a bridge (named after its '/'), and the one now is at that bridge
inline bool ontoBridge(const char *before, const char *now) {
  while (*before && *before != '/') before++;
  return *before && (jHas(before + 1, "고가") || jHas(before + 1, "육교")) && (jHas(now, "고가") || jHas(now, "육교"));
}
inline bool jSays(const char *s, const char *w) {  // anywhere in the name, where to included
  for (; *s; s++) { int i = 0; while (w[i] && s[i] == w[i]) i++; if (!w[i]) return true; }
  return false;
}
inline bool jTown(const char *s) { return jHas(s, "거리") || jHas(s, "교차로"); }   // a crossing in a town, by its own name ("나래 오거리 / 다온IC")
inline int jBit(int deg) { return deg <= -68 ? 0 : deg <= -23 ? 1 : deg < 23 ? 2 : deg < 68 ? 3 : 4; }
inline int jWay(int turn) {                       // the way's own direction, -1 where the sign alone can say it
  switch (turn) {
    case T_STRAIGHT: return 2;
    case T_RIGHT: case T_SHARP_R: return 4;
    case T_LEFT: case T_SHARP_L: return 0;
    case T_SLIGHT_R: case T_FORK_R: case T_KEEP_R: return 3;
    case T_SLIGHT_L: case T_FORK_L: case T_KEEP_L: return 1;
    default: return -1;
  }
}
// 상허니 (2026-12-31 14:33 "톨게이트 진입 후 우측으로 빠지는 길이 고가도로 옆길로 나왔고 … 고속도로 진출할때도"): on a motorway and at its interchanges the way off to a side is an exit.
// Its bridges are on the map as elevated roads: they made it the way past a bridge
inline bool jMotorway(const Inputs &in) {
  const char *s = in.junc;
  if (jTown(s)) return false;
  return jSays(s, "고속도로") || jSays(in.road, "고속도로") || jHas(s, "IC") || jHas(s, "JC") || jHas(s, "TG") || jHas(s, "나들목") || jHas(s, "분기점") || jHas(s, "인터체인지") || jHas(s, "톨게이트") || jHas(s, "요금소") || jHas(s, "영업소");
}
inline Junc junctionOf(const Inputs &in) {
  Junc j = { 0, J_NONE, false, false, false };
  if (in.jHeld) { j.roads = in.jRoads; j.kind = in.jKind; j.beside = in.jBeside; j.ic = in.jIc; j.down = in.jDown; return j; }
  const char *s = in.junc;
  const int way = in.cpRouting ? jWay(in.cpTurn) : -1;
  // v4.5, 상허니 (2026-12-28 23:07 "인터체인지랑 톨게이트도 그려줘"): by their names, as the bridges. None of his logs has a motorway in it: the words are
  // those of the road signs. "OO IC 네거리" is a crossroads in a town
  j.ic = in.cpRouting && (jHas(s, "IC") || jHas(s, "JC") || jHas(s, "나들목") || jHas(s, "분기점") || jHas(s, "인터체인지")) && !jHas(s, "거리") && !jHas(s, "교차로");
  // v4.5, 상허니 (2026-12-28 23:16 "고가도로에서 오른쪽 내리막 같은 구간 표시는?"): the phone never says that a road goes down. Off to a side while still on
  // the bridge, or a bridge's name with the word for its way out: that goes down
  const bool fast = jMotorway(in);
  const bool off = fast && in.cpRouting && (in.cpTurn == T_EXIT_R || in.cpTurn == T_EXIT_L || in.cpTurn == T_FORK_R || in.cpTurn == T_FORK_L || in.cpTurn == T_KEEP_R || in.cpTurn == T_KEEP_L);
  if (off) j.ic = true;
  const int side = in.cpRouting ? in.cpTurn == T_EXIT_R || way == 3 ? 1 : in.cpTurn == T_EXIT_L || way == 1 ? -1 : 0 : 0;
  if (side && !off && (in.onBridge || ((jHas(s, "고가") || jHas(s, "육교")) && (jHas(s, "진출") || jHas(s, "출구") || jHas(s, "내리막") || jHas(s, "하부")))) && !jHas(s, "거리")) { j.down = true; return j; }
  if (in.mapDown && side && !fast) { j.down = true; return j; }      // v6.4: the map has a way down (or a ramp) off the elevated road just there
  if (way < 0) return j;
  if (way > 0 && way < 4 && (jHas(s, "톨게이트") || jHas(s, "요금소") || jHas(s, "영업소") || jHas(s, "TG")) && !jHas(s, "거리") && !jHas(s, "교차로")) { j.kind = J_TOLL; return j; }
  if (off || in.intoIt) {}                         // an exit of a motorway; or the structure named comes after this turn, straight on ("솔빛 지하차도 / 새나루", then "솔빛 지하차도"): not beside it
  else if (jHas(s, "터널")) j.kind = J_TUNNEL;
  else if (jHas(s, "지하차도") || jHas(s, "언더패스") || jHas(s, "굴다리")) j.kind = J_UNDER;
  else if (jHas(s, "고가") || jHas(s, "육교")) j.kind = J_OVER;
  if (!j.kind && in.mapJ && !off && !in.intoIt && !(in.mapBeside && fast) && way > 0 && way < 4) { j.kind = in.mapJ; j.beside = in.mapBeside; return j; }   // v6.4: the phone does not name it, the map has it there
  if (j.kind) {
    j.beside = jHas(s, "옆") || (way == 3 && !jHas(s, "진입"));
    if (way == 0 || way == 4) { j.kind = J_NONE; j.beside = false; }
    else return j;
  }
  const int ways = jHas(s, "육거리") ? 6 : jHas(s, "오거리") ? 5 : jHas(s, "네거리") || jHas(s, "사거리") ? 4 : jHas(s, "삼거리") ? 3 : 0;
  int b = 0;
  for (int i = 0; i < in.cpLanes && i < 8; i++)
    for (int k = 0; k < in.cpLaneNa[i] && k < 3; k++) { const int d = in.cpLaneDir[i][k]; if (d > -150 && d < 150) b |= 1 << jBit(d); }
  if (!ways && !(b & ~(1 << way))) return j;      // nothing is known of the others
  if (way == 2 && !ways) return j;                // straight on, a place without a name: no crossing said
  b |= 1 << way;
  // v3.9 of 2026-12-30, 상허니 (08:36, 나래 오거리: "오거리인데 육거리로 보임"): the lanes named all four others (left, half left, half right, right) and straight on came
  // on top. What the lanes name counts first; the name only fills up to its number: across both ways, straight on, then the slanting ones
  if (ways >= 4) {
    int have = 0; for (int i = 0; i < 5; i++) have += b >> i & 1;
    const int fill[5] = { ways == 4 && way == 1 ? -1 : 0, ways == 4 && way == 3 ? -1 : 4, 2, way <= 2 ? 3 : 1, way <= 2 ? 1 : 3 };
    for (int i = 0; i < (ways == 4 ? 3 : 5) && have < ways - 1; i++) if (fill[i] >= 0 && !(b >> fill[i] & 1)) { b |= 1 << fill[i]; have++; }
  }
  if (b & (b - 1)) j.roads = b;
  return j;
}
struct Plan {
  Screen screen;
  bool fromCp, laneDirs;
  int turn, remainM, lanes; u16 laneMask;
  bool haveEta; int leftMin;
};
inline Plan decide(const Inputs &in) {
  Plan p;
  p.fromCp = false; p.laneDirs = false; p.turn = T_STRAIGHT; p.remainM = -1; p.lanes = 0; p.laneMask = 0;
  p.haveEta = in.leftMin >= 0; p.leftMin = in.leftMin;
  if (in.bmwLanes > 0) { p.lanes = in.bmwLanes; p.laneMask = in.bmwLaneMask; }
  else if (in.cpRouting && in.cpLanes > 0) { p.lanes = in.cpLanes; p.laneMask = in.cpLaneMask; p.laneDirs = true; }
  if (in.cpRouting) { p.fromCp = true; p.turn = in.cpTurn; p.remainM = in.cpRemainM; }
  else if (in.bmwRouting) { p.turn = T_STRAIGHT; p.remainM = in.bmwRemainM; }
  if (in.forceScreen >= 0)                p.screen = (Screen)in.forceScreen;
  else if (in.gear == 2)                  p.screen = S_REVERSE;
  else if (in.warning)                    p.screen = S_WARNING;
  else if (in.cpRouting || in.bmwRouting) p.screen = S_GUIDE;
  else if (!in.parked)                    p.screen = S_IDLE;     // v5.5: standing at a light stays the driving screen
  else                                    p.screen = S_PARKED;
  return p;
}

// ---- the compositor ------------------------------------------------------------------------------------------------------------
struct alignas(4) Col { u8 r, g, b, pad; };   // one word: copied in a register, never through memcpy
static const Col WHITE  = { 242, 246, 250 };
static const Col DIM    = { 150, 158, 170 };
static const Col CYAN   = { 79, 195, 247 };
static const Col RED    = { 255, 72, 60 };
static const Col ORANGE = { 255, 146, 48 };
const int kQuickM = 150;   // a turn this near behind another one
static const Col YELLOW = { 255, 210, 64 };
static const Col GREEN  = { 84, 214, 152 };
// v4.4, 상허니 (2027-01-01 15:16 "정차, 안심주행, 일반모드와 AR모드에서 회색글씨를 흰색으로 바꾸는 설정을 넣어줘"): the menu's row: the words drawn in grey are white. Not the
// sport gauges and the parking sensors, where the grey tells the unit from the value
static bool g_whiteText;
inline Col grey(Col c) { return g_whiteText ? WHITE : c; }

struct Canvas {
  u8 *px;
  int clipL = 0, clipR = W;   // v2.2: the columns drawn (a scrolling line keeps to its box)
  void clear() { memset(px, 0, (u32)W * H * 4); clipL = 0; clipR = W; }
  inline void put(int x, int y, Col c, u32 a /*0..65025*/) {
    if (x < clipL || x >= clipR || (unsigned)y >= (unsigned)H || !a) return;
    u8 *q = px + ((u32)y * W + x) * 4;
    const u32 A = a / 255, B = 255 - A;
    q[0] = (u8)((c.r * A + q[0] * B) / 255);
    q[1] = (u8)((c.g * A + q[1] * B) / 255);
    q[2] = (u8)((c.b * A + q[2] * B) / 255);
    const u32 na = A + q[3] * B / 255;
    q[3] = (u8)(na > 255 ? 255 : na);
  }
  // one atlas mask, tinted, its anchor at (ax, ay)
  void mask(int id, int ax, int ay, Col c, u8 alpha = 255) {
    if (id < 0) return;
    const pipart::Mask &m = pipart::kMask[id];
    const int x0 = ax + m.ox, y0 = ay + m.oy;
    for (int j = 0; j < m.h; j++) {
      const u8 *src = pipart::kAtlas + (u32)(m.y + j) * pipart::ATLAS_W + m.x;
      for (int i = 0; i < m.w; i++)
        if (src[i]) put(x0 + i, y0 + j, c, (u32)src[i] * alpha);
    }
  }
  void car(u8 alpha = 255) {
    for (int j = 0; j < pipart::CAR_H; j++)
      for (int i = 0; i < pipart::CAR_W; i++) {
        const u8 *s = pipart::kCar + ((u32)j * pipart::CAR_W + i) * 4;
        if (s[3]) { Col c = { s[0], s[1], s[2], 0 }; put(pipart::CAR_X + i, pipart::CAR_Y + j, c, (u32)s[3] * alpha); }
      }
  }
  static u32 isqrt(u32 v) {
    u32 r = 0, b = 1u << 30;
    while (b > v) b >>= 2;
    while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; }
    return r;
  }
  // a rounded rectangle with an analytic edge; every argument in 1/16 px
  void rrect(int x, int y, int w, int h, int r, Col c, u8 alpha = 255) {
    if (w <= 0 || h <= 0) return;
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    const int cx = x + w / 2, cy = y + h / 2, hx = w / 2 - r, hy = h / 2 - r;
    for (int j = (y >> 4) - 1; j <= ((y + h) >> 4) + 1; j++)
      for (int i = (x >> 4) - 1; i <= ((x + w) >> 4) + 1; i++) {
        int dx = i * 16 + 8 - cx, dy = j * 16 + 8 - cy;
        dx = dx < 0 ? -dx : dx; dy = dy < 0 ? -dy : dy;
        dx = dx > hx ? dx - hx : 0; dy = dy > hy ? dy - hy : 0;
        const int d = (int)isqrt((u32)(dx * dx + dy * dy)) - r;      // 1/16 px outside the edge
        int cov = (8 - d) * 255 / 16;
        if (cov <= 0) continue;
        if (cov > 255) cov = 255;
        put(i, j, c, (u32)cov * alpha);
      }
  }
};

// ---- text from the atlas ---------------------------------------------------------------------------------------------------------
inline u32 nextCp(const char *&s) {
  const u8 c = (u8)*s++;
  if (c < 0x80) return c;
  if ((c & 0xE0) == 0xC0) { u32 v = (c & 0x1F) << 6; if (*s) v |= (u8)*s++ & 0x3F; return v; }
  if ((c & 0xF8) == 0xF0) { for (int i = 0; i < 3 && *s; i++) s++; return 0; }   // past the BMP (emoji): none of ours
  if (!s[0] || !s[1]) { while (*s) s++; return 0; }                               // cut short
  u32 v = (c & 0x0F) << 12; v |= ((u8)*s++ & 0x3F) << 6; v |= (u8)*s++ & 0x3F; return v;
}
inline const pipart::Glyph *glyph(const pipart::Font &f, u32 cp) {
  int lo = 0, hi = f.n - 1;
  while (lo <= hi) {
    const int mid = (lo + hi) >> 1;
    if (f.g[mid].cp == cp) return &f.g[mid];
    if (f.g[mid].cp < cp) lo = mid + 1; else hi = mid - 1;
  }
  return 0;
}
// width in 1/64 px; tracking in 1/64 px a glyph
inline int textW64(const pipart::Font &f, const char *s, int track64 = 0) {
  int w = 0, n = 0;
  while (*s) { const pipart::Glyph *g = glyph(f, nextCp(s)); if (g) { w += g->adv64 + track64; n++; } }
  return n ? w - track64 : 0;
}
inline int textW(const pipart::Font &f, const char *s, int track64 = 0) { return (textW64(f, s, track64) + 32) >> 6; }
inline void text(Canvas &c, const pipart::Font &f, int x, int baseline, const char *s, Col col, u8 alpha = 255, int track64 = 0) {
  int pen = x << 6;
  while (*s) {
    const pipart::Glyph *g = glyph(f, nextCp(s));
    if (!g) continue;
    if (g->mask >= 0) c.mask(g->mask, (pen + 32) >> 6, baseline, col, alpha);
    pen += g->adv64 + track64;
  }
}
inline void textMid(Canvas &c, const pipart::Font &f, int cx, int baseline, const char *s, Col col, u8 a = 255, int tr = 0) {
  text(c, f, cx - (textW64(f, s, tr) >> 7), baseline, s, col, a, tr);
}
inline void textRight(Canvas &c, const pipart::Font &f, int xr, int baseline, const char *s, Col col, u8 a = 255, int tr = 0) {
  text(c, f, xr - textW(f, s, tr), baseline, s, col, a, tr);
}
// a number and its unit, set as one line
struct Run { const char *s; const pipart::Font *f; Col c; int gap; };
inline int runsW(const Run *r, int n) { int w = 0; for (int i = 0; i < n; i++) w += textW(*r[i].f, r[i].s) + r[i].gap; return w; }
inline void runs(Canvas &c, const Run *r, int n, int x, int baseline) {
  for (int i = 0; i < n; i++) { text(c, *r[i].f, x, baseline, r[i].s, r[i].c); x += textW(*r[i].f, r[i].s) + r[i].gap; }
}

inline void numStr(char *o, int v, int pad = 0) {
  char t[12]; int n = 0;
  if (v < 0) v = 0;
  if (!v) t[n++] = '0';
  for (; v && n < 11; v /= 10) t[n++] = (char)('0' + v % 10);
  int k = 0;
  for (int i = n; i < pad; i++) o[k++] = '0';
  while (n) o[k++] = t[--n];
  o[k] = 0;
}
inline void clockStr(char *o, int h, int m) { char a[4], b[4]; numStr(a, h, 2); numStr(b, m, 2); o[0]=a[0]; o[1]=a[1]; o[2]=':'; o[3]=b[0]; o[4]=b[1]; o[5]=0; }
inline void leftStr(char *o, int min) { if (min > 5999) min = 5999; clockStr(o, min / 60, min % 60); }   // 65 -> "01:05"
inline void kmStr(char *o, int metres) {          // 1400 -> "1.4"
  const int t = (metres + 50) / 100; char a[8]; numStr(a, t / 10);
  int k = 0; for (int i = 0; a[i]; i++) o[k++] = a[i];
  o[k++] = '.'; o[k++] = (char)('0' + t % 10); o[k] = 0;
}
// 450 -> "450" "m"; 1400 -> "1.4" "km"; rounded the way a driver reads it
inline const char *distStr(char *o, int m) {
  if (m >= 9950) { numStr(o, (m + 500) / 1000); return "km"; }   // v4.3: "12km", no tenths: the room beside the arrow
  if (m >= 975) { kmStr(o, m < 1000 ? 1000 : m); return "km"; }   // v3.2: 975..999 rounded to "1000 m"
  int r = m >= 300 ? (m + 25) / 50 * 50 : m >= 100 ? (m + 5) / 10 * 10 : m;
  numStr(o, r); return "m";
}

static const pipart::Font &FXL = pipart::kFont_xl, &FM = pipart::kFont_m,
                          &FMT = pipart::kFont_mt, &FS = pipart::kFont_s, &FSD = pipart::kFont_sd, &FSN = pipart::kFont_sn, &FXS = pipart::kFont_xs, &FXXS = pipart::kFont_xxs,
                          &FSONG = pipart::kFont_song, &FSONGS = pipart::kFont_songs, &FSONGM = pipart::kFont_songm;

// v5.3: the song line: a note, the title in white, " · " and the artist dimmed, cut with "…" to maxW pixels. A character the
// atlas does not hold (outside KS X 1001, CJK ideographs, emoji) takes a space's width
inline int songAdv(const pipart::Font &f, u32 cp) {
  const pipart::Glyph *g = glyph(f, cp);
  if (g) return g->adv64;
  const pipart::Glyph *sp = glyph(f, ' ');
  return cp ? (sp ? sp->adv64 : 256) : 0;
}
inline int songPart(Canvas &c, int pen64, int end64, int baseline, const char *s, Col col, u8 alpha, bool &cut,
                    const pipart::Font &f = FSONG) {
  const int ell = songAdv(f, 0x2026);
  while (*s) {
    const char *t = s;
    const u32 cp = nextCp(t);
    const int a = songAdv(f, cp);
    // the rest must fit, or this glyph and an ellipsis
    if (pen64 + a > end64 - ((t[0] || cut) ? ell : 0)) {
      int restW = 0; for (const char *q = s; *q;) restW += songAdv(f, nextCp(q));
      if (pen64 + restW > end64) {
        const pipart::Glyph *e = glyph(f, 0x2026);
        if (e && e->mask >= 0) c.mask(e->mask, (pen64 + 32) >> 6, baseline, col, alpha);
        cut = true;
        return end64;
      }
    }
    const pipart::Glyph *g = glyph(f, cp);
    if (g && g->mask >= 0) c.mask(g->mask, (pen64 + 32) >> 6, baseline, col, alpha);
    pen64 += a;
    s = t;
  }
  return pen64;
}
// v2.2 (the owner, 2026-12-22 01:12: "도로명 동네명 노래제목이 길면 흘러가면서 풀네임 보이게"): a line longer than its box
// scrolls: still 2 s at its start, then left at 24 px a second, round again after a 40 px gap (NEXTHUD's 40), the whole name in
// turn. g_drawNow is the picture's time (pipon.h compose); g_drawScrolled tells the loop to post faster while something moves
static u32 g_drawNow;
static bool g_drawScrolled;
const u32 kScrollHoldMs = 2000, kScrollPxS = 24, kScrollGap = 40;
inline void songLine(Canvas &c, int x, int baseline, int maxW, const char *title, const char *artist, Col col, bool center = false,
                     const pipart::Font &f = FSONG, bool note = true) {
  if (!title || !title[0]) return;
  int w = note ? songAdv(f, 0x266A) + songAdv(f, ' ') : 0;
  for (const char *q = title; *q;) w += songAdv(f, nextCp(q));
  if (artist && artist[0]) { w += songAdv(f, ' ') * 2 + songAdv(f, 0xB7); for (const char *q = artist; *q;) w += songAdv(f, nextCp(q)); }
  if (!center && w > (maxW << 6) && maxW > 0) {
    const u32 span64 = (u32)w + (kScrollGap << 6), roundMs = span64 * 1000u / (kScrollPxS << 6);
    const u32 t = g_drawNow % (kScrollHoldMs + roundMs);
    const int off64 = t < kScrollHoldMs ? 0 : (int)((t - kScrollHoldMs) * (kScrollPxS << 6) / 1000u);
    if (off64) g_drawScrolled = true;
    const int oldL = c.clipL, oldR = c.clipR;
    c.clipL = x > oldL ? x : oldL;
    c.clipR = x + maxW < oldR ? x + maxW : oldR;
    for (int k = 0; k < 2; k++) {
      int pen = (x << 6) - off64 + k * (int)span64;
      if (pen >= ((x + maxW) << 6)) break;
      bool cut = false;
      const int end = 0x7fffffff;
      if (note) pen = songPart(c, pen, end, baseline, "\xe2\x99\xaa ", CYAN, 255, cut, f);
      pen = songPart(c, pen, end, baseline, title, col, 255, cut, f);
      if (artist && artist[0]) {
        pen = songPart(c, pen, end, baseline, " \xc2\xb7 ", grey(DIM), g_whiteText ? 255 : 220, cut, f);
        songPart(c, pen, end, baseline, artist, grey(DIM), g_whiteText ? 255 : 220, cut, f);
      }
      if (!off64) break;
    }
    c.clipL = oldL; c.clipR = oldR;
    return;
  }
  const int max64 = maxW << 6;
  int pen = x << 6;
  if (center && w < max64) pen += (max64 - w) / 2;
  const int end = (x << 6) + max64;
  bool cut = false;
  if (note) pen = songPart(c, pen, end, baseline, "\xe2\x99\xaa ", CYAN, 255, cut, f);
  pen = songPart(c, pen, end, baseline, title, col, 255, cut, f);
  if (!cut && artist && artist[0]) {
    pen = songPart(c, pen, end, baseline, " \xc2\xb7 ", grey(DIM), g_whiteText ? 255 : 220, cut, f);
    songPart(c, pen, end, baseline, artist, grey(DIM), g_whiteText ? 255 : 220, cut, f);
  }
}

// AR's corner: this turn larger, the next one smaller (arCorners)
inline int cornerMask(int t, bool now) {
  using namespace pipart;
#define PIP_ROW(P) { M_##P##_STRAIGHT, M_##P##_RIGHT, M_##P##_LEFT, M_##P##_SLIGHT_R, M_##P##_SLIGHT_L, M_##P##_SHARP_R, M_##P##_SHARP_L, M_##P##_UTURN, M_##P##_FORK_R, M_##P##_EXIT_R, M_##P##_STRAIGHT, \
                     M_##P##_FORK_L, M_##P##_EXIT_L, M_##P##_ARRIVE, M_##P##_ROUND_R, M_##P##_ROUND_L, M_##P##_ROUND_S, M_##P##_KEEP_L, M_##P##_KEEP_R }
  static const int big[T_COUNT] = PIP_ROW(NOW), sm[T_COUNT] = PIP_ROW(NEXT);
#undef PIP_ROW
  if (t < 0 || t >= T_COUNT) t = 0;
  return now ? big[t] : sm[t];
}
inline int turnMask(int t, bool small) {
  using namespace pipart;
  static const int big[T_COUNT] = { M_TURN_STRAIGHT, M_TURN_RIGHT, M_TURN_LEFT, M_TURN_SLIGHT_R, M_TURN_SLIGHT_L,
                               M_TURN_SHARP_R, M_TURN_SHARP_L, M_TURN_UTURN, M_TURN_FORK_R, M_TURN_EXIT_R, M_TURN_STRAIGHT,
                               M_TURN_FORK_L, M_TURN_EXIT_L, M_TURN_ARRIVE, M_TURN_ROUND_R, M_TURN_ROUND_L, M_TURN_ROUND_S,
                               M_TURN_KEEP_L, M_TURN_KEEP_R };
  static const int sm[T_COUNT]  = { M_THEN_STRAIGHT, M_THEN_RIGHT, M_THEN_LEFT, M_THEN_SLIGHT_R, M_THEN_SLIGHT_L,
                               M_THEN_SHARP_R, M_THEN_SHARP_L, M_THEN_UTURN, M_THEN_FORK_R, M_THEN_EXIT_R, M_THEN_STRAIGHT,
                               M_THEN_FORK_L, M_THEN_EXIT_L, M_THEN_ARRIVE, M_THEN_ROUND_R, M_THEN_ROUND_L, M_THEN_ROUND_S,
                               M_THEN_KEEP_L, M_THEN_KEEP_R };
  if (t < 0 || t >= T_COUNT) t = 0;
  return small ? sm[t] : big[t];
}
// v5.8: where a lane arrow's stem stands (pip_assets.py arrow_paths, the 100-unit box at 18 px): a lane's arrows share one stem, as
// TMAP draws a lane for straight and left
inline int laneStemShift(int id) {
  using namespace pipart;
  return id == M_LANE_LEFT || id == M_LANE_UTURN ? -3 * K : id == M_LANE_RIGHT ? 3 * K
       : id == M_LANE_SLIGHT_L ? -2 * K : id == M_LANE_SLIGHT_R ? 2 * K : 0;
}
// v5.8: a lane's direction (degrees, positive = right) -> its lane arrow, as the KOMBI's own (kombi.h laneArrow)
inline int laneMaskOf(int a) {
  using namespace pipart;
  const int m = a < 0 ? -a : a;
  if (m <= 20) return M_LANE_STRAIGHT;
  if (m <= 60) return a < 0 ? M_LANE_SLIGHT_L : M_LANE_SLIGHT_R;
  if (m <= 170) return a < 0 ? M_LANE_LEFT : M_LANE_RIGHT;
  return M_LANE_UTURN;
}
inline int glowOf(int id) { return id < 0 ? -1 : pipart::kGlow[id]; }

// v5.5: the turn signals on every screen but reverse (the owner, 2026-12-21: "턴시그널 표시 안되"): green arrows each side
// v6.0 (the owner, 2026-12-21: "턴시그널은 50% 수준으로 크기 줄이고"): the half-size arrows
// v5.9, 상허니 (2026-12-30 05:34 "129줄은 오른쪽과 왼쪽 끝에만 좀 가려져. 그부분만 안쓰면 되는거지. HUD 하단 빨간선 영역 표시되었던거 찾아서 가용 영역을 정의해"): what can be seen of
// our 277 x 160 in the HUD. From his photo of 05:35 (our picture, the HUD's own line and the factory's lanes in one), by our texts' known places: the
// line's top is at row 155 from x 46 to 238, 146 at x 0, 146 at x 254, 136 at x 262; what we draw goes dark about 13 rows over it: a lane line drawn
// evenly to row 148 is whole to 142 and gone at 146. nexthud-aa's photos of another G30 (docs/design/hud-area.md, sunyruru) say the same within 2 rows.
// The last row that is seen whole, as shown (the picture's 3 rows down counted in); words and signs stay above it (tests/test_v59_area.py)
inline int seenTo(int x) {
  static const short at[10][2] = { { 0, 130 }, { 10, 133 }, { 20, 134 }, { 34, 138 }, { 46, 142 }, { 238, 142 }, { 246, 134 }, { 256, 125 }, { 266, 117 }, { 276, 109 } };
  if (x <= 0) return at[0][1];
  for (int i = 1; i < 10; i++)
    if (x <= at[i][0]) return at[i - 1][1] + (at[i][1] - at[i - 1][1]) * (x - at[i - 1][0]) / (at[i][0] - at[i - 1][0]);
  return at[9][1];
}
inline void signalsSmall(Canvas &c, const Inputs &in, int lx, int rx, int y) {
  using namespace pipart;
  const bool l = (in.turnSignal == 1 || in.turnSignal == 3), r = (in.turnSignal == 2 || in.turnSignal == 3);
  if (l) { if (in.sigLit) c.mask(glowOf(M_SIGS_L), lx, y, GREEN, 170); c.mask(M_SIGS_L, lx, y, GREEN, in.sigLit ? 255 : 70); }
  if (r) { if (in.sigLit) c.mask(glowOf(M_SIGS_R), rx, y, GREEN, 170); c.mask(M_SIGS_R, rx, y, GREEN, in.sigLit ? 255 : 70); }
}
// v6.0: "12.21 월" and the clock in one line, in one font, the weekday a step smaller
inline int dateClock(Canvas &c, const Inputs &in, const pipart::Font &f, const pipart::Font &fw, int x, int baseline, Col col,
                     bool withTemp = true) {
  char d[8], t[8];
  static const char *const kWd[7] = { "일", "월", "화", "수", "목", "금", "토" };
  Run r[3]; int n = 0;
  if (in.dateMo > 0 && in.dateD > 0) {
    d[0] = (char)('0' + in.dateMo / 10); d[1] = (char)('0' + in.dateMo % 10); d[2] = '.';
    d[3] = (char)('0' + in.dateD / 10); d[4] = (char)('0' + in.dateD % 10); d[5] = 0;
    r[n++] = { d, &f, col, f.cap / 4 * K + 2 * K };
    r[n++] = { in.weekday >= 0 && in.weekday < 7 ? kWd[in.weekday] : "", &fw, grey(DIM), f.cap / 2 * K + 2 * K };
  }
  clockStr(t, in.clockH, in.clockM);
  r[n++] = { t, &f, col, 0 };
  runs(c, r, n, x, baseline);
  int w = runsW(r, n);
  if (in.tempKnown && withTemp) {   // v2.1: a little apart, "-3.5°" (the degree from the song font: the digit fonts have none)
    char tp[12]; int v = in.tempX10, k = 0;
    if (v < 0) { tp[k++] = '-'; v = -v; }
    char dd[8]; numStr(dd, v / 10);
    for (const char *q = dd; *q; q++) tp[k++] = *q;
    tp[k++] = '.'; tp[k++] = (char)('0' + v % 10); tp[k] = 0;
    const int tx = x + w + 9 * K, tw = textW(f, tp);
    text(c, f, tx, baseline, tp, col);
    // the degree: a small ring (no font here has the sign)
    const int dx = tx + tw + 2 * K, dy = baseline - f.cap * K;
    c.rrect(dx * 16, dy * 16, 4 * K * 16, 4 * K * 16, 2 * K * 16, col);
    c.rrect((dx + K) * 16, (dy + K) * 16, 2 * K * 16, 2 * K * 16, K * 16, Col{ 0, 0, 0 });
    w += 9 * K + tw + 6 * K;
  }
  return w;
}
// v6.0: the road the car is on and its neighbourhood (CDS currentPositionDetailedInfo: houseNumber "별종로", street "대사동")
// v4.4, 상허니 (2027-01-01 07:05 "도로명 표시줄에 처음 시동 시 5초간 띄우고 사라지게 하자"): OpenStreetMap's credit; the licence is in the menu. The fonts have no ©
const char *const kCredit = "\xec\xa7\x80\xeb\x8f\x84 \xec\x9e\x90\xeb\xa3\x8c: OpenStreetMap";
static bool g_creditSeen;    // it was drawn in this picture
inline void roadLine(Canvas &c, const Inputs &in, int x, int baseline, int maxW, bool center,
                     const pipart::Font &f = FSONG) {
  if (in.credit) { g_creditSeen = true; songLine(c, x, baseline, maxW, kCredit, "", grey(DIM), center, f, false); return; }
  if (in.hideRoad || (!in.road[0] && !in.dong[0])) return;
  // v2.1b (the owner, 2026-12-22 00:17: "날짜 동네명 노래제목 글자크기를 더 키워"): when the road and the neighbourhood do not fit
  // at this size, the neighbourhood alone
  // v2.2: a name too long for its box scrolls (songLine), the road and the neighbourhood both shown
  char line[170];
  u32 k = 0;
  for (const char *q = in.road; *q && k + 1 < sizeof line; q++) line[k++] = *q;
  if (in.road[0] && in.dong[0] && k + 4 < sizeof line) { line[k++] = ' '; line[k++] = (char)0xC2; line[k++] = (char)0xB7; line[k++] = ' '; }
  for (const char *q = in.dong; *q && k + 1 < sizeof line; q++) line[k++] = *q;
  line[k] = 0;
  songLine(c, x, baseline, maxW, line, "", grey(DIM), center, f, false);
}
inline void signals(Canvas &c, const Inputs &in, int lx, int rx, int y) {
  using namespace pipart;
  const bool l = (in.turnSignal == 1 || in.turnSignal == 3), r = (in.turnSignal == 2 || in.turnSignal == 3);
  if (l) { if (in.sigLit) c.mask(glowOf(M_SIG_L), lx, y, GREEN, 170); c.mask(M_SIG_L, lx, y, GREEN, in.sigLit ? 255 : 70); }
  if (r) { if (in.sigLit) c.mask(glowOf(M_SIG_R), rx, y, GREEN, 170); c.mask(M_SIG_R, rx, y, GREEN, in.sigLit ? 255 : 70); }
}

// ---- S_GUIDE -------------------------------------------------------------------------------------------------------------------
// v6.0 (the owner, 2026-12-21): the clock top left with the song under it; the turn arrow (white) and the distance (half the old
// size) in the middle with the turn signals either side of them; the road and the neighbourhood under them; the lanes at the bottom
// as a road: a cell per lane between lane lines, the lanes to take lit red; the next turn under "다음" on the right with the arrival
// under it; the route done as a bar down the left edge.
inline void gearBox(Canvas &c, const Inputs &in, int left, int top, bool bright = false);
// v2.3 (the owner, 22:21/22:31: "제한속도 시험 기능…단속구간 정보를 최대한 전부…순정에서 오는 정보를 동일하게 합쳐서"): the factory's
// enforcement warning in a small block: the red roundel with the limit (the camera when the words have none), the words under it
// ("구간", "과속주의"), the countdown's distance and its bar. (x, y) the roundel's middle; w the block's width
// v4.3 (the owner, 2026-12-23: "단속정보를 안심주행의 90%로 만들고 모든 구간 단속 크기를 동일하게"): one size on every screen, 94 x 61
// (the driving screen's was 104 x 68), whatever it says. (left, top) its corner
const int kLimH = 61;
inline int songW(const pipart::Font &f, const char *s);
// v3.3 (the owner, 2026-12-27 08:52: "단속정보의 좌우 폭을 글자개수에 맞게 조정해서 꽉차보이지 않게"): as wide as its words need with room
// round them, 58 to 104. Every figure counts as an 8, so that the width changes only with how many there are
inline int limitW(const Inputs &in) {
  using namespace pipart;
  const auto wide = [&](const char *s, const pipart::Font &num, const pipart::Font *unit) {   // unit: the words after the figures in their own font
    char b[56]; u32 k = 0;
    for (const char *q = s; *q && k + 1 < sizeof b; q++) b[k++] = *q >= '0' && *q <= '9' ? '8' : *q;
    b[k] = 0;
    if (!unit) return songW(num, b);
    char n[12]; u32 i = 0;
    while ((b[i] == '8' || b[i] == '.') && i + 1 < sizeof n) { n[i] = b[i]; i++; }
    n[i] = 0;
    return i ? textW(num, n) + 1 + textW(*unit, b[i] == 'k' || (b[i] == ' ' && b[i + 1] == 'k') ? "km" : "m") : 0;
  };
  int w = 0;
  const auto most = [&](int v) { if (v > w) w = v; };
  if (in.limitKmh > 0) {
    if (in.limitAvg > 0) { most(songW(FSONGS, "평균")); most(textW(FS, "88") + 8); most(wide(in.limitDist, FXS, &FXXS)); }
    else if (in.limitLabel[0]) { most(wide(in.limitLabel, FSONGS, nullptr)); most(wide(in.limitDist, FSN, &FXXS)); }
    else most(wide(in.limitDist, FSN, &FXXS));
    w = w ? w + 7 + 36 + 7 + 9 : 58;                                          // the edge, the sign, the gap, the words, the edge
  } else {
    if (in.limitAvg > 0) { most(songW(FSONGS, "평균") + 4 + textW(FS, "888")); most(wide(in.limitDist, FSONGM, nullptr)); }
    else { most(wide(in.limitLabel, FSONGM, nullptr)); most(wide(in.limitDist, FSONGM, nullptr)); }
    w += 20;
  }
  return w < 58 ? 58 : w > 104 ? 104 : w;
}
inline void limitBadge(Canvas &c, const Inputs &in, int left, int top) {
  using namespace pipart;
  if (!in.limitOn) return;
  const int kLimW = limitW(in);
  const int x = (left + kLimW / 2) * K, y = (top + 17) * K, inW = (kLimW - 6) * K;   // the middle; the room for words
  // v2.7 (the owner: "단속구간은 노란색 백그라운드"), v2.8: solid; the words black on it, the limit a road sign (white disc, red ring)
  c.rrect(left * K * 16, top * K * 16, kLimW * K * 16, kLimH * K * 16, 5 * K * 16, YELLOW, 128);
  // v4.3 (the owner, 20:23: "노란색 배경을 50% 투명하게"): half see-through, so the words on it are white; black stays on the sign
  const Col INK = { 0, 0, 0 }, TXT = WHITE;
  const auto bar = [&]() {
    if (in.limitBar < 0) return;
    const int bw = (kLimW - 14) * K, bx = x - bw / 2, barY = (top + 54) * K;
    c.rrect(bx * 16, barY * 16, bw * 16, 3 * K * 16, 24 * K, INK, 90);
    c.rrect(bx * 16, barY * 16, bw * in.limitBar / 100 * 16, 3 * K * 16, 24 * K, RED, 255);
  };
  // v3.6 (the owner, 2026-12-26 00:46: "제한속도는 좌측으로 표시하고 나머지 공간에 표시되는 필요한 정보를 배치해줘"; 01:01: that was for the usual
  // picture): the limit's sign large at the block's left (36 px, it was 26), the rest beside it: the way to it; in a section check
  // "평균", the average speed (white on red over the limit) and the way left, one under the other
  if (in.limitKmh > 0) {
    char n[12]; u32 k = 0; const char *q = in.limitDist, *unit = "";
    while (((*q >= '0' && *q <= '9') || *q == '.') && k + 1 < sizeof n) n[k++] = *q++;
    n[k] = 0;
    while (*q == ' ') q++;
    unit = *q == 'k' || *q == 'K' ? "km" : "m";
    const bool dist = k > 0, avg = in.limitAvg > 0, words = !avg && in.limitLabel[0];
    const int r = 18, sx = dist || avg || words ? left + 7 + r : left + kLimW / 2, sy = top + (in.limitBar < 0 ? 30 : avg ? 27 : 28);
    c.rrect((sx - r) * 16, (sy - r) * 16, 2 * r * 16, 2 * r * 16, r * 16, RED);
    c.rrect((sx - 14) * 16, (sy - 14) * 16, 28 * 16, 28 * 16, 14 * 16, WHITE);
    char l[8];
    numStr(l, in.limitKmh);
    const pipart::Font &fl = in.limitKmh >= 100 ? FSN : FS;
    textMid(c, fl, sx, sy + (fl.cap + 1) / 2, l, INK, 255, in.limitKmh >= 100 ? -72 : -40);
    const int x0 = left + 2 * r + 12, room = left + kLimW - 7 - x0, mid = x0 + room / 2;
    const auto way = [&](int base, const pipart::Font &first) {   // the number and its unit, the larger size that fits
      const pipart::Font *const f[3] = { &first, &FSN, &FXS };
      for (int i = 0; i < 3; i++) {
        Run u[2] = { { n, f[i], TXT, 1 }, { unit, &FXXS, TXT, 0 } };
        const int w = runsW(u, 2);
        if (w <= room || i == 2) { runs(c, u, 2, mid - w / 2, base); break; }
      }
    };
    if (avg) {
      const bool over = in.limitAvg > in.limitKmh;
      numStr(l, in.limitAvg);
      const pipart::Font &f = in.limitAvg >= 100 ? FSN : FS;
      const int nw = textW(f, l), base = sy + (f.cap + 1) / 2 - 1;
      songLine(c, mid - songW(FSONGS, "평균") / 2, sy - 12, room, "평균", "", TXT, false, FSONGS, false);
      if (over) c.rrect((mid - nw / 2 - 4) * 16, (base - f.cap - 3) * 16, (nw + 8) * 16, (f.cap + 6) * 16, 3 * 16, RED, 255);
      text(c, f, mid - nw / 2, base, l, TXT);
      if (dist) way(sy + 22, FXS);
    } else if (words) {
      const int w = songW(FSONGS, in.limitLabel);
      songLine(c, w < room ? mid - w / 2 : x0, sy - 6, room, in.limitLabel, "", TXT, w > room, FSONGS, false);
      if (dist) way(sy + 14, FSN);
    } else if (dist) way(sy + (FSN.cap + 1) / 2, FSN);   // v3.3: one size from 1.2km down to 50m
    bar();
    return;
  }
  if (in.limitAvg > 0) {   // a section check whose limit is not known: the average alone, the way left under it
    char a[8];
    numStr(a, in.limitAvg);
    const pipart::Font &fw = FSONGS;
    const int ww = songW(fw, "평균"), nw = textW(FS, a), px = x - (ww + 4 + nw) / 2, base = y + (FS.cap + 1) / 2;
    songLine(c, px, base - 1, ww + 2, "평균", "", TXT, false, fw, false);
    text(c, FS, px + ww + 4, base, a, TXT);
  }
  // v4.3: without a limit the words ("과속주의") take the sign's place, as large as the distance under them; the camera when there are none
  char line[56];
  u32 k = 0;
  const bool words = !in.limitKmh && !in.limitAvg && in.limitLabel[0] && in.limitDist[0];
  if (words) {
    int adv = 0;
    for (const char *q = in.limitLabel; *q;) adv += songAdv(FSONGM, nextCp(q));
    songLine(c, x - inW / 2, y + 7 * K, inW, in.limitLabel, "", TXT, adv <= inW << 6, FSONGM, false);
  } else if (!in.limitKmh && !in.limitAvg) c.mask(M_CAM, x, y, TXT);
  for (const char *q = words ? "" : in.limitLabel; *q && k + 1 < sizeof line; q++) line[k++] = *q;
  if (k && in.limitDist[0] && k + 1 < sizeof line) line[k++] = ' ';
  for (const char *q = in.limitDist; *q && k + 1 < sizeof line; q++) line[k++] = *q;
  line[k] = 0;
  if (k) {
    // v2.9: the largest size that shows all of it ("과속주의 450m"), else the distance alone
    const pipart::Font *const sizes[3] = { &FSONGM, &FSONG, &FSONGS };
    const pipart::Font *f = nullptr;
    for (int i = 0; i < 3 && !f; i++) {
      int adv = 0;
      for (const char *q = line; *q;) adv += songAdv(*sizes[i], nextCp(q));
      if (adv <= inW << 6) f = sizes[i];
    }
    const char *what = f || !in.limitDist[0] ? line : in.limitDist;
    if (!f) f = &FSONGM;
    songLine(c, x - inW / 2, (top + 49) * K, inW, what, "", TXT, true, *f, false);
  }
  bar();
}
// v2.1 (the owner, 22:01: "직좌를 분리하지 말고…합쳐서 두되 직진부분을 좀더 길게…좌회전을 길이를 좀 줄여"): in a lane of two or three
// ways the arrows keep one stem; the straight one sits higher (longer), the turns lower (shorter)
// v4.3, 상허니 (2026-12-28 22:37 "직좌, 직우에서 직진과 회전 화살표가 상하로 어긋나 있어"): they stand on one foot. The straight one still reaches
// 3 px higher, or the turn would cover its head: its stem is made that much longer, not moved up
inline int comboDy(int m, int na) { return na > 1 && m == pipart::M_LANE_STRAIGHT ? -3 * K : 0; }
inline void comboFoot(Canvas &c, int m, int na, int x, int cy, Col col, int al) {
  if (comboDy(m, na)) c.rrect((x - 1 * K) * 16, (cy + 5 * K) * 16, 2 * K * 16, 4 * K * 16, 4, col, al);
}
// v4.8, 상허니 (2026-12-29 00:18 "유턴과 좌회전을 함께 그리지는 말자"): a lane for both had the two arrows over one another. One of them: the U-turn where that
// is the way to drive in it (hl), else the turn to the left (also beside straight on). out: the directions to draw; returns how many
inline int laneOne(const int *dir, int na, int hl, int *out) {
  na = na > 3 ? 3 : na;
  bool u = false, l = false; int n = 0;
  const auto isU = [](int d) { return d > 170 || d < -170; };
  for (int k = 0; k < na; k++) { u = u || isU(dir[k]); l = l || (dir[k] <= -68 && !isU(dir[k])); }
  const bool goU = hl > -400 && hl < 400 && isU(hl);
  for (int k = 0; k < na; k++) if (!(u && l) || (goU ? isU(dir[k]) || dir[k] > -68 : !isU(dir[k]))) out[n++] = dir[k];
  return n;
}
const Col LANE = { 182, 189, 202 };   // v3.8: the other lanes: lighter than DIM, which daylight swallows
inline int laneRow(Canvas &c, const Inputs &in, const Plan &p, int cx, int cy, bool fromLeft = false, int room = 140) {
  using namespace pipart;
  // v2.1 (the owner, 21:45: "차선정보가 차선을 넘어보이는데 좀더 얇게…차선을 좀 더 키워줘"): wider cells, thinner arrows (baked)
  // v2.9 (the owner, 23:55: "차선정보를 더 키워줘"): cells 24 x 21 (narrower when many lanes: the row ends before the right column)
  // v3.9 (the owner, 2026-12-26 01:14: "좌측 끝 우측 끝 차선을 표시하고 내가 주행하지 않아도 되는 차선은 점으로 표현하고 내가 주행하여야 하는
  // 차선은 표시될 수 있도록"; 01:28: "최대 채울 수 있는 차선 수는 그대로 표현하고 … 넘어 갈때 점으로"): as many lanes as
  // fit (18 px each: 7 in the usual picture, all in the AR one) have all their arrows (they are up to 16 wide). On a wider road the leftmost, the rightmost and those to take keep their arrows, every other
  // lane is one dot in its place
  const int n = p.lanes > 8 ? 8 : p.lanes, ch = 21 * K;
  int at[9], full = 0, dots = 0, groups = 0;
  bool dot[8];
  for (int i = 0; i < n; i++) {
    dot[i] = n > room / 18 && (p.laneMask & ((1u << n) - 1)) && i > 0 && i < n - 1 && !(p.laneMask >> i & 1);
    if (!dot[i]) full++;
    else { dots++; if (!dot[i - 1]) groups++; }
  }
  const int dw = 7 * K, pad = 3 * K, rest = room * K - dots * dw - groups * 2 * pad, cw = full * 24 * K > rest ? rest / full : 24 * K;
  int w = 0;
  for (int i = 0; i < n; i++) { at[i] = w; w += dot[i] ? dw + (dot[i - 1] ? 0 : pad) + (dot[i + 1] ? 0 : pad) : cw; }   // (the last lane is never a dot)
  at[n] = w;
  const int y0 = cy - ch / 2;
  if (fromLeft) cx = cx + w / 2;   // v2.4: cx is the row's left edge
  if (cx - w / 2 < 14 * K) cx = 14 * K + w / 2;
  const int x0 = cx - w / 2;
  c.rrect((x0 - 3 * K) * 16, (y0 - 2 * K) * 16, (w + 6 * K) * 16, (ch + 4 * K) * 16, 4 * K * 16, WHITE, 18);   // the road
  for (int i = 0; i < n; i++)  // the lanes to take: their cell lit faintly red
    if ((p.laneMask >> i) & 1) c.rrect((x0 + at[i] + 1 * K) * 16, y0 * 16, (cw - 2 * K) * 16, ch * 16, 2 * K * 16, RED, 46);
  for (int i = 0; i <= n; i++) {  // the lane lines: solid at the road's edges, dashed between lanes
    if (i > 0 && i < n && dot[i] && dot[i - 1]) continue;
    const int x = x0 + at[i];
    if (i == 0 || i == n) c.rrect((x - K / 2) * 16, y0 * 16, K * 16 + 8, ch * 16, 8, WHITE, 200);
    else for (int y = y0 + 1 * K; y < y0 + ch; y += 7 * K) c.rrect((x - K / 2) * 16, y * 16, K * 16 + 8, 4 * K * 16, 8, WHITE, 120);
  }
  const int laneTurn = p.turn == T_RIGHT || p.turn == T_SHARP_R ? M_LANE_RIGHT
                     : p.turn == T_LEFT || p.turn == T_SHARP_L ? M_LANE_LEFT
                     : p.turn == T_SLIGHT_R || p.turn == T_FORK_R || p.turn == T_EXIT_R ? M_LANE_SLIGHT_R
                     : p.turn == T_SLIGHT_L || p.turn == T_FORK_L || p.turn == T_EXIT_L ? M_LANE_SLIGHT_L
                     : p.turn == T_UTURN ? M_LANE_UTURN : M_LANE_STRAIGHT;
  for (int i = 0; i < n; i++) {
    const bool on = (p.laneMask >> i) & 1;
    if (dot[i]) {
      const int d = x0 + at[i] + (dot[i - 1] ? 0 : pad) + dw / 2;
      c.rrect((d * 16) - 32 * K, (cy - 2 * K) * 16, 4 * K * 16, 4 * K * 16, 2 * K * 16, LANE, 240);
      continue;
    }
    const int x = x0 + at[i] + cw / 2;
    if (p.laneDirs && in.cpLaneNa[i] > 0) {  // v5.8: the lane's own arrows on one stem; only the way to drive in a lane to take is red
      int dirs[3]; const int na = laneOne(in.cpLaneDir[i], in.cpLaneNa[i], in.cpLaneHl[i], dirs);
      const bool hasHl = in.cpLaneHl[i] > -400 && in.cpLaneHl[i] < 400;
      for (int k = 0; k < na; k++) {
        const int m = laneMaskOf(dirs[k]);
        const bool lit = on && (!hasHl || m == laneMaskOf(in.cpLaneHl[i]) || na == 1);
        if (!lit) { comboFoot(c, m, na, x, cy, on ? WHITE : LANE, on ? 235 : 225); c.mask(m, x + laneStemShift(m), cy + comboDy(m, na), on ? WHITE : LANE, on ? 235 : 225); }   // v2.1: in a lit lane, white (직좌)
      }
      for (int k = 0; k < na; k++) {
        const int m = laneMaskOf(dirs[k]);
        const bool lit = on && (!hasHl || m == laneMaskOf(in.cpLaneHl[i]) || na == 1);
        if (lit) { const int sx = x + laneStemShift(m), sy = cy + comboDy(m, na); c.mask(glowOf(m), sx, sy, RED, 90); comboFoot(c, m, na, x, cy, RED, 255); c.mask(m, sx, sy, RED); }
      }
      continue;
    }
    if (on) { c.mask(glowOf(laneTurn), x, cy, RED, 90); c.mask(laneTurn, x + laneStemShift(laneTurn), cy, RED); }
    else c.mask(M_LANE_STRAIGHT, x, cy, LANE, 225);
  }
  return x0 + w + 3 * K;
}
bool jSignPx(Canvas &c, const Junc &j, int way, int x, int y, int r, int w, Col col);
struct Glyph;
struct GlyphAt { int x0, x1, wx; bool wordsL, under; };   // drawn: its left and right end, where the distance goes
// 상허니 (2027-01-02 07:28 "일반주행모드에서도 과속하면 화살표가 빨간색으로 변해서 깜빡이게 해줘. 깜빡이는건 부드럽게"): over an enforcement's limit the usual picture's arrow goes softly
// from red to white and back (07:35 "흰색과 빨간색으로 변하는 것으로 깜빡이는 표현으로"), 1.2 s, as bright all the while. -1: not over; else 256 red .. 0 white
static int g_overK = -1;
inline int overPulse(u32 now) {
  int p = (int)(now % 1200) * 512 / 1200; if (p > 256) p = 512 - p;          // up and down
  const int e = p * p / 256 * (768 - 2 * p) / 256;                            // soft at both ends
  return 256 - e;
}
GlyphAt mainGlyph(Canvas &c, const Inputs &in, int turn, int L, int R, int top, int H, int room);
// v5.5, 상허니 (2026-12-29 18:16 "일반모드 경로안내 시 500미터 이상 이번경로가 남았을때는 직진 표시로 나오게해"): the large arrow goes straight on until 500 m
// before the turn; which turn it is stands under "다음" meanwhile. Once the turn is shown a distance that grows a little does not take it away
// v3.8 of 2026-12-30 (after 6.9), 상허니 (08:14 "속도 50km미만일때는 500m기준으로 하고 그 이상일때는 원래대로 1km 기준으로 … 이미 경로 정보가 표시되어 있으면 유지하고"):
// from 50 km/h on it shows from 1 km before the turn, below from 500 m; once shown it stays, however slow the car gets, until the turn is done
// (the distance then jumps up: that is the next one) or the way there got longer
const int kFarM = 500, kFarFastM = 1000, kFarFast = 50, kFarJump = 120;
struct FarOff {
  bool far; int least;                          // the turn stands small yet; the shortest distance since it shows large
  bool step(bool begins, int turn, int m, int kmh) {
    if (begins) far = true;
    if (turn == 10 || m < 0) return far = false;   // T_NONE, or no distance: nothing to wait for
    if (!far && m < least + kFarJump) { if (m < least) least = m; return false; }
    far = m >= (kmh >= kFarFast ? kFarFastM : kFarM);
    least = m;
    return far;
  }
};
void destMark(Canvas &c, const Inputs &in, int cx, int cy, int out, int h);
inline void wordMid(Canvas &c, const pipart::Word &w, int cx, int top, Col col) {   // a word of pipwords.h, its middle at cx
  const int x0 = cx - (w.w + 1) / 2;
  for (int y = 0; y < w.h; y++) for (int x = 0; x < w.w; x++) { const u8 a = w.a[y * w.w + x]; if (a) c.put(x0 + x, top + y, col, (u32)a * 255u); }
}
inline void drawGuide(Canvas &c, const Inputs &in, const Plan &p) {
  // v2.4 (the owner's drawing, 2026-12-21 23:33: "이런구성으로…최대한 그린 화면 구성하고 동일하게"):
  //   top row     the turn signals at both ends; the date and the clock, the road and the neighbourhood between them
  //   second row  the song
  //   middle      the enforcement block (left), the turn (middle), its distance; the right column: 다음, its arrow and distance,
  //               도착 and the time
  //   bottom      the gear badge, the lanes to its right; all above the HUD's own red line (its lowest, y ~150, is in the middle)
  using namespace pipart;
  char a[12], b[12];
  // v2.5 (the owner's second drawing, 2026-12-22 19:36, "위치 변경하는 설정"): low = the arrow, the enforcement block and the right column
  // on top, then the gear and the lanes, the signals with the date and the road, the song last. The rows of each arrangement:
  const bool low = in.low;
  // v4.3 (the owner, 2026-12-23: the song 18 px, the date, the clock and the road 16 px, one enforcement block, the gear as large as
  // its place allows, the progress bar 60 % as long): the rows laid out again, 3 px or more between any two
  const int yBlock = low ? 5 : 49, yLanes = low ? 86 : 127, yDate = low ? 118 : 20, ySig = low ? 112 : 14,
            ySong = low ? 139 : 42, dCol = low ? -28 : 0;   // v3.4: 2 px lower (car 2026-12-23: the top of "다음" was cut); v4.9: 1 more (the owner, 21:47: still faint)
  // v3.7 (the owner, 2026-12-26 01:03: "경로 진행바는 왼쪽이 아니라 우측에 배치하자"): the route done, a bar down the right edge, beside the
  // arrival it leads to. The room it leaves: the enforcement block where the other screens have it (it does not jump when a route
  // starts), the turn 5 and the right column 7 px to the left
  if (in.progress >= 0 && !in.hideBar) {
    const int bx = 265 * K, top = (low ? 25 : 54) * K, bot = (low ? 75 : 104) * K, h = bot - top, y = bot - h * in.progress / 1000;
    // v2.5 (the owner, 2026-12-22 19:23: "경로 진행바도 바탕이 반투명이라 잘 구분이 안되. 흰색으로 선이 뚜렷하게"): the whole way a
    // solid white line, the part done over it wider in cyan, the place a white dot with a dark edge
    c.rrect(bx * 16, top * 16, 3 * K * 16, h * 16, 1 * K * 16, WHITE, 255);
    if (bot > y) c.rrect((bx - 1 * K) * 16, y * 16, 5 * K * 16, (bot - y) * 16, 2 * K * 16, CYAN, 255);
    const Col EDGE = { 0, 0, 0 };
    c.rrect((bx - 3 * K) * 16, (y - 5 * K) * 16, 9 * K * 16, 9 * K * 16, 72 * K, EDGE, 255);
    c.rrect((bx - 2 * K) * 16, (y - 4 * K) * 16, 7 * K * 16, 7 * K * 16, 56 * K, WHITE, 255);
  }
  signalsSmall(c, in, 19 * K, (low ? 250 : 256) * K, ySig * K);
  // v2.1b: the sight NEXTHUD measured from its driver's photos (nexthud.h: x 10..266, rows 4..148) as the margins
  // v2.4: the date and the clock 18 px (90 %), the room saved goes to the road and the neighbourhood
  // v4.1: without the date and the clock the road has the row for itself, from its left end
  const int dw = in.hideDate || in.credit ? -6 * K : dateClock(c, in, FSN, FXXS, 32 * K, yDate * K, grey(DIM), false);
  roadLine(c, in, 32 * K + dw + 6 * K, (yDate + 1) * K, (low ? 236 : 242) * K - (32 * K + dw + 6 * K), false, FSONG);
  if (in.song[0] && !in.hideSong) songLine(c, (low ? 40 : 19) * K, (low ? ySong - 2 : ySong) * K, (low ? 198 : 191) * K, in.song, in.artist, WHITE, false, FSONGM);   // v2.1b: 20 px
  limitBadge(c, in, 14, yBlock);
  static_assert(T_NONE == 10, "FarOff");
  alignas(8) static FarOff fo; static u32 tFar;
  const bool far = p.fromCp && fo.step(!tFar || g_drawNow - tFar > 5000, p.turn, p.remainM, in.speed);   // begins: the directions begin (again)
  tFar = g_drawNow;
  const int turn = far ? (int)T_STRAIGHT : p.turn;
  alignas(8) static Inputs plain;               // the same without the junction: a plain arrow
  if (far) { plain = in; plain.jHeld = false; plain.junc[0] = 0; plain.cpLanes = 0; plain.cpTurn = T_STRAIGHT; plain.destSide = 0; }
  const Inputs &gi = far ? plain : in;
  const bool isExit = turn == T_EXIT_R || turn == T_EXIT_L;
  // v3.9 (the owner, 2026-12-27 14:16: "메인 화살표 표시가 핵심 정보이니까 … 허용가능한 범위 안에서 모두 최대한 크기를 키워줘"): the room from the song down to
  // the lanes, 64 high (y 50..114, low 7..71); where no lanes are shown down to the bottom row's end, 89, then right of the gear. Between the
  // enforcement block and the right column (207). mainGlyph makes the sign as large as that lets it, the distance (16 px) in the corner the
  // sign leaves free, or under it (v3.3, 08:52: "거리를 하단에 표시하고 화살표랑 공간을 함께 쓰도록")
  const bool lanesOn = p.lanes > 0 && !in.hideLanes && !in.lanesBelow;
  // the menu's 70 %: the room the sign has beside the lanes (62 of 89), with the sizes that go with it, in the middle of the height. With the lanes in the picture it is that small already
  const bool small = in.smallTurn && !lanesOn, tight = lanesOn || small;
  const int yT = (low ? 7 : 50) + (small ? 13 : 0), H = lanesOn ? 64 : small ? 62 : 89, L = in.limitOn ? 14 + limitW(in) + 5 : lanesOn || in.hideGear ? 40 : 74, R = 203, base = yT + H - (lanesOn ? 2 : 3);
  // v4.0 (the owner, 2026-12-27 14:28: "회전 남은 거리 글자 크기를 더 키워줘"): 20 px, its unit 14 (16 and 12 before);
  // where the enforcement block and the lanes, or a structure beside the way, leave it little room 18 and 12, or the sign itself had to shrink for it
  const bool narrow = in.limitOn && (tight || junctionOf(gi).beside);
  // v4.6: without the limit's block it is as large as in the AR picture; with the lanes only where the sign leaves the height for it
  const bool roomy = !in.limitOn && turn != T_ROUND_S && (!tight || (((!small && (turn == T_LEFT || turn == T_RIGHT)) || turn == T_STRAIGHT) && !junctionOf(gi).kind));
  const Font &fd = narrow ? FSD : roomy ? FM : FS, &fu = narrow ? FXXS : FXS;
  Run dr[2] = { { a, &fd, WHITE, 1 * K }, { "", &fu, WHITE, 0 } };
  if (p.remainM >= 0) dr[1].s = distStr(a, p.remainM); else a[0] = 0;
  const int dw2 = p.remainM >= 0 ? runsW(dr, 2) : 0;
  g_overK = in.limitOn && in.limitKmh > 0 && in.speed > in.limitKmh ? overPulse(g_drawNow) : -1;
  const GlyphAt at = mainGlyph(c, gi, turn, L, R, yT, H, textW(fd, "8.8") + textW(fu, "km") + 2);   // the widest distance ("1.2km"), so that the sign stands still while it counts
  g_overK = -1;
  if (dw2) runs(c, dr, 2, at.under ? at.wx - dw2 / 2 : at.wordsL ? at.wx - dw2 : at.wx, base);
  if (turn == T_ARRIVE && in.destSide) destMark(c, in, in.destSide > 0 ? at.x1 - 12 : at.x0 + 12, yT + 22, 1, 10);
  // v2.5 (the owner's drawing, 23:37): OUT beside the stem under the head; v3.3: over the distance
  if (isExit) text(c, FXS, at.wordsL ? at.wx - textW(FXS, "OUT") : at.wx, base - fd.cap - 3, "OUT", WHITE);
  // the bottom row: the gear, then the lanes
  // v2.9 (the owner, 2026-12-22 00:01: "레이아웃에 라인을 잘 맞춰서"): the bottom row 3 px clear of the HUD's red line as traced
  // from the owner's drawing (y 149 in the middle, rising to 140 at x 8 and to 130 at x 272)
  // v4.3: the gear fills the room under the block: 54 x 33 low, 46 x 28 over the red line; the lanes after it, up to the right column
  // v4.6 (the owner, 2026-12-23 21:29: "기어 정보는 경로안내 기본에서의 기어표시 크기로 모두 맞춰줘"): 46 x 28 on every screen
  if (!in.hideGear) gearBox(c, in, low ? 23 : 30, low ? 72 : 109);   // v5.9: seenTo
  if (lanesOn) laneRow(c, in, p, (low ? 77 : 81) * K, yLanes * K, true, low ? 126 : 122);
  // the right column
  // v5.5: this turn itself is the next thing to do. v6.8, 상허니 (2026-12-30 08:04 "500m전까지 직진 표시를 하면 이번 회전 정보가 안나오잖아 … 다음 경로에 이번 경로
  // 정보가 나오게 하고 이번 경로가 중앙에 나오면 정상적으로 다음경로를 표시"): also with the row "next" switched off (it hides only the one after), and also a bridge, an underpass or a toll gate gone straight on through
  const Junc sj = junctionOf(in);
  const bool built = far && p.turn == T_STRAIGHT && sj.kind, soon = far && (p.turn != T_STRAIGHT || built);
  const int nTurn = soon ? p.turn : in.thenTurn, nM = soon ? p.remainM : in.thenM;
  const bool next = nTurn != T_NONE && (soon || !in.hideNext), eta = p.haveEta && !in.hideEta;
  if (next || !in.hideNext || !in.hideEta) c.rrect(207 * K * 16, (34 + dCol) * K * 16, K * 16, (next ? 95 : 90) * K * 16, 8, WHITE, 40);
  // v3.6 (the owner: "16px로 하자. 배치나 간격은 함께 조절"): the gaps between the inked rows were 8, 1, 3 and 4 px; now 4 and 4 inside
  // the next turn (word, arrow, distance), 6 before the arrival, 4 inside it (word, time)
  const int rx = 236 * K, dNext = dCol, dEta = dCol + (next ? 5 : 0);
  if (next) {
    // v3.9 of 2026-12-30, 상허니 (08:38 "다음 글자가 좀 작고 흐려보여"): 16 px, 12 until then; v4.1 (09:21 "글자 화살표 남은 거리가 좀 빡빡해 보이네.1px 줄일까?"): 15,
    // and the pixels won lie between the rows: 5 within the next turn, 6 before the time left, 4 in it
    // 상허니 (2027-01-02 14:20 "경로안내 품질 높여"): a turn again within 150 m of this one: its arrow and metres orange, so that the lane for it is taken in time
    const bool quick = !soon && nM > 0 && nM <= kQuickM && p.remainM >= 0 && p.remainM <= 500;
    wordMid(c, pipart::kWordNext, rx, 35 + dNext, quick ? ORANGE : WHITE);
    const int sm = turnMask(nTurn, true);
    if (!built || !jSignPx(c, sj, 2, rx, (64 + dNext) * K, 11, 4, WHITE)) {
      c.mask(glowOf(sm), rx, (64 + dNext) * K, quick ? ORANGE : WHITE, quick ? 90 : 50);
      c.mask(sm, rx, (64 + dNext) * K, quick ? ORANGE : WHITE, quick ? 255 : 235);
    }
    const char *u = distStr(b, nM);
    Run r[2] = { { b, &FXS, quick ? ORANGE : WHITE, 1 * K }, { u, &FXXS, quick ? ORANGE : grey(LANE), 0 } };
    runs(c, r, 2, rx - runsW(r, 2) / 2, (94 + dNext) * K);
  }
  if (eta) {
    // v4.3 (the owner, 2026-12-26 18:23: "도착 시간은 남은 시간으로 변경해줘", 18:29: "잔여 00:05 이런식으로 표시"): the time left, hours and minutes
    leftStr(a, p.leftMin);
    wordMid(c, pipart::kWordLeft, rx, 95 + dEta, WHITE);
    textMid(c, FSN, rx, (124 + dEta) * K, a, WHITE);   // v3.6: 16 px
  }
}

// ---- S_REVERSE -----------------------------------------------------------------------------------------------------------------
inline int pdcLevel(int v) { return v < 40 ? 0 : v < 70 ? 1 : v < 110 ? 2 : v < 200 ? 3 : -1; }
inline Col pdcCol(int lvl) { return lvl == 0 ? RED : lvl == 1 ? ORANGE : lvl == 2 ? YELLOW : GREEN; }
inline void pdcSide(Canvas &c, const int *d, bool rear) {
  using namespace pipart;
  for (int k = 0; k < 4; k++) {
    // v4.4: the outermost value of each end looks sideways (it stands alone in 1,600 lines of the logs): it has its own place beside
    // the car now, and the corner shows its neighbour alone
    const int a = d[k ? k * 2 : 1], b = d[k < 3 ? k * 2 + 1 : 6], v = a < b ? a : b;
    const int lvl = v >= 250 ? -1 : pdcLevel(v);
    for (int l = 0; l < 4; l++) {
      const int id = kSeg[rear ? 0 : 1][k][l];
      if (l == lvl) { c.mask(glowOf(id), 0, 0, pdcCol(l), 150); c.mask(id, 0, 0, pdcCol(l)); }
      else c.mask(id, 0, 0, WHITE, 44);                                      // the empty grid, always there
    }
  }
}
// v4.4 (the owner, 2026-12-23: "주차센서는 좌우 옆면은 표시가 안되나?", "순정에서는 앞뒤 측정거리를 기준으로 옆면의 거리를 추정해서
// 표시하거든. 동일하게"): four places down each side of the car, in the bands of the arcs. The first and the last are what the side
// sensors see now; the two at the doors are worked out (pipside.h) and drawn weaker, without a glow: known, not seen
inline void sideBands(Canvas &c, const Inputs &in) {
  for (int s = 0; s < 2; s++) {
    const int v[4] = { in.pdcFront[s ? 7 : 0], in.door[s][0], in.door[s][1], in.pdcRear[s ? 7 : 0] };
    for (int k = 0; k < 4; k++) {
      const int lvl = v[k] >= 250 ? -1 : pdcLevel(v[k]);
      const bool seen = k == 0 || k == 3;
      for (int l = 0; l < 4; l++) {
        const int x = s ? 195 + l * 8 : 139 - l * 8, y = 54 + k * 13;
        if (l == lvl && seen) c.rrect((x - 1) * K * 16, (y - 1) * K * 16, 8 * K * 16, 14 * K * 16, 3 * K * 16, pdcCol(l), 70);
        if (l == lvl) c.rrect(x * K * 16, y * K * 16, 6 * K * 16, 12 * K * 16, 2 * K * 16, pdcCol(l), seen ? 255 : 165);
        else c.rrect(x * K * 16, y * K * 16, 6 * K * 16, 12 * K * 16, 2 * K * 16, WHITE, 44);
      }
    }
  }
}
inline void drawReverse(Canvas &c, const Inputs &in) {
  using namespace pipart;
  pdcSide(c, in.pdcFront, false);
  pdcSide(c, in.pdcRear, true);
  sideBands(c, in);
  c.car();
  // the gear, top left (v2.1: the owner, 21:47 "후진 화면에서는 기어 정보가 왼쪽 상단이 맞는거 같아"); v3.1: the gear the car is in
  // (the picture now also comes for forward parking)
  gearBox(c, in, 12, 11, true);  // v4.6: 46 x 28, in line with the numbers under it. 상허니 (2026-12-30 11:19 "기어 정보 윗줄이 잘려 3px 내려줘"): 11, was 8
  // v3.1 (the owner: "앞쪽 주차 센서도 나오게 해줘"): the nearest in front and the nearest behind, each with its word; the one in the
  // direction of travel big (behind in R, in front otherwise), the other small above it
  int nearR = 999, nearF = 999;
  for (int i = 1; i < 7; i++) {   // v4.4: without the two that look sideways
    if (in.pdcRear[i] < 250 && in.pdcRear[i] < nearR) nearR = in.pdcRear[i];
    if (in.pdcFront[i] < 250 && in.pdcFront[i] < nearF) nearF = in.pdcFront[i];
  }
  const bool fwd = in.gear != 2;
  const int big = fwd ? nearF : nearR, small = fwd ? nearR : nearF;
  char a[12];
  if (small < 999) {
    numStr(a, small);
    const int l = pdcLevel(small);
    Run r[3] = { { fwd ? "후방 " : "전방 ", &FSONG, DIM, 0 }, { a, &FS, l <= 1 && l >= 0 ? pdcCol(l) : WHITE, 1 * K }, { "cm", &FXXS, DIM, 0 } };
    runs(c, r, 3, 12 * K, 80 * K);
  }
  if (big < 999) {
    numStr(a, big);
    const int l = pdcLevel(big);
    Run r[2] = { { a, &FM, l <= 1 && l >= 0 ? pdcCol(l) : WHITE, 2 * K }, { "cm", &FXS, DIM, 0 } };
    runs(c, r, 2, 12 * K, 112 * K);
  } else {
    text(c, FM, 12 * K, 108 * K, "--", DIM);
  }
  textMid(c, FSONG, 30 * K, 136 * K, fwd ? "전방" : "후방", DIM);
}

// ---- S_WARNING ------------------------------------------------------------------------------------------------------------------
inline void drawWarning(Canvas &c, const Inputs &in) {
  using namespace pipart;
  char a[12];
  const bool over = in.limitKmh > 0 && in.speed > in.limitKmh;
  if (in.limitKmh > 0) {
    c.mask(glowOf(M_RING), 50 * K, 70 * K, RED, 120);
    c.mask(M_RING, 50 * K, 70 * K, RED);
    numStr(a, in.limitKmh);
    textMid(c, FS, 50 * K, 77 * K, a, WHITE);
  }
  c.mask(glowOf(M_CAM), 118 * K, 26 * K, over ? RED : YELLOW, 90);
  c.mask(M_CAM, 118 * K, 26 * K, over ? RED : YELLOW);
  text(c, FXS, 140 * K, 31 * K, "구간단속", over ? RED : YELLOW);
  numStr(a, in.speed);
  Run r[2] = { { a, &FXL, over ? RED : WHITE, 3 * K }, { "km/h", &FS, grey(DIM), 0 } };
  runs(c, r, 2, 104 * K, 106 * K);
  if (in.warnRemainM >= 0) {
    int t = 1000 - in.warnRemainM / 2;                               // permille of the stretch behind us
    t = t < 40 ? 40 : (t > 1000 ? 1000 : t);
    c.rrect(16 * K * 16, 134 * K * 16, 245 * K * 16, 6 * K * 16, 3 * K * 16, WHITE, 52);
    c.rrect(16 * K * 16, 134 * K * 16, 245 * K * 16 * t / 1000, 6 * K * 16, 3 * K * 16, over ? RED : YELLOW);
    const char *u = distStr(a, in.warnRemainM);
    Run q[3] = { { "남은", &FXS, grey(DIM), 4 * K }, { a, &FXS, WHITE, 2 * K }, { u, &FXS, grey(DIM), 0 } };
    runs(c, q, 3, 261 * K - runsW(q, 3), 125 * K);
  }
}

// ---- S_IDLE ---------------------------------------------------------------------------------------------------------------------
// 안심주행 (moving, no route): the factory draws the speed and the limit beside the PiP, so not here (the owner, 2026-12-20):
// the date, the clock, the gear, the rev band and the turn signals
// v6.0b (the owner, 2026-12-21: "목적지 없을때는 날짜는 50% 키우고 시계는 날짜와 동일한 크기로 해. 노래 제목은 현재의 50% 수준으로
//하고 하단에 도로명, 동네명이 나오게 해. 그리고 기어 상태도 표시해줘. RPM 정보가 나오면 좋을 것 같아."): one layout for driving
// without a route and for standing: the date and the clock in one line, the gear in its badge, the song, the revs as a band with the
// number, the turn signals beside the band, the road and the neighbourhood at the bottom.
// v2.1 (the owner, 21:44/21:47/21:49): the gear in a small badge (about 70 %, the number the size of the letter) with the drive
// mode to its right, low on the guidance and driving screens, near the lanes and clear of the right edge where the HUD's own red
// layout line runs. driving.mode35up: only 4 seen so far (the owner's usual drive, taken as COMFORT); another number shows as itself
// until a drive through the modes names them (pip.log logs each change)
// v4.3 (the owner, 2026-12-23: "기어정보는 해당 위치에서 다른 영역을 침범하지 않고 키울수 있는 최대의 크기로"): three sizes;
// v4.6: one again, the directions screen's 46 x 28. (left, top) its corner
inline void gearBox(Canvas &c, const Inputs &in, int left, int top, bool bright) {
  using namespace pipart;
  if ((in.gear <= 0 || in.gear == 15) && !bright) return;
  const pipart::Font &f = pipart::kFont_ga;
  const int gx = (left + 23) * K, gy = (top + 14) * K;
  if (bright) c.mask(M_GA_FILL, gx, gy, CYAN, 40);
  c.mask(M_GA_BOX, gx, gy, bright ? CYAN : DIM, bright ? 200 : 140);
  char g[4];
  if (in.gear >= 5 && in.gear <= 12) { g[0] = 'D'; g[1] = (char)('0' + in.gear - 4); g[2] = 0; }
  else { g[0] = in.gear == 1 ? 'P' : in.gear == 3 ? 'N' : in.gear == 4 ? 'D' : in.gear == 2 || bright ? 'R' : '-'; g[1] = 0; }
  textMid(c, f, gx, gy + (f.cap * K + 1) / 2, g, in.gear == 2 && !bright ? RED : CYAN);
}
// v5.4 (the owner, 2026-12-24 11:11: "목적지 설정이 없을 때 스포츠 모드를 하면 RPM, 토크, 마력이 표시되게 ... 하단 화면은 그대로 유지하고, 단속구간은
// 기어표시 옆에 빨간색 문자로만 ... 왼쪽에 RPM 바 게이지형태로 1,2,3열로 순서대로 배치해주고 게이지 옆에 숫자 ... 530i 에서 30% 상향해서
// 한계점을 설정하고 3등분하여 파란색, 노란색, 빨간색"): three gauges like the rev gauge, one under the other, each number at its right.
// The full scale: a stock 530i (G30, B48: 7000 rpm, 350 Nm, 252 PS) and 30 %: 9100 rpm; v5.5 (the owner, 11:20: "최대마력은 320으로 하고
// 최대 토크는 450으로"): 450 Nm, 320 PS; a third blue, yellow, red
inline int songW(const pipart::Font &f, const char *s);
const int kSpRpm = 9100, kSpNm = 450, kSpPs = 320, kSpN = 18;
inline void kmDot(char *o, int t) {   // tenths: 357 -> "35.7"
  numStr(o, t / 10);
  int n = 0;
  while (o[n]) n++;
  o[n++] = '.'; o[n++] = (char)('0' + t % 10); o[n] = 0;
}
// v2.5 (the owner, 2026-12-25 18:31: "난 A가 맘에 들어"): with the G values the bars give up a third of their length and a circle stands at
// their right: outer ring 1.0 g, inner 0.5 g, the dot where the body is pushed (braking: up, a right turn: left), the sum under it
inline void gRing(Canvas &c, int cx, int cy, int r16, int w16, Col col, u8 al) {
  for (int j = cy - (r16 >> 4) - 2; j <= cy + (r16 >> 4) + 2; j++)
    for (int i = cx - (r16 >> 4) - 2; i <= cx + (r16 >> 4) + 2; i++) {
      const int dx = (i - cx) * 16, dy = (j - cy) * 16;   // the middle of the pixel (cx, cy)
      int d = (int)Canvas::isqrt((u32)(dx * dx + dy * dy)) - r16;
      d = (d < 0 ? -d : d) - w16 / 2;
      int cov = (8 - d) * 255 / 16;
      if (cov <= 0) continue;
      c.put(i, j, col, (u32)(cov > 255 ? 255 : cov) * al);
    }
}
// v2.6 (the owner, 2026-12-25 19:05: "최대 G값은 표기하면 좋겠다"): a small white dot stays where the drive's highest G was, its number
// under the present one
// v6.1: how far out a G of t/100 stands, in 1/100 of the ring. On the road 0.1 .. 0.2 G is a lot already and hardly moved the ball on an even scale:
// 0.12 G at a quarter, 0.25 at the inner ring, 0.5 at three quarters, 1.0 at the outer one, straight between. The scale is nexthud-aa's (sunyruru,
// docs/design/car-info.md, 0.5.2: "gPlace"); the numbers beside it stay the G itself
inline int gOut(int t) {
  static const short at[5][2] = { { 0, 0 }, { 12, 25 }, { 25, 50 }, { 50, 75 }, { 100, 100 } };
  for (int i = 1; i < 5; i++)
    if (t <= at[i][0]) return at[i - 1][1] + (at[i][1] - at[i - 1][1]) * (t - at[i - 1][0]) / (at[i][0] - at[i - 1][0]);
  return 100;
}
inline void gSpot(int lat, int lon, int cx, int cy, int r, int &x, int &y) {   // the place on the circle in 1/16 px, held inside the outer ring
  const int t = (int)Canvas::isqrt((u32)(lat * lat + lon * lon));
  int dx = -lat, dy = lon;              // pushed against the acceleration; the picture's y grows downwards: accelerating = down
  const int o = gOut(t), m = t > 0 ? t : 1;
  x = cx * 16 + 8 + dx * r * 16 / 100 * o / m; y = cy * 16 + 8 + dy * r * 16 / 100 * o / m;
}
inline void gNum(char *a, int v) {
  if (v > 199) v = 199;
  a[0] = (char)('0' + v / 100); a[1] = '.'; a[2] = (char)('0' + v / 10 % 10); a[3] = (char)('0' + v % 10); a[4] = 0;
}
inline void gBall(Canvas &c, const Inputs &in, int cx, int cy, int r, int numRight, int base) {
  const int t = (int)Canvas::isqrt((u32)(in.gLat * in.gLat + in.gLon * in.gLon));
  c.rrect((cx - r) * 16, cy * 16, (2 * r + 1) * 16, 16, 0, DIM, 150);
  c.rrect(cx * 16, (cy - r) * 16, 16, (2 * r + 1) * 16, 0, DIM, 150);
  gRing(c, cx, cy, r * 16, 26, DIM, 230);
  gRing(c, cx, cy, r * 8, 18, DIM, 200);
  int x, y;
  char a[6];
  if (in.gMax > 0) {
    const int m = 40;                   // 2.5 px
    gSpot(in.gMaxLat, in.gMaxLon, cx, cy, r, x, y);
    c.rrect(x - m, y - m, 2 * m, 2 * m, m, WHITE);
    gNum(a, in.gMax);
    textRight(c, FXXS, numRight + 12, base + 14, a, WHITE);
    textRight(c, FXXS, numRight - 18, base + 14, "MAX", DIM);
  }
  gSpot(in.gLat, in.gLon, cx, cy, r, x, y);
  const int q = 72;                     // the dot's radius, 4.5 px
  c.rrect(x - q, y - q, 2 * q, 2 * q, q, t < 35 ? CYAN : t < 65 ? YELLOW : RED);
  gNum(a, t);
  textRight(c, FS, numRight, base, a, WHITE);
  text(c, FXXS, numRight + 2, base, "G", DIM);
}
// v2.6 (the owner, 2026-12-25 19:06: "스포츠 모드에서는 노래제목, 날짜, 시간, 로도명은 없애자. 그리고 화면 배치와 크기를 최적화 해줘"): the
// sport screen has the whole picture, one layout whatever the menu says of the bottom rows: the gear and the revs large with their bar
// under them, the torque and the power, the circle at the right (without G the bars go across), the enforcement words between the
// turn signals at the foot
inline void sportBar(Canvas &c, int v, int full, int x0, int x1, int y, int h, int n) {
  const int lit = (v * n + full / 2) / full, w = (x1 - x0 + 2) * K * 16;
  for (int i = 0; i < n; i++) {
    const int a = w * i / n / 16 * 16, b = w * (i + 1) / n / 16 * 16;   // whole pixels: every block's edge is sharp
    c.rrect(x0 * K * 16 + a, y * K * 16, b - a - 2 * K * 16, h * K * 16, 24 * K, i < n / 3 ? CYAN : i < 2 * n / 3 ? YELLOW : RED,
            v > 0 && i < lit ? 240 : 45);
  }
}
inline void sportGauges(Canvas &c, const Inputs &in) {
  const int right = in.gOk ? 182 : 262, n = in.gOk ? 18 : 27, m = in.gOk ? 12 : 18;
  const int unitX = right - 29, numR = unitX - 3, bar2 = numR - 48;
  char a[8];
  gearBox(c, in, 14, 9);
  auto num = [&](const pipart::Font &f, int base, int v, bool dec, const char *unit) {
    if (v < 0) { a[0] = a[1] = '-'; a[2] = 0; }
    else if (dec) kmDot(a, (v * 10197 + 5000) / 10000);   // v5.8: Nm -> kgf m with one decimal (1 Nm = 0.10197)
    else numStr(a, v);
    textRight(c, f, numR * K, base * K, a, v >= 0 ? WHITE : DIM);
    text(c, FXXS, unitX * K, base * K, unit, DIM);
  };
  num(FM, 34, in.spRpm, false, "RPM");
  sportBar(c, in.spRpm, kSpRpm, 14, right, 43, 16, n);
  num(FS, 85, in.spNm, true, "KGM");
  sportBar(c, in.spNm, kSpNm, 14, bar2, 69, 17, m);
  num(FS, 111, in.spPs, false, "HP");
  sportBar(c, in.spPs, kSpPs, 14, bar2, 95, 17, m);
  if (in.gOk) gBall(c, in, 227, 44, 35, 243, 103);
}
// the enforcement warning as red words beside the gear: "30km  250m"; a section check "100km  평균 92  4.2km"; "과속주의  450m"
inline void limitWords(Canvas &c, const Inputs &in, int mid, int baseline, int maxW) {
  if (!in.limitOn) return;
  char line[80];
  u32 k = 0;
  auto add = [&](const char *a, const char *b) {
    if (k && k + 2 < sizeof line) { line[k++] = ' '; line[k++] = ' '; }
    for (const char *q = a; *q && k + 1 < sizeof line; q++) line[k++] = *q;
    for (const char *q = b; *q && k + 1 < sizeof line; q++) line[k++] = *q;
  };
  char n[8];
  if (in.limitKmh > 0) { numStr(n, in.limitKmh); add(n, "km"); }
  if (in.limitAvg > 0) { numStr(n, in.limitAvg); add("평균 ", n); }
  if (in.limitLabel[0]) add(in.limitLabel, "");
  if (in.limitDist[0]) add(in.limitDist, "");
  line[k] = 0;
  if (!k) return;
  const pipart::Font *const sizes[3] = { &FSONGM, &FSONG, &FSONGS };
  const pipart::Font *f = &FSONGS;
  if (songW(FSONGS, line) > maxW) {   // v2.5: beside the G number the longest one (100km 평균 104 12.3km) needs its double spaces
    u32 w = 0;
    for (u32 r = 0; r < k; r++) if (line[r] != ' ' || !w || line[w - 1] != ' ') line[w++] = line[r];
    line[w] = 0;
  }
  for (int i = 2; i >= 0; i--) if (songW(*sizes[i], line) <= maxW) f = sizes[i];
  const int w = songW(*f, line), x = mid - (w < maxW ? w : maxW) / 2;
  songLine(c, x, baseline, maxW, line, "", RED, false, *f, false);
}
// v2.6 (the owner, 2026-12-25 19:13: "스포츠 플러스 모드를 하면 더 공격적으로 … 제로백도 넣어줘 … 스포츠 EXPERT의 느낌"): SPORT PLUS as a
// race car's dash: a rev bar over the whole width that grows to the right, amber then red, the gear large in the middle, the figures
// at the left, G at the right, 0-100 under the gear. At kPlusShift the whole bar and the gear go red: shift. (No blinking: it would
// post pictures.) The bar ends at the engine's own 7000, not at the sport gauge's 9100: a shift light has to mean something
const int kPlusEnd = 7000, kPlusShift = 6200;
inline void slant(Canvas &c, int x0, int x1, int top, int bot, Col col, int a) {   // leaning to the right, 1 in 3, soft edges
  for (int j = top; j < bot; j++) {
    const int d = (bot - 1 - j) * 16 / 3, l = x0 * 16 + d, r = x1 * 16 + d;
    for (int i = l >> 4; i <= r >> 4; i++) {
      const int p = i * 16, s = p > l ? p : l, e = p + 16 < r ? p + 16 : r;
      if (e > s) c.put(i, j, col, (u32)((e - s) * 255 / 16 * a));
    }
  }
}
inline void drawPlus(Canvas &c, const Inputs &in) {
  signalsSmall(c, in, 60 * K, 217 * K, 132 * K);
  limitWords(c, in, 138 * K, 136 * K + (FSONGM.cap * K + 1) / 2, 210 * K);
  char a[8];
  const bool shift = in.spRpm >= kPlusShift;
  const int n = 25;
  for (int i = 0; i < n; i++) {
    const bool lit = in.spRpm > 0 && (shift || i < (in.spRpm * n + kPlusEnd / 2) / kPlusEnd);
    const Col col = shift || i >= n * 5 / 7 ? RED : i >= n * 3 / 7 ? ORANGE : WHITE;
    slant(c, 10 + i * 10, 17 + i * 10, 18 - i * 12 / (n - 1), 28, col, lit ? 245 : 48);
  }
  auto num = [&](const pipart::Font &f, int xr, int base, int v, bool dec) {
    if (v < 0) { a[0] = a[1] = '-'; a[2] = 0; }
    else if (dec) kmDot(a, (v * 10197 + 5000) / 10000);
    else numStr(a, v);
    textRight(c, f, xr, base, a, v >= 0 ? WHITE : DIM);
  };
  auto thin = [&](int v, int full, int y) {
    const int w = v <= 0 ? 0 : v >= full ? 84 : v * 84 / full;
    slant(c, 12, 96, y, y + 5, DIM, 60);
    if (w) slant(c, 12, 12 + w, y, y + 5, w > 56 ? RED : ORANGE, 245);
  };
  num(FM, 92, 59, in.spRpm, false);
  num(FS, 63, 82, in.spNm, true);
  text(c, FXXS, 66, 82, "KGM", DIM);
  thin(in.spNm, kSpNm, 86);
  num(FS, 63, 110, in.spPs, false);
  text(c, FXXS, 66, 110, "HP", DIM);
  thin(in.spPs, kSpPs, 114);
  {  // the gear alone, between two strokes
    const Col g = in.gear == 2 || shift ? RED : WHITE;
    a[0] = in.gear >= 5 && in.gear <= 12 ? (char)('0' + in.gear - 4) : in.gear == 1 ? 'P' : in.gear == 2 ? 'R' : in.gear == 3 ? 'N' : in.gear == 4 ? 'D' : '-';
    a[1] = 0;
    textMid(c, pipart::kFont_xl, 143, 77, a, g);
    slant(c, 101, 105, 36, 76, RED, 230);
    slant(c, 168, 172, 36, 76, RED, 230);
  }
  // 0-100: under the gear; without G in G's place, larger
  const int mx = in.gOk ? 143 : 226, b = in.gOk ? 111 : 84;
  textMid(c, FXXS, mx, in.gOk ? 91 : 54, "0-100", in.zSt == 1 ? GREEN : in.zSt == 2 ? YELLOW : DIM);
  int t = in.zMs / 10;
  if (t > 9999) t = 9999;
  char z[8]; int k = 0;
  if (t >= 1000) z[k++] = (char)('0' + t / 1000);
  z[k++] = (char)('0' + t / 100 % 10); z[k++] = '.'; z[k++] = (char)('0' + t / 10 % 10);
  if (in.zSt != 2) z[k++] = (char)('0' + t % 10);
  z[k] = 0;
  const pipart::Font &zf = in.gOk ? FS : FM;
  const int zw = textW(zf, z);
  text(c, zf, mx - (zw + 8) / 2, b, z, in.zSt == 4 ? YELLOW : in.zMs > 0 ? WHITE : DIM);
  text(c, FXXS, mx - (zw + 8) / 2 + zw + 2, b, "s", DIM);
  if (in.zBest > 0) {
    int q = in.zBest / 10;
    k = 0;
    if (q >= 1000) z[k++] = (char)('0' + q / 1000 % 10);
    z[k++] = (char)('0' + q / 100 % 10); z[k++] = '.'; z[k++] = (char)('0' + q / 10 % 10); z[k++] = (char)('0' + q % 10); z[k] = 0;
    const int w1 = textW(FXXS, "BEST"), w2 = textW(FXXS, z), x = mx - (w1 + 4 + w2) / 2;
    text(c, FXXS, x, b + 14, "BEST", DIM);
    text(c, FXXS, x + w1 + 4, b + 14, z, WHITE);
  }
  if (in.gOk) gBall(c, in, 230, 63, 27, 246, 111);
}
inline void drawCruise(Canvas &c, const Inputs &in) {
  // v2.6 (the owner's drawing, 2026-12-21 23:42): the top row as on the guidance screen (the turn signals at both ends, the date and
  // the clock, the road and the neighbourhood); the enforcement block on the left; the title and the artist on the right; the gear
  // badge bottom left; the revs (number and gauge) bottom middle; all above the HUD's red line
  if (in.sport && in.plus) { drawPlus(c, in); return; }
  if (in.sport) {   // v2.6: a screen of its own
    signalsSmall(c, in, 60 * K, 217 * K, 131 * K);
    limitWords(c, in, 138 * K, 131 * K + (FSONGM.cap * K + 1) / 2, 210 * K);
    sportGauges(c, in);
    return;
  }
  using namespace pipart;
  char a[12];
  // v2.7 (the owner, 2026-12-22 19:51: "하단으로 배치되는 기능은 정차와 안심주행에도 동일하게"): low = the enforcement block, the gear and
  // the revs on top; the signals with the date and the road, and the song (one line) on the directions screen's own two rows
  const bool low = in.lowIdle;
  const int yDate = low ? 118 : 20;   // v4.3: the rows as on the directions screen
  signalsSmall(c, in, (low ? 19 : 18) * K, (low ? 250 : 258) * K, (low ? 112 : 14) * K);
  // v2.1b: the sight NEXTHUD measured from its driver's photos (nexthud.h: x 10..266, rows 4..148) as the margins
  const int dw = in.hideDate || in.credit ? -6 * K : dateClock(c, in, FSN, FXXS, 31 * K, yDate * K, grey(DIM), false);   // v4.3: 16 px
  roadLine(c, in, 31 * K + dw + 6 * K, (yDate + 1) * K, (low ? 236 : 244) * K - (31 * K + dw + 6 * K), false, FSONG);
  limitBadge(c, in, 14, low ? 5 : 28);
  if (low) {
    if (in.song[0] && !in.hideSong) songLine(c, 40 * K, 137 * K, 198 * K, in.song, in.artist, WHITE, false, FSONGM);
  } else if (in.song[0] && !in.hideSong) {
    // without the enforcement block the song takes its room (the title is not cut short)
    const int sx = in.limitOn ? 14 + limitW(in) + 8 : 40 * K;
    songLine(c, sx, 54 * K, 266 * K - sx, in.song, "", WHITE, false, FSONGM);
    if (in.artist[0]) songLine(c, sx + 16 * K, 74 * K, 250 * K - sx, in.artist, "", grey(DIM), false, FSONG, false);
  }
  if (!in.hideRpm) {
    // v4.7 (the owner, 2026-12-23 21:38: "안심주행과 정차 시 rpm 정보는 기어표시 옆으로 이동해줘"): right of the gear on both layouts, the
    // number and the gauge together as tall as the gear's badge
    // v4.7 (the owner, 21:40: "오른쪽으로 이동해서 중앙 정렬하듯이 간격을 고려해서 재배치"): the same gap to the gear on its left (69) and to
    // the end of the date and road row on its right (244)
    const int mid = 155, gTop = low ? 72 : 113;
    numStr(a, in.rpm);
    Run q[2] = { { a, &FS, WHITE, 2 * K }, { "rpm", &FXXS, WHITE, 0 } };
    runs(c, q, 2, mid * K - runsW(q, 2) / 2, (gTop + 14) * K);
    // 14 blocks of 500 rpm: blue to 4000, yellow to 6000, red above (the owner, 23:14)
    const int n = 14, x0 = (mid - 37) * K, x1 = (mid + 38) * K, y = (gTop + 21) * K, sh = 7 * K;
    const int sw16 = (x1 - x0) * 16 / n;
    const int lit = (in.rpm + 250) / 500;
    for (int i = 0; i < n; i++) {
      const Col col = i < 8 ? CYAN : i < 12 ? YELLOW : RED;
      c.rrect(x0 * 16 + i * sw16, y * 16, sw16 - 32 * K, sh * 16, 24 * K, col, i < lit ? 240 : 45);
    }
  }
  if (!in.hideGear) gearBox(c, in, low ? 23 : 30, low ? 72 : 109);   // v4.6: the size and the place of the directions screen: it does not jump when a route starts
}
inline void drawIdle(Canvas &c, const Inputs &in) { drawCruise(c, in); }
inline void drawParked(Canvas &c, const Inputs &in) { drawCruise(c, in); }

// ---- v2.7: the directions as a road ahead (the owner, 2026-12-25 19:30: "경로안내를 증강현실로 하면 … 경로와 단속정보만", 19:34: "켜고 끌 수 있게") --
// A strip of arrows in perspective, bending where the turn is, upright arrows standing at it; the camera as a gate over the road with
// the limit on it; a section check as posts along both sides. Top row: the turn after, the lanes, the arrival. It is a drawing, not
// laid on the real road: nothing in the car tells this plugin where the lane is. All our own: no other project's code
// Fixed point, 1/4096 (the unit's plugins get no floating point helpers: PipOn would not load with them). Literals are worked out by
// the compiler; a division is made by hand, 12 bits after the point
struct QRaw { int v; };
struct Q {
  int v;
  Q() {}
  constexpr explicit Q(QRaw r) : v(r.v) {}
  constexpr Q(int i) : v(i * 4096) {}
  Q(float) = delete;                       // a number with a point is written 1.5_q: never a float at run time
  Q(double) = delete;
  explicit operator int() const { return v >> 12; }
  static Q raw(int r) { Q q; q.v = r; return q; }
};
constexpr int qLit(long double f) { return (int)(f * 4096.0L + 0.5L); }
inline constexpr Q operator""_q(long double f) { return Q(QRaw{ qLit(f) }); }
inline Q operator+(Q a, Q b) { return Q::raw(a.v + b.v); }
inline Q operator-(Q a, Q b) { return Q::raw(a.v - b.v); }
inline Q operator-(Q a) { return Q::raw(-a.v); }
inline Q operator*(Q a, Q b) { return Q::raw((int)((long long)a.v * b.v >> 12)); }
inline Q operator/(Q a, Q b) {
  const bool neg = (a.v < 0) != (b.v < 0);
  const u32 n = a.v < 0 ? 0u - (u32)a.v : (u32)a.v, d = b.v < 0 ? 0u - (u32)b.v : (u32)b.v;
  if (!d) return Q::raw(0);
  u32 q = n / d, r = n % d;
  for (int i = 0; i < 12; i++) { r <<= 1; q <<= 1; if (r >= d) { r -= d; q |= 1; } }
  return Q::raw(neg ? -(int)q : (int)q);
}
inline Q &operator+=(Q &a, Q b) { a.v += b.v; return a; }
inline Q &operator*=(Q &a, Q b) { a = a * b; return a; }
inline bool operator<(Q a, Q b) { return a.v < b.v; }
inline bool operator>(Q a, Q b) { return a.v > b.v; }
inline bool operator<=(Q a, Q b) { return a.v <= b.v; }
inline bool operator>=(Q a, Q b) { return a.v >= b.v; }
inline bool operator!=(Q a, Q b) { return a.v != b.v; }
inline bool operator==(Q a, Q b) { return a.v == b.v; }
struct ArPt { Q x, y; };
const Q kArX = 138.0_q, kArY = 46.0_q, kArF = 400.0_q, kArO = 154.0_q;   // the vanishing point; focal length x height; focal length
// arSway: how far the road ahead turns, 1/16 degree, + right (set by arScene; one thread draws)
static int arSway;
// v3.5: from one wave (and one dash of the own lane's lines) to the next as drawn: 6.8 = 17 m of road up to 60 km/h, 13.6 at 120 (pipon.h ArMove)
static Q arWave;
inline Q arSin(Q x) { const Q q = x * x; return x * (1.0_q - q / 6.0_q * (1.0_q - q / 20.0_q * (1.0_q - q / 42.0_q))); }   // |x| < 1.7
inline Q arCos(Q x) { const Q s = arSin(x / 2); return 1.0_q - 2.0_q * s * s; }
// v4.2 (the owner, 2026-12-27 17:31: "핸들 연동시에는 화살표가 최대 90까지도 회전 ... 회전 반경을 고려해서"): the road ahead as the wheels take the car:
// an arc of one radius over 12 depths (30 m), then straight on the new way. Its angle is the wheel's (pipon.h ArMove::wheel), at
// most a right angle in 30 m, 19 m of radius (v4.3: at 360 degrees of the wheel). Until now the road only leaned aside. Ours
const Q kArArc = 12.0_q, kArBow = 4.0_q;      // how long the arc is; where it begins
static Q arA, arAs, arAc, arEx, arEz;         // the whole angle, its sine and cosine, the arc's end
inline ArPt arBow(Q s, Q a) { const Q h = a / 2, e = s * (1.0_q - a * a / 24.0_q); return { e * arSin(h), e * arCos(h) }; }   // s along, turned by a in all
inline void arSteer(int sway) {
  sway = sway > 1440 ? 1440 : sway < -1440 ? -1440 : sway;
  arSway = sway; arA = Q::raw(sway * 4096 / 917);     // 917 = 16 degrees' sixteenths a radian (916.7)
  arAs = arSin(arA); arAc = arCos(arA);
  const ArPt e = arBow(kArArc, arA); arEx = e.x; arEz = e.y;
}
// v3.5, 상허니 (2026-12-28 11:26 "도로와 일직선으로는 안보이는거 같아", 11:30 "15도 기울이면", 11:31 "멀수록 확 좁아지게하고 끝부분이 기존보다 3배 너비로"):
// our picture stands at the right of the HUD while the real road runs to a point up on the left, so the way leans that way, and it ends
// 14 px wide instead of 4.5 in a point: lying on the road, not a triangle standing on it. It leans about its middle row: about its foot
// its far end stood in the words at the left. The menu chooses the lean (g_arTilt)
static int g_arTilt = 1097;                   // tangent x 4096: 15 degrees
const Q kArTiltY = 100.0_q, kArFoot = 130.0_q, kArWide = 2.67_q; // the row it leans about; where it is as wide as before; how much wider a unit across is at the horizon, px
inline Q arTilt(Q y) { return Q::raw(g_arTilt) * (y - kArTiltY); }
inline Q arWide(Q x, Q y) {                   // nothing at row 130, all of it at the horizon; what stands far aside only moves along
  const Q v = x > Q(6) ? 6.0_q : x < Q(-6) ? -6.0_q : x;
  return y >= kArFoot ? 0.0_q : v * kArWide * ((kArFoot - y) * 0.0119_q);
}
// a place on the ground: x across (0.454 m), z along the way (2.5 m)
static Q arSide;   // v4.7: how far aside what is drawn now stands (arScene: the road the way leaves)
inline ArPt arPr(Q x, Q z) {
  x = x + arSide;
  if (z < 3.3_q) z = 3.3_q;
  if (!arSway || z <= kArBow) { const Q y = kArY + kArF / z; ArPt q = { kArX + kArO * x / z + arWide(x, y) + arTilt(y), y }; return q; }
  Q s = z - kArBow, gx, gz, sn, cs;
  if (s < kArArc) { const Q a = arA * s / kArArc; const ArPt g = arBow(s, a); gx = g.x; gz = g.y; sn = arSin(a); cs = arCos(a); }
  else { s = s - kArArc; gx = arEx + arAs * s; gz = arEz + arAc * s; sn = arAs; cs = arAc; }
  const Q ax = x * cs;
  gx += ax; gz = gz + kArBow - x * sn * 1.2_q;     // round the bend its width lies along the view: 1.2 for it to stay a band
  if (gz < 3.3_q) gz = 3.3_q;
  const Q y = kArY + kArF / gz;
  ArPt q = { kArX + kArO * (gx / gz) + arWide(ax, y) + arTilt(y), y };
  return q;
}
inline Q arLean(Q z) { const ArPt q = arPr(0, z); const Q t = arTilt(q.y), v = q.x - kArX - t; return v * 60 / (Q(60) + (v < Q(0) ? Q(0) - v : v)) + t; }   // for what is drawn on the picture, not on the ground (ArTurn, the marks)
// how deep a distance is drawn: 6 (here) .. 32, the near ones apart, the far ones pressed together
inline Q arZ(int m) { const Q q = (m < 0 ? 0 : m) / 190.0_q; return 6.2_q + 26.0_q * q / (q + 0.75_q); }
// v4.1, 상허니: while set, what arFill draws goes out softly towards the four sides (arRoads): full between l1..r0 and t1..b0, gone at l0, r1, t0, b1
struct ArSoft {
  int l0, l1, r0, r1, t0, t1, b0, b1;
  int at(int x, int y) const {
    const auto up = [](int v, int a, int b) { return v >= b ? 256 : v <= a ? 0 : (v - a) * 256 / (b - a); };
    const int h = x < 138 ? up(x, l0, l1) : 256 - up(x, r0, r1), v = up(y, t0, t1) * (256 - up(y, b0, b1)) / 256;
    return h * v / 256;
  }
};
static const ArSoft *arSoft;
// a filled shape, even-odd, four lines a pixel row and exact ends: soft edges for little work.
// v4.2, 상허니 (2026-12-28 22:01 "속도 느려지지 않고"): it took more than half of an AR picture's time: each edge's slope is worked out once (a division is a
// long way round on this unit) and a line only notes where it begins and ends, summed up once a row
inline void arFill(Canvas &c, const ArPt *p, int n, Col col, int al) {
  if (n < 3 || n > 72 || al <= 0) return;
  struct Edge { int y0, y1, x, k; } e[72];                                   // 1/65536 px; k: x a row
  int m = 0, top = 0x7fffffff, bot = -0x7fffffff;
  const int most = 400 << 16;
  const auto lim = [](Q v) { const int t = 4000 << 12; return (v.v > t ? t : v.v < -t ? -t : v.v) * 16; };   // Q counts in 1/4096
  for (int i = 0, k = n - 1; i < n; k = i++) {
    int ax = lim(p[k].x), ay = lim(p[k].y), bx = lim(p[i].x), by = lim(p[i].y);
    if (ay > by) { int t = ax; ax = bx; bx = t; t = ay; ay = by; by = t; }
    if (ay < top) top = ay; if (by > bot) bot = by;
    if (ay == by) continue;
    const Q slope = Q::raw((bx - ax) / 16) / Q::raw(by - ay < 256 ? 16 : (by - ay) / 16);
    e[m].y0 = ay; e[m].y1 = by; e[m].x = ax; e[m].k = slope.v > (1 << 26) ? 1 << 30 : slope.v < -(1 << 26) ? -(1 << 30) : slope.v * 16; m++;
  }
  int j0 = top < (1 << 16) ? 1 : top >> 16, j1 = bot > (145 << 16) ? 145 : bot >> 16;     // the rows the HUD shows (draw() moves all 3 down)
  int acc[W + 2];
  for (int i = 0; i < W + 2; i++) acc[i] = 0;
  for (int j = j0; j <= j1; j++) {
    int lo = W, hi = -1;
    for (int s = 0; s < 4; s++) {
      const int y = (j << 16) + 8192 + s * 16384;
      int x[12], q = 0;
      for (int i = 0; i < m; i++) {
        if (y < e[i].y0 || y >= e[i].y1 || q >= 12) continue;
        const long long xx = e[i].x + ((long long)e[i].k * (y - e[i].y0) >> 16);
        const int v = xx > most ? most : xx < -most ? -most : (int)xx;
        int t = q++;
        while (t > 0 && x[t - 1] > v) { x[t] = x[t - 1]; t--; }
        x[t] = v;
      }
      for (int i = 0; i + 1 < q; i += 2) {
        const int a = x[i] < 0 ? 0 : x[i], b = x[i + 1] > (W << 16) ? W << 16 : x[i + 1];
        if (b <= a) continue;
        const int ia = a >> 16, ib = b >= (W << 16) ? W - 1 : b >> 16;
        if (ia < lo) lo = ia; if (ib > hi) hi = ib;
        if (ia == ib) { acc[ia] += b - a; acc[ia + 1] -= b - a; continue; }
        const int l = 65536 - (a & 65535), g = b - (ib << 16);
        acc[ia] += l; acc[ia + 1] += 65536 - l; acc[ib] += g - 65536; acc[ib + 1] -= g;
      }
    }
    int sum = 0;
    for (int q = lo; q <= hi; q++) {
      sum += acc[q]; acc[q] = 0;
      if (sum <= 0) continue;
      const int v = sum >= 262144 ? 255 : (sum >> 4) * 255 >> 14;
      c.put(q, j, col, (u32)(v * (arSoft ? al * arSoft->at(q, j) / 256 : al)));
    }
    if (hi >= lo) acc[hi + 1] = 0;
  }
}
// v2.8 (the owner, 2026-12-25 19:50: "방향 표시가 너무 고딕이야 이어지는 부드러운 느낌"): one ribbon of light instead of cut arrows: it runs
// over the ground, follows the road round the bend and fades out; soft waves run along it. No head at its end, small gull marks float
// at the bend instead (the owner, 19:54: "끝부분을 화살표 같은 느낌으로 할 필요는 없는거", "플로팅하여 방향을 갈매기 표시로 … 좀 작게").
// Drawn as a strip of triangles whose pixels each know how far along (d) and across (l) they are: no hard edge anywhere
// v2.9 (the owner, 2026-12-25 20:09: "300미터까지는 저멀리 갈매기 표시만 … 도로는 직진 … 300미터 이하일때만 도로도 꺾이는 … 거리가 많이
// 남았을 때는 꺾이는 부분이 멀리에서 … 적을수록 가까이에서"): where a turn is drawn. From 300 m to here the bend comes evenly nearer
// (22 .. 6); farther off, up to 1 km, only the gull marks stand near the horizon (22 .. 36) and the road runs straight on
const int kArBendM = 300, kArMarkM = 1000, kArSoonM = 2000;
// v3.0 (the owner, 2026-12-25 20:23: "실제 차량이 이동해서 눈으로 보이는거랑 유사하게"): real = true perspective: a place on the ground stands
// 1/distance under the horizon.
// v3.2 (the owner, 2026-12-25 21:05: "키 175인 사람이 앉아서 HUD를 본다고 가정했을때를 기준으로 거리별 표시 상태를 개선"): the eyes of a driver of
// 175 cm stand about 1.18 m over the road (seat about 0.53 m, seat to eyes about 0.65 m leaning back). 50 px a degree: the whole view about
// 2.5 times smaller than the real one (F01 handbook: 200 mm at 2.7 m = about 110 px a degree): at full size nothing nearer than 80 m would fit.
// v3.3 (the owner, 2026-12-25 23:39, a turn 77 m ahead beside the road of his own drive: "실제 좌측 커브 대비 AR이 과하게꺾이잖아"): the whole
// view through the windscreen, from 9 m before the eyes to the horizon, set into the picture as it is: 847 px x 1.18 m / distance = 1000 / m
// under the horizon. A depth of 1 is 2.5 m of road (kArMz a metre), 1 across 0.454 m; a turn has its real radius of some 12 m, so across it is
// 5.5 times as wide as deep (ArRibbon::q). The last metres are held up a little by root(z0^2 + (k m)^2)
const Q kArMz = 0.4_q, kArEnd = 120.0_q, kArTrack = 1.76_q, kArLane = 3.0_q;   // the car's own track, 1.6 m, half; posts and gates beside it
inline Q arRoot(Q a, Q b) {               // root(a^2 + b^2), 1/16 exact
  int x = a.v >> 6, y = b.v >> 6; const int big = 32000;                      // v4.2: far outside the picture: near enough
  x = x > big ? big : x < -big ? -big : x; y = y > big ? big : y < -big ? -big : y;
  return Q::raw((int)Canvas::isqrt((u32)(x * x) + (u32)(y * y)) << 6);
}
inline Q arTurnZ(int m, bool real = false, bool crossing = false) {
  if (m < 0) m = 0;
  if (real) {
    return arRoot(crossing ? 9.0_q : 5.0_q, Q(m > kArMarkM ? kArMarkM : m) * kArMz);
  }
  if (m <= kArBendM) return Q(6.2_q) + Q(m) * 16 / kArBendM;
  return Q(22.2_q) + Q((m > kArMarkM ? kArMarkM : m) - kArBendM) * 14 / (kArMarkM - kArBendM);
}
struct ArRibbon {
  Q z, a, r, end;                       // the bend's place, its angle (+ right), its radius; the length
  Q L, arc;                             // where the bend begins, how long it is
  Q q;                                  // v3.3: how much wider than deep the bend is
  Q off;                                // v3.3: a split of the motorway: not a bend but a move over by this much, then straight on again beside the main road
  int full;                             // v3.5: a split: how far its way out is lit all over, 0..256
  Q drop;                               // v4.5: a split down from a bridge: how far below the road it comes to run
  Q low(Q d) const {                    // how far under the road it is there
    if (drop <= Q(0)) return 0;
    Q t = (d - L - arc * 0.25_q) / (arc * 1.5_q);
    if (t <= Q(0)) return 0; if (t > Q(1)) t = 1;
    return drop * (t * t * (Q(3) - t * 2));
  }
  Q lat(Q d) const {                    // how far over the way is there, 0..off
    // v3.5: eased by the picture's rows, not by metres: over it goes in one S and then runs straight up to a point of its own beside
    // the main road's (before it came back towards the middle in a sharp zigzag)
    if (d <= L) return 0;
    const Q y0 = Q(400) / L, y1 = Q(400) / (L + arc), y = Q(400) / d;
    Q t = (y0 - y) / (y0 - y1);
    if (t > Q(1)) t = 1;
    return off * d / (L + arc * 0.5_q) * (t * t * (Q(3) - t * 2));
  }
  void fit() {
    L = 10000; arc = 0;
    if (a == Q(0)) return;
    const Q aa = a < 0 ? -a : a;
    L = z - r * arSin(aa / 2) / arCos(aa / 2); arc = r * aa;
  }
  ArPt at(Q d, Q l) const {             // l -1..1 across
    Q w = kArTrack * l;                 // v3.2: as wide as the car's own wheels: a width the eye knows
    if (d <= L) return arPr(w, d);
    if (off > Q(0)) { ArPt q = arPr((a < 0 ? -lat(d) : lat(d)) + w, d); if (drop > Q(0)) q.y = q.y + low(d) * kArO / d; return q; }
    if (z > Q(13)) {                    // far off, a road lying across the view would be a hair: it widens as it goes round
      Q t = (d - L) / arc;
      if (t > Q(1)) t = 1;
      w = w * (1 + (z / 13 - 1) * t * 1.4_q);
    }
    {                                   // round the bend its width lies along the view: there the narrow one
      Q t = (d - L) / arc;
      if (t > Q(1)) t = 1;
      w = w * (1 - 0.3_q * t);
    }
    const Q g = a < 0 ? -1 : 1, aa = a * g;
    Q t = (d - L) / r, e = 0;
    if (t > aa) { e = (t - aa) * r; t = aa; }
    const Q s = arSin(t), c = arCos(t);
    return arPr(g * q * (r * (1 - c) + e * s) + w * c, L + r * s + e * c - w * s * g);
  }
};
// v3.5 (the owner, 2026-12-26 00:49: "낮이든 밤이든 시인성이 좋게 된거지?"): a HUD adds its light to the road behind it, so by day a grey goes
// under first. The AR picture's grey is lighter than the other screens', its lines and the far road brighter; at night the car dims all
const Col ARDIM = { 214, 220, 232 };
struct ArLight { int phase; Q z0, bend, end; Col col; Q fade; int k, full, melt, mode; };   // mode (v6.5): 0 the way, 1 a wall standing beside it (arWall)   // fade: how long before its end it goes out; v3.5: k: 256 a wave; full: how far the bend is lit all over, 0..256
inline int arSm(int t) { if (t <= 0) return 0; if (t >= 256) return 256; return (int)((u32)(t * t) * (u32)(768 - 2 * t) >> 16); }   // smoothstep, 0..256
// one pixel of the ribbon. All in 1/256
static int arBandAl = 256;   // v6.5: how strong a band beside the way is drawn (arOther)
inline void arWallGlow(Canvas &c, int x, int y, int d, int l, const ArLight &g) {   // v6.5: l -256 its foot .. 256 its top
  if (l <= -256 || l >= 256) return;
  const int t = (l + 256) / 2, f = (d * g.k / 8192 - g.phase) & 255;
  const int post = f < 40 ? arSm(f * 6) : f < 80 ? arSm((80 - f) * 6) : 0;     // a soft light going by at each wave
  const int top = arSm((t - 214) * 11), up = 256 - arSm((t - 246) * 26), foot = arSm(t * 9);
  int v = 16 + g.melt * t / 256 + t * t / 256 * 84 / 256 + post * (20 + t * 40 / 256) / 256;
  v += (236 - v) * top / 256;
  const int in = arSm((d - g.z0.v / 16) * 256 / 260), out = arSm((g.end.v / 16 - d) * 256 / (g.fade.v / 16 + 1));
  v = v * up / 256 * foot / 256 * in / 256 * out / 256 * g.full / 256;
  const int w = top * 170 / 256 + post * 30 / 256;
  const Col q = { (u8)(g.col.r + (255 - g.col.r) * w / 256), (u8)(g.col.g + (255 - g.col.g) * w / 256), (u8)(g.col.b + (255 - g.col.b) * w / 256) };
  if (arSoft) v = v * arSoft->at(x, y) / 256;
  c.put(x, y, q, (u32)v * 255u);
}
inline void arSideGlow(Canvas &c, int x, int y, int d, int l, const ArLight &g) {   // v6.5: another road: an even, quiet ground, two fine lines, one slow light along it; mode 3: with a middle line; 4, 5: going off to the right, the left; melt: its lines twice as broad (one that runs flat across the view)
  const int m = l < 0 ? -l : l;
  if (m >= 256) return;
  const int dz = d >> 8, sl_ = dz >= 36 ? 4 : dz <= 11 ? 13 : 144 / dz, sl = g.melt ? sl_ / 2 + 1 : sl_, mid = 256 - 230 / sl;   // the lines as fine near by as far off
  int rim = arSm(256 - (m > mid ? m - mid : mid - m) * sl); const int edge = arSm((256 - m) * 12);
  if (g.mode >= 4 && (l < 0) == (g.mode == 4) && d < g.full) rim = 0;           // 4, 5: the right and the left one of a fork: no line between them before they part
  const int f = ((d + (m * m >> 10)) * g.k / 8192 - g.phase) & 255, wave = arSm(f < 150 ? f * 256 / 150 : (256 - f) * 256 / 106);
  int v = 92 + wave * 78 / 256, w = 0;
  if (g.mode == 3 && m < 34 && ((d * 9 >> 10) & 1)) { const int q = arSm((34 - m) * 12); v += (220 - v) * q / 256; w = q; }
  v += (232 - v) * rim / 256; if (rim > w) w = rim;
  const int in = arSm((d - g.z0.v / 16) * 256 / 300), out = arSm((g.end.v / 16 - d) * 256 / (g.fade.v / 16));
  v = v * edge / 256 * in / 256 * out / 256 * arBandAl / 256;
  const Col q = { (u8)(g.col.r + (255 - g.col.r) * w / 256), (u8)(g.col.g + (255 - g.col.g) * w / 256), (u8)(g.col.b + (255 - g.col.b) * w / 256) };
  c.put(x, y, q, (u32)v * 255u);
}
inline void arGlow(Canvas &c, int x, int y, int d, int l, const ArLight &g) {
  if (g.mode == 1) { arWallGlow(c, x, y, d, l, g); return; }
  if (g.mode) { arSideGlow(c, x, y, d, l, g); return; }
  const int m = l < 0 ? -l : l;
  if (m >= 256) return;
  // v4.2, 상허니 (2026-12-28 22:01 "시인성이 좋게 … 명확히 한눈에"): the sides firm (they went out over a quarter of the half width) and the lines just inside
  // them brighter; both from a table: they are the same for every pixel as far across
  static unsigned short side[256][2]; static bool ready;
  if (!ready) { for (int i = 0; i < 256; i++) { side[i][0] = (unsigned short)arSm((256 - i) * 9); side[i][1] = (unsigned short)arSm(256 - (i > 222 ? (i - 222) * 8 : (222 - i) * 7)); } ready = true; }
  const int edge = side[m][0], rim = side[m][1];
  const int bend = m * m >> 8;                                  // a wave is an arc, its middle ahead
  const int f = ((d + bend * 4) * g.k / 8192 - g.phase) & 255;   // v3.5: arWave from wave to wave, more arched
  int wave = f < 160 ? arSm(f * 256 / 160) : arSm((256 - f) * 256 / 96);
  // v3.5: far off, where a wave is 7 px and fewer high, they melt into one even light: as thin lines they would glitter as the car goes
  if (d > g.melt) { const int q = arSm((d - g.melt) * 512 / g.melt); wave += (132 - wave) * q / 256; }
    // swelling slowly, gone softly
  const int past = arSm((d - g.bend.v / 16) / 5) * g.full / 256;               // the bend shines a little, growing slowly: one way, not two (v3.5)
  // v3.5 (the owner, 2026-12-27 09:02: "시인성이 좋게"): it was lit nearly the same all over (73 to 100 %), so that neither its edges nor its running
  // showed. Now firm lighter lines at both sides, the ground between them at 40 %, the waves at 100 %; from a little before a bend on all of it is lit,
  // so that where the way goes shows by day too (g.full: that comes as the bend opens and goes as the car turns in, never at once)
  const int turn = arSm((d - g.bend.v / 16 + 640) / 4) * g.full / 256, bar = arSm((wave - 56) * 256 / 170);
  int v = 88 + turn * 112 / 256;
  v += (256 - v) * bar / 256;
  if (rim * 255 / 256 > v) v = rim * 255 / 256;
  if (v > 255) v = 255;
  const int in = arSm((d - g.z0.v / 16) * 256 / 200), z = (d - g.z0.v / 16) / 48, dim = z > 44 ? 44 : z, far = 256 - dim * (256 - past) / 256;
  const int out = arSm((g.end.v / 16 - d) * 256 / (g.fade.v / 16));   // it fades out
  v = v * edge / 256 * in / 256 * far / 256 * out / 256 * arBandAl / 256;
  const int w = wave * wave / 256 * (300 - m) / 256 * (40 + past * 110 / 256) / 256 + past * 14 / 256 + rim * 130 / 256;   // the crest a little whiter, the lines at the sides more
  const Col q = { (u8)(g.col.r + (255 - g.col.r) * w / 256), (u8)(g.col.g + (255 - g.col.g) * w / 256), (u8)(g.col.b + (255 - g.col.b) * w / 256) };
  c.put(x, y, q, (u32)v * 255u);
}
struct ArV { int x, y; Q d, l, u; };    // x, y in 1/16 px; u the ribbon's width there in px, l times u: divided again at each pixel, l stays true where the strip narrows
inline void arTri(Canvas &c, const ArV *a, const ArV *b, const ArV *e, const ArLight &g) {
  int A = (b->x - a->x) * (e->y - a->y) - (e->x - a->x) * (b->y - a->y);
  if (A < 0) { const ArV *t = b; b = e; e = t; A = -A; }
  if (A < 40) return;                   // under a sixth of a pixel
  int x0 = a->x, x1 = x0, y0 = a->y, y1 = y0;
  for (int i = 0; i < 2; i++) {
    const ArV *q = i ? e : b;
    if (q->x < x0) x0 = q->x; if (q->x > x1) x1 = q->x; if (q->y < y0) y0 = q->y; if (q->y > y1) y1 = q->y;
  }
  x0 = x0 < 0 ? 0 : x0 >> 4; y0 = y0 < 16 ? 1 : y0 >> 4; x1 >>= 4; y1 >>= 4;
  if (x1 >= W) x1 = W - 1; if (y1 > 145) y1 = 145;
  if (x0 > x1 || y0 > y1) return;
  const ArV *v[3] = { a, b, e };
  int dx[3], dy[3], w0[3];
  for (int i = 0; i < 3; i++) {         // the three edges; a pixel on a shared one belongs to one triangle only
    const ArV *p = v[(i + 1) % 3], *q = v[(i + 2) % 3];
    dx[i] = q->x - p->x; dy[i] = q->y - p->y;
    w0[i] = dx[i] * (y0 * 16 + 8 - p->y) - dy[i] * (x0 * 16 + 8 - p->x) - (dy[i] < 0 || (dy[i] == 0 && dx[i] > 0) ? 0 : 1);
  }
  // d and l by their slopes over the picture
  const Q area = Q::raw(A * 16);        // px2 x 256 -> Q
  const Q bx = Q::raw((b->x - a->x) * 256), by = Q::raw((b->y - a->y) * 256), ex = Q::raw((e->x - a->x) * 256), ey = Q::raw((e->y - a->y) * 256);
  const Q bd = b->d - a->d, ed = e->d - a->d, bl = b->l - a->l, el = e->l - a->l, bu = b->u - a->u, eu = e->u - a->u;
  const Q ddx = (bd * ey - ed * by) / area, ddy = (ed * bx - bd * ex) / area, dlx = (bl * ey - el * by) / area, dly = (el * bx - bl * ex) / area,
          dux = (bu * ey - eu * by) / area, duy = (eu * bx - bu * ex) / area;
  const Q px = Q::raw((x0 * 16 + 8 - a->x) * 256), py = Q::raw((y0 * 16 + 8 - a->y) * 256);
  Q d0 = a->d + ddx * px + ddy * py, l0 = a->l + dlx * px + dly * py, u0 = a->u + dux * px + duy * py;
  for (int y = y0; y <= y1; y++) {
    int w1 = w0[0], w2 = w0[1], w3 = w0[2];
    Q d = d0, l = l0, u = u0;
    for (int x = x0; x <= x1; x++) {
      if ((w1 | w2 | w3) >= 0 && u.v > 0) arGlow(c, x, y, d.v >> 4, l.v * 256 / u.v, g);
      w1 -= dy[0] * 16; w2 -= dy[1] * 16; w3 -= dy[2] * 16;
      d += ddx; l += dlx; u += dux;
    }
    for (int i = 0; i < 3; i++) w0[i] += dx[i] * 16;
    d0 += ddy; l0 += dly; u0 += duy;
  }
}
inline int arMelt() { return (11.6_q + arWave * 1.235_q).v / 16; }   // where a wave is some 7 px high: 20 (50 m of road) at 6.8, 28 at 13.6
inline int arK() { return 8192 * 256 / (arWave.v / 16); }   // arGlow counts d in 1/256: 256 a wave = d * k / 8192
inline void arRoad(Canvas &c, const ArRibbon &p, int phase, Col col) {
  const bool own = p.a != Q(0) || p.full;
  int lit = arSway < 0 ? -arSway : arSway; lit = lit > 480 ? 256 : lit * 256 / 480;      // v4.2: the wheel's bend is lit too, all of it from 30 degrees on
  const ArLight g = { phase, 3.7_q, own ? p.L : lit ? 6.5_q : Q(10000), p.end, col, p.end >= kArEnd ? Q(60) : p.end * 0.22_q, arK(), p.full ? p.full : own ? 256 : lit, arMelt() };
  ArV a[2], b[2];
  Q d = g.z0;
  for (int i = 0; d < p.end && i < 120; i++) {
    for (int k = 0; k < 2; k++) {
      const ArPt q = p.at(d, k ? 1 : -1);
      a[k] = b[k];
      b[k].x = q.x.v >> 8; b[k].y = q.y.v >> 8; b[k].d = d;
    }
    {
      int wx = b[1].x - b[0].x, wy = b[1].y - b[0].y;
      if (wx < 0) wx = -wx; if (wy < 0) wy = -wy;
      int w = wx > wy ? wx + wy * 3 / 8 : wy + wx * 3 / 8;   // about its length, 1/16 px
      if (w < 16) w = 16;
      b[0].u = b[1].u = Q::raw(w * 256);
      b[0].l = -b[0].u; b[1].l = b[1].u;
    }
    if (i) { arTri(c, &a[0], &a[1], &b[0], g); arTri(c, &a[1], &b[1], &b[0], g); }
    // short steps where it bends or closes, long ones where it is straight
    Q st = d < p.L - 1 || (p.off > Q(0) && d > p.L + p.arc) ? d * 0.16_q : p.off > Q(0) ? d * 0.05_q : 0.2_q;
    if (arSway && d < kArBow + kArArc && st > Q(0.6_q)) st = 0.6_q;   // v4.2: round the wheel's bend
    if (d < p.L && d + st > p.L) st = p.L - d + 0.02_q;
    if (d + st > p.end && d < p.end - 0.02_q) st = p.end - d - 0.01_q;
    d += st;
  }
}
// v6.5, 상허니 (2026-12-30 07:07 "그림이 조잡해"): any band in the way's own light: pt(d, side) gives its two edges from d0 to d1 in n steps
template <class F> inline void arBand(Canvas &c, const ArLight &g, Q d0, Q d1, int n, const F &pt) {
  ArV a[2], b[2];
  for (int i = 0; i <= n; i++) {
    const Q d = d0 + (d1 - d0) * i / n;
    for (int k = 0; k < 2; k++) { const ArPt q = pt(d, k); a[k] = b[k]; b[k].x = q.x.v >> 8; b[k].y = q.y.v >> 8; b[k].d = d; }
    int wx = b[1].x - b[0].x, wy = b[1].y - b[0].y; if (wx < 0) wx = -wx; if (wy < 0) wy = -wy;
    int w = wx > wy ? wx + wy * 3 / 8 : wy + wx * 3 / 8; if (w < 16) w = 16;
    b[0].u = b[1].u = Q::raw(w * 256); b[0].l = -b[0].u; b[1].l = b[1].u;
    if (i) { arTri(c, &a[0], &a[1], &b[0], g); arTri(c, &a[1], &b[1], &b[0], g); }
  }
}
// v3.5 (the owner, 2026-12-26 00:36: "AR 도로와 차선은 회전구간과 직진 구간 연결이 부자연 스러운데 자연스럽게 연결되게"): a crossing's turn. The way and
// the lines beside it are one family of curves on the picture: each runs up its own straight line, leaves it without a corner and
// goes on along the new road. l says which one: 0 the middle, +-1 the way's edges (+ the inner side), 1.34 the lane's lines. As the car
// turns in (u 0..256) the new road swings up from the side until every curve is its straight line again: the end of the turn IS the
// straight road, nothing jumps. Ours
struct ArTurn {
  int g; Q ye, k, he, ya, dA, dC, u, S, f, x0, x1;   // the side; the crossing's row, how far under the horizon; half the new road's height; where the curve begins
  Q rowX(Q l, Q y) const { return kArX + Q(g) * (l * 0.678_q * (y - kArY) + arWide(l * kArTrack, y)); }
  void set(Q z, bool right, int turned, int slight) {   // slight: 0 a turn, 1 to the side, 2 the slanting road of a junction known to have one
    g = right ? 1 : -1;
    k = kArF / z; ye = kArY + k;
    u = Q(turned > 256 ? 256 : turned) / 256;
    // v4.3, 상허니 (22:37 "교차로 회전을 너무 부드럽게 다듬어서 회전이 아니고 2시 10시 방향으로 가는거 같아"): straight up to the crossing, round in a short
    // bend, and the new road level: until v4.2 it began to bend early and rose towards its end
    if (slight) { const Q s0 = slight == 2 ? 0.42_q : 0.26_q; u = s0 + u * (Q(1) - s0); }
    he = k * 0.24_q;
    // v4.7, 상허니 (2026-12-28 23:57 "주행화살표가 갑자기 짧아졌다가 서서히 길어짐"): a slanting way began to bend 25 px under the crossing however far that was: from
    // 300 m on, where its road is drawn, the way ended half way. Now that part goes with the distance; near by it is as before
    { const Q s0 = slight == 2 ? 0.42_q : slight ? 0.26_q : 0.0_q; ya = ye + k * (0.56_q + s0 * 1.36_q) + Q(60) * (u - s0); }
    if (ya > Q(147)) ya = 147;
    dA = kArF / (ya - kArY);
    S = Q(200);
    f = 0.21_q * k / 44 + 0.035_q; f = f + (0.6_q - f) * u;
  }
  ArPt corner(Q l) const { const Q y = ye + he * l * (Q(1) - u); return { rowX(l, y) + arLean(kArF / k), y }; }
  ArPt far(Q l, const ArPt &c) const {            // the new road's far end: at the side, then up over the shoulder, then straight ahead
    const ArPt a = { c.x + Q(g) * S, c.y - 5 }, m = { kArX + Q(g) * (Q(100) + l * 9) + arTilt(56.0_q + l * 6), 56.0_q + l * 6 }, e = { rowX(l, 49.4_q) + arLean(120), 49.4_q };
    const Q v = Q(1) - u, p = v * v, q = v * u * 2, r = u * u;
    return { a.x * p + m.x * q + e.x * r, a.y * p + m.y * q + e.y * r };
  }
  ArPt curve(Q l, Q t) const {                    // t 0..1 the bend, 1..2 the new road
    const ArPt c = corner(l), e = far(l, c), b = { c.x + (e.x - c.x) * f, c.y + (e.y - c.y) * f };
    if (t >= Q(1)) { t = t - 1; return { b.x + (e.x - b.x) * t, b.y + (e.y - b.y) * t }; }
    const ArPt a = { rowX(l, ya) + arLean(dA), ya };
    const Q v = Q(1) - t, p = v * v, q = v * t * 2, r = t * t;
    return { a.x * p + c.x * q + b.x * r, a.y * p + c.y * q + b.y * r };
  }
};
const int kArTurnN = 26, kArBendN = 16;           // steps: the bend, then the new road
struct ArTurnD { Q d[kArTurnN + 1]; };
inline Q arTurnT(int i) { return i <= kArBendN ? Q(i) / kArBendN : Q(1) + Q(i - kArBendN) / (kArTurnN - kArBendN); }
// how far along each step is, in the road's depths, for the waves and the dashes: as the straight road where the curve begins, and evenly on
inline void arTurnSteps(const ArTurn &t, ArTurnD &o) {
  const Q k0 = t.dA * t.dA / 400, k1 = t.dA / 120;
  ArPt w = t.curve(0, 0);
  o.d[0] = t.dA;
  for (int i = 1; i <= kArTurnN; i++) {
    const ArPt n = t.curve(0, arTurnT(i));
    const Q dx = n.x - w.x, dy = n.y - w.y, len = Q::raw((int)Canvas::isqrt((u32)((dx.v >> 6) * (dx.v >> 6) + (dy.v >> 6) * (dy.v >> 6))) << 6);
    Q s = Q(i) / kArBendN; if (s > Q(1)) s = 1;
    Q flat = len * (k0 + (k1 - k0) * s), y0 = w.y - kArY, y1 = n.y - kArY;
    if (y0 < 3.3_q) y0 = 3.3_q; if (y1 < 3.3_q) y1 = 3.3_q;
    Q deep = kArF / y1 - kArF / y0; if (deep < Q(0)) deep = 0;
    const Q u2 = t.u * t.u;
    o.d[i] = o.d[i - 1] + flat + (deep - flat) * u2;
    w = n;
  }
}
inline Q arTurnFade(const ArTurn &t, Q end) { const Q f = end * (0.3_q + t.u * 0.3_q); return f < Q(3) ? Q(3) : f; }
inline void arTurnRoad(Canvas &c, const ArTurn &t, const ArTurnD &s, Q end, int phase, Col col, int open = 256, Q fade0 = 0) {
  const Q fade = fade0 > Q(0) ? fade0 : arTurnFade(t, end);
  const ArLight g = { phase, 3.7_q, t.dA, end, col, fade, arK(), (int)((Q(1) - t.u) * open), arMelt() };
  ArV a[2], b[2];
  bool first = true;
  const auto put = [&](const ArPt &l, const ArPt &r, Q d) {
    a[0] = b[0]; a[1] = b[1];
    b[0].x = l.x.v >> 8; b[0].y = l.y.v >> 8; b[1].x = r.x.v >> 8; b[1].y = r.y.v >> 8; b[0].d = b[1].d = d;
    int wx = b[1].x - b[0].x, wy = b[1].y - b[0].y;
    if (wx < 0) wx = -wx; if (wy < 0) wy = -wy;
    int w = wx > wy ? wx + wy * 3 / 8 : wy + wx * 3 / 8;
    if (w < 16) w = 16;
    b[0].u = b[1].u = Q::raw(w * 256); b[0].l = -b[0].u; b[1].l = b[1].u;
    if (!first) { arTri(c, &a[0], &a[1], &b[0], g); arTri(c, &a[1], &b[1], &b[0], g); }
    first = false;
  };
  for (Q d = 3.7_q; d < t.dA - 0.05_q; d += d * 0.16_q) {
    const Q y = kArY + kArF / d;
    put({ t.rowX(-1, y) + arLean(d), y }, { t.rowX(1, y) + arLean(d), y }, d);
  }
  for (int i = 0; i <= kArTurnN && (i == 0 || s.d[i - 1] < end); i++) put(t.curve(-1, arTurnT(i)), t.curve(1, arTurnT(i)), s.d[i]);
}
// a painted line along the same curves. dash: 0 solid, 1 dashed, 2 dashed from the crossing on (the guide lines through it); it fades towards end
inline void arTurnLine(Canvas &c, const ArTurn &t, const ArTurnD &s, Q l, Q end, int phase, Col col, int al, int dash, bool cross = false) {   // cross (v4.4): none inside the junction
  const Q off = Q(phase & 255) * arWave / 256, dash_ = arWave * 0.4265_q;
  const auto pt = [&](int i, Q q, Q w) -> ArPt {     // on step i (-1 the straight before the bend), q of it
    if (i < 0) { const Q d = 3.9_q + (t.dA - 3.9_q) * q, y = kArY + kArF / d; return { t.rowX(l + w, y) + arLean(d), y }; }
    const Q a = arTurnT(i), b = arTurnT(i + 1);
    return t.curve(l + w, a + (b - a) * q);
  };
  // each dash (or the solid line) is one shape, both its sides gathered step by step; where it fades, one a step
  ArPt e[2 * (kArTurnN + 9)], back[kArTurnN + 9];
  int n = 0, A = 0;
  const auto flush = [&]() {
    if (n > 1 && A > 6) { for (int q = 0; q < n; q++) e[n + q] = back[n - 1 - q]; arFill(c, e, 2 * n, col, A); }
    n = 0;
  };
  const auto add = [&](int i, Q q, Q w) { if (n < kArTurnN + 9) { e[n] = pt(i, q, -w); back[n++] = pt(i, q, w); } };
  for (int i = -1; i < kArTurnN; i++) {
    const Q d0 = i < 0 ? 3.9_q : s.d[i], d1 = i < 0 ? t.dA : s.d[i + 1], len = d1 - d0;
    if (d0 >= end) break;
    if (len < 0.004_q) continue;
    if (cross && i >= 0 && i < kArBendN + 1) { flush(); continue; }
    const auto wide = [&](Q q) { const Q v = i < 0 ? 0.0_q : i >= kArBendN ? 1.0_q : (Q(i) + q) / kArBendN; return 0.06_q + v * 0.09_q * (Q(1) - t.u); };
    const bool solid = dash == 0 || (dash == 2 && i < 0);
    Q from = off - arWave / 2;
    if (!solid) while (from + dash_ < d0) from += arWave;
    for (int q = 0; q < 6; q++, from += arWave) {
      const Q x = solid || from < d0 ? d0 : from, y = solid || from + dash_ > d1 ? d1 : from + dash_;
      if (x >= d1 || x >= end) break;
      if (y > x) {
        const Q rest = (end - x) / (end * 0.4_q), p0 = (x - d0) / len, p1 = (y - d0) / len;
        const int now = rest < Q(1) ? (int)(rest * al) : al;
        if (x > d0 || now != A) flush();
        A = now;
        if (!n) add(i, p0, wide(p0));
        // v4.3, 상허니 (22:37 "핸들 조향할 때 내 차선에 나오는 도로 선도 자연스럽게 꺾이게"): up to the crossing it bends with the wheel as the way does (it was one straight piece)
        if (i < 0 && arSway) for (int v = 1; v < 8; v++) { const Q f = p0 + (p1 - p0) * v * v / 64; add(i, f, wide(f)); }
        add(i, p1, wide(p1));
        if (y < d1) flush();
      }
      if (solid) break;
    }
  }
  flush();
}
// the straight road; just after a turn what is left of it swings out of it (in.arLeave: + the turn was to the right), so that the
// picture does not jump when the phone goes on to the next turn before the car is through this one
inline void arWay(Canvas &c, const ArRibbon &r, int leave, int phase, Col col) {
  if (leave > -4 && leave < 4) { arRoad(c, r, phase, col); return; }
  ArTurn t; ArTurnD s;
  t.set(9, leave > 0, 256 - (leave < 0 ? -leave : leave), false);
  arTurnSteps(t, s);
  arTurnRoad(c, t, s, s.d[kArTurnN] * (1.4_q - 0.4_q * (t.u > 0.33_q ? 1.0_q : t.u * 3)), phase, col);
}
// three small gull marks floating over the bend: round ends, a light passing through them one after the other
inline int arSeg(int px, int py, int ax, int ay, int bx, int by) {   // the distance to a line, 1/16 px
  const int vx = bx - ax, vy = by - ay, wx = px - ax, wy = py - ay, n = vx * vx + vy * vy;
  int t = wx * vx + wy * vy;
  t = t <= 0 || !n ? 0 : t >= n ? 256 : t / (n / 256 + 1);
  const int dx = wx - vx * t / 256, dy = wy - vy * t / 256;
  return (int)Canvas::isqrt((u32)(dx * dx + dy * dy));
}
inline void arGulls(Canvas &c, Q z, bool right, bool flat, int phase, Col col, bool split = false, int fade = 256, int up = 0, int over = 30) {   // up: 1/16 px higher, over the new road (v3.5)
  const Q k = kArO / z;                              // pixels a metre there
  int h = (12 + 90 / z).v / 256;                      // v3.2: it grows all the way, 10 px far, 13 at 100 m, 22 here (was 12 until 100 m), in 1/16
  h = h > (split ? 17 : 22) * 16 ? (split ? 17 : 22) * 16 : h;   // v3.3: a split's stand under the arrival's words
  const int g = right ? 1 : -1, w = h * 7 / 16, half = h / 10 + 11, step = h * 7 / 8;   // v4.2: bolder and a little further apart: three marks at a glance
  int cy = (kArY + kArF / z - k * 0.5_q).v / 256 - h / 2 - (flat ? 5 * 16 / 2 : 4 * 16) - up;   // v3.2: clear of the hair a far crossing is
  if (!flat && cy > 66 * 16) cy = 66 * 16;           // a split: clear of the way out on the ground
  if (cy < over * 16 + h / 2 + (flat ? 0 : h / 2)) cy = over * 16 + h / 2 + (flat ? 0 : h / 2);   // over: the row they stay under (v4.2: 37 beside the distance)
  if (split && cy > (over + 16) * 16 - h / 2) cy = (over + 16) * 16 - h / 2;   // v3.3: over the far end of the way that goes straight on again
  // v4.2: 52 px from the middle at the most: from there on stand the arrival's words at the right, the turn after at the left
  int off = arLean(z).v / 256 * g + (k * 1.5_q).v / 256 + h / 4;
  const int most = 51 * 16 - 2 * step - w - half - 12;
  if (off > most) off = most;
  if (off < 5 * 16) off = 5 * 16;     // v4.4: a road leaning the other way does not take them under the turn's distance
  for (int i = 0; i < 3; i++) {
    const int x = 138 * 16 + g * (off + i * step), y = cy - (flat || split ? 0 : i * h / 5);
    const int f = (phase - i * 52) & 255, on = 70 + (f < 128 ? arSm(f * 2) : arSm((255 - f) * 2)) * 186 / 256;
    const Col q = { (u8)(col.r + (255 - col.r) * on / 256), (u8)(col.g + (255 - col.g) * on / 256), (u8)(col.b + (255 - col.b) * on / 256) };
    const int al = (200 + on * 55 / 256) * fade / 256, tip = x + g * w, r = half + 12;
    const int x0 = ((x < tip ? x : tip) - r) >> 4, x1 = ((x > tip ? x : tip) + r) >> 4;
    for (int j = (y - h / 2 - r) >> 4; j <= (y + h / 2 + r) >> 4; j++)
      for (int m = x0; m <= x1; m++) {
        const int px = m * 16 + 8, py = j * 16 + 8;
        const int d = py < y ? arSeg(px, py, x, y - h / 2, tip, y) : arSeg(px, py, x, y + h / 2, tip, y);
        int cov = (half + 8 - d) * 16;
        if (cov > 0) c.put(m, j, q, (u32)((cov > 255 ? 255 : cov) * al));
      }
  }
}
inline void arSign(Canvas &c, const Inputs &in, int x, int y, int r) {
  using namespace pipart;
  if (in.limitKmh <= 0) { c.mask(M_CAM, x, y, RED); return; }
  char l[8];
  numStr(l, in.limitKmh);
  c.rrect((x - r) * 16, (y - r) * 16, 2 * r * 16, 2 * r * 16, r * 16, RED);
  const int q = r * 25 / 32;
  c.rrect((x - q) * 16, (y - q) * 16, 2 * q * 16, 2 * q * 16, q * 16, WHITE);
  const Col INK = { 0, 0, 0 };
  const Font &f = in.limitKmh >= 100 || r < 13 ? FXXS : FSD;
  textMid(c, f, x, y + (f.cap + 1) / 2, l, INK, 255, in.limitKmh >= 100 ? -56 : 0);
}
inline int songW(const pipart::Font &f, const char *s);
inline int arMetres(const char *s) {      // "350m", "1.2 km" -> metres, -1 without a number
  if (!(*s >= '0' && *s <= '9')) return -1;
  int v = 0, d = 0;
  while (*s >= '0' && *s <= '9' && v < 100000) v = v * 10 + (*s++ - '0');
  if ((*s == '.' || *s == ',') && s[1] >= '0' && s[1] <= '9') d = s[1] - '0', s += 2;
  while (*s == ' ' || (*s >= '0' && *s <= '9')) s++;
  return *s == 'k' || *s == 'K' ? v * 1000 + d * 100 : v;
}
inline bool arOver(const Inputs &in) { return in.limitOn && in.limitKmh > 0 && in.speed > in.limitKmh; }
// what runs (pipon.h moves the phase and posts 5 pictures a second): within 300 m of a turn or a camera, or too fast
inline bool arRuns(const Inputs &in, int turnM) {
  if (in.speed <= 0) return false;
  const int m = in.limitOn ? arMetres(in.limitDist) : -1;
  return (turnM >= 0 && turnM <= 300) || (m >= 0 && m <= 300) || arOver(in);
}
inline int arDist(Canvas &c, int x, int base, int m, const pipart::Font &f, Col col, int mode) {   // mode 0 from x, 1 round x, 2 up to x
  char a[12];
  const char *u = distStr(a, m);
  Run r[2] = { { a, &f, col, 2 }, { u, &FXXS, col.b == WHITE.b ? grey(ARDIM) : col, 0 } };
  const int w = runsW(r, 2);
  runs(c, r, 2, mode == 0 ? x : mode == 1 ? x - w / 2 : x - w, base);
  return w;
}
inline int arCam(Canvas &c, int x, int base, const char *s, const pipart::Font &f, Col col, bool only = false) {   // only: its width, nothing drawn
    // the enforcement's distance as the car words it
  char n[8]; int k = 0;
  while (((*s >= '0' && *s <= '9') || *s == '.') && k < 7) n[k++] = *s++;
  n[k] = 0;
  while (*s == ' ') s++;
  Run r[2] = { { n, &f, col, 2 }, { *s == 'k' || *s == 'K' ? "km" : "m", &FXXS, col.b == WHITE.b ? grey(ARDIM) : col, 0 } };
  if (!only) runs(c, r, 2, x, base);
  return runsW(r, 2);
}
// v3.3 (the owner, 2026-12-25 23:47: "AR 표시경로가 차선정보도 최대한 실제같이 표현되게"): the lanes lie on the road itself, not in a box: the lines
// between them dashed and running towards the car, the road's edge solid (its left one yellow, the middle of a Korean road), and painted
// arrows: dark on the way's own lane, blue on another lane that may be taken, grey on one that may not. A lane is drawn 4.7 wide (2.1 m for
// 3.3), so that the next ones still show beside the way
struct ArLanes { int n, own; };
inline ArLanes arOwn(const Plan &p, int side) {      // the lane the way is drawn in: of those to take the one nearest the turn
  const int n = p.lanes > 8 ? 8 : p.lanes;
  ArLanes a = { n, side > 0 ? n - 1 : 0 };
  if (side == 0) {                                   // v3.3: straight on: the middle one of those to take, so that both neighbours show
    int m = 0, k = 0;
    for (int i = 0; i < n; i++) m += p.laneMask >> i & 1;
    a.own = (n - 1) / 2;
    for (int i = 0; i < n; i++) if ((p.laneMask >> i & 1) && k++ == (m - 1) / 2) { a.own = i; break; }
    return a;
  }
  if (side > 0) { for (int i = n - 1; i >= 0; i--) if (p.laneMask >> i & 1) { a.own = i; break; } }
  else for (int i = 0; i < n; i++) if (p.laneMask >> i & 1) { a.own = i; break; }
  return a;
}
const Q kArLaneW = 4.7_q, kArSideW = 2.6_q, kArSideZ = 4.4_q;   // v3.3: a neighbour lane as wide as looks right beside the way; from where on its far line shows (nearer it would stand in the words)
inline void arQuad(Canvas &c, Q x0, Q z0, Q x1, Q z1, Q w, Col col, int al) {   // a painted line from one place to another, w half as wide across
  if (arSway && z1 > kArBow && z0 < kArBow + kArArc && z1 - z0 > Q(1.2_q)) {   // v4.2: round the wheel's bend; v4.5: as one shape (piece by piece the seams showed)
    ArPt l[23], e[46]; int n = 0;
    const Q dx = (x1 - x0) / (z1 - z0);
    for (Q z = z0; n < 22;) { const Q x = x0 + dx * (z - z0); l[n] = arPr(x + w, z); e[n++] = arPr(x - w, z); if (z >= z1) break; const bool on = z < kArBow + kArArc; z = on && z + 0.9_q < z1 ? z + 0.9_q : z1; }
    for (int i = 0; i < n; i++) e[n + i] = l[n - 1 - i];
    arFill(c, e, 2 * n, col, al);
    return;
  }
  const ArPt s[4] = { arPr(x0 - w, z0), arPr(x0 + w, z0), arPr(x1 + w, z1), arPr(x1 - w, z1) };
  arFill(c, s, 4, col, al);
}
static bool g_arNoSide;   // v3.5, 상허니 (2026-12-28 12:38: "옆 차선 그리는 것도 설정에서 선택"): its own menu row; the own lane's lines and the lanes at the bottom stay
// cutSide +-1: there the first line is open from in0 to in1 (a split's way out goes over it). clearSide: there stands the distance
// v4.4, 상허니 (2026-12-28 22:52 "교차로 중앙에서는 차선이 안보여야 하는거 아냐?"): no lane lines inside a junction: they end at the stop line and go on
// behind it where the road goes on straight. From arGapA to arGapB there are none; arCross sets it for a junction at z, growing in with it
static Q arGapA = Q(100), arGapB = Q(100); static int arGapAl = 256, arNearAl = 256;   // arNearAl: the line on the way's side up to where the way crosses it: it goes first   // arGapAl (v4.7): how much of those behind it is left: they go as the car turns
// v4.0, 상허니 (2026-12-30 20:13 "AR 고가도로 올라가거나 회전과 고가도로 연달아 있거나 하면 화면이 겹치는 문제"): what stands beside the road and the painted lines
// lay in one place. arGapOut: from there on no line of a neighbour lane; arSideLit: how much of the neighbours' is left (walls stand there);
// arCutS / A / B: the own line at that side (1 right, -1 left) is open from A to B: another road goes over it
static Q arGapOut = Q(100), arCutA = Q(100), arCutB = Q(100); static int arSideLit = 256, arCutS;
static int g_arPassAl = 256;   // how much of the tunnel's lamps the car drives through is left: they go as the next turn's roads come
inline void arClearOf() { arGapOut = arCutA = arCutB = 100; arSideLit = 256; arCutS = 0; }
inline Q arCrossW(Q z) { const Q w = z * 0.2_q; return (w > 1.34_q ? w : 1.34_q) * 1.9_q; }
inline void arCross(Q z, int al, bool ahead) { const Q w = arCrossW(z) * al / 256; arGapA = z - w; arGapB = ahead ? z + w : 100.0_q; }
inline void arCrossNo() { arGapA = arGapB = 100; arGapAl = arNearAl = 256; }
inline void arLaneLines(Canvas &c, const ArLanes &a, int phase, Q end, int al, int cutSide, Q in0, Q in1, int clearSide, bool noOwn = false) {   // noOwn: the own lane's are drawn with the turn (v3.5)
  if (al <= 8) return;
  const Col gold = { 255, 196, 40 };
  const Q off = Q(phase & 255) * arWave / 256, dash_ = arWave * 0.4265_q;
  for (int i = a.own - 1; i <= a.own + 2; i++) {
    if (i < 0 || i > a.n) continue;
    const int k = i - a.own;                         // 0 and 1 the own lane's
    // v3.3 (the owner, 2026-12-27 19:54: "차선정보를 기반으로 … 좌우 1차선씩은 보이게 … 끝차선이면 표시할 수 있는 차선만"): the neighbour at each side
    // where the lane data have one: its far line. At the road's edge the own lane's line is the edge, solid, and nothing beyond it
    const Q x = k == 0 || k == 1 ? (Q(k) - 0.5_q) * kArLaneW : Q(k < 0 ? -1 : 1) * (kArLaneW / 2 + kArSideW), ax = x < 0 ? -x : x;
    const bool behind = noOwn && (k == 0 || k == 1);          // v4.4: before the junction with the way (arTurnLine), behind it here
    if (behind && arGapB >= Q(100)) continue;
    if (g_arNoSide && k != 0 && k != 1) continue;   // v3.5
    const bool first = k == 0 || k == 1, edge = i == 0 || i == a.n;
    const int g = x < 0 ? -1 : 1;
    Q from = first ? 3.9_q : 8.4_q;
    if (!first) from = clearSide == 2 ? kArSideZ : g == clearSide ? 17.0_q : from;
    int lit = al;                                    // the far line inside the wheel's bend would fold over itself: it goes from 10 to 30 degrees
    if (!first && arSway * g > 160) lit = arSway * g >= 480 ? 0 : al * (480 - arSway * g) / 320;
    if (lit <= 8) continue;
    // v4.1, 상허니 (2026-12-28 21:52 "옆차선은 좀 더 흐리게 보이게 해줘"); v4.3 (22:37 "너무 투명해. 3.5에서 70% 수준으로"): 70 % of v3.5's, in its colours
    if (!first) lit = lit * 179 / 256 * arSideLit / 256;
    if (lit <= 8) continue;
    const Col col = i == 0 ? gold : WHITE;
    const Q w = first ? (edge ? 0.12_q : 0.09_q) : edge ? 0.19_q : 0.17_q;   // v3.3: a line at the side lies flatter in the picture: wider, to look the same
    const bool cut = first && g == cutSide && in0 < Q(100);
    Q till = !first && g == cutSide && in0 < end ? in0 : end;   // the way out goes over the neighbour: its line ends there
    if (!first && arGapOut < till) till = arGapOut;
    const bool cutBy = g == arCutS && !cut;          // v4.0: another road goes over it, or comes in over it
    for (int part = 0; part < 2; part++) {
      Q z0 = part ? in1 : from, z1 = cut && !part ? in0 : till;
      if (cutBy) { if (part) { z0 = arCutB > from ? arCutB : from; if (arCutB >= Q(100)) break; } else if (arCutA < till) z1 = arCutA; }
      else if (part && (!cut || in1 >= Q(100))) break;
      if (z1 <= z0) continue;
      for (int h = behind ? 1 : 0; h < 2; h++) {            // v4.4: before the junction and behind it
        const Q a0 = h && arGapB > z0 ? arGapB : z0, a1 = !h && arGapA < z1 ? arGapA : z1;
        if (h && arGapA >= Q(100)) break;
        if (a1 <= a0) continue;
        const int li = h ? lit * arGapAl / 256 : cut && !part ? lit * arNearAl / 256 : lit;
        if (li <= 6) continue;
        if (edge) { arQuad(c, x, a0, x, a1, w, col, li); continue; }
        int nq = 0;
        for (Q d = off - arWave / 2; d < a1 && nq < 14; d += arWave, nq++) {   // 7 m of line, 10 of gap
          const Q s = d < a0 ? a0 : d, e = d + dash_ > a1 ? a1 : d + dash_;
          if (e > s && !(e == a1 && a1 < till && e - s < dash_ * 0.35_q)) arQuad(c, x, s, x, e, w, col, li);   // v4.0: no crumb of one at a wall
        }
      }
    }
    (void)ax;
  }
}
inline void arLaneArrow(Canvas &c, Q x, Q z, int dir, Col col, int al) {      // dir in degrees; z its foot; 2.2 deep
  const Q w = 0.2_q, xc = arPr(x, z + 1.1_q).x;
  // v3.5 (the owner, 2026-12-26 00:39, asked what the ones at the sides mean): upright. With even a quarter of its true lean straight on read as a turn
  const auto pt = [=](Q px, Q pz) { ArPt q = arPr(x, pz); q.x = xc + kArO * (px - x) / pz; return q; };
  const auto quad = [&](Q x0, Q z0, Q x1, Q z1) { const ArPt q[4] = { pt(x0 - w, z0), pt(x0 + w, z0), pt(x1 + w, z1), pt(x1 - w, z1) }; arFill(c, q, 4, col, al); };
  const int g = dir < 0 ? -1 : 1, ad = dir < 0 ? -dir : dir;
  if (ad < 23) {
    quad(x, z, x, z + 1.4_q);
    const ArPt h[3] = { pt(x - 0.62_q, z + 1.35_q), pt(x + 0.62_q, z + 1.35_q), pt(x, z + 2.2_q) };
    arFill(c, h, 3, col, al);
  } else if (ad < 68) {
    quad(x, z, x, z + 0.8_q);
    quad(x, z + 0.75_q, x + Q(g) * 0.6_q, z + 1.6_q);
    const ArPt h[3] = { pt(x + Q(g) * 0.1_q, z + 1.75_q), pt(x + Q(g) * 1.25_q, z + 1.3_q), pt(x + Q(g) * 1.0_q, z + 2.2_q) };
    arFill(c, h, 3, col, al);
  } else {                                           // a turn; a U-turn hangs its head down
    const bool u = ad > 135;
    quad(x, z, x, z + 1.65_q);
    const Q q = Q(g) * (u ? 1.0_q : 0.75_q);
    const ArPt b[4] = { pt(x - Q(g) * w, z + 1.25_q), pt(x + q, z + 1.25_q), pt(x + q, z + 1.7_q), pt(x - Q(g) * w, z + 1.7_q) };
    arFill(c, b, 4, col, al);
    if (u) {
      quad(x + q, z + 0.8_q, x + q, z + 1.65_q);
      const ArPt h[3] = { pt(x + q - 0.6_q, z + 0.85_q), pt(x + q + 0.6_q, z + 0.85_q), pt(x + q, z + 0.1_q) };
      arFill(c, h, 3, col, al);
    } else {
      const ArPt h[3] = { pt(x + q, z + 0.8_q), pt(x + q, z + 2.2_q), pt(x + q + Q(g) * 0.9_q, z + 1.48_q) };
      arFill(c, h, 3, col, al);
    }
  }
}
// v4.3: the junction as a sign: the roads there in grey, the way in and out of it in white with its head; r its size (the middle to a road's
// end), w the way's width. A tunnel's mouth, a bridge to pass under or over
inline void jBar(Canvas &c, Q x0, Q y0, Q x1, Q y1, Q w, Col col, int al) {
  const Q dx = x1 - x0, dy = y1 - y0, len = arRoot(dx, dy);
  if (len < 0.5_q) return;
  const Q nx = Q(0) - dy * (w / 2) / len, ny = dx * (w / 2) / len;
  const ArPt p[4] = { { x0 + nx, y0 + ny }, { x1 + nx, y1 + ny }, { x1 - nx, y1 - ny }, { x0 - nx, y0 - ny } };
  arFill(c, p, 4, col, al);
}
// the directions of a junction's roads as drawn, in degrees (v4.4, the owner, 2026-12-26 18:42: "이건 오거리가 아니라 사거리잖아"): with a
// slanting road at one side the one across lies further back there, so that all five stand apart as in a star
inline int jDeg(const Junc &j, int i) {
  static const short kD[5] = { -90, -45, 0, 45, 90 };
  if (i == 4 && (j.roads & 8)) return 108;
  if (i == 0 && (j.roads & 2)) return -108;
  return (i == 1 || i == 3) && (j.roads & (i == 3 ? 16 : 1)) ? kD[i] * 11 / 10 : kD[i];
}
inline Q jSinD(int d) { return arSin(Q(d > 90 ? 180 - d : d < -90 ? -180 - d : d) * 0.0174533_q); }
inline Q jCosD(int d) { const Q v = jSinD(90 - (d < 0 ? -d : d)); return v; }
inline bool jSign(Canvas &c, const Junc &j, int way, Q x, Q y, Q r, Q w, Col col) {
  if (way < 0 || (!j.roads && !j.kind)) return false;
  const Col grey = { 172, 180, 190, 0 };
  const auto ux = [&](int i) { return jSinD(jDeg(j, i)); };
  const auto uy = [&](int i) { return Q(0) - jCosD(jDeg(j, i)); };
  const Q g = w * 0.72_q;
  const Q ex = x + ux(way) * (r - w * 1.1_q), ey = y + uy(way) * (r - w * 1.1_q);
  if (j.kind && j.beside) {
    // v4.4 (the owner, 18:42: "고가차로를 바라보며 달리다가 우리 옆차로로 고가도로 옆으로 이동하여 직진하는 모양"): the structure straight ahead, the way
    // over to its side and on beside it
    const Q sx = x - r * 0.45_q, tx = x + r * 0.55_q, y1 = y + r * 0.42_q, y2 = y - r * 0.12_q, top = y - r * 0.55_q;
    if (j.kind == J_OVER) {
      const ArPt f[4] = { { sx - g * 0.95_q, y + r * 0.2_q }, { sx - g * 0.6_q, y - r }, { sx + g * 0.6_q, y - r }, { sx + g * 0.95_q, y + r * 0.2_q } };
      arFill(c, f, 4, grey, 120);
      for (int k = -1; k <= 1; k += 2) jBar(c, sx + Q(k) * g * 1.05_q, y + r * 0.2_q, sx + Q(k) * g * 0.7_q, y - r, g * 0.4_q, grey, 255);
    } else {
      const Q by = y - r * 0.4_q;
      jBar(c, sx - r * 0.5_q, by, sx + r * 0.5_q, by, g * 1.3_q, grey, 255);
      for (int k = -1; k <= 1; k += 2) jBar(c, sx + Q(k) * r * 0.42_q, by, sx + Q(k) * r * 0.42_q, y + r * 0.12_q, g * 0.6_q, grey, 255);
    }
    jBar(c, sx, y + r, sx, y1 - w * 0.2_q, w, col, 255); jBar(c, sx, y1, tx, y2, w, col, 255); jBar(c, tx, y2 + w * 0.2_q, tx, top, w, col, 255);
    const ArPt hd[3] = { { tx, y - r * 1.15_q }, { tx + w * 1.3_q, top + 0.5_q }, { tx - w * 1.3_q, top + 0.5_q } };
    arFill(c, hd, 3, col, 255);
    return true;
  }
  if (j.kind == J_TOLL) {
    jBar(c, x - r * 0.92_q, y - r * 0.6_q, x + r * 0.92_q, y - r * 0.6_q, g * 1.3_q, Col{ 205, 212, 220, 0 }, 255);
    for (int k = -1; k <= 1; k += 2) { jBar(c, x + Q(k) * r * 0.82_q, y - r * 0.6_q, x + Q(k) * r * 0.82_q, y + r * 0.5_q, g * 0.7_q, Col{ 205, 212, 220, 0 }, 255); jBar(c, x + Q(k) * r * 0.42_q, y - r * 0.6_q, x + Q(k) * r * 0.42_q, y + r * 0.5_q, g * 0.6_q, Col{ 205, 212, 220, 0 }, 255); }
    jBar(c, x, y + r, x, y + r * 0.2_q, w * 0.9_q, col, 255);
    const ArPt hd[3] = { { x, y - r * 0.28_q }, { x + w * 1.25_q, y + r * 0.3_q }, { x - w * 1.25_q, y + r * 0.3_q } };
    arFill(c, hd, 3, col, 255);
    return true;
  }
  if (j.kind) {
    const Q sx = j.beside ? x - r * 0.35_q : x, gw = r * 0.62_q, top = y - r;
    const int al = j.beside ? 230 : 255;
    const Col sc = j.beside ? grey : Col{ 205, 212, 220, 0 };
    if (j.kind == J_TUNNEL) {                     // the mouth: an arch
      ArPt a[18];
      for (int i = 0; i < 9; i++) {
        const Q t = Q(i - 4) * 0.3927_q, cs = arCos(t), sn = arSin(t);
        a[i] = { sx + sn * gw * 1.3_q, y + r * 0.1_q - cs * r * 1.05_q };
        a[17 - i] = { sx + sn * (gw * 1.3_q - g), y + r * 0.1_q - cs * (r * 1.05_q - g) };
      }
      arFill(c, a, 18, sc, al);
      for (int k = -1; k <= 1; k += 2) jBar(c, sx + Q(k) * (gw * 1.3_q - g / 2), y + r * 0.05_q, sx + Q(k) * (gw * 1.3_q - g / 2), y + r * 0.8_q, g, sc, al);
    } else {
      const Q by = j.kind == J_UNDER ? y - r * 0.42_q : y + r * 0.1_q, bw = j.beside ? r * 0.8_q : r * 1.05_q;
      if (j.beside) jBar(c, sx, y + r, sx, top, g, grey, 215);
      if (j.kind == J_OVER && !j.beside) {        // the road crossed, broken where the way goes over it
        jBar(c, sx - bw, by, sx - w * 1.1_q, by, g * 1.5_q, sc, al); jBar(c, sx + w * 1.1_q, by, sx + bw, by, g * 1.5_q, sc, al);
        for (int k = -1; k <= 1; k += 2) jBar(c, sx + Q(k) * w * 1.05_q, by - r * 0.36_q, sx + Q(k) * w * 1.05_q, by + r * 0.36_q, w * 0.28_q, sc, al);
      } else if (j.kind == J_OVER) {              // beside it: its rails
        for (int k = -1; k <= 1; k += 2) jBar(c, sx + Q(k) * g * 1.1_q, y + r * 0.7_q, sx + Q(k) * g * 1.1_q, top, g * 0.42_q, grey, 255);
      } else {                                    // under a bridge: the way broken by its deck
        jBar(c, sx - bw, by, sx + bw, by, g * 1.7_q, sc, al);
        for (int k = -1; k <= 1; k += 2) jBar(c, sx + Q(k) * bw * 0.8_q, by, sx + Q(k) * bw * 0.8_q, by + r * 0.55_q, g * 0.8_q, sc, al);
      }
    }
    if (!j.beside && j.kind != J_OVER) {
      if (j.kind == J_UNDER) {
        const Q by = y - r * 0.42_q, h = g * 0.85_q + w * 0.3_q;
        jBar(c, x, y + r, x, by + h, w, col, 255);
        const ArPt hd[3] = { { x, y - r * 1.35_q }, { x + w * 1.35_q, by - h + 0.5_q }, { x - w * 1.35_q, by - h + 0.5_q } };
        arFill(c, hd, 3, col, 255);
        return true;
      }
      jBar(c, x, y + r, x, y + r * 0.05_q, w, col, 255);
      const ArPt hd[3] = { { x, y - r * 0.55_q }, { x + w * 1.35_q, y + r * 0.1_q }, { x - w * 1.35_q, y + r * 0.1_q } };
      arFill(c, hd, 3, col, 255);
      return true;
    }
  } else {
    for (int i = 0; i < 5; i++) if (i != way && (j.roads >> i & 1)) jBar(c, x, y, x + ux(i) * r * 1.12_q, y + uy(i) * r * 1.12_q, g, grey, 230);
  }
  jBar(c, x, y + r, x, way == 2 ? y : y - w / 2, w, col, 255);
  jBar(c, x, y, ex, ey, w, col, 255);
  const Q hx = ux(way), hy = uy(way), hw = w * 1.35_q, tx = x + hx * (r + w * 0.75_q), ty = y + hy * (r + w * 0.75_q);
  const Q bx = ex - hx * 0.5_q, by = ey - hy * 0.5_q;
  const ArPt hd[3] = { { tx, ty }, { bx - hy * hw, by + hx * hw }, { bx + hy * hw, by - hx * hw } };
  arFill(c, hd, 3, col, 255);
  return true;
}
// v4.4 (the owner, 2026-12-26 18:42: "목적지 표시 좌우 옆에 빨간색으로 조금만 삼각형을 표시해서 목적지가 왼쪽인지 오른쪽인지 구분되게"): a small red
// triangle at the side of the destination's pin, where the phone says the side (iAP2 24 left, 25 right; TMAP's 12 says none)
inline void destMark(Canvas &c, const Inputs &in, int cx, int cy, int out, int h) {
  if (!in.destSide || in.cpTurn != T_ARRIVE) return;
  const int g = in.destSide;
  const ArPt t[3] = { { cx + g * (out + h), cy }, { cx + g * out, Q(cy) - Q(h) * 0.8_q }, { cx + g * out, Q(cy) + Q(h) * 0.8_q } };
  arFill(c, t, 3, RED, 255);
}
inline int gRoot(int v) { int r = 0; for (int b = 1 << 14; b; b >>= 1) if ((r + b) * (r + b) <= v) r += b; return r; }   // up to 2^30
// v3.9 (the owner, 2026-12-27 14:16: "꺾인 화살표는 꺾인 부위가 분리되어 보이는데 연결되어 보이도록 품질을 높여줘. 그리고 메인 화살표 표시가 핵심 정보이니까
// … 허용가능한 범위 안에서 모두 최대한 크기를 키워줘", 14:22: "화살표가 커진 것은 좋은데 너무 두꺼워. 화살표는 각진게 좋아 … 구조물 모양인 이전 같은 도안이
// 좋은거 같아"): the usual directions' sign. It was put together from bars, whose ends gaped at a bend, and baked arrows of one size. Now it is
// paths with square ends and sharp mitred corners and a head, and a point's light goes by its distance to them: one shape, no seams, at any
// size. It is made as large as its room lets it (GlyphAt) and kept until the sign or the room changes, so that it costs nothing while the distance
// counts. The structures as jSign has them
struct Glyph {
  struct S { short ax, ay, bx, by, r, e0, e1, c0, c1; };     // 1/16 px in a box 64 high; r: half the width; e0, e1: how far on past its ends, for the corner; c0, c1: how round a free end's corners are
  struct T { short x[3], y[3]; };
  S s[3][24]; T t[3][3]; int n[3], m[3];             // [0] the way, [1] what else belongs to the sign, [2] the same, faint
  int lo, hi, wx, cut, pin; bool wl, under, red;     // the ends; the free corner's end for the distance (wl: its right one); under: rather below; cut: 1 the way passes under, 3 a hole; pin: no arrow, its triangle as it is
  int K_, W_, at_; bool on; int px, py;                   // the path being drawn
  void from(int k, int x, int y, int w) { K_ = k; W_ = w; on = false; px = x; py = y; }
  void to(int x, int y) {
    const int k = K_;
    if (n[k] >= 24) return;
    const int me = n[k]++;
    S &q = s[k][me];
    q = { (short)px, (short)py, (short)x, (short)y, (short)(W_ / 2), 0, 0, (short)(on || k ? 0 : W_ * 28 / 100), 0 };
    if (on) {                                        // the corner: both on by w/2 tan(half the turn), so that their outer edges meet in a point
      S &o = s[k][at_];
      const Q ax = Q(o.bx - o.ax) / 16, ay = Q(o.by - o.ay) / 16, bx = Q(x - px) / 16, by = Q(y - py) / 16;
      const Q la = Q(gRoot((o.bx - o.ax) * (o.bx - o.ax) + (o.by - o.ay) * (o.by - o.ay))) / 16, lb = Q(gRoot((x - px) * (x - px) + (y - py) * (y - py))) / 16;
      if (la > Q(0) && lb > Q(0)) {
        Q cr = (ax / la) * (by / lb) - (ay / la) * (bx / lb); const Q dt = (ax / la) * (bx / lb) + (ay / la) * (by / lb);
        const int left = cr > Q(0) ? 1 : -1;
        if (cr < Q(0)) cr = Q(0) - cr;
        // v4.0 (the owner, 2026-12-27 14:26, the two outer corners marked in a picture: "모서리 부분만 약간 부드럽게 다듬어줘"): the outer corner is
        // rounded a little (3.5 of the way's 10 wide, some 5 px at full size): both pieces end where a round of that size touches their outer
        // edges, and the round fills the corner. The inner corner stays sharp, an arc's small steps as they are
        const int rd = cr > 0.42_q && n[k] < 24 ? W_ * 35 / 100 : 0;
        const Q d1 = Q(1) + dt, hw = Q(W_) / 2 - Q(rd); const Q e = (d1 < 0.3_q ? hw : hw * cr / d1) + Q(rd ? 0 : 8);   // an arc's steps lap over a little: no seam
        o.e1 = q.e0 = (short)(e.v / 4096);
        if (rd) {
          const int cx = px + ((ax / la) * e + (ay / la) * hw * left).v / 4096, cy = py + ((ay / la) * e - (ax / la) * hw * left).v / 4096;
          s[k][n[k]++] = { (short)cx, (short)cy, (short)cx, (short)cy, (short)rd, 0, 0, 0, 0 };
        }
      }
    }
    at_ = me; on = true; px = x; py = y;
  }
  void soft() { S &q = s[K_][at_]; q.c1 = (short)(W_ * 28 / 100); }       // the path's last end too
  void bar(int k, int ax, int ay, int bx, int by, int w) { from(k, ax, ay, w); to(bx, by); }
  void arc(int k, int cx, int cy, int rr, int d0, int d1, int w, bool go = false, int step = 24) {       // degrees by the compass; go: the path goes on along it
    const int q = d1 > d0 ? 1 : -1, nn = (d1 - d0) * q / step + 1;
    for (int i = 0; i <= nn; i++) {
      int d = d0 + (d1 - d0) * i / nn; while (d > 180) d -= 360; while (d < -180) d += 360;
      const int x = cx + (jSinD(d) * rr).v / 4096, y = cy - (jCosD(d) * rr).v / 4096;
      if (i || go) { if (x != px || y != py) to(x, y); } else from(k, x, y, w);
    }
  }
  void tri(int k, int x0, int y0, int x1, int y1, int x2, int y2) { if (m[k] < 3) t[k][m[k]++] = { { (short)x0, (short)x1, (short)x2 }, { (short)y0, (short)y1, (short)y2 } }; }
  void tip(int x, int y, int hl = 23 * 16, int hw = 16 * 16) {      // the path's last piece, with the head at its end
    const Q dx0 = Q(x - px) / 16, dy0 = Q(y - py) / 16, l = Q(gRoot((x - px) * (x - px) + (y - py) * (y - py))) / 16;
    if (l < Q(1)) return;
    const Q dx = dx0 / l, dy = dy0 / l;
    const int k = K_, bx = x - (dx * hl).v / 4096, by = y - (dy * hl).v / 4096, ox = (dy * hw).v / 4096, oy = (dx * hw).v / 4096;
    to(bx + (dx * 24).v / 4096, by + (dy * 24).v / 4096);
    tri(k, x, y, bx - ox, by + oy, bx + ox, by - oy);
  }
  // v4.6: the path's corner at (x, y) as a short round bend towards (nx, ny), beginning and ending `rr` before and after it
  void bend(int x, int y, int nx, int ny, int rr) {
    const int la = gRoot((x - px) * (x - px) + (y - py) * (y - py)), lb = gRoot((nx - x) * (nx - x) + (ny - y) * (ny - y));
    if (!la || !lb) return;
    const int ax = x - (x - px) * rr / la, ay = y - (y - py) * rr / la, bx = x + (nx - x) * rr / lb, by = y + (ny - y) * rr / lb;
    to(ax, ay);
    for (int i = 1; i <= 5; i++) { const int t = i, u = 5 - i; to((ax * u * u + x * 2 * u * t + bx * t * t) / 25, (ay * u * u + y * 2 * u * t + by * t * t) / 25); }
  }
  void box(int l, int h, int w, bool left = false) { lo = l; hi = h; wx = w; wl = left; }
  void mirror(int w) {                               // left for right, in a box w wide
    for (int k = 0; k < 3; k++) {
      for (int i = 0; i < n[k]; i++) { s[k][i].ax = (short)(w - s[k][i].ax); s[k][i].bx = (short)(w - s[k][i].bx); }
      for (int i = 0; i < m[k]; i++) for (int q = 0; q < 3; q++) t[k][i].x[q] = (short)(w - t[k][i].x[q]);
    }
    const int l = lo; lo = w - hi; hi = w - l; wx = w - wx; wl = !wl;
  }
};
inline void glyphOf(Glyph &g, const Junc &j, int turn, bool wide) {   // wide: low but wide room (the lanes shown): longer to a side
  memset(&g, 0, sizeof g);
  const int U = 16, W = 10 * U, B = 63 * U;            // the way's width; where a stem ends
  // v5.6, 상허니 (2026-12-29 18:25 "도로달리다가 내려간거처럼"): off the bridge at its side: the road goes straight on, the way leaves it
  if (j.down && (turn == T_SLIGHT_R || turn == T_KEEP_R || turn == T_FORK_R)) turn = T_EXIT_R;
  if (j.down && (turn == T_SLIGHT_L || turn == T_KEEP_L || turn == T_FORK_L)) turn = T_EXIT_L;
  const int way = jWay(turn);
  if (j.kind && j.beside) {                          // the structure straight ahead, the way over to its side and on beside it
    if (j.kind == J_OVER) {
      g.tri(2, 8 * U, 2 * U, 19 * U, 2 * U, 22 * U, 34 * U); g.tri(2, 8 * U, 2 * U, 22 * U, 34 * U, 5 * U, 34 * U);
      g.bar(2, 8 * U, 2 * U, 22 * U, 34 * U, 2 * U);                // over the seam of the two halves
      g.bar(1, 5 * U, 34 * U, 8 * U, 2 * U, 3 * U); g.bar(1, 22 * U, 34 * U, 19 * U, 2 * U, 3 * U);
    } else {
      // v3.1 (the owner, 18:36: "지하차도 옆길도 케이스가 있어야 하겠어"): the main road goes down between its walls, in under the deck
      g.tri(2, 9 * U, 13 * U, 18 * U, 13 * U, 22 * U, 34 * U); g.tri(2, 9 * U, 13 * U, 22 * U, 34 * U, 5 * U, 34 * U); g.bar(2, 9 * U, 13 * U, 22 * U, 34 * U, 2 * U);
      g.bar(1, 5 * U, 34 * U, 8 * U, 14 * U, 3 * U); g.bar(1, 22 * U, 34 * U, 19 * U, 14 * U, 3 * U); g.bar(1, 0, 9 * U, 27 * U, 9 * U, 9 * U);
    }
    g.from(0, 13 * U, B, W); g.bend(13 * U, 45 * U, 46 * U, 28 * U, 9 * U); g.bend(46 * U, 28 * U, 46 * U, 1 * U, 9 * U); g.tip(46 * U, 1 * U, 17 * U, 12 * U);   // v3.1 (18:36: "화살표 머리가 너무 커"): 21 x 32 until then
    g.box(0, 58 * U, 23 * U);
    if (way == 1) g.mirror(62 * U);                  // the way beside it at the left
    return;
  }
  if (j.kind == J_UNDER) {                           // under a bridge: the way broken by its deck
    g.bar(1, 3 * U, 30 * U, 61 * U, 30 * U, 10 * U); g.bar(1, 10 * U, 30 * U, 10 * U, 43 * U, 6 * U); g.bar(1, 54 * U, 30 * U, 54 * U, 43 * U, 6 * U);
    g.from(0, 32 * U, B, W); g.tip(32 * U, 1 * U, 16 * U, 12 * U); g.cut = 1; g.box(3 * U, 61 * U, 42 * U);
    return;
  }
  if (j.kind == J_TOLL) {                            // v4.5: the roof over three gates, the way through the middle one
    g.bar(1, 2 * U, 17 * U, 62 * U, 17 * U, 9 * U);
    for (int i = 0; i < 4; i++) g.bar(1, (i == 0 ? 5 : i == 1 ? 21 : i == 2 ? 43 : 59) * U, 17 * U, (i == 0 ? 5 : i == 1 ? 21 : i == 2 ? 43 : 59) * U, 42 * U, 5 * U);
    g.from(0, 32 * U, B, W); g.tip(32 * U, 28 * U, 16 * U, 12 * U); g.box(2 * U, 62 * U, 46 * U);
    return;
  }
  if (j.kind == J_OVER) {                            // over a road: that one broken, the way between its rails
    g.from(0, 32 * U, B, W); g.tip(32 * U, 1 * U, 19 * U, 14 * U);
    g.bar(1, 3 * U, 35 * U, 21 * U, 35 * U, 10 * U); g.bar(1, 43 * U, 35 * U, 61 * U, 35 * U, 10 * U);
    g.bar(1, 21 * U, 26 * U, 21 * U, 44 * U, 3 * U); g.bar(1, 43 * U, 26 * U, 43 * U, 44 * U, 3 * U); g.box(3 * U, 61 * U, 42 * U);
    return;
  }
  if (j.kind == J_TUNNEL) {                          // the way into the mouth
    // v3.1 (the owner, 2026-12-27 18:38: "터널도 잘 구분이 안되는거 같아. 터널 입구가 너무 큰거 같아"): the arch stood round the whole way as a gate. Now a
    // small mouth in the hillside's wall, lit faintly inside, at the way's far end: the way comes from in front and goes in
    g.from(2, 32 * U, 20 * U, 32 * U); g.to(32 * U, 20 * U); g.bar(2, 32 * U, 20 * U, 32 * U, 38 * U, 32 * U);
    g.from(1, 7 * U, 38 * U, 5 * U); g.to(15 * U, 38 * U); g.to(15 * U, 20 * U); g.arc(1, 32 * U, 20 * U, 17 * U, -90, 90, 5 * U, true, 15); g.to(49 * U, 38 * U); g.to(57 * U, 38 * U);
    g.from(0, 32 * U, B, W); g.tip(32 * U, 10 * U, 16 * U, 11 * U); g.box(5 * U, 59 * U, 42 * U);
    return;
  }
  if (way >= 0 && j.roads) {                         // a junction: the way large, the other roads thin behind it, from its middle
    const bool side = way == 0 || way == 4;
    const int cy = (side ? 23 : 37) * U, d = way == 0 ? -90 : way == 4 ? 90 : jDeg(j, way), tip = (side ? wide ? 50 : 45 : 52) * U;
    const int tx = way == 2 ? 0 : (jSinD(d) * tip).v / 4096, ty = way == 2 ? 1 * U : cy - (jCosD(d) * tip).v / 4096;
    int lo = -6 * U, hi = 6 * U;
    for (int i = 0; i < 5; i++) {
      if (i == way || !(j.roads >> i & 1)) continue;
      const int a = jDeg(j, i), len = i == 2 ? cy - 2 * U : (a > 90 || a < -90 ? 18 : 29) * U, x = (jSinD(a) * len).v / 4096;
      g.bar(1, 0, cy, x, cy - (jCosD(a) * len).v / 4096, 7 * U); g.soft();
      if (x < lo) lo = x;
      if (x > hi) hi = x;
    }
    g.from(0, 0, B, W); if (way == 1 || way == 3) g.bend(0, cy, tx, ty, 10 * U); else if (way != 2) g.to(0, cy);
    g.tip(tx, ty);
    const int hw = way == 2 ? 16 * U : way == 1 || way == 3 ? 2 * U : 0;
    if (tx - hw < lo) lo = tx - hw;
    if (tx + hw > hi) hi = tx + hw;
    g.box(lo, hi, (way < 2 ? -10 : 10) * U, way < 2);
    return;
  }
  bool left = false;
  switch (turn) {
    case T_LEFT: left = true; turn = T_RIGHT; break;       case T_SLIGHT_L: left = true; turn = T_SLIGHT_R; break;
    case T_SHARP_L: left = true; turn = T_SHARP_R; break;  case T_FORK_L: left = true; turn = T_FORK_R; break;
    case T_EXIT_L: left = true; turn = T_EXIT_R; break;    case T_KEEP_L: left = true; turn = T_KEEP_R; break;
    default: break;
  }
  switch (turn) {
    case T_RIGHT: g.from(0, 7 * U, B, W); g.to(7 * U, 18 * U); g.tip(57 * U, 18 * U); g.box(2 * U, 57 * U, 19 * U);   // v3.1 (18:36: "너무 과하게 길어"): 80 until then
      break;
    case T_SLIGHT_R: g.from(0, 8 * U, B, W); g.bend(8 * U, 40 * U, 52 * U, 2 * U, 11 * U); g.tip(52 * U, 2 * U); g.box(3 * U, 55 * U, 20 * U); break;
    case T_SHARP_R: g.from(0, 8 * U, B, W); g.to(8 * U, 7 * U); g.to(27 * U, 7 * U); g.tip(60 * U, 40 * U); g.box(3 * U, 62 * U, 20 * U); break;
    // v4.0 (the owner, 2026-12-27 14:27: "유턴 기존처럼 각지지 않게"): round over the top again
    case T_UTURN: g.from(0, 56 * U, B, W); g.arc(0, 38 * U, 23 * U, 18 * U, 90, -90, W, true, 13); g.tip(20 * U, 43 * U, 19 * U); g.box(4 * U, 61 * U, 47 * U, true); break;
    case T_FORK_R:
      g.from(1, 27 * U, 52 * U, W); g.to(27 * U, 42 * U); g.to(6 * U, 21 * U); g.soft();
      g.from(0, 27 * U, B, W); g.bend(27 * U, 42 * U, 68 * U, 2 * U, 11 * U); g.tip(68 * U, 2 * U); g.red = true; g.box(3 * U, 70 * U, 39 * U); break;
    case T_EXIT_R:
      g.bar(1, 8 * U, 40 * U, 8 * U, 2 * U, W); g.soft();
      g.from(0, 8 * U, B, W); g.bend(8 * U, 31 * U, 63 * U, 7 * U, 11 * U); g.tip(63 * U, 7 * U, 22 * U, 15 * U); g.red = true; g.box(3 * U, 64 * U, 20 * U); break;
    case T_KEEP_R: g.from(0, 8 * U, B, W); g.bend(8 * U, 47 * U, 32 * U, 32 * U, 9 * U); g.bend(32 * U, 32 * U, 32 * U, 1 * U, 9 * U); g.tip(32 * U, 1 * U, 19 * U, 14 * U); g.box(3 * U, 47 * U, 22 * U); break;
    case T_ROUND_R: case T_ROUND_L: case T_ROUND_S: {  // the ring faint, the way round it, against the clock
      const bool up = turn == T_ROUND_S;
      g.red = true;                                    // v4.0 (the owner, 2026-12-27 14:29: "회전교차로로 OUT 색이랑 동일하게"): the way red, the rest of the ring white
      const int cx = (turn == T_ROUND_L ? 60 : 20) * U, cy = (up ? 39 : 20) * U, rr = (up ? 11 : 13) * U, w = 8 * U;
      g.s[1][g.n[1]++] = { (short)cx, (short)cy, (short)cx, (short)cy, (short)(7 * U / 2), 0, 0, 0, (short)rr };   // v4.6: a true ring (it had corners)
      g.from(0, cx, B, w); g.arc(0, cx, cy, rr, 180, turn == T_ROUND_R ? 90 : up ? 0 : -90, w, true, 13);
      const int q = turn == T_ROUND_L ? -1 : 1;
      g.on = false;                                    // out of the ring at a right angle: no corner to point
      if (up) { g.py += 4 * U; g.tip(cx, 1 * U, 19 * U, 14 * U); g.box(4 * U, 36 * U, 31 * U); }
      else { g.px -= q * 4 * U; g.tip(cx + q * 48 * U, cy, 20 * U, 15 * U); if (q > 0) g.box(3 * U, 68 * U, 31 * U); else g.box(12 * U, 77 * U, 49 * U, true); }
      break;
    }
    case T_ARRIVE:                                     // the pin
      g.from(0, 22 * U, 20 * U, 38 * U); g.to(22 * U, 20 * U); g.tri(0, 22 * U, 63 * U, 37 * U, 31 * U, 7 * U, 31 * U);
      g.from(1, 22 * U, 20 * U, 14 * U); g.to(22 * U, 20 * U); g.cut = 3; g.pin = 1; g.box(3 * U, 41 * U, 36 * U); break;
    default: g.from(0, 20 * U, B, W); g.tip(20 * U, 1 * U); g.box(4 * U, 36 * U, 30 * U); break;
  }
  if (left) g.mirror(80 * U);
}
const int kGW = 150, kGH = 104;
alignas(8) static u8 gBuf[3][kGW * kGH];               // 64 - the distance to the edge, 1/16 px (0: 4 px and more outside, 72: inside)
inline void glyphRaster(const Glyph &g, int k, int sc, int ext, int ox, int oy) {   // sc: 1/1024; ext: how much longer the stem is, 1/16 px
  struct P { int ax, ay, ux, uy, len, r, e0, e1, c0, c1; };
  static P q[24]; static P e[3][3];
  const auto X = [&](int x) { return ox + x * sc / 1024; };
  const auto Y = [&](int y) { return oy + y * sc / 1024 + (y >= 56 * 16 ? ext : 0); };
  const auto seg = [](P &p, int ax, int ay, int bx, int by, int r) {
    const int dx = bx - ax, dy = by - ay, l = gRoot(dx * dx + dy * dy);
    p.e0 = p.e1 = p.c0 = p.c1 = 0; p.ax = ax; p.ay = ay; p.len = l; p.r = r; p.ux = l ? dx * 1024 / l : 0; p.uy = l ? dy * 1024 / l : 0;
  };
  const int n = g.n[k], m = g.m[k];
  for (int i = 0; i < n; i++) { const Glyph::S &a = g.s[k][i]; seg(q[i], X(a.ax), Y(a.ay), X(a.bx), Y(a.by), a.r * sc / 1024); q[i].e0 = a.e0 * sc / 1024; q[i].e1 = a.e1 * sc / 1024; q[i].c0 = a.c0 * sc / 1024; q[i].c1 = a.c1 * sc / 1024; }
  // a head's corners are round too: the triangle a little smaller, and that much round it
  const int hr = k == 0 && !g.pin ? 28 * sc / 1024 : 5, sm = hr / 2;       // smaller by half of it only: the head looks as large as before
  for (int i = 0; i < m; i++) {
    const Glyph::T &t = g.t[k][i];
    int vx[3], vy[3], sd[3], sum = 0, area = 0;
    for (int j = 0; j < 3; j++) { vx[j] = X(t.x[j]); vy[j] = Y(t.y[j]); }
    for (int j = 0; j < 3; j++) { const int a = (j + 1) % 3, b = (j + 2) % 3, dx = vx[b] - vx[a], dy = vy[b] - vy[a]; sd[j] = gRoot(dx * dx + dy * dy); sum += sd[j]; }
    area = (vx[1] - vx[0]) * (vy[2] - vy[0]) - (vx[2] - vx[0]) * (vy[1] - vy[0]); if (area < 0) area = -area;
    const int in = sum ? area / sum : 0;                                      // the round that fits into it
    if (k == 0 && !g.pin && in > hr) {
      int cx = 0, cy = 0;
      for (int j = 0; j < 3; j++) { cx += sd[j] * vx[j]; cy += sd[j] * vy[j]; }
      cx /= sum; cy /= sum;
      for (int j = 0; j < 3; j++) { vx[j] = cx + (vx[j] - cx) * (in - sm) / in; vy[j] = cy + (vy[j] - cy) * (in - sm) / in; }
    }
    for (int j = 0; j < 3; j++) { const int b = (j + 1) % 3; seg(e[i][j], vx[j], vy[j], vx[b], vy[b], 0); }
  }
  const auto far = [](const P &p, int x, int y, int most) {   // the distance to a line, `most` where it is more for sure
    const int dx = x - p.ax, dy = y - p.ay, al = (dx * p.ux + dy * p.uy) / 1024;
    int cr = (dx * p.uy - dy * p.ux) / 1024; if (cr < 0) cr = -cr;
    if (cr >= most) return most;
    const int o = al < 0 ? -al : al > p.len ? al - p.len : 0;
    return !o ? cr : o >= most ? most : gRoot(o * o + cr * cr);
  };
  for (int y = 0; y < kGH; y++)
    for (int x = 0; x < kGW; x++) {
      const int px = x * 16 + 8, py = y * 16 + 8;
      int d = 64;
      for (int i = 0; i < n && d > -8; i++) {
        const P &p = q[i];
        int v;
        if (!p.len) {                                                     // a round; v4.6: with c1 a ring of that radius
          v = gRoot((px - p.ax) * (px - p.ax) + (py - p.ay) * (py - p.ay)) - p.c1; if (p.c1 && v < 0) v = -v; v -= p.r;
        }
        else {                                                            // a bar with square ends
          const int dx = px - p.ax, dy = py - p.ay, al = (dx * p.ux + dy * p.uy) / 1024;
          int cr = (dx * p.uy - dy * p.ux) / 1024; if (cr < 0) cr = -cr;
          const int b = al * 2 < p.len ? -al - p.e0 : al - p.len - p.e1;
          v = cr - p.r;
          const int cc = al * 2 < p.len ? p.c0 : p.c1, qx = v + cc, qy = b + cc;
          if (cc && qx > 0 && qy > 0) v = gRoot(qx * qx + qy * qy) - cc;
          else if (b > v) v = b;
        }
        if (v < d) d = v;
      }
      for (int i = 0; i < m && d > -8; i++) {
        int in = 0, out = 4096;
        for (int j = 0; j < 3; j++) {
          const P &p = e[i][j];
          const int cr = ((px - p.ax) * p.uy - (py - p.ay) * p.ux) / 1024;
          in += cr > 0 ? 1 : cr < 0 ? -1 : 0;
          const int v = far(p, px, py, 200); if (v < out) out = v;
        }
        const int v = (in == 3 || in == -3 ? -out : out) - hr;
        if (v < d) d = v;
      }
      gBuf[k][y * kGW + x] = (u8)(d < -8 ? 72 : 64 - d);
    }
}
inline GlyphAt mainGlyph(Canvas &c, const Inputs &in, int turn, int L, int R, int top, int H, int room) {
  alignas(8) static Glyph g;
  alignas(8) static int key[9];
  alignas(8) static int sc, gx, wx, x0, x1;
  alignas(8) static bool under;
  const Junc j = junctionOf(in);
  const int now[9] = { 1, turn, j.roads, j.kind * 4 + j.down * 2 + j.beside, L, R, H, room, in.destSide };
  bool same = true;
  for (int i = 0; i < 9; i++) if (key[i] != now[i]) { same = false; key[i] = now[i]; }
  if (!same) {
    glyphOf(g, j, turn, H < 70 && R - L > 130);
    const bool pin = turn == T_ARRIVE && !j.kind && !j.roads, words2 = turn == T_EXIT_R || turn == T_EXIT_L;
    if (pin && in.destSide) { if (in.destSide > 0) g.hi += 13 * 16; else g.lo -= 13 * 16; }
    const int wide = (R - L) * 16;
    const auto l = [&](int s) { const int a = g.lo * s / 1024, b = g.wl ? g.wx * s / 1024 - room * 16 : a; return a < b ? a : b; };
    const auto h = [&](int s) { const int a = g.hi * s / 1024, b = g.wl ? a : g.wx * s / 1024 + room * 16; return a > b ? a : b; };
    // the distance in the free corner, or a row of its own under the sign: whichever leaves the sign larger
    int s1 = H * 16, s2 = (H - 20) * 16; if (s1 > 1440) s1 = 1440; if (s2 > 1440) s2 = 1440;
    while (s1 > 300 && h(s1) - l(s1) > wide) s1 -= 8;
    while (s2 > 300 && (g.hi - g.lo) * s2 / 1024 > wide) s2 -= 8;
    under = !words2 && (s2 > s1 + s1 / 14);
    sc = under ? s2 : s1;
    const int a = under ? g.lo * sc / 1024 : l(sc), b = under ? g.hi * sc / 1024 : h(sc);
    const int left = L * 16 + (wide - (b - a)) / 2 - a;                       // where the sign's own 0 is, 1/16 px
    x0 = (left + g.lo * sc / 1024) / 16; x1 = (left + g.hi * sc / 1024 + 15) / 16;
    wx = under ? (left + (g.lo + g.hi) / 2 * sc / 1024) / 16 : (left + g.wx * sc / 1024) / 16;
    gx = x0 - 5;
    // height to spare: the stem longer, up to a third; the rest above and below
    int rest = ((under ? H - 20 : H) - sc / 16) * 16, ext = pin ? 0 : rest > 20 * 16 ? 20 * 16 : rest;
    if (ext < 0) ext = 0;
    rest = (rest - ext) / 2; if (rest < 0) rest = 0;
    for (int k = 0; k < 3; k++) glyphRaster(g, k, sc, ext, left - gx * 16, 5 * 16 + rest);
  }
  // v3.5, 상허니 (2026-12-28 12:54: "흰색으로 하고 출구 안내 화살표만 주황색으로"): the way white, the way out orange (red until v3.4);
  // the roundabout's goes with it (v4.0: "회전교차로로 OUT 색이랑 동일하게")
  const int ok = g_overK; const auto mix = [ok](int a, int b) { return (u8)(a + (b - a) * ok / 256); };
  const Col way = ok >= 0 ? Col{ mix(WHITE.r, RED.r), mix(WHITE.g, RED.g), mix(WHITE.b, RED.b), 0 } : g.red ? ORANGE : WHITE, other = g.red ? WHITE : j.kind && !j.beside ? Col{ 205, 212, 220, 0 } : Col{ 178, 186, 197, 0 };
  for (int y = 0; y < kGH; y++)
    for (int x = 0; x < kGW; x++) {
      const int a = gBuf[0][y * kGW + x], b = gBuf[1][y * kGW + x], f = gBuf[2][y * kGW + x];
      if (!a && !b && !f) continue;
      const auto cov = [](int v) { return v <= 56 ? 0 : v >= 72 ? 255 : (v - 56) * 255 / 16; };
      const auto near = [](int v) { return v <= 24 ? 0 : v >= 40 ? 255 : (v - 24) * 255 / 16; };   // 2 px round it
      int m = cov(a), n = cov(b);
      // v4.6, 상허니 (2026-12-28 23:33 "일반모드도 품질을 높여 보자"): a dark line all round the way: it lies on the other roads, not in one lump with them
      if (!g.cut) { const int v = near(a); n = n * (255 - v) / 255; }
      if (g.cut == 1) m = m * (255 - near(b)) / 255;
      if (g.cut == 3) { m = m * (255 - n) / 255; n = 0; }
      const int px = gx + x, py = top - 5 + y;
      const int glow = a > 64 ? 0 : a * 46 / 64;
      if (glow && m < 255 && !(g.cut && b > 24)) c.put(px, py, way, (u32)glow * 255);
      if (f > 56 && (g.cut || a <= 40)) c.put(px, py, other, (u32)cov(f) * 105);
      if (n) c.put(px, py, other, (u32)n * 240);
      if (m) c.put(px, py, way, (u32)m * 255);
    }
  const GlyphAt r_ = { x0, x1, wx, g.wl, under };
  return r_;
}
inline bool jSignPx(Canvas &c, const Junc &j, int way, int x, int y, int r, int w, Col col) { return jSign(c, j, way, x, y, r, w, col); }
// the junction on the road ahead: its other roads in grey, lying on the ground from the main road's edge out (v4.4, the owner, 18:42: "멀리
// 있을때는 차선연결이 부자연 스러워": they were cut out of ArTurn's curves and hung beside the road like wings), each in its own direction by the
// same eye as the road; the way's own in its colour, from the light's edge on, until it opens (own 0..256)
// v4.1, 상허니 (2026-12-28 21:51 "교차로도 이쁘게 다듬어봐"): the junction is one paved place: all its roads (but the one to be taken, that is the way itself)
// and the middle in one shape, its corners round as kerbs are, one firm line round them, the far ends going out softly, a dashed line
// along the middle of the roads at the sides and the stop line before it. Until v4.0 each road was a cut plate of its own. xl, xr: the own road's edges
inline void jLine(Canvas &c, const ArPt *p, int n, Q w, Col col, int al) {   // a line through n points (12 at the most) as one shape
  ArPt q[24];
  if (n < 2 || n > 12 || al < 6) return;
  for (int i = 0; i < n; i++) {
    const ArPt &a = p[i ? i - 1 : 0], &b = p[i + 1 < n ? i + 1 : n - 1];
    const Q dx = b.x - a.x, dy = b.y - a.y; Q len = arRoot(dx, dy); if (len < 0.1_q) len = 0.1_q;
    const Q nx = Q(0) - dy * (w / 2) / len, ny = dx * (w / 2) / len;
    q[i] = { p[i].x + nx, p[i].y + ny }; q[2 * n - 1 - i] = { p[i].x - nx, p[i].y - ny };
  }
  arFill(c, q, 2 * n, col, al);
}
// swing (v4.7): how far the car has turned, radians, + to the right: the crossing it turns on goes past the other way, instead of only fading
inline void arRoads(Canvas &c, const Junc &j, int way, Q z, int al, Q xl, Q xr, bool words, Q swing = Q(0)) {
  const Col grey = { 166, 175, 187, 0 }, kerb = { 214, 221, 230, 0 }, gold = { 255, 196, 40, 0 };
  const Q wide = z * 0.2_q > 1.34_q ? z * 0.2_q : 1.34_q;                   // a road across the view would be a hair far off
  // the arms round the middle from the own road on, clockwise: their direction on the ground, both edges (a the one before, b the one after)
  struct Arm { int bit; ArPt d, a, b; Q to; };
  Arm m[6]; int n = 0;
  m[n++] = { -1, { 0, Q(-1) }, { xr, z }, { xl, z }, z * 0.6_q < wide * 2 ? wide * 2 : z * 0.6_q };   // up to where it has gone out
  for (int i = 0; i < 5; i++) {
    if (!(j.roads >> i & 1) || (i == way && i != 2)) continue;
    Arm &r = m[n++];
    r.bit = i;
    if (i == 2) { r.d = { 0, 1 }; r.a = { xl, z }; r.b = { xr, z }; r.to = kArEnd - z; if (r.to < Q(2)) n--; continue; }
    const int deg = jDeg(j, i);
    const Q sn = jSinD(deg), cs = jCosD(deg), sg = sn < Q(0) ? -1 : 1, as = sn * sg, hw = 1.34_q + (wide - 1.34_q) * as;
    r.d = { sn, cs };
    const ArPt o = { hw * cs, hw * as };                    // across it: + the near edge
    const ArPt nearE = { sg * o.x, z - o.y }, farE = { Q(0) - sg * o.x, z + o.y };
    r.a = sg < Q(0) ? nearE : farE; r.b = sg < Q(0) ? farE : nearE;
    Q to = 3;
    for (int k = 0; k < 40; k++) {                // as far as the picture's edge, or clear of the words at both sides (as before)
      const Q L = to * 1.12_q + 0.2_q, dz = z + L * cs;
      const ArPt e = arPr(sn * L, dz < 4.2_q ? 4.2_q : dz);
      const Q q = e.x - kArX, rest = e.y <= Q(60) ? 0.0_q : e.y >= Q(76) ? 1.0_q : (e.y - 60) / 16;
      if (dz > 100) break;
      if (q < Q(-44) - rest * 110 || q > Q(66) + rest * 90) { to = L; break; }
      to = L;
    }
    r.to = to;
  }
  if (n < 2 || (n == 2 && m[1].bit == 2 && way == 2)) return;   // v4.4, 상허니 (22:52 "직진 우회전 도로인데 직진 차선이 사라졌어"): turning off, the road ahead is there also when it is the only other one
  const Q sc = arCos(swing), ss = arSin(swing);
  const auto pr = [&](const ArPt &g0) { const ArPt g = swing == Q(0) ? g0 : ArPt{ g0.x * sc - g0.y * ss, g0.x * ss + g0.y * sc }; return arPr(g.x, g.y < 3.6_q ? 3.6_q : g.y); };
  const auto on = [](const ArPt &p, const ArPt &d, Q t) -> ArPt { return { p.x + d.x * t, p.y + d.y * t }; };
  // the outline: from each arm's end in along its edge, round the corner, out along the next one's
  ArPt all[72], cor[6][11]; int na = 0, nc[6];
  for (int i = 0; i < n; i++) {
    const int k = (i + 1) % n;
    const Arm &A = m[i], &B = m[k];
    const Q det = A.d.x * B.d.y - A.d.y * B.d.x;                             // about 0: one line
    const ArPt P = A.b, R = B.a;
    int &v = nc[i]; v = 0;
    cor[i][v++] = on(P, A.d, A.to);
    if (det <= Q(-0.12_q) || det >= 0.12_q) {
      const Q ex = R.x - P.x, ey = R.y - P.y, t = (ex * B.d.y - ey * B.d.x) / det, u = (ex * A.d.y - ey * A.d.x) / det;
      const ArPt K = on(P, A.d, t);
      const auto rad = [&](const Arm &w, Q from) { const Q ax = w.d.x < Q(0) ? Q(0) - w.d.x : w.d.x, q = (wide * 0.9_q) * (Q(1) - ax) + 2.6_q * ax, most = (w.to - from) * 0.8_q; return q < most ? q : most > Q(0) ? most : 0.0_q; };
      const ArPt a = on(P, A.d, t + rad(A, t)), e = on(R, B.d, u + rad(B, u));
      for (int q = 0; q <= 8; q++) {
        const Q f = Q(q) / 8, g = Q(1) - f, x = g * g, y = f * g * 2, w = f * f;
        cor[i][v++] = { a.x * x + K.x * y + e.x * w, a.y * x + K.y * y + e.y * w };
      }
    }
    cor[i][v++] = on(R, B.d, B.to);
    for (int q = 0; q < v; q++) { cor[i][q] = pr(cor[i][q]); if (na < 72) all[na++] = cor[i][q]; }
  }
  // the ends: each side as far as its shorter road there
  const int yFar = (int)(kArY + kArF / (z + wide)), yNear = (int)(kArY + kArF / (z - wide > Q(3.6_q) ? z - wide : 3.6_q));
  ArSoft soft = { -400, -399, 700, 701, 0, 1, 700, 701 };
  for (int i = 1; i < n; i++) {
    if (m[i].bit == 2) continue;
    const ArPt e = pr(on({ 0, z }, m[i].d, m[i].to));                          // its reach and how long it takes to go out both grow with the row: nothing springs
    const Q rest = e.y <= Q(60) ? 0.0_q : e.y >= Q(76) ? 1.0_q : (e.y - 60) / 16;
    const bool l = m[i].d.x < Q(0);
    int far = (int)((l ? 44.0_q : 66.0_q) + rest * 110);
    const int end = l ? 138 - (int)e.x : (int)e.x - 138;
    if (far > end) far = end; if (far < 4) far = 4;
    int out = 1 + (int)(Q(far) * 0.55_q * (Q(1) - rest));
    if (l && words && far > 92) { far = 92; if (out < 30) out = 30; }          // v4.2: not behind "다음" and its arrow
    if (l && 138 - far > soft.l0) { soft.l0 = 138 - far; soft.l1 = soft.l0 + out; }
    if (!l && 138 + far < soft.r1) { soft.r1 = 138 + far; soft.r0 = soft.r1 - out; }
  }
  soft.t0 = 46; soft.t1 = 46 + (yFar - 46) * 3 / 5; if (soft.t1 <= soft.t0) soft.t1 = soft.t0 + 1;
  bool ahead = false; for (int i = 1; i < n; i++) ahead = ahead || m[i].bit == 2;
  if (!ahead) { soft.t0 = 0; soft.t1 = 1; }
  soft.b0 = yNear; soft.b1 = yNear + 4 + (yNear - 46) * 2 / 3;
  arSoft = &soft;
  const int line = al * (z > Q(26) ? 150 : 205) / 256;
  arFill(c, all, na, grey, al * 88 / 256);
  for (int i = 1; i < n; i++) {                                              // the side roads' middle lines
    const Arm &r = m[i];
    if (r.bit == 2 || z >= Q(26)) continue;
    const int shine = z <= Q(16) ? 256 : (int)((Q(26) - z) * 25.6_q);
    const ArPt o = { (r.a.x + r.b.x) / 2, (r.a.y + r.b.y) / 2 };
    const Q in = r.d.x < Q(0) ? Q(0) - xl : xr;
    Q t = in + 3;
    for (int k = 0; k < 6 && t < r.to; k++) {
      const Q e = t + 1.5_q + t * 0.12_q;
      const ArPt q[2] = { pr(on(o, r.d, t)), pr(on(o, r.d, e > r.to ? r.to : e)) };
      jLine(c, q, 2, 1.2_q + 4 / z, gold, al * 170 / 256 * shine / 256);
      t = e + 1.0_q + t * 0.1_q;
    }
  }
  for (int i = 0; i < n; i++) {                                              // the kerbs; where the way goes over them only the road's ahead, from behind the way on
    const int k = (i + 1) % n, l = m[i].bit < 0 ? -1 : m[i].bit, q = m[k].bit < 0 ? 5 : m[k].bit;
    if (way != 2 && way > l && way < q) {
      const bool from = l == 2;
      if (!from && q != 2) continue;
      const Arm &r = from ? m[i] : m[k];
      const ArPt &g = from ? r.b : r.a;
      const Q t0 = wide * (way == 1 || way == 3 ? 4.6_q : 2.4_q);   // v4.4: a slanting way lies over it farther up
      if (t0 >= r.to) continue;
      const ArPt e[2] = { pr(on(g, r.d, t0)), pr(on(g, r.d, r.to)) };
      jLine(c, e, 2, 1.2_q, kerb, line);
      continue;
    }
    jLine(c, cor[i], nc[i], 1.3_q, kerb, line);
  }
  arSoft = 0;
}
// the structures: a tunnel's mouth, a bridge over the road that goes down under it, a ramp going up. Things of the road's own scale (the eye
// 2.6 over it); dx: how far aside
inline ArPt arUp(Q x, Q h, Q z) { ArPt q = arPr(x, z); q.x = q.x - arWide(x + arSide, q.y); q.y = q.y - h * kArO / (z < 3.3_q ? 3.3_q : z); return q; }
inline void arArch(Canvas &c, Q dx, Q z, Q w, Q h, Q t, Col col, int al) {
  const int n = 17;                                                          // v4.2: round (9 until v4.1: its corners showed from near by)
  ArPt a[2 * n + 4];
  a[0] = arUp(dx - w, 0, z); a[n + 1] = arUp(dx + w, 0, z); a[2 * n + 3] = arUp(dx - w + t, 0, z); a[n + 2] = arUp(dx + w - t, 0, z);
  for (int i = 0; i < n; i++) {
    const Q g = Q(i - n / 2) * 0.19635_q, cs = arCos(g), sn = arSin(g);
    a[1 + i] = arUp(dx + sn * w, h * 0.42_q + cs * h * 0.58_q, z);
    a[2 * n + 2 - i] = arUp(dx + sn * (w - t), h * 0.42_q + cs * (h * 0.58_q - t), z);
  }
  arFill(c, a, 2 * n + 4, col, al);
}
// v3.6 (the owner, 2026-12-27 09:32: "삼거리 사거리 오거리 교차로 고가로도 육교 터널 지하차도 언더패스 효과도 개선이 되었어?"): larger while it is far (1.7 times
// from 100 m on, its own size from 10 m), so that it is made out in time; it still grows all the way. One end is left once it is passed
inline Q arFar(Q z) { return z <= Q(9) ? 1.0_q : z >= Q(44) ? 1.7_q : 1.0_q + (z - 9) * 0.02_q; }
inline int arPassing(Q z, int al) { return z >= Q(10) ? al : z <= Q(4.6_q) ? 0 : al * ((z - 4.6_q).v >> 8) / 86; }
// how far the way is drawn towards a structure: up to it, and as the car comes to it on again, so that nothing springs up behind it
inline Q arUpTo(Q z) { const Q e = z * 1.25_q; if (z >= Q(14)) return e > kArEnd ? kArEnd : e; const Q g = Q(14) - (z < Q(4) ? Q(4) : z), r = e + g * g * 1.3_q; return r > kArEnd ? kArEnd : r < Q(8) ? 8.0_q : r; }
// v4.5: a toll plaza: one roof over all its gates, posts on islands between them, our own gate in the middle, a mark in the way's colour over it.
// Its ends go out softly: near by they would lie behind the words at both sides
inline void arToll(Canvas &c, Q z, int phase, Col way, int al0) {
  int al = arPassing(z, al0); if (al > 255) al = 255;
  if (al < 8) return;
  const Q k = arFar(z) * 0.86_q, w = 2.5_q * k, h = 3.0_q * k, t = 0.62_q * k;
  const Col lightC = { 226, 232, 240, 0 }, grey = { 176, 185, 197, 0 }, gold = { 255, 196, 40, 0 };
  const Q half = w * 3 * kArO / z;
  ArSoft soft = { -400, -399, 700, 701, 0, 1, 700, 701 };
  const int out = (int)(half > Q(60) ? 60.0_q : half);
  soft.l0 = 138 - out - 1; soft.l1 = 138 - out * 5 / 8; soft.r1 = 138 + out + 1; soft.r0 = 138 + out * 5 / 8;
  if (half > Q(40)) arSoft = &soft;
  for (int g = -3; g <= 3; g += 2) {                                         // the islands with their posts, four of them: three gates
    const Q x = Q(g) * w, a = 0.24_q * k, near = z * 0.8_q < Q(3.9_q) ? 3.9_q : z * 0.8_q;
    const ArPt i[4] = { arUp(x - a, 0, near), arUp(x - a, 0, z), arUp(x + a, 0, z), arUp(x + a, 0, near) };
    const ArPt u[4] = { arUp(x - a, 0.3_q * k, near), arUp(x - a, 0.3_q * k, z), arUp(x + a, 0.3_q * k, z), arUp(x + a, 0.3_q * k, near) };
    arFill(c, u, 4, grey, al * 150 / 256);
    const ArPt f[4] = { i[0], u[0], u[3], i[3] };                            // its end towards us, yellow: that is what one must not hit
    arFill(c, f, 4, gold, al);
    const ArPt b = arUp(x, 0, z), e = arUp(x, h, z);
    Q wide = 0.3_q * k * kArO / z; if (wide < 1.3_q) wide = 1.3_q;
    jBar(c, b.x, b.y, e.x, e.y, wide, lightC, al);
  }
  const ArPt a = arUp(Q(0) - w * 3.25_q, h, z), b = arUp(w * 3.25_q, h + t, z);
  const ArPt roof[4] = { { a.x, b.y }, { b.x, b.y }, { b.x, a.y }, { a.x, a.y } };
  arFill(c, roof, 4, grey, al * 120 / 256);
  jBar(c, a.x, b.y, b.x, b.y, 2.0_q, lightC, al); jBar(c, a.x, a.y, b.x, a.y, 1.4_q, lightC, al);
  arSoft = 0;
  const Q m = (a.y + b.y) / 2, r = (a.y - b.y) * 0.46_q;                      // over our gate: down here
  if (r > Q(1.6_q)) { const ArPt v[3] = { { arUp(0, h, z).x - r * 1.5_q, m - r * 0.7_q }, { arUp(0, h, z).x + r * 1.5_q, m - r * 0.7_q }, { arUp(0, h, z).x, m + r * 0.9_q } }; arFill(c, v, 3, way, al); }
  (void)phase;
}
// v4.5: an interchange, while the way leaves the main road (v: the way's ribbon over to side g): the main road goes on, paved. 상허니 (2026-12-31 14:33
// "우측으로 빠지는 길이 고가도로 옆길로 나왔고 … 고속도로 진출할때도"): the road that crossed over it, a deck on two piers, made it a bridge the way goes past: gone. Between it and the ramp the hatched nose that opens where they part
inline void arInter(Canvas &c, const ArRibbon &v, Q z, int g, Q edge, int al) {
  if (al < 10) return;
  if (al > 255) al = 255;
  const Col grey = { 166, 175, 187, 0 };
  const Q from = v.L > Q(5) ? v.L : 5.0_q; (void)z;
  const ArPt road[4] = { arPr(Q(0) - Q(g) * edge, from), arPr(Q(g) * edge, from), arPr(Q(g) * edge, kArEnd), arPr(Q(0) - Q(g) * edge, kArEnd) };
  const int yb = (int)(kArY + kArF / from);
  ArSoft soft = { -400, -399, 700, 701, 0, 1, 46 + (yb - 46) / 3, yb };
  arSoft = &soft; arFill(c, road, 4, grey, al * 84 / 256); arSoft = 0;
  // the nose: from where there is room between the main road's edge and the ramp's, its two sides and the bars across
  const auto in = [&](Q d) { return v.lat(d) - kArTrack - 0.45_q - Q(g) * arSide; };
  Q n0 = 100;
  for (Q d = v.L; d < v.L + v.arc + 1; d += Q(0.25_q)) if (in(d) > edge + 0.12_q) { n0 = d; break; }
  if (n0 >= Q(100)) return;
  const Q n1 = n0 * 1.75_q;
  const auto at = [&](Q u, Q d) { return arPr(Q(g) * (edge + (in(d) - edge) * u), d); };
  for (int i = 0; i < 4; i++) {
    const Q d0 = n0 + (n1 - n0) * (Q(i) / 4 + 0.08_q), d1 = d0 + (n1 - n0) * 0.13_q;
    const ArPt q[4] = { at(0, d0), at(0, d1), at(1, d1 + (n1 - n0) * 0.1_q), at(1, d0 + (n1 - n0) * 0.1_q) };
    arFill(c, q, 4, WHITE, al * 215 / 256);
  }
}
// v4.5: down from a bridge: the bridge itself goes on straight, paved, its side seen as a wall over the way that sinks beside it, a rail along both edges
inline void arDown(Canvas &c, const ArRibbon &v, int g, Q edge, int al) {
  if (al < 10) return;
  if (al > 255) al = 255;
  const Col grey = { 166, 175, 187, 0 }, lightC = { 232, 237, 244, 0 };
  const Q from = v.L > Q(5) ? v.L : 5.0_q, d0 = v.L + v.arc * 0.42_q, far = 60;
  const ArPt road[4] = { arPr(Q(0) - Q(g) * edge, from), arPr(Q(g) * edge, from), arPr(Q(g) * edge, kArEnd), arPr(Q(0) - Q(g) * edge, kArEnd) };
  const int yb = (int)(kArY + kArF / from);
  ArSoft soft = { -400, -399, 700, 701, 0, 1, 46 + (yb - 46) / 3, yb };
  arSoft = &soft; arFill(c, road, 4, grey, al * 84 / 256); arSoft = 0;
  if (d0 >= far) return;
  const int n = 12;
  ArPt w[2 * n], top[n], other[n];
  Q d = d0;                                                                  // steps even in the picture
  for (int i = 0; i < n; i++) {
    const Q y = Q(400) / d0 + (Q(400) / far - Q(400) / d0) * i / (n - 1); d = Q(400) / y;
    const ArPt a = arPr(Q(g) * edge, d);
    w[i] = a; w[2 * n - 1 - i] = { a.x, a.y + (v.low(d) + 0.5_q) * kArO / d };
    const Q up = 0.62_q * (i < 2 ? Q(i) / 2 : 1.0_q) * kArO / d;
    top[i] = { a.x, a.y - up }; other[i] = arPr(Q(0) - Q(g) * edge, d); other[i].y = other[i].y - up;
  }
  arFill(c, w, 2 * n, Col{ 120, 130, 144, 0 }, al * 200 / 256);
  jLine(c, top, n, 1.8_q, lightC, al); jLine(c, other, n, 1.8_q, lightC, al * 200 / 256);
  for (int i = 2; i < n; i += 3) { jBar(c, top[i].x, top[i].y, w[i].x, w[i].y, 1.2_q, lightC, al * 200 / 256); jBar(c, other[i].x, other[i].y, other[i].x, other[i].y + (w[i].y - top[i].y), 1.2_q, lightC, al * 150 / 256); }
}
// v4.7, 상허니 (2026-12-29 00:01 "지하차도 옆길로 돌아가는 느낌보다는 지하차도가 분해되는 모습으로 보임"): beside an underpass. It stood on the road as a frame and
// went to pieces as it faded. Now the main road goes down in its cut: paved, a wall at each side growing deeper, into the dark mouth under the road
// that crosses at the ground's level; low parapets along the cut. We stay at the ground's level and it goes by at our side as one piece
inline void arCut(Canvas &c, Q z, int al, Q dx) {
  if (al < 10) return;
  if (al > 255) al = 255;
  const Col grey = { 166, 175, 187, 0 }, lightC = { 232, 237, 244, 0 }, dark = { 96, 106, 120, 0 }, warm = { 255, 196, 104, 0 };
  const Q z1 = z * 1.75_q + 2, hw = 2.61_q, deep = 2.1_q;
  const int n = 9;
  const auto low = [&](Q d) { Q t = (d - z) / (z1 - z); if (t < Q(0)) t = 0; if (t > Q(1)) t = 1; return deep * t; };   // even: the floor never comes lower in the picture than the road before it
  const auto at = [&](int s, Q d, Q down) { ArPt q = arPr(dx + Q(s) * hw, d); q.y = q.y + down * kArO / d; return q; };
  ArPt l[n], r[n], lf[n], rf[n], lp[n], rp[n];
  for (int i = 0; i < n; i++) {
    const Q d = Q(400) / (Q(400) / z + (Q(400) / z1 - Q(400) / z) * i / (n - 1)), up = Q(0) - 0.55_q * (i < 2 ? Q(i) / 2 : 1.0_q);
    l[i] = at(-1, d, 0); r[i] = at(1, d, 0); lf[i] = at(-1, d, low(d)); rf[i] = at(1, d, low(d)); lp[i] = at(-1, d, up); rp[i] = at(1, d, up);
  }
  ArPt q[2 * n];
  {                                                                          // the main road up to the cut, coming up out of the dark towards us
    const Q from = z * 0.55_q < Q(4.4_q) ? 4.4_q : z * 0.55_q;
    const ArPt p[4] = { at(-1, from, 0), at(1, from, 0), r[0], l[0] };
    ArSoft soft = { -400, -399, 700, 701, 0, 1, (int)l[0].y, (int)p[0].y + 1 };
    if (from < z) { arSoft = &soft; arFill(c, p, 4, grey, al * 96 / 256); arSoft = 0; }
  }
  for (int i = 0; i < n; i++) { q[i] = lf[i]; q[2 * n - 1 - i] = rf[i]; }
  arFill(c, q, 2 * n, grey, al * 96 / 256);                                   // the floor, then the walls: the side towards us is seen from behind, darker
  for (int i = 0; i < n; i++) { q[i] = l[i]; q[2 * n - 1 - i] = lf[i]; }
  arFill(c, q, 2 * n, grey, al * 150 / 256);
  for (int i = 0; i < n; i++) { q[i] = r[i]; q[2 * n - 1 - i] = rf[i]; }
  arFill(c, q, 2 * n, dark, al * 200 / 256);
  const int e = n - 1;                                                       // the mouth: dark, its lintel at the ground's level with the warning stripes
  const Q h = (lf[e].y - l[e].y) * 0.3_q;
  const ArPt m[4] = { { l[e].x, l[e].y + h }, { r[e].x, r[e].y + h }, rf[e], lf[e] };
  arFill(c, m, 4, Col{ 24, 28, 34, 0 }, al * 235 / 256);
  const Q p = (r[e].x - l[e].x) / 7;
  const ArPt b[4] = { { l[e].x, l[e].y - h * 0.6_q }, { r[e].x, r[e].y - h * 0.6_q }, { r[e].x, r[e].y + h }, { l[e].x, l[e].y + h } };
  arFill(c, b, 4, Col{ 60, 66, 74, 0 }, al * 230 / 256);
  if (p > Q(2.2_q)) for (int i = 0; i < 4; i++) {
    const Q x = l[e].x + p * (i * 2), sl = p * 0.45_q, x1 = x + p > r[e].x ? r[e].x : x + p;
    const ArPt s[4] = { { x + sl > r[e].x ? r[e].x : x + sl, b[0].y }, { x1 + sl > r[e].x ? r[e].x : x1 + sl, b[0].y }, { x1, b[2].y }, { x, b[2].y } };
    arFill(c, s, 4, warm, al);
  }
  jLine(c, lp, n, 1.9_q, lightC, al); jLine(c, rp, n, 1.9_q, lightC, al);      // the parapets
  for (int i = 0; i < n; i++) { q[i] = lp[i]; q[2 * n - 1 - i] = l[i]; } arFill(c, q, 2 * n, grey, al * 90 / 256);
  for (int i = 0; i < n; i++) { q[i] = rp[i]; q[2 * n - 1 - i] = r[i]; } arFill(c, q, 2 * n, grey, al * 90 / 256);
  jLine(c, lf, n, 1.1_q, lightC, al * 120 / 256);
}
inline void arLit(Canvas &c, const ArPt &a, const ArPt &b, Q w, Col col, int al) {   // a line of light: a faint wide one under a firm thin one
  jBar(c, a.x, a.y, b.x, b.y, w * 2.6_q + 1, col, al * 46 / 256); jBar(c, a.x, a.y, b.x, b.y, w, Col{ (u8)(col.r + (255 - col.r) / 3), (u8)(col.g + (255 - col.g) / 3), (u8)(col.b + (255 - col.b) / 3), 0 }, al);
}
// v6.7, 상허니 (2026-12-30 07:48 "지하도로 내려감하고 고가도로도 옆길 고가도로 빠지는길 등 표시가 부자연스러워"): a wall that follows the road: where it stands (x), its foot and its top at each depth
template <class X, class L, class T> inline void arWallOn(Canvas &c, X x, L lo, T hi, Q z0, Q z1, Q fade, int phase, Col col, int al, int more = 0, int line = 0) {   // line: its top drawn as a line of its own, for a low wall that runs steeply on the picture
  if (al < 8 || z1 < z0 + 0.5_q) return;
  const ArLight g = { phase, z0, Q(10000), z1, col, fade, arK(), al > 256 ? 256 : al, more, 1 };
  ArV a[2], b[2]; const Q y0 = Q(1) / z0, y1 = Q(1) / z1; const int n = 20;
  for (int i = 0; i <= n; i++) {
    const Q d = Q(1) / (y0 + (y1 - y0) * i / n), f = lo(d), t = hi(d);
    for (int k = 0; k < 2; k++) { const ArPt q = arUp(x(d), k ? t : f, d); a[k] = b[k]; b[k].x = q.x.v >> 8; b[k].y = q.y.v >> 8; b[k].d = d; }
    int wy = b[1].y - b[0].y; if (wy < 0) wy = -wy; if (wy < 16) wy = 16;
    b[0].u = b[1].u = Q::raw(wy * 256); b[0].l = -b[0].u; b[1].l = b[1].u;
    if (i) { arTri(c, &a[0], &a[1], &b[0], g); arTri(c, &a[1], &b[1], &b[0], g); }
  }
  if (line) { ArPt p[12]; for (int i = 0; i < 12; i++) { const Q d = Q(1) / (y0 + (y1 - y0) * i / 11); p[i] = arUp(x(d), hi(d), d); } jLine(c, p, 12, 3.8_q, col, line * 60 / 256); jLine(c, p, 12, 1.5_q, Col{ 232, 238, 248, 0 }, line); }
}
inline Q arEase(Q t) { return t <= Q(0) ? 0.0_q : t >= Q(1) ? 1.0_q : t * t * (Q(3) - t * 2); }
static int g_arBy;   // at which side another road goes past the bridge or the mouth: 1 right, -1 left, 0 none; the walls begin later there
// the road that goes on level past a bridge's foot or an underpass's mouth at z: it leaves the way early, is clear of the walls at z (slope: how far out its
// middle must stand there, 1/16) and goes on that way. px over to the side at d
inline Q arLeaves(Q z) { return z * 0.2_q < Q(2.6_q) ? 2.6_q : z * 0.2_q; }
struct ArAside {
  Q L, ly, lh, out;
  ArAside(Q z, int slope) {
    if (z < Q(9)) z = 9;
    L = arLeaves(z); ly = Q(100) / L; lh = ly - Q(100) / 62; const Q t = (ly - Q(100) / z) / lh;
    out = (Q(slope) / 16 * kArO / z + 8) / (t * (0.22_q + t * 0.78_q)); if (out > Q(132)) out = 132;
  }
  Q at(Q d) const { if (d <= L) return 0; const Q t = (ly - Q(100) / d) / lh; return out * t * (0.22_q + t * 0.78_q); }
  Q inner(Q d) const { return at(d) * d / kArO - kArTrack - 0.35_q; }        // its near edge, across, less a little
};
const int kArPastUp = 84, kArPastIn = 108;
struct ArHill { Q z, z1, h; Q up(Q d) const { return h * arEase((d - z) / (z1 - z)); } };   // a climb: its foot, its crest, how high
inline ArHill arHill(Q z0, int f) { const Q z = arRoot(7.0_q, z0 < Q(5) ? 5.0_q : z0); return { z * 0.8_q, z * 1.9_q, 3.5_q * arFar(z) * f / 256 }; }
// down into an underpass whose mouth is at z: the road sinks between two walls that rise beside it, as wide and as high as inside (arKind), a deck over the mouth, the lamps going on in it
const Q kArDeep = 0.95_q, kArMouthX = 3.6_q, kArWallX = 4.3_q;
inline Q arSunk(Q z, Q d) { return kArDeep * arEase((d - z * 0.3_q) / (z * 0.7_q)); }
inline void arMouth(Canvas &c, Q z, int phase, int al, Q dx = Q(0), bool first = false, bool small = false) {   // small: beside the way, so that it stays under the words
    // first: nothing but the other roads stands there yet, they are cleared from it
  const Q k = arFar(z), h = (small ? 2.7_q : 4.4_q) * k - kArDeep, W_ = small ? 3.0_q : kArMouthX;
  const Col cool = { 124, 142, 168, 0 }, warm = { 255, 186, 92, 0 }, light = { 226, 238, 255, 0 };
  ArSoft soft = { -14, 14, 246, 277, 6, 30, 139, 150 }; const ArSoft *was = arSoft; arSoft = &soft;
  // the mouth's own dark: what lies behind it does not show through (the way is drawn over it)
  if (first) { const ArPt q[4] = { arUp(dx - W_, h, z), arUp(dx + W_, h, z), arUp(dx + (g_arBy > 0 ? kArTrack : W_), Q(0) - kArDeep, z), arUp(dx - (g_arBy < 0 ? kArTrack : W_), Q(0) - kArDeep, z) }; arSoft = 0; arFill(c, q, 4, Col{ 0, 0, 0, 0 }, al); arSoft = &soft; }   // v4.0: not a corner out of the road that goes past
  for (int g = -1; g <= 1; g += 2) {
    const auto x = [&](Q) { return dx + Q(g) * W_; };
    arWallOn(c, x, [&](Q) { return Q(0) - kArDeep; }, [&](Q) { return h; }, z, z * 2.4_q, z * 1.1_q, phase, cool, al * 150 / 256, 20);
    for (int i = 0; i < 4; i++) {                                            // lamps along the walls inside
      const Q d = z * (1.08_q + Q(i) * 0.3_q), e = d + z * 0.13_q; const int a = al * (240 - i * 50) / 256;
      arLit(c, arUp(x(d), h * 0.5_q, d), arUp(x(d), h * 0.5_q, e), 5.0_q / d + 0.9_q, warm, a);
    }
    const Q at = z * (g == g_arBy ? 0.75_q : 0.42_q), z0 = at < Q(3.7_q) ? 3.7_q : at;
    arWallOn(c, x, [&](Q d) { return Q(0) - arSunk(z, d); }, [&](Q d) { return 0.12_q + (h - 0.12_q) * arEase((d - z * 0.3_q) / (z * 0.7_q)); }, z0, z * 1.01_q, 0.02_q, phase, cool, al, 50);
  }
  for (int i = 3; i >= 1; i--) { const Q d = z * (Q(1) + Q(i) * 0.28_q); arLit(c, arUp(dx - W_ * 0.66_q, h, d), arUp(dx + W_ * 0.66_q, h, d), 6.0_q / d + 0.7_q, light, al * (170 - i * 40) / 256); }
  // the deck over it, its lower edge a line of light
  const Q t = (small ? 0.6_q : 0.95_q) * k, e = W_ + 0.7_q; const ArPt a = arUp(dx - e, h, z), b = arUp(dx + e, h, z), u = arUp(dx + e, h + t, z), v = arUp(dx - e, h + t, z);
  const ArPt q[4] = { a, b, u, v }; if (first) arFill(c, q, 4, Col{ 0, 0, 0, 0 }, al); arFill(c, q, 4, Col{ 138, 156, 182, 0 }, al * 96 / 256);
  jBar(c, v.x, v.y, u.x, u.y, 1.1_q, Col{ 190, 204, 224, 0 }, al * 150 / 256); arLit(c, a, b, 1.7_q, light, al * 235 / 256);
  arSoft = was;
}
// v6.7: the bridge or the underpass the way does NOT take, straight ahead while the way moves over beside it: a grey road with the same walls as when it is taken
inline void arBeside(Canvas &c, bool over, Q z, int phase, int al, Q dx) {
  if (al < 8) return;
  const ArHill hl = arHill(z, over ? 256 : 0); const Q k = arFar(z), w = kArTrack * 1.25_q, z0 = z * 0.6_q < Q(4.4_q) ? 4.4_q : z * 0.6_q, z1 = over ? hl.z1 : z * 1.7_q;
  const auto up = [&](Q d) { return over ? hl.up(d) : Q(0) - arSunk(z, d); };
  ArPt q[24]; const Q y0 = Q(1) / z0, y1 = Q(1) / (over ? z1 : z);
  for (int i = 0; i < 12; i++) { const Q e = Q(1) / (y0 + (y1 - y0) * i / 11); q[i] = arUp(dx - w, up(e), e); q[23 - i] = arUp(dx + w, up(e), e); }
  arFill(c, q, 24, Col{ 0, 0, 0, 0 }, al);                                  // no lane lines across it
  if (!over) arMouth(c, z, phase, al, dx, false, true);
  const int was = arBandAl; arBandAl = al * 235 / 256;
  const ArLight g = { phase, z0, Q(10000), z1, Col{ 158, 180, 210, 0 }, (z1 - z0) * (over ? 0.12_q : 0.5_q), arK(), 0, 0, 2 };
  ArV a[2], b[2]; Q d = z0;
  for (int i = 0; i < 60 && d < z1; i++) {
    for (int n = 0; n < 2; n++) { const ArPt p = arUp(dx + (n ? w : Q(0) - w), up(d), d); a[n] = b[n]; b[n].x = p.x.v >> 8; b[n].y = p.y.v >> 8; b[n].d = d; }
    int ww = b[1].x - b[0].x; if (ww < 0) ww = -ww; if (ww < 16) ww = 16;
    b[0].u = b[1].u = Q::raw(ww * 256); b[0].l = -b[0].u; b[1].l = b[1].u;
    if (i) { arTri(c, &a[0], &a[1], &b[0], g); arTri(c, &a[1], &b[1], &b[0], g); }
    d += d * 0.05_q;
  }
  arBandAl = was;
  for (int s = -1; s <= 1 && over; s += 2)
    arWallOn(c, [&](Q) { return dx + Q(s) * (w + 0.7_q); }, up, [&](Q e) { return up(e) + 1.1_q * k * arEase((e - z * 0.4_q) / (z * 0.8_q)); }, z0, z1, (z1 - z0) * 0.1_q, phase, Col{ 150, 168, 190, 0 }, al, 90, al * 215 / 256);
}
inline void arStructure(Canvas &c, const Junc &j, Q z, int phase, Col way, int al0, Q dx = Q(0)) {
  if (j.beside && (j.kind == J_UNDER || j.kind == J_OVER)) { arBeside(c, j.kind == J_OVER, z, phase, arPassing(z, al0), dx); return; }
  if (j.kind == J_TOLL) { arToll(c, z, phase, way, al0); return; }
  const Col grey = { 192, 200, 210, 0 }, warm = { 255, 196, 104, 0 };
  int al = arPassing(z, al0);
  if (j.beside) al = al * 215 / 256;
  if (j.kind == J_TUNNEL) {
    // the lamps inside, each at its own place, 9 m apart: they come and go by at the car's speed, the last ones after the mouth is passed
    for (int i = 7; i >= 1; i--) {
      const Q d = z + Q(i) * 3.6_q;
      const int a = arPassing(d, al0) * (250 - i * 22) / 256;
      if (a < 8 || d < Q(4.6_q)) continue;
      const Q k = arFar(d);
      arArch(c, dx, d, 2.1_q * k, 2.5_q * k, 0.26_q * k, warm, a);
    }
    if (al < 8) return;
    // v3.1 (the owner, 18:38): two thirds of what it was, its rim thicker, and the hillside's wall at both sides: a mouth, not a gate over the road
    const Q k = arFar(z), w = 2.6_q * k, h = 3.0_q * k;
    for (int n = 0; n < 4; n++) arArch(c, dx, z, w * (1.04_q + Q(n) * 0.06_q), h * (1.03_q + Q(n) * 0.05_q), (0.5_q + Q(n) * 0.3_q) * k, Col{ 150, 172, 204, 0 }, al * 30 / 256);   // v6.5: a rim of light instead of a white hoop and grey wings
    arArch(c, dx, z, w, h, 0.3_q * k, Col{ 232, 240, 252, 0 }, al * 240 / 256);
    return;
  }
  if (al < 8) return;
  if (j.kind == J_UNDER) { arMouth(c, z, phase, al, dx);
  } else if (j.kind == J_OVER) {
    const Q k = arFar(z), z1 = z * 1.9_q, h = 4.4_q * k, w = j.beside ? 2.56_q : 1.76_q * k;   // v4.7: beside us as wide as the road it takes on
    const auto at = [&](Q x, Q t, Q up) { return arUp(dx + x, h * t + up, z + (z1 - z) * t); };
    const Col col = j.beside ? grey : way;
    if (j.beside) {                                                          // v4.7: the road up to it, and the ramp's side walls down to the ground: one solid thing at our side
      const Q from = z * 0.55_q < Q(4.4_q) ? 4.4_q : z * 0.55_q;
      const ArPt p[4] = { arPr(dx - w, from), arPr(dx + w, from), arPr(dx + w, z), arPr(dx - w, z) };
      ArSoft soft = { -400, -399, 700, 701, 0, 1, (int)p[2].y, (int)p[0].y + 1 };
      if (from < z) { arSoft = &soft; arFill(c, p, 4, grey, al * 96 / 256); arSoft = 0; }
      for (int g = -1; g <= 1; g += 2) { const ArPt s[3] = { at(Q(g) * w, 0, 0), at(Q(g) * w, 1, 0), at(Q(g) * w, 1, Q(0) - h) }; arFill(c, s, 3, Col{ 110, 120, 134, 0 }, al * 170 / 256); }
    }
    const ArPt q[4] = { at(-w, 0, 0), at(-w, 1, 0), at(w, 1, 0), at(w, 0, 0) };
    arFill(c, q, 4, col, al * (j.beside ? 130 : 104) / 256);
    for (int i = 0; i < 3 && !j.beside; i++) {                              // v3.6: the way's own waves go on up it
      const Q t = Q((phase + i * 85) & 255) / 256, e = t + 0.13_q > Q(1) ? 1.0_q : t + 0.13_q;
      const int f = t > Q(0.8_q) ? (int)((Q(1) - t) * 1280) : t < Q(0.1_q) ? (int)(t * 2560) : 256;
      ArPt b[14];                                                            // v4.2: arcs as on the way, not angles
      for (int v = 0; v < 7; v++) { const Q x = Q(v - 3) / 3, bow = (Q(1) - x * x) * 0.075_q; b[v] = at(x * w, t + bow, 0); b[13 - v] = at(x * w, e + bow, 0); }
      arFill(c, b, 14, way, al * f / 256);
    }
    const Col side = { (u8)(col.r + (255 - col.r) * 90 / 256), (u8)(col.g + (255 - col.g) * 90 / 256), (u8)(col.b + (255 - col.b) * 90 / 256), 0 };
    for (int g = -1; g <= 1; g += 2) {                                      // its edges as the way's, its rails, on posts
      const Q x = Q(g) * w, xr = Q(g) * (w + (j.beside ? 0.06_q : 0.3_q * k)), up = 0.6_q * k;
      const ArPt a0 = at(x, 0, 0), b0 = at(x, 1, 0), a = at(xr, 0, up), b = at(xr, 1, up), f0 = at(xr, 0, 0), f1 = at(xr, 1, 0);
      if (!j.beside) jBar(c, a0.x, a0.y, b0.x, b0.y, 2, side, al);
      jBar(c, a.x, a.y, b.x, b.y, 2.2_q, Col{ 232, 237, 244, 0 }, al);
      for (int i = 0; i <= 4; i++) { const Q t = Q(i) / 4; jBar(c, a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, f0.x + (f1.x - f0.x) * t, f0.y + (f1.y - f0.y) * t, 1, grey, al * 200 / 256); }
    }
  }
}
// v4.4, 상허니 (2026-12-28 22:48, the bridge at 0 m: "이런 화면에서 자연스럽게 연결되도록 해"): onto a bridge the way itself climbs: one ribbon from the car up to
// the crest, its waves and its width running on, its foot and its crest round, rails beside the climb. Until v4.3 the ramp was a second piece laid
// over the flat way's end. As the car comes onto it the climb goes down into the road ahead (arPassing)
// Right after a turn the way still swings out of it (arLeave): no bridge then, it would stand straight ahead across the way (22:49, 1.7 km left just
// past a left turn); once the way lies straight it rises within 0.7 s
inline int arRise(int leave) {
  static int grown = 256; static u32 was;
  const u32 dt = g_drawNow - was; was = g_drawNow;
  if (leave <= -4 || leave >= 4) return grown = 0;
  if (grown < 256) { grown += (int)(dt > 400 ? 400 : dt) * 3 / 8; if (grown > 256) grown = 256; }
  return arSm(grown);
}
// v4.5, 상허니 (2026-12-28 23:04 "고가는 시작점 부터 움직임 간격이 촘촘하게 해서 고가 도로 올라가는 느낌이 더 나게"): from the foot on the waves come
// close behind one another, some four on the climb however far it is, each still lying at its place on the ground. And it is really climbed: the
// foot stays a little ahead of the car (it does not run out under it), and over the bridge's first kArClimbCm the climb sinks to the level road
const int kArClimbCm = 6000;
inline bool arInside(const Inputs &in) { return in.passKind && !(in.passKind == J_OVER && in.passCm < -2500); }   // the structure is what is guided to still; on the bridge the next turn's sign shows
inline Q arFoot(Q z, int behind) {                         // from the car to where the climb begins; as it sinks the lane lines grow on along the road
  const Q f = arRoot(7.0_q, z < Q(5) ? 5.0_q : z);
  if (behind < kArClimbCm / 2) return f;
  const int g = behind >= kArClimbCm ? 256 : arSm((behind - kArClimbCm / 2) * 256 / (kArClimbCm / 2));
  return f + (kArEnd - f) * (g * g / 256) / 256;
}
inline void arClimb(Canvas &c, Q z0, int al0, int phase, Col col, int behind = 0, Q lines = Q(0), bool walls = true) {   // behind: cm driven since its foot; lines: where the road's own lines run (half the width), the rails go on from them
  const int f = behind <= 0 ? al0 : al0 * (256 - arSm(behind >= kArClimbCm ? 256 : behind * 256 / kArClimbCm)) / 256;
  const ArHill hill = arHill(z0, f); const Q z = hill.z, z1 = hill.z1, len = z1 - z, k = arFar(z);
  const auto up = [&](Q d) { return hill.up(d); };
  const auto at = [&](Q x, Q d, Q over) { ArPt q = arPr(x, d); q.y = q.y - (up(d) + over) * kArO / (d < 3.3_q ? 3.3_q : d); return q; };
  Q end = z1;                                                                // the crest; the lower the climb, the more of the road behind it
  if (f < 140 && z1 < kArEnd) end = z1 + (kArEnd - z1) * (140 - f) / 140;
  int lit = arSway < 0 ? -arSway : arSway; lit = lit > 480 ? 256 : lit * 256 / 480;
  const Q fade = f >= 140 || z1 >= kArEnd ? len * 0.16_q : len * 0.16_q + (Q(60) - len * 0.16_q) * (140 - f) / 140;
  // the depth the waves count in: the road's own up to the foot, from there so many times as fast that they lie about 11 px apart
  const Q tall = at(0, z, 0).y - at(0, z1, 0).y, bands = tall < Q(11) ? 1.0_q : tall > Q(46) ? 4.2_q : tall / 11;
  Q dense = bands * arWave / len; if (dense < Q(1)) dense = 1;
  dense = 1.0_q + (dense - 1) * f / 256;
  const auto deep = [&](Q q) { return q <= z ? q : q <= z1 ? z + (q - z) * dense : z + len * dense + (q - z1); };
  const ArLight g = { phase, 3.7_q, 6.5_q, deep(end), col, (fade < Q(0.5_q) ? 0.5_q : fade) * (end <= z1 ? dense : 1.0_q), arK(), lit, arMelt() };
  ArLight up_ = g; up_.melt = g.melt + (int)((deep(z1).v >> 4) * 2) * f / 256;   // close together, but high: they do not melt into one light
  if (f >= 12) {   // v6.7: the bridge itself: its deck from the road's own width on, a parapet at each side, one with the climb from its foot to its crest
    const Col cool = { 150, 168, 190, 0 }; const int fa = f * f / 256;
    const Q wide = kArTrack + 0.8_q;
    // at the other road's side it begins where that one is clear of it
    Q clear = z * 0.55_q; if (g_arBy) { const ArAside past(z0, kArPastUp); for (int i = 0; i < 24 && clear < z1 && past.inner(clear) < wide; i++) clear = clear * 1.05_q; }
    const auto from = [&](Q n) { return z * n < Q(3.7_q) ? 3.7_q : z * n; };
    ArPt q[24]; const Q sq = clear > from(0.88_q) ? clear : from(0.88_q), y0 = Q(1) / sq, y1 = Q(1) / z1;
    for (int i = 0; i < 12; i++) { const Q e = Q(1) / (y0 + (y1 - y0) * i / 11); q[i] = arUp(Q(0) - wide, up(e), e); q[23 - i] = arUp(wide, up(e), e); }
    if (walls) { arFill(c, q, 24, Col{ 0, 0, 0, 0 }, fa); }
    for (int s = -1; s <= 1 && walls; s += 2)
      arWallOn(c, [&](Q) { return Q(s) * wide; }, [&](Q e) { return up(e); }, [&](Q e) { return up(e) + 1.1_q * k * arEase((e - z * 0.4_q) / (z * 0.8_q)); }, s == g_arBy && clear > from(0.55_q) ? clear : from(0.55_q), z1, len * 0.1_q, phase, cool, fa, 90, fa * 215 / 256);
  }
  ArV a[2], b[2];
  Q d = g.z0;
  for (int i = 0; d < end && i < 90; i++) {
    const ArLight &G = d > z ? up_ : g;
    for (int v = 0; v < 2; v++) { const ArPt q = at(v ? kArTrack : Q(0) - kArTrack, d, 0); a[v] = b[v]; b[v].x = q.x.v >> 8; b[v].y = q.y.v >> 8; b[v].d = deep(d); }
    int wx = b[1].x - b[0].x, wy = b[1].y - b[0].y;
    if (wx < 0) wx = -wx; if (wy < 0) wy = -wy;
    int w = wx > wy ? wx + wy * 3 / 8 : wy + wx * 3 / 8; if (w < 16) w = 16;
    b[0].u = b[1].u = Q::raw(w * 256); b[0].l = -b[0].u; b[1].l = b[1].u;
    if (i) { arTri(c, &a[0], &a[1], &b[0], G); arTri(c, &a[1], &b[1], &b[0], G); }
    Q st = d >= z && d < z1 ? len / 14 : d * 0.16_q;
    if (arSway && d < kArBow + kArArc && st > Q(0.6_q)) st = 0.6_q;
    if (d < z && d + st > z) st = z - d + 0.01_q;
    if (d + st > end && d < end - 0.02_q) st = end - d - 0.01_q;
    d += st;
  }
  (void)lines;
}
// v6.3, 상허니 (2026-12-30 06:28 "도로 종류에따라 그리는 방식으로 하고 도로 종류별 AR이미지를 생성하자"): the kind of road the car is on, at both sides of the way.
// Not the road's real shape: a picture for each kind, so that one look says bridge road, underpass, tunnel, ramp. All of it stands on the ground of arPr,
// bends with the way and comes by at the waves' own pace; under the words at the top it goes out softly (ArSoft)
enum { R_PLAIN, R_OVER, R_UNDER, R_TUNNEL, R_RAMP };   // 06:36 "골목 교량 고속도로는 기존처럼 일반도로 모양을 유지"
static int g_roadKind;
inline void arWall(Canvas &c, Q x, Q h, Q z0, Q z1, int phase, Col col, int al, Q sink = Q(0), int more = 0, bool firm = false) {   // a wall beside the road, its top a line of light; sink: where it goes down at its end, how deep
  if (z1 < z0 + 2) return;
  const ArLight g = { phase, z0, Q(10000), z1, col, (z1 - z0) * (firm ? 0.04_q : sink > Q(0) ? 0.22_q : 0.5_q), arK(), al, more, 1 };
  // nearer ones in shorter steps: the band runs in 1/z
  ArV a[2], b[2]; const Q y0 = Q(1) / z0, y1 = Q(1) / z1; const int n = 14;
  for (int i = 0; i <= n; i++) {
    const Q d = Q(1) / (y0 + (y1 - y0) * i / n), t = (d - z1 * 0.6_q) / (z1 * 0.4_q), dn = t > Q(0) ? sink * t * t : 0.0_q;
    for (int k = 0; k < 2; k++) { const ArPt q = arUp(x, k ? h - dn : Q(0) - dn, d); a[k] = b[k]; b[k].x = q.x.v >> 8; b[k].y = q.y.v >> 8; b[k].d = d; }
    int wy = b[1].y - b[0].y; if (wy < 0) wy = -wy; if (wy < 16) wy = 16;
    b[0].u = b[1].u = Q::raw(wy * 256); b[0].l = -b[0].u; b[1].l = b[1].u;
    if (i) { arTri(c, &a[0], &a[1], &b[0], g); arTri(c, &a[1], &b[1], &b[0], g); }
  }
}
inline void arClear(Canvas &c, int x0, int y0, int x1, int y1, int keep = 0) {   // the words' own place: dark (keep of 256 left), going over softly in 10 px
  for (int y = y0 < 0 ? 0 : y0 - 10 < 0 ? 0 : y0 - 10; y < y1 + 10 && y < H; y++)
    for (int x = x0 - 10 < 0 ? 0 : x0 - 10; x < x1 + 10 && x < W; x++) {
      const int dx = x < x0 ? x0 - x : x >= x1 ? x - x1 + 1 : 0, dy = y < y0 ? y0 - y : y >= y1 ? y - y1 + 1 : 0, d = dx > dy ? dx : dy;
      u8 *q = c.px + (y * W + x) * 4;
      if (d >= 10) continue;
      for (int n = 0; n < 4; n++) q[n] = (u8)(q[n] * (keep + (256 - keep) * d / 10) / 256);
    }
}
const Q kArOff = 74.0_q;                                     // px it stands beside the way's own point on the horizon
inline Q arForkAt(Q z) { const Q l = z * 0.52_q; return l < Q(4.2_q) ? 4.2_q : l; }          // where it leaves the way
inline Q arForkX(Q L, Q d) {                               // px over to the side there: away in one even bend, never back
  if (d <= L) return 0;
  const Q y0 = Q(400) / L, t = (y0 - Q(400) / d) / (y0 - 3.0_q); if (t >= Q(1)) return kArOff;
  return kArOff * t * (0.22_q + t * 0.78_q);
}
inline Q arForkFree(Q z) { const Q L = arForkAt(z); Q d = L; for (int i = 0; i < 40; i++, d += d * 0.05_q) if (arForkX(L, d) * d >= kArTrack * kArO * 0.92_q) break; return d; }   // from where on the two of a fork lie apart
inline Q arRampLow(Q L, Q d) { const Q t = arForkX(L, d) / kArOff; return t * (Q(2) - t) * 1.5_q; }                                  // how far a ramp off a bridge has gone down there
// a road over a crest and down: how far it has gone down there. amp 0..256: how much of it (as the car comes over it the road lies level again); arCrest: where it is seen no further
inline Q arFall(Q z, Q d, int amp) { const Q t = (d - z * 0.7_q) / (z * 0.48_q); return t <= Q(0) ? 0.0_q : t >= Q(5) ? 60.0_q * amp / 256 : t * t * 2.4_q * amp / 256; }
inline int arFallAmp(Q z, int al) { return z >= Q(13) ? al : z <= Q(5.5_q) ? 0 : al * arSm((int)((z - 5.5_q) * 34)) / 256; }
inline Q arCrest(Q z, int amp) { Q d = z * 0.7_q < Q(3.7_q) ? 3.7_q : z * 0.7_q; for (int i = 0; i < 60 && d < kArEnd; i++) { const Q n = d * 1.03_q; if ((2.6_q + arFall(z, n, amp)) / n >= (2.6_q + arFall(z, d, amp)) / d) break; d = n; } return d; }
struct ArNext { int ev, side; Q z; int al; };   // v6.7: what comes next on the road, for its walls to go with it; side: 1 right, -1 left
// 상허니 (2026-12-31 14:33 "노란 표지 흐르는게 거꾸로 흘러"): with the car's own movement (arReal) the phase falls as it drives, without it it grows. What
// stands beside the road took it the one way only and ran off ahead of the car. arFwd: 0..255, always growing as the car drives
static bool g_arFalls;
inline int arFwd(int phase) { return (g_arFalls ? 255 - phase : phase) & 255; }
static int g_arOverhead = 256;   // v4.0: how much of the lights overhead: none where the turn's marks or those of the way up stand
inline void arKind(Canvas &c, int kind, int phase, Q end, int al0, bool words, bool limit, const ArNext &nx, bool sinks = false, bool firm = false) {   // words: the turn, the arrival and what comes next stand at the top; sinks: the road goes down at end
  if (kind <= R_PLAIN || kind > R_RAMP || al0 < 8) return;
  const Col cool = { 150, 168, 190, 0 }, warm = { 255, 186, 92, 0 }, yellow = { 255, 196, 30, 0 }, light = { 226, 238, 255, 0 };
  ArSoft soft = { -14, 14, 246, 277, 12, 40, 139, 150 };
  arSoft = &soft;
  const Q zn = 3.7_q, zf = end < Q(46) ? end : 46.0_q, step = arWave < Q(5) ? 5.0_q : arWave;
  const Q run = Q(255 - arFwd(phase)) / 256;
  const auto place = [&](int i, Q every) { return Q(2.6_q) + (Q(i) + run) * every; };                 // the i-th thing, nearer as the car goes
  const auto seen = [&](Q z) { const int far = z >= zf ? 0 : firm ? 256 : z > zf * 0.55_q ? (int)((zf - z) / (zf * 0.45_q) * 256) : 256, near = z <= Q(3.6_q) ? 0 : z < Q(5.4_q) ? (int)((z - 3.6_q) / 1.8_q * 256) : 256; return al0 * arSm(far) / 256 * near / 256; };
  if (zf < Q(8)) { arSoft = 0; return; }
  if (kind == R_OVER) {                       // up on the elevated road: a parapet at each side, a rail over it; nothing beyond
    for (int g = -1; g <= 1; g += 2) {
      const Q x = Q(g) * kArWallX;
      const auto rail = [&](Q a, Q b, int al) { if (b < a + 2 || al < 8) return; ArPt p[8]; const Q y0 = Q(1) / b, y1 = Q(1) / a; for (int i = 0; i < 8; i++) p[i] = arUp(x, 2.0_q, Q(1) / (y0 + (y1 - y0) * i / 7)); jLine(c, p, 8, 3.6_q, cool, al * 50 / 256); jLine(c, p, 8, 1.4_q, light, al * 170 / 256); };
      if (sinks) {                                                           // down: they go down with the road, to its crest and no further
        const int amp = arFallAmp(nx.z, nx.al); Q e = arCrest(nx.z, amp); if (e > Q(46)) e = 46;
        arWallOn(c, [&](Q) { return x; }, [&](Q d) { return Q(0) - arFall(nx.z, d, amp); }, [&](Q d) { return 1.25_q - arFall(nx.z, d, amp); }, zn, e, 0.02_q + e * 0.4_q * (256 - amp) / 256, phase, cool, al0, 30);
      } else if (g == nx.side && nx.al > 7 && nx.ev >= 8 && nx.ev != 9 && nx.ev != 3) {      // a road comes in there: open up to where it is in
        arWall(c, x, 1.25_q, nx.z, zf, phase, cool, al0); rail(nx.z, zf, al0);
      } else if (g == nx.side && nx.al > 7 && nx.ev == 3) {                    // a ramp goes down there: the parapet goes off with it, a new one begins between the two
        const Q L = arForkAt(nx.z), free = arForkFree(nx.z) * 1.05_q;
        const auto over = [&](Q d) { return arForkX(L, d) * d / kArO; };
        const int a = al0 * nx.al / 256, was = al0 - a;
        arWallOn(c, [&](Q d) { const Q o = over(d) + kArTrack + 0.5_q; return Q(g) * (o > kArWallX ? o : kArWallX); }, [&](Q d) { return Q(0) - arRampLow(L, d); }, [&](Q d) { return 1.25_q - arRampLow(L, d); }, zn, 40, 22, phase, cool, a, 30);
        if (free < zf - 2) arWallOn(c, [&](Q d) { const Q m = kArTrack + 0.45_q; return Q(g) * (m + (kArWallX - m) * arEase((d - free) / (free * 2))); }, [&](Q) { return 0.0_q; }, [&](Q d) { return 1.25_q * arEase((d - free) / (free * 0.7_q)); }, free, zf, (zf - free) * 0.5_q, phase, cool, a, 60, a * 150 / 256);
        if (was > 7) { arWall(c, x, 1.25_q, zn, zf, phase, cool, was); rail(zn, zf, was); }
      } else { arWall(c, x, 1.25_q, zn, zf, phase, cool, al0); rail(zn, zf, al0); }
    }
  } else if (kind == R_UNDER) {               // down in the underpass: a high wall at each side, lamps along it, bars of light overhead
    for (int g = -1; g <= 1; g += 2) {
      const Q x = Q(g) * 4.3_q;
      if (nx.ev == 5 && nx.al > 7) {                                         // up and out: the walls' foot climbs with the road, their top comes down to the level it reaches
        const ArHill hl = arHill(nx.z, nx.al);
        arWallOn(c, [&](Q) { return x; }, [&](Q d) { return hl.up(d); }, [&](Q d) { return 4.4_q + (hl.h + 0.5_q - 4.4_q) * arEase((d - hl.z * 0.7_q) / (hl.z1 - hl.z * 0.7_q)); }, zn, hl.z1, (hl.z1 - hl.z) * 0.12_q, phase, Col{ 124, 142, 168, 0 }, al0, 56);
      } else arWall(c, x, 4.4_q, zn, zf, phase, Col{ 124, 142, 168, 0 }, al0, 0, 56);
      for (int i = 0; i < 8; i++) { const Q z = place(i, step * 0.8_q), e = z + step * 0.36_q; const int a = seen(z); if (a < 8 || e >= zf) continue; arLit(c, arUp(x, 2.7_q, z), arUp(x, 2.7_q, e), 9.0_q / z + 0.9_q, warm, a * 220 / 256); }
    }
    for (int i = 6; i >= 1; i--) { const Q z = place(i, step); const int a = seen(z); if (a > 8) arLit(c, arUp(-2.5_q, 4.6_q, z), arUp(2.5_q, 4.6_q, z), 15.0_q / z + 0.9_q, light, a * 210 / 256 * g_arOverhead / 256); }
  } else if (kind == R_TUNNEL) {              // in the tunnel: its round lining lit in rings, the walls glowing low down
    for (int g = -1; g <= 1; g += 2) arWall(c, Q(g) * 4.5_q, 1.7_q, zn, zf, phase, Col{ 196, 138, 66, 0 }, al0 * 230 / 256, 0, 26, firm);
    for (int i = 6; i >= 0; i--) {
      const Q z = place(i, step); const int a = seen(z); if (a < 8) continue;
      if (z < Q(13)) for (int n = 0; n < 3; n++) arArch(c, 0, z, 4.65_q + Q(n) * 0.08_q, 6.36_q + Q(n) * 0.1_q, 0.3_q + Q(n) * 0.18_q, warm, a * 24 / 256);
      arArch(c, 0, z, 4.6_q, 6.3_q, 0.2_q, Col{ 255, 214, 150, 0 }, a * 225 / 256);
    }
  } else {                                    // a ramp: one lane, a low wall at its inner side, the boards of the bend at its outer one, as they stand on the road: yellow, the mark dark
    const int side = arSway < -60 ? 1 : -1;
    arWall(c, Q(-side) * 3.6_q, 0.9_q, zn, zf, phase, cool, al0);
    if (!words) { ArPt p[8]; const Q y0 = Q(1) / zf, y1 = Q(1) / zn; for (int i = 0; i < 8; i++) p[i] = arUp(Q(side) * 3.0_q, 0, Q(1) / (y0 + (y1 - y0) * i / 7)); jLine(c, p, 8, 3.6_q, cool, al0 * 50 / 256); jLine(c, p, 8, 1.5_q, light, al0 * 200 / 256); }
    for (int i = 6; i >= 0; i--) {
      const Q z = place(i, step * 0.85_q); const int a = seen(z); if (a < 8 || z < Q(5)) continue;
      const Q x = Q(side) * 4.3_q, w = 0.62_q; const ArPt l = arUp(x - w, 1.1_q, z), r = arUp(x + w, 2.6_q, z), m = arUp(x, 0, z);
      const Q bw = r.x - l.x, bh = l.y - r.y;
      jBar(c, m.x, m.y, m.x, l.y, 5.0_q / z + 0.7_q, cool, a * 180 / 256);
      c.rrect((int)(l.x * 16), (int)(r.y * 16), (int)(bw * 16), (int)(bh * 16), (int)(bw * 2.2_q), yellow, (u8)(a > 255 ? 255 : a));
      if (bw < Q(5)) continue;
      const Q cx = (l.x + r.x) / 2, cy = (l.y + r.y) / 2, u = bw * 0.17_q * (0 - side), t = bw * 0.2_q; const Col dark = { 8, 8, 8, 0 };
      jBar(c, cx - u, r.y + bh * 0.16_q, cx + u, cy, t, dark, a); jBar(c, cx - u, l.y - bh * 0.16_q, cx + u, cy, t, dark, a);
    }
  }
  arSoft = 0;
  if (words) { arClear(c, 0, 0, 118, 41); arClear(c, 0, 45, 78, 78, 60); arClear(c, 176, 0, W, 47); if (limit) arClear(c, 112, 0, 178, 26); }
  else arClear(c, 8, 6, 64, 42);                                             // the gear
}
// v4.2 (the owner, 2026-12-26 14:23: "도착시간 남은거리는 좀 더 크게하고 좌우 회전 남은 거리는 위치를 조정해봐. 어떤거리를 뜻하는건지 구분이 잘 안되"):
// three distances stand on this picture, each now with what says whose it is, and always at the same place: the turn to take, its sign and
// its distance side by side, large at the upper left; under it small "다음" with the turn after it; at the upper right "잔여" the time to the destination (v4.3;
// the arrival's clock until then), large, and "남은" the way to it. slim: a limit stands at the top in the middle: the turn's a size smaller
inline void arCorners(Canvas &c, const Inputs &in, const Plan &p, bool slim, bool next) {
  using namespace pipart;
  char a[8];
  const int m = p.remainM;
  if (p.turn != T_NONE) {
    // v4.2 (the owner, 2026-12-27 17:31: "회전까지 거리 표시되는거 앞에 2D 화살표 ... 없애줘. 더 헷갈려"): the distance alone; which way, the marks and the
    // road say. v3.5, 상허니 (2026-12-28 11:37: "이번 화살표도 선택적으로 표시되게 해줘"): a menu row of its own
    // v3.7, 상허니 (2026-12-28 21:23 "이번 회전 화살표는 가야할 방향을 주황색으로"): the way orange, the other roads grey as before; the arrival's sign white
    const Col sign = { 255, 116, 0, 0 };   // v4.2: a deeper orange than ORANGE: over the bright road by day that one went white
    if (in.turnSign && !arInside(in)) { if (!jSign(c, junctionOf(in), jWay(p.turn), 26, 22, 18, 5.0_q, sign)) { c.mask(cornerMask(p.turn, true), 27, 22, p.turn == T_ARRIVE ? WHITE : sign); destMark(c, in, 27, 20, 13, 6); } }
    // 상허니 (2026-12-31 15:09 "이번 회전은 크게 다음 회전은 작게 회전까지 남은 거리는 지금의 80% 수준으로"): the arrow 26 -> 36 px, the number 22 -> 17 px high (15 -> 12
    // beside a limit), the next turn's arrow 26 -> 20; its unit is as small as can be read already
    if (m >= 0) arDist(c, in.turnSign && !arInside(in) ? (slim ? 47 : 48) : 12, slim ? 27 : 30, m, slim ? FSN : FMT, WHITE, 0);
  }
  if (in.thenTurn != T_NONE && !in.hideNext) {
    if (next) {
      const int w = songW(FSONGS, "다음");
      const bool quick = in.thenM > 0 && in.thenM <= kQuickM && m >= 0 && m <= 500; const Col nc = quick ? ORANGE : grey(ARDIM);   // as in the usual mode
      songLine(c, 12, 54, w + 2, "다음", "", nc, false, FSONGS, false);
      // v3.5, 상허니 (2026-12-28 11:38: "다음 화살표는 다음 글자 밑으로 내려서 배치 가운데 공간을 최대한 간섭하지 않게 해"): under the word, its distance beside
      // the word: the row ends at 75 instead of 97, and what hangs below it is only the arrow, clear of the lane lines
      c.mask(cornerMask(in.thenTurn, false), 21, 67, nc, quick ? 255 : 230);
      arDist(c, 12 + w + 5, 54, in.thenM, FXXS, nc, 0);
    }
  } else if (next && !in.hideNext && !in.hideRoad && in.road[0])   // v3.5, 상허니 (11:37: "다음 화살표 없앨때 나오는 도로명은 없애줘"): with "next" off the place stays empty
    songLine(c, 12, 56, 88, in.road, "", grey(ARDIM), songW(FSONGS, in.road) > 88, FSONGS, false);
  if (p.haveEta && !in.hideEta) {
    leftStr(a, p.leftMin);
    textRight(c, FS, 266, 24, a, WHITE);
    const int tw = textW(FS, a), lw = songW(FSONGS, "잔여");
    if (!slim) songLine(c, 266 - tw - 5 - lw, 23, lw + 2, "잔여", "", grey(ARDIM), false, FSONGS, false);
    if (in.routeLeftM > 0) {
      const int dw = arDist(c, 266, 44, in.routeLeftM, FXS, WHITE, 2), sw = songW(FSONGS, "남은");
      songLine(c, 266 - dw - 5 - sw, 43, sw + 2, "남은", "", grey(ARDIM), false, FSONGS, false);
    }
  }
}
// v6.4, 상허니 (2026-12-30 06:54 "전국자료에 있는 도로 유형을 모두 분석해서 고가도로 올라가는거 내려가는거 우측 내려가는길로 빠지는거 등 유형별로 AR에서 표현"): what the road does next, by the
// map (roadkind.h E_*): how the way itself goes on (up, down, into, out of) and the road that parts from it or joins it at a side, grey as the other roads
enum { V_NONE, V_UP, V_DOWN, V_BR, V_UIN, V_UOUT, V_TIN, V_TOUT, V_OFF, V_FORK, V_JOIN, V_IN };
static int g_ev, g_evSide, g_evCm;             // which; the other road's side: 1 right, 2 left; cm to it
// v6.6, 상허니 (2026-12-30 07:23 "이건 표현이 이상하잖아"): the other road lies on the ground as the way does, as wide as it, and runs to the horizon beside it: until then it
// was drawn straight onto the picture and stood out from the way like a horn. Going off: along the way first, then over to its side and on, one lane and
// more away (ArRibbon, as the way itself moves over at a motorway's exit). Coming in: beside the way from the picture's edge on, over to it, in it at z
inline void arUnder(Canvas &c, Q end) {                    // the place of the way cleared: what lies there before does not shine through it
  ArPt q[24]; const Q y0 = Q(1) / end, y1 = Q(1) / 3.7_q;
  for (int i = 0; i < 12; i++) { const Q d = Q(1) / (y0 + (y1 - y0) * i / 11); q[i] = arPr(Q(0) - kArTrack * 0.93_q, d); q[23 - i] = arPr(kArTrack * 0.93_q, d); }
  arFill(c, q, 24, Col{ 0, 0, 0, 0 }, 255);
}
inline void arOther(Canvas &c, Q z, int sg, bool join, int slope, bool wide, int phase, int al, Col col = Col{ 158, 180, 210, 0 }) {
  if (al < 8) return;
  const int was = arBandAl; arBandAl = al * 250 / 256;
  if (!join) {
    const bool level = slope > 0; const Q L = level ? arLeaves(z) : arForkAt(z), end = 62; const ArAside by(z, level ? slope : 0);
    const auto aside = [&](Q d) { return level ? by.at(d) : arForkX(L, d); };
    const ArLight g = { phase, level && L * 1.1_q > Q(3.7_q) ? L * 1.1_q : level ? 3.7_q : L * 0.8_q, Q(10000), end, col, Q(40), arK(), level ? (z * 0.5_q).v / 16 : arForkFree(z).v / 16, 0, sg > 0 ? 4 : 5 };
    ArV a[2], b[2]; Q d = g.z0;
    for (int i = 0; i < 70 && d < end; i++) {
      const Q x = aside(d), low = slope < 0 ? arRampLow(L, d) * kArO / d : 0.0_q;
      for (int k = 0; k < 2; k++) { ArPt q = arPr(k ? kArTrack : Q(0) - kArTrack, d); q.x = q.x + Q(sg) * x; q.y = q.y + low; a[k] = b[k]; b[k].x = q.x.v >> 8; b[k].y = q.y.v >> 8; b[k].d = d; }
      int w = b[1].x - b[0].x; if (w < 0) w = -w; if (w < 16) w = 16;
      b[0].u = b[1].u = Q::raw(w * 256); b[0].l = -b[0].u; b[1].l = b[1].u;
      if (i) { arTri(c, &a[0], &a[1], &b[0], g); arTri(c, &a[1], &b[1], &b[0], g); }
      d += d * 0.05_q;
    }
  } else {
    const Q from = z * 0.42_q, beside = wide ? 6.4_q : 4.7_q, hw = wide ? 3.3_q : kArTrack;
    const Q end = z * 1.25_q;
    const ArLight g = { phase, 3.7_q, Q(10000), end, col, end * 0.24_q, arK(), 0, 1, wide ? 3 : 2 };
    ArV a[2], b[2]; Q d = 3.7_q;
    for (int i = 0; i < 60 && d < end; i++) {
      Q t = (d - from) / (z - from); t = t < Q(0) ? 0.0_q : t > Q(1) ? 1.0_q : t;
      const Q s_ = t * t * (Q(3) - t * 2), x = Q(sg) * beside * (Q(1) - s_), h = hw + (kArTrack - hw) * s_;
      for (int k = 0; k < 2; k++) { const ArPt q = arPr(x + (k ? h : Q(0) - h), d); a[k] = b[k]; b[k].x = q.x.v >> 8; b[k].y = q.y.v >> 8; b[k].d = d; }
      int w = b[1].x - b[0].x; if (w < 0) w = -w; if (w < 16) w = 16;
      b[0].u = b[1].u = Q::raw(w * 256); b[0].l = -b[0].u; b[1].l = b[1].u;
      if (i) { arTri(c, &a[0], &a[1], &b[0], g); arTri(c, &a[1], &b[1], &b[0], g); }
      d += d * 0.06_q;
    }
  }
  arBandAl = was;
}
inline void arUpDown(Canvas &c, Q x, Q y, bool up, int phase, int al) {       // three marks one over the other, a light running through them: up or down
  for (int i = 0; i < 3; i++) {
    const int l = (up ? phase + i * 85 : phase + (2 - i) * 85) & 255, a = al * (76 + (l > 127 ? 255 - l : l) * 178 / 127) / 256;
    const Q cy = y + Q(i - 1) * 6.0_q, t = up ? -2.2_q : 2.2_q;
    for (int g = -1; g <= 1; g += 2) arLit(c, ArPt{ x + Q(g) * 7, cy - t }, ArPt{ x, cy + t }, 2.3_q, CYAN, a > 255 ? 255 : a);
  }
}
// the way with its ground lowered; to its end, or to where it hides behind its own crest
template <class L> inline void arWayLow(Canvas &c, L low, Q e, Q fade, int phase, Col way) {
  const ArLight g = { phase, 3.7_q, Q(10000), e, way, fade, arK(), 0, arMelt(), 0 };
  ArV a[2], b[2]; Q d = 3.7_q; int top = 1 << 20;
  for (int i = 0; i < 70 && d < e; i++) {
    for (int k = 0; k < 2; k++) { ArPt q = arPr(k ? kArTrack : Q(0) - kArTrack, d); q.y = q.y + low(d) * kArO / d; a[k] = b[k]; b[k].x = q.x.v >> 8; b[k].y = q.y.v >> 8; b[k].d = d; }
    if (b[0].y > top + 4) break;
    top = b[0].y;
    int w = b[1].x - b[0].x; if (w < 0) w = -w; if (w < 16) w = 16;
    b[0].u = b[1].u = Q::raw(w * 256); b[0].l = -b[0].u; b[1].l = b[1].u;
    if (i) { arTri(c, &a[0], &a[1], &b[0], g); arTri(c, &a[1], &b[1], &b[0], g); }
    d += d * 0.06_q;
  }
}
// the way over a crest and down: it bends down as it is, up to where it hides behind its own crest (0.86 z); a soft line of light there, from parapet to parapet
inline void arBrow(Canvas &c, const ArRibbon &r0, Q z, int leave, int phase, Col way, int al) {
  const int amp = arFallAmp(z, al);
  if (amp < 6) { arWay(c, r0, leave, phase, way); return; }
  const Q d = arCrest(z, amp), dn = Q(0) - arFall(z, d, amp);
  arWayLow(c, [&](Q e) { return arFall(z, e, amp); }, d * 1.02_q, 0.3_q + d * 0.3_q * (256 - amp) / 256, phase, way);
  al = amp;
  const ArPt l = arUp(Q(0) - kArTrack, dn, d), m = arUp(kArTrack, dn, d), l1 = arUp(Q(0) - kArWallX, dn, d), m1 = arUp(kArWallX, dn, d);
  jBar(c, l1.x, l1.y, l.x, l.y, 1.2_q, Col{ 190, 204, 224, 0 }, al * 130 / 256); jBar(c, m.x, m.y, m1.x, m1.y, 1.2_q, Col{ 190, 204, 224, 0 }, al * 130 / 256);
  arLit(c, l, m, 1.7_q, way, al * 200 / 256);
  arUpDown(c, (l.x + m.x) / 2, l.y - 17.0_q, false, arFwd(phase), al);
}
// v4.0: from where on the walls of a bridge or of an underpass's mouth stand beside the road (arClimb, arMouth): no line there. lit 0..256: how much of them is
// there; behind: cm driven since the foot: as they go the lines grow on along the road again
inline Q arWallsAt(Q z0, int lit, int behind = 0, bool mouth = false) {
  Q w = mouth ? z0 * 0.42_q : arRoot(7.0_q, z0 < Q(5) ? 5.0_q : z0) * 0.44_q; if (w < Q(3.7_q)) w = 3.7_q;
  int f = lit; if (behind > 0) f = f * (256 - arSm(behind >= kArClimbCm ? 256 : behind * 256 / kArClimbCm)) / 256;
  const int g = 256 - (f > 256 ? 256 : f), t = g * g / 256 * g / 256;
  return w + (Q(100) - w) * (t * t / 256) / 256;
}
// the place of the way as it moves over to a side cleared (arUnder's, for a split)
inline void arUnderBy(Canvas &c, const ArRibbon &v) {
  ArPt q[40]; const Q y0 = Q(1) / 3.7_q, y1 = Q(1) / 60;
  for (int i = 0; i < 20; i++) { const Q d = Q(1) / (y0 + (y1 - y0) * i / 19); q[i] = v.at(d, -0.95_q); q[39 - i] = v.at(d, 0.95_q); }
  arFill(c, q, 40, Col{ 0, 0, 0, 0 }, 255);
}
// the way with what is next on it. climbed / wide: as arClimb's last two
inline void arGoing(Canvas &c, const ArRibbon &r, int ev, Q z, int al, int leave, int phase, Col way, Q lines) {
  if (al < 8 || (ev != V_UP && ev != V_UOUT && ev != V_DOWN && ev != V_UIN && ev != V_FORK)) { arWay(c, r, leave, phase, way); return; }
  if (ev == V_FORK) { ArRibbon t = r; const Q e0 = arForkFree(z) * 1.12_q, e = e0 + (kArEnd - e0) * (256 - al) / 256; if (e < t.end) t.end = e; arWay(c, t, leave, phase, way); return; }
  if (ev == V_DOWN) { arBrow(c, r, z, leave, phase, way, al); return; }
  if (ev == V_UIN) {                                       // v6.7: down between its walls and on into the mouth (arMouth, drawn before the words)
    const Q e = arUpTo(z) * 1.3_q, f = e + (kArEnd - e) * (256 - al) / 256;
    const int amp = arFallAmp(z, al);
    arWayLow(c, [&](Q d) { return arSunk(z, d) * amp / 256; }, f < r.end ? f : r.end, f * 0.35_q, phase, way);
    return;
  }
  arClimb(c, z, al, phase, way, 0, lines, ev == V_UP);
  const ArHill g = arHill(z, al); const ArPt t = arUp(0, g.h, g.z1);
  arUpDown(c, t.x, t.y - 12, true, arFwd(phase), al);
}
inline void arScene(Canvas &c, const Inputs &in, const Plan &p) {
  using namespace pipart;
  char a[8];
  arSteer(in.arBend);
  arWave = in.arWave > 0 ? Q(in.arWave) / 250 : 6.8_q;
  g_arFalls = in.arReal;
  const int m = p.remainM, camM = in.limitOn ? arMetres(in.limitDist) : -1;
  const Junc jc = junctionOf(in);          // v4.3: the junction's roads and structures stand on the road from 300 m on
  int ang = 0;                            // +-2 a crossing's turn, +-1 a little to the side, 0 a shape only the sign can say
  switch (p.turn) {
    case T_RIGHT: case T_SHARP_R: ang = 2; break;
    case T_LEFT: case T_SHARP_L: ang = -2; break;
    case T_SLIGHT_R: case T_FORK_R: case T_EXIT_R: case T_KEEP_R: ang = 1; break;
    case T_SLIGHT_L: case T_FORK_L: case T_EXIT_L: case T_KEEP_L: ang = -1; break;
    default: if (jc.beside) ang = 1; break;
  }
  const bool over = arOver(in), lanes = p.lanes > 0 && !in.hideLanes, turnNow = m >= 0 && m <= kArBendM && (m <= 200 || camM < 0 || camM > m);
  const ArLanes al = lanes ? arOwn(p, ang > 0 ? 1 : ang < 0 || p.turn == T_UTURN ? -1 : 0) : ArLanes{ 0, 0 };
  // v4.1: the own road's edges for the junction (arRoads): the own lane's lines, or the neighbours' far ones where they are drawn
  const Q roadL = lanes && !g_arNoSide && al.own > 0 ? Q(0) - (kArLaneW / 2 + kArSideW) : Q(0) - kArLaneW / 2, roadR = lanes && !g_arNoSide && al.own < al.n - 1 ? kArLaneW / 2 + kArSideW : kArLaneW / 2;
  if (in.limitOn && !turnNow) {
    // v3.6 (the owner, 2026-12-26 01:01: "AR모드에서의 배치는 재검토"): what stands at a place stays there. The turn and its distance where the
    // directions have them, the arrival at the upper right, and the limit always at the top in the middle, over the road it is for, its
    // distance beside it: the eyes go up the road to the gate and to its sign in one line. "감속" at the right, clear of all
    arCorners(c, in, p, true, true);
    if (in.limitAvg > 0) {
      const ArRibbon r = { 0, 0, 1, kArEnd, 10000, 0, 1, 0 };
      arRoad(c, r, in.arPhase, over ? RED : ORANGE);
      for (int g = -1; g <= 1; g += 2) {
        Q z = 7.4_q;                       // v3.5: the nearest clear of the words at both sides
        for (int i = 0; i < 8; i++, z *= 1.27_q) {
          const ArPt q = arPr((Q)g * kArLane, z);
          const Q k = kArO / z, w = 0.05_q * k + 0.5_q;
          const ArPt s[4] = { { q.x - w, q.y - 0.62_q * k }, { q.x + w, q.y - 0.62_q * k }, { q.x + w, q.y }, { q.x - w, q.y } };
          arFill(c, s, 4, RED, 250 - i * 20);
        }
      }
      const bool fast = in.limitKmh > 0 && in.limitAvg > in.limitKmh;
      numStr(a, in.limitAvg);
      const Font &fa = in.limitAvg >= 100 ? FS : FM;
      const int w = textW(fa, a), sw = in.limitKmh > 0 ? 36 : 0, lw = songW(FSONGS, "평균"), x = 144 - (sw + w + 4 + lw) / 2;
      if (sw) arSign(c, in, x + 16, 21, 16);
      songLine(c, x + sw + w + 4, 30, 40, "평균", "", grey(ARDIM), false, FSONGS, false);
      text(c, fa, x + sw, 21 + fa.cap / 2, a, fast ? RED : WHITE);
      if (camM >= 0) {
        const int d0 = arCam(c, 0, 0, in.limitDist, FS, WHITE, true);
        const Font &fd = d0 > 56 ? FSN : FS;   // clear of the posts
        const int d = arCam(c, 0, 0, in.limitDist, fd, WHITE, true);
        songLine(c, 238 - songW(FSONGS, "구간 끝까지") / 2, 66, 70, "구간 끝까지", "", grey(ARDIM), false, FSONGS, false);
        arCam(c, 238 - d / 2, 90, in.limitDist, fd, WHITE);
      }
      return;
    }
    const Q z = camM < 0 ? 17.0_q : in.arReal ? arTurnZ(camM, true) : arZ(camM * 3 / 5);   // v3.2: the same eye as the turns
    const ArRibbon r = { 0, 0, 1, z < 9 ? Q(9) : z, 10000, 0, 1, 0 };
    if (lanes) arLaneLines(c, al, in.arPhase, kArEnd, 232, 0, 100, 100, 2);
    arRoad(c, r, in.arPhase, over ? RED : CYAN);
    // the gate: two posts and the beam, as wide as the road there
    const Q gz = z < 8.4_q ? 8.4_q : z;    // v3.5: it stops short of the words at both sides
    const ArPt l = arPr(-kArLane, gz), e = arPr(kArLane, gz);
    const Q k = kArO / gz, w = 0.13_q * k < 1.2_q ? 1.2_q : 0.13_q * k;
    Q top = l.y - 1.9_q * k;
    if (top < 41.0_q) top = 41.0_q;       // under the sign
    const ArPt q[8] = { { l.x, l.y }, { l.x, top }, { e.x, top }, { e.x, e.y }, { e.x - w, e.y }, { e.x - w, top + w }, { l.x + w, top + w }, { l.x + w, l.y } };
    arFill(c, q, 8, RED, 255);
    {
      const int w = camM >= 0 ? arCam(c, 0, 0, in.limitDist, FS, RED, true) : -6, x = 142 - (32 + 6 + w) / 2;
      arSign(c, in, x + 16, 21, 16);
      if (camM >= 0) arCam(c, x + 38, 30, in.limitDist, FS, RED);
    }
    const char *say = over ? "감속" : in.limitLabel;
    if (*say) { const int w = songW(FSONGM, say); songLine(c, 236 - (w < 66 ? w : 66) / 2, 72, 66, say, "", RED, w > 66, FSONGM, false); }
    return;
  }
  const int near = in.arM >= 0 ? in.arM : m;
  // v4.0: one thing at a time. A bridge or an underpass comes first and the turn right after it: the turn's roads wait until the car is up (or in), then
  // they come in half a second. Until now the climb was cut off in one picture by a flat crossing, or went at 300 m from the turn though it still lay ahead
  static int come = 256; static u32 comeT;
  const u32 cDt = g_drawNow - comeT > 400 ? 400 : g_drawNow - comeT; comeT = g_drawNow;
  // v4.2, 상허니 (21:26 "겹치지 않게해서 연결이 부자연스러운거 아냐?"): it was: the climb gone and the crossing there from one picture to the next. The climb lies down
  // first (lie, 0.8 s), then the turn's road grows out of the way; and what a new step brings grows in as well, it does not stand there at once
  static int lie, oldNear = -1, oldKey = -1;
  const bool next_ = ang || jc.kind || jc.roads;
  if (in.passKind != J_OVER || !next_ || in.limitOn) lie = 0;
  else if (near >= 0 && near <= (ang ? 78 : 45)) { lie += (int)cDt * 256 / 800; if (lie > 256) lie = 256; }
  const int key = ang * 64 + jc.kind * 2 + jc.beside;
  if (near >= 0 && near < 220 && !in.arTurned && (oldNear < 0 || near > oldNear + 12 || key != oldKey)) come = 0;
  oldNear = near; oldKey = key;
  const bool waits = next_ && !in.arTurned && near > 20 && ((in.passKind == J_OVER && (ang ? lie < 256 && near > 30 : in.passCm > -kArClimbCm * 9 / 10 && lie < 256)) ||
                     ((in.passKind == J_UNDER || in.passKind == J_TUNNEL) && near > (ang ? 60 : 20)) || near > 60 &&
                     (!in.passKind && !in.limitOn && near < 300 && (g_ev == V_UP || g_ev == V_UIN || g_ev == V_UOUT) && ang && g_evCm / 100 + 60 < near && in.arLeave > -4 && in.arLeave < 4));
  if (waits) come = 0; else if (come < 256) { come += (int)cDt * 256 / 600; if (come > 256) come = 256; }
  const bool far = (m < 0 || m > (jc.ic || p.turn == T_EXIT_R || p.turn == T_EXIT_L ? kArSoonM : kArMarkM)) && !lanes;
  const int jw = jWay(p.turn), jal = near < 0 || near >= 300 ? 0 : (near > 200 ? (300 - near) * 256 / 100 : 256) * arSm(come) / 256;
  {  // v4.2: from 100 to 60 m before a crossing's turn the wheel's bend gives way to the turn's own (its road opens, then follows the car's heading):
     // two bends at once would show neither. Towards a tunnel or a bridge no more than 10 degrees, or it would stand over the words
    int s = in.arBend;
    if ((ang == 2 || ang == -2) && near >= 0 && near < 100) s = near <= 60 ? 0 : s * (near - 60) / 40;
    if (jc.kind || in.passKind) { const int most = 1440 - (1440 - 160) * (in.passKind ? 256 : jal) / 256; s = s > most ? most : s < -most ? -most : s; }
    if (s != in.arBend) arSteer(s);
  }
  const int rise = arRise(in.arLeave) * (256 - (in.passKind == J_OVER ? arSm(lie) : 0)) / 256;
  g_arPassAl = next_ ? 256 - jal : 256;
  const Q jz = in.arReal ? Q(5) + Q(near < 0 ? 0 : near) * kArMz : arTurnZ(near, false);
  // v6.3: the road's kind, up to what comes next on it; gone where the way turns off
  static int kSeen, kAl; static u32 kT;                                      // it comes in 0.6 s and goes in 0.35 s
  const u32 kDt = g_drawNow - kT > 400 ? 400 : g_drawNow - kT; kT = g_drawNow;
  const int kWant = !in.passKind && !in.arTurned && in.arLeave > -4 && in.arLeave < 4 && !(jal && (jc.kind || jc.beside)) ? g_roadKind : R_PLAIN;
  if (kSeen != kWant) { kAl -= (int)kDt * 256 / 350; if (kAl <= 0) { kAl = 0; kSeen = kWant; } }
  else if (kAl < 256) { kAl += (int)kDt * 256 / 600; if (kAl > 256) kAl = 256; }
  static int eSeen, eSide, eAl;                                             // v6.4: what is next: from 260 m on, in 0.5 s, gone in 0.3
  const bool eTurns = near >= 0 && near < 300 && !waits && (ang != 0 || jc.kind || jc.roads);
  const int eM = g_evCm / 100, eAny = g_ev && eM < 260 && !in.passKind && !in.arTurned && in.arLeave > -4 && in.arLeave < 4 && !eTurns && !in.limitOn ? g_ev : 0;
  // v6.7, 상허니 (2026-12-30 07:48 "옆길은 경로안내 할때만 표시하고"): other roads only while a route is guided; without one only what the road itself does
  const bool guided = in.cpRouting || in.bmwRouting;
  const bool eSides = eAny == V_BR || eAny == V_OFF || eAny == V_FORK || eAny == V_JOIN || eAny == V_IN;
  const int eWant = eSides && !guided ? 0 : eAny, eBy = guided ? g_evSide : 0;
  if (eSeen != eWant || (eWant && eSide != eBy)) { eAl -= (int)kDt * 256 / 300; if (eAl <= 0) { eAl = 0; eSeen = eWant; eSide = eBy; } }
  else if (eAl < 256) { eAl += (int)kDt * 256 / 500; if (eAl > 256) eAl = 256; }
  const Q eZ = arTurnZ(eM < 0 ? 0 : eM, true);
  const int eF = eSeen ? eM > 200 ? eAl * (260 - eM) / 60 : eAl : 0, eA = eF < 0 ? 0 : arSm(eF);
  const bool eEnds = eSeen == V_DOWN || eSeen == V_UOUT || eSeen == V_TOUT || eSeen == V_JOIN;   // the kind the car is in ends there
  if (eA > 7 && (eSide || eSeen == V_FORK)) {
    const int sg = eSide == 2 ? -1 : 1;
    if (eSeen == V_FORK) { arOther(c, eZ, 1, false, 0, false, in.arPhase, eA, CYAN); arOther(c, eZ, -1, false, 0, false, in.arPhase, eA, CYAN); }   // either may be the way: both in its colour
    else arOther(c, eZ, sg, eSeen == V_JOIN || eSeen == V_IN, eSeen == V_UP ? kArPastUp : eSeen == V_UIN ? kArPastIn : (eSeen == V_BR || eSeen == V_OFF) && g_roadKind == R_OVER ? -1 : 0, eSeen == V_JOIN, in.arPhase, eSeen == V_UP || eSeen == V_UIN ? arPassing(eZ, eA) : eA);
    if (in.cpRouting || p.haveEta || m >= 0) arClear(c, 0, 45, 78, 78, 60);   // "next" stands there
    if (eSeen != V_FORK) arUnder(c, eSeen == V_UP || eSeen == V_UOUT || eSeen == V_UIN || eSeen == V_DOWN ? eZ * 0.95_q < Q(8) ? 8.0_q : eZ * 0.95_q : kArEnd);
  }
  if (eA > 7 && eSeen == V_TOUT) {                                           // the tunnel's end: its last ring, and the day in it, as large as the lining that leads there
    const int a = arPassing(eZ, eA); const Q w = 4.6_q, h = 6.3_q; ArPt q[19];
    q[0] = arUp(-w, 0, eZ); q[18] = arUp(w, 0, eZ);
    for (int i = 0; i < 17; i++) { const Q g = Q(i - 8) * 0.19635_q; q[1 + i] = arUp(arSin(g) * w, h * 0.42_q + arCos(g) * h * 0.58_q, eZ); }
    const int day = eZ > Q(20) ? 256 : eZ < Q(9) ? 0 : (int)((eZ - 9) * 23);      // as the car comes out the day is all round it
    arFill(c, q, 19, Col{ 168, 206, 250, 0 }, a * 84 / 256 * day / 256);
    for (int n = 0; n < 3; n++) arArch(c, 0, eZ, w + Q(n) * 0.16_q, h + Q(n) * 0.2_q, 0.4_q + Q(n) * 0.36_q, Col{ 226, 238, 255, 0 }, a * 40 / 256);
    arArch(c, 0, eZ, w, h, 0.22_q, Col{ 240, 246, 255, 0 }, a * 240 / 256);
  }
  const int kOut = ang && jal ? near <= 40 ? 0 : near >= 90 ? 256 : (near - 40) * 256 / 50 : 256;    // v4.0: its walls lay across the road the way turns into
  const int kA = kOut * (kSeen == R_RAMP && (eSeen == V_JOIN || eSeen == V_FORK) ? kAl * (256 - eA) / 256 : kAl) / 256;   // its boards make room for the other road
  g_arBy = eA > 7 && (eSeen == V_UP || eSeen == V_UIN) ? eSide == 2 ? -1 : eSide : 0;
  const ArNext nx = { eSeen == V_OFF ? (int)V_BR : eSeen, eSide == 2 ? -1 : eSide == 1 ? 1 : 0, eZ, eA };
  { const int ov = ang && jal ? 256 - jal : 256, uo = eSeen == V_UOUT ? 256 - eA : 256; g_arOverhead = ov < uo ? ov : uo; }
  if (kSeen && kA > 7)
    arKind(c, kSeen, in.arPhase, eA > 7 && eEnds && eSeen != V_DOWN ? eZ : near >= 0 && near < 300 ? jz * 0.85_q : 46.0_q, kA, in.cpRouting || p.haveEta || m >= 0, in.limitOn, nx, eSeen == V_DOWN && arFallAmp(eZ, eA) >= 6, eA > 100 && eSeen == V_TOUT);
  const bool under = jal && jc.kind == J_UNDER && !jc.beside;               // v6.7: the mouth of an underpass first, then the words
  const bool inU = in.passKind == J_UNDER && !in.limitOn && in.arLeave > -4 && in.arLeave < 4;   // v4.0: driven into, the phone a step further on: the mouth lay over the distance
  if (under || inU || (eA > 7 && eSeen == V_UIN)) {
    const Q uz = inU ? Q(5) + Q(in.passCm) / 100 * kArMz : under ? jz : eZ; const int ua = inU ? 256 : under ? jal : eA;
    if (arPassing(uz, ua) > 7) arMouth(c, uz, in.arPhase, arPassing(uz, ua), 0, true);
    if (guided || p.haveEta || m >= 0) { arClear(c, 0, 0, 118, 41); arClear(c, 0, 45, 78, 78, 60); arClear(c, 176, 0, W, 47); } else arClear(c, 8, 6, 64, 42);
  }
  arCorners(c, in, p, in.limitOn, !(ang < 0 && near >= 0 && near <= 120) && !(jc.kind && near >= 0 && near <= 45) && in.arBend > -14 * 16);   // v4.4: nor where the road bends over to it   // near a turn to the left its marks and its road come to where the turn after stands
  if (in.limitOn) {
    const int w = camM >= 0 ? arCam(c, 0, 0, in.limitDist, FXS, RED, true) : -4, r = in.limitKmh >= 100 ? 13 : 12, x = 145 - (2 * r + 4 + w) / 2;   // v3.6: small, at its own place
    arSign(c, in, x + r, 15, r);
    if (camM >= 0) arCam(c, x + 2 * r + 4, 20, in.limitDist, FXS, RED);
  }
  const Col way = over ? RED : CYAN;
  arClearOf();                                                               // v4.0: the lines keep clear of what stands beside the road
  if (kSeen && kA > 7) arSideLit = 256 - (kA > 256 ? 256 : kA);
  const bool eStands = eA > 7 && (eSeen == V_UP || eSeen == V_UIN);
  const Q eGap = eStands ? arWallsAt(eZ, arPassing(eZ, eA) < eA && eSeen == V_UIN ? arPassing(eZ, eA) : eA, 0, eSeen == V_UIN) : 100.0_q;
  if (eStands) arGapOut = eGap;
  if (inU) arGapOut = 3.7_q;
  if (under) { const Q u = arWallsAt(jz, arPassing(jz, jal), 0, true); if (u < arGapOut) arGapOut = u; }
  if (eA > 7 && eSeen == V_FORK) { const Q l = arForkAt(eZ); const int g = 256 - eA; const Q w = l + (Q(100) - l) * (g * g / 256 * g / 256) / 256; arGapA = w; if (w < arGapOut) arGapOut = w; }
  if (eA > 7 && eSide && eSeen != V_FORK) {
    const bool in_ = eSeen == V_JOIN || eSeen == V_IN, level = eSeen == V_UP || eSeen == V_UIN;
    arCutS = eSide == 2 ? -1 : 1;
    if (in_) { arCutA = 0; arCutB = 3.9_q + (eZ - 3.9_q) * eA / 256; }
    else { const Q l = level ? arLeaves(eZ) : arForkAt(eZ); const int g = 256 - eA; arCutA = l + (Q(100) - l) * (g * g / 256 * g / 256) / 256; arCutB = level || g_roadKind == R_OVER ? 100.0_q : arForkFree(eZ) * 1.15_q; if (arCutB < arCutA) arCutB = arCutA; }
  }
  const Q upGap = arRoot(7.0_q, eZ < Q(5) ? 5.0_q : eZ) * 0.8_q + (Q(100) - arRoot(7.0_q, eZ < Q(5) ? 5.0_q : eZ) * 0.8_q) * (256 - eA) / 256;   // the way up out of an underpass lies over the road's lines from its foot on
  const auto bridgeGap = [&](Q w) { if (w < arGapA) arGapA = w; if (w < arGapOut) arGapOut = w; };
  if (far || ang == 0) {
    // 상허니 (2027-01-01 15:21 "종료까지 거리가 많이 남았는데 종료 지점이 표시되어서 겹쳐"): with the lanes known the sign stood at the way's end from any distance (7.4 km).
    // The arrival's from 300 m on, coming in over 60 m, as the mini map's flag; a U-turn's and a roundabout's from 1 km on, as without lanes
    const int stopM = p.turn == T_ARRIVE ? kArBendM : kArMarkM;
    const bool stop = !far && p.turn != T_STRAIGHT && p.turn != T_NONE && m >= 0 && m < stopM;
    const int comes = p.turn != T_ARRIVE || m <= kArBendM - 60 ? 256 : arSm((kArBendM - m) * 256 / 60);
    const Q z0 = stop ? arTurnZ(in.arM >= 0 ? in.arM : m, in.arReal) : kArEnd, z = z0 + (kArEnd - z0) * (256 - comes) / 256;
    // v4.7: past the sign's place it goes out and the way grows on from there, over 30 m
    const int over_ = stop && p.turn != T_ARRIVE && in.arPast > 0 ? arSm(in.arPast >= 30 ? 256 : in.arPast * 256 / 30) : 0;
    const ArRibbon r = { 0, 0, 1, z + (kArEnd - z) * (over_ * over_ / 256) / 256, 10000, 0, 1, 0 };
    if (jal && (jc.roads & ~4) && !far) arCross(arTurnZ(near, in.arReal, true), jal, true);
    if (rise && !in.limitOn && ((jal && jc.kind == J_OVER && !jc.beside) || in.passKind == J_OVER)) bridgeGap(jal && jc.kind == J_OVER ? arWallsAt(jz, jal * rise / 256) : arWallsAt(Q(5) + Q(in.passCm) / 100 * kArMz, rise, -in.passCm));   // v4.5: the climb has rails, no lane lines across it
    else if (eSeen == V_UP) bridgeGap(eGap);
    else if (eSeen == V_UOUT && eA > 7) bridgeGap(upGap);
    if (lanes) arLaneLines(c, al, in.arPhase, z, 232, 0, 100, 100, 2);
    arCrossNo();
    if (stop) arRoad(c, r, in.arPhase, way);
    else {
      ArRibbon t = r;
      if (jal && jc.roads) arRoads(c, jc, 2, arTurnZ(near, in.arReal, true), jal, roadL, roadR, in.thenTurn != T_NONE && !in.hideNext);
      const Q pz = Q(5) + Q(in.passCm) / 100 * kArMz;
      const bool climb = jal && jc.kind == J_OVER && !jc.beside, on = !climb && in.passKind == J_OVER && !in.limitOn;
      if (climb || on) { if (rise) arClimb(c, climb ? jz : pz, (climb ? jal : 256) * rise / 256, in.arPhase, way, climb ? 0 : -in.passCm, lanes ? kArLaneW / 2 : 0.0_q); else arWay(c, r, in.arLeave, in.arPhase, way); return; }   // v4.4
      if (jal && jc.kind && jc.kind != J_TUNNEL && jc.kind != J_TOLL && !jc.beside) t.end = arUpTo(jz);
      else if (in.passKind && in.passKind != J_TUNNEL && in.passKind != J_TOLL) t.end = arUpTo(Q(5) + Q(in.passCm) / 100 * kArMz);
      if (jal && jc.kind && (jc.kind == J_OVER || jc.beside)) arStructure(c, jc, jz, in.arPhase, way, jal);
      if (under) arGoing(c, r, V_UIN, jz, jal, in.arLeave, in.arPhase, way, 0.0_q);
      else arGoing(c, t, eSeen, eZ, eA, in.arLeave, in.arPhase, way, lanes ? kArLaneW / 2 : 0.0_q);
      if (eA > 7 && eSeen == V_TIN) { const Junc j = { 0, J_TUNNEL, false, false, false }; arStructure(c, j, eZ, in.arPhase, way, eA); }
      if (jal && jc.kind && jc.kind != J_OVER && !under && !jc.beside) arStructure(c, jc, jz, in.arPhase, way, jal);
    }
    if (stop && over_ < 250) {            // a U-turn, a roundabout, the arrival: the sign itself stands at the place
      const int k = turnMask(p.turn, false);
      const ArPt at = arPr(0, z);
      const int y = (int)at.y - 26, sx = at.x < Q(96) ? 96 : at.x > Q(180) ? 180 : (int)at.x;
      c.mask(glowOf(k), sx, y < 56 ? 56 : y, WHITE, 60 * (256 - over_) / 256 * comes / 256);
      c.mask(k, sx, y < 56 ? 56 : y, WHITE, 255 * (256 - over_) / 256 * comes / 256);
      if (comes > 128) destMark(c, in, sx, y < 56 ? 56 : y, pipart::kMask[k].w / 2 + 5, 10);
    }
    return;
  }
  const bool right = ang > 0, flat = ang == 2 || ang == -2;
  // the owner, 19:36: "증강현실에서 고속도로 아웃은 어떻게 표현이 되지?": the main road goes on, white and without arrows, the way out
  // leaves it in the route's colour, OUT beside its marks
  const bool bends = m >= 0 && m <= kArBendM && !waits;
  // v4.7, 상허니 (2026-12-29 00:04 "인터체인지 출구 고속도로 분기점 인터체인지 램프 등 옆으로 돌아가는건 너무 빠르게 안내하는거 같아. 속도가 빠르니까 미리미리"): it opened 90 m before at any
  // speed, 3 seconds at 100 km/h. Now some 10 seconds before; and so that it is seen that far off, the picture's metres are shorter by as much
  const bool off = !flat && !jc.beside && (jc.down || (p.turn != T_SLIGHT_R && p.turn != T_SLIGHT_L));
  const int opens = in.arFrom > 90 ? in.arFrom : 90;
  const auto near_ = [&](int q) { return off && q >= 0 ? q < opens ? q * 90 / opens : q - opens + 90 : q; };
  const Q z = arTurnZ(m < 0 ? kArMarkM : near_(in.arM >= 0 ? in.arM : m), in.arReal, flat);   // v3.3: a crossing's turn stays far enough up that its whole sweep shows
  // v3.3 (the owner, 2026-12-25 23:06: "고속도로 분기점에서 직진하다가 우회전 하다가 직진인데"): a motorway's fork or exit is straight on, over to the
  // side within some 75 m of road, and straight on again. While it is driven what is left of it runs out, the main road goes from the picture
  const bool split = !flat && (jc.beside || jc.down || (p.turn != T_SLIGHT_R && p.turn != T_SLIGHT_L));   // v4.4: beside a bridge: over by one lane, then straight on
  const int gone = !split || in.arPast <= 0 ? 0 : arSm(in.arPast >= (in.arOff > 55 ? in.arOff : 55) ? 256 : in.arPast * 256 / (in.arOff > 55 ? in.arOff : 55));   // v4.7: 55 (75: it was not over yet when the next step came)
  // v3.3 (the owner, 2026-12-25 23:41: "길따라 가는 표시가 나오고 멀리서 우회전 갈매기 표시로 우회전이 있다고 알려주는거지"): far off the way only
  // follows the road, straight up to the crossing, and the gull marks there say which way; it opens to the side as the crossing comes near
  const int at = m < 0 ? kArMarkM : in.arM >= 0 ? in.arM : m, from = off ? opens : split ? 90 : 60, over_m = off ? opens * 2 / 5 : 30;
  const int open = at >= from ? 0 : (at <= from - over_m ? 256 : (from - at) * 256 / over_m) * come / 256;
  ArRibbon v = { z, right ? 1 : -1, 1, kArEnd, 0, 0, 1, 0 };
  Q in0 = 100, in1 = 100;         // from where to where the way out lies over the main road's edge; from where the middle is free
  if (split && bends && open) {   // v4.2: it begins earlier (0.55 of the way there until v4.1): a softer corner
    v.L = z * 0.42_q < Q(3.8_q) ? 3.8_q : z * 0.42_q; v.arc = jc.beside ? z * 0.73_q + 5 : z * 1.03_q + 12; v.drop = jc.down ? 2.0_q * arSm(open) / 256 * (256 - gone) / 256 : 0.0_q; v.off = Q(jc.beside ? 4.2_q : jc.ic || jc.down ? 5.7_q : 4.6_q) * (256 - gone) / 256 * arSm(open) / 256;
    for (Q d = v.L; d < v.L + v.arc + 1; d += Q(0.25_q)) {
      const Q o = v.lat(d);
      if (o > Q(0.6_q) && in0 == Q(100)) in0 = d;
      if (o > Q(4.1_q)) { in1 = d; break; }
    }
  }
  const int left = in.arLeave < 0 ? -in.arLeave : in.arLeave;
  int seen = lanes ? 256 - (gone > in.arTurned ? gone : in.arTurned) - left : 0;   // they go as the car turns off them
  // v4.0, 상허니 (2026-12-28 21:44 "교차로 차선이 따로 붙여 놓은거 같아. 자연스럽게 연결되도록"): where the junction's roads are shown, the road to be taken was
  // a flat piece laid over the end of the straight way until 60 m before it. Now the way itself runs round into it, one ribbon, from the first on
  const bool joined = !split && bends && jal > 8 && jc.roads && jw >= 0 && jw != 2;
  const bool turns = !split && bends && (open || joined);   // v3.5: drawn by ArTurn, the lane's lines with the way
  const int beside = in.arTurned || seen < 0 ? seen - in.arTurned * 2 : seen;   // the other lanes' lines go sooner
  const bool cross = turns && (flat || jc.roads), over2 = jw == 3 && (jc.roads & 16);   // v4.4; over2: another road lies right of the way: its kerb is the junction's
  // v4.7: as the car moves over, the road it leaves goes to the other side with all that belongs to it: lines, bridge, cut (they stood still and faded)
  const Q aside = split && gone ? Q(right ? -1 : 1) * Q(jc.beside ? 4.2_q : jc.ic || jc.down ? 5.7_q : 4.6_q) * gone / 256 : 0.0_q;
  arSide = aside;
  const int first_ = gone >= 48 ? 0 : 256 - gone * 256 / 48; if (split) arNearAl = first_;
  if (lanes) {
    if (cross && jc.roads && jal) { arCross(z, jal, (jc.roads & 4) != 0); arGapAl = in.arTurned >= 40 ? 0 : 256 - in.arTurned * 256 / 40; }
    else if (in.passKind == J_OVER && rise && !in.limitOn && (!bends || (!open && !joined))) bridgeGap(arWallsAt(Q(5) + Q(in.passCm) / 100 * kArMz, rise, -in.passCm));
    else if (eSeen == V_UP) bridgeGap(eGap);
    else if (eSeen == V_UOUT && eA > 7) bridgeGap(upGap);
    else if (jal && jc.beside && (jc.kind == J_OVER || jc.kind == J_UNDER)) {   // the bridge the way does not take stands where the own lane goes on
      const Q bz = jz * 1.25_q < Q(8.5_q) ? 8.5_q : jz * 1.25_q, w = bz * 0.55_q < Q(4.4_q) ? 4.4_q : bz * 0.55_q; const Q g = w + (Q(100) - w) * (256 - jal) / 256;
      if (g < arGapA) arGapA = g;
    }
    arLaneLines(c, al, in.arPhase, cross && jc.roads && jal ? kArEnd : flat && bends ? z - 3.5_q > Q(5) ? z - 3.5_q : 5.0_q : kArEnd, beside > 0 ? 232 * beside / 256 : 0, right ? 1 : -1, in0, in1, 2, turns);
    arCrossNo();
  }
  if (jc.down && split && bends && open) arDown(c, v, right ? 1 : -1, lanes ? kArLaneW / 2 + 0.2_q : 2.61_q, arSm(open) * (256 - gone) / 256);
  else if (jc.ic && split && bends && open && !lanes) arInter(c, v, z, right ? 1 : -1, 2.61_q, arSm(open) * (256 - gone) / 256);   // v4.5
  else if (jc.ic && split && bends && open) arInter(c, v, z, right ? 1 : -1, kArLaneW / 2 + 0.2_q, arSm(open) * (256 - gone) / 256);
  if (!flat && gone < 250) {
    const int al = 232 * (256 - gone) / 256;
    for (int g = -1; g <= 1 && !lanes && !turns; g += 2) {   // turns: they run round with the way (v4.3, below)
      const Q near = 3.9_q;
      const Q w = Q(g) * Q(2.5_q), w2 = Q(g) * Q(2.72_q);
      const bool cut = (g > 0) == right && in0 < Q(100);
      const bool up = in.passKind == J_OVER && !in.limitOn && rise && (!bends || (!open && !joined));   // v4.7: on the bridge: up to the climb's foot, the rail goes on
      const Q foot = up ? arWallsAt(Q(5) + Q(in.passCm) / 100 * kArMz, rise, -in.passCm) : eSeen == V_UP && eStands ? eGap : !jc.beside || !jal ? kArEnd : jz * 0.7_q < Q(4.7_q) ? 4.7_q : jz * 0.7_q;   // v4.4: up to the bridge's foot
      Q to = cut ? in0 : foot;
      if (jal > 128 && jc.roads && !split && z * 0.62_q < to) to = z * 0.62_q;   // v4.1: from there on the junction's own kerbs (arRoads)
      if (to > near) {
        const int n_ = cut ? al * first_ / 256 : al;
        if (n_ > 6) arQuad(c, (w + w2) / 2, near, (w + w2) / 2, to, 0.11_q, WHITE, n_);   // v4.5: round the wheel's bend with the way (on a ramp the straight line lay across it)
      }
      if (cut && in1 < Q(100) && in1 < foot) {           // past it: the line between the two roads
        arQuad(c, (w + w2) / 2, in1, (w + w2) / 2, foot, 0.11_q, WHITE, al);
      }
    }
  }
  if (jal) {
    const int gn = (in.arTurned > gone && jc.roads && !split) ? in.arTurned * 3 / 2 : 2 * (in.arTurned > gone ? in.arTurned : gone); int a = gn >= 256 ? 0 : jal * (256 - gn) / 256;
    const int hard = arSway < 0 ? -arSway : arSway;
    if (hard > 240) a = hard >= 720 ? 0 : a * (720 - hard) / 480;   // v4.3: with the wheel well over the other roads would lie across the way
    if (a > 8 && jc.roads && !split) arRoads(c, jc, jw, z, a, roadL, roadR, right && in.thenTurn != T_NONE && !in.hideNext, in.arTurned && flat ? Q(right ? in.arTurned : -in.arTurned) / 256 * 1.2_q : 0.0_q);
    if (jc.kind) {
      const int b = !jc.beside ? a : gone >= 256 ? 0 : jal * (256 - gone) / 256;
      const Q bz = !jc.beside ? jz : jz * 1.25_q < Q(8.5_q) ? 8.5_q : jz * 1.25_q;
      if (b > 8 && !under) arStructure(c, jc, bz, in.arPhase, way, b, 0.0_q);   // it goes past at the left as the car moves over
    }
  }
  arSide = 0;
  if (!bends || (!open && !joined) || (split && gone >= 250)) {   // v4.7: moved over: straight on
    const ArRibbon r = { 0, 0, 1, split || !bends ? kArEnd : z * 1.25_q, 10000, 0, 1, 0 };   // to the crossing, going out softly
    if (in.passKind == J_OVER && !in.limitOn && rise) arClimb(c, Q(5) + Q(in.passCm) / 100 * kArMz, rise, in.arPhase, way, -in.passCm, lanes ? kArLaneW / 2 : 2.61_q);   // v4.4: still on the bridge, the next turn far ahead
    else { arGoing(c, r, eSeen, eZ, eA, in.arLeave, in.arPhase, way, lanes ? kArLaneW / 2 : 0.0_q); if (eA > 7 && eSeen == V_TIN) { const Junc j = { 0, J_TUNNEL, false, false, false }; arStructure(c, j, eZ, in.arPhase, way, eA); } }
  } else if (split) {
    v.end = kArEnd; v.full = arSm(open) * (256 - gone) / 256;
    if (jal && jc.beside && jc.kind) arUnderBy(c, v);                        // v4.0: its rail shone through the way
    arRoad(c, v, in.arPhase, way);
  } else {
    ArTurn q; ArTurnD s;
    q.set(z, right, in.arTurned, flat ? 0 : jc.roads ? 2 : 1);
    arTurnSteps(q, s);
    // turned in, the new road's end comes into the picture: there it goes out softly
    const Q whole = s.d[kArTurnN] * (1.4_q - 0.4_q * (q.u > 0.33_q ? 1.0_q : q.u * 3)), stub = z * 1.15_q;
    Q end = whole > stub ? stub + (whole - stub) * arSm(open) / 256 : whole, fade = 0;
    int lit = arSm(open);
    if (joined && open < 256) {
      // so far round as the road beside may go (arRoads: clear of the words while it stands beside them), and going out over the new road only
      const Q y = q.ye, rest = y <= Q(60) ? 0.0_q : y >= Q(76) ? 1.0_q : (y - 60) / 16, most = (right ? 62.0_q : 52.0_q) + rest * 100;
      int i = 1;
      while (i < kArTurnN) { const Q o = q.curve(0, arTurnT(i)).x - kArX; if ((o < Q(0) ? Q(0) - o : o) > most) break; i++; }
      const Q near = q.dA + (s.d[i] - q.dA) * (64 + arSm(jal) * 3 / 4) / 256, out = (near - q.dA) * 0.35_q,   // it grows out of the straight way from 300 m on
              f1 = arTurnFade(q, whole);
      const int o = arSm(open);
      end = near + (whole - near) * o / 256;
      fade = out + (f1 - out) * o / 256;
      const int l = arSm(jal) * 3 / 4;
      if (lit < l) lit = l;
    }
    if (lanes && seen > 8) for (int i = 0; i < 2; i++) {   // the own lane's two lines round the bend with it: the kerb's solid, the others as the dashes through a crossing
      const int line = al.own + i;                         // 0 the road's left edge, n its right one
      const bool edge = line == 0 || line == al.n, kerb = line == al.n && right;
      arTurnLine(c, q, s, (i ? 1.34_q : -1.34_q) * (right ? 1 : -1), end, in.arPhase, line == 0 ? Col{ 255, 196, 40, 0 } : WHITE, 232 * seen / 256, kerb ? 0 : edge ? 2 : 1, cross && (!kerb || over2));
    }
    if (!lanes && !flat && in.arTurned < 250)                // v4.3, 상허니 (22:37 "차선은 너무 곧게 뻗었어")
      for (int i = -1; i <= 1; i += 2) arTurnLine(c, q, s, Q(i) * 1.5_q, end, in.arPhase, WHITE, 232 * (256 - in.arTurned) / 256, 0, cross && (!(right && i > 0) || over2));
    arTurnRoad(c, q, s, end, in.arPhase, way, lit, fade);
  }
  const bool roofed = kA > 7 && (kSeen == R_UNDER || kSeen == R_TUNNEL);
  const int marks = roofed ? near < 300 && !waits ? jal : 0 : eStands || eSeen == V_UOUT || eSeen == V_TIN || eSeen == V_FORK ? eA >= 128 ? 0 : 256 - 2 * eA : waits && in.passKind ? 0 : 256;   // v4.0: they stood on the bridge's rail, or among the lights overhead: those go first, from 300 m to the turn on its marks
  // 상허니 (2026-12-31 14:33 "2km전까지는 갈매기 안나와야 해", "OUT표시가 계속 남았어"): the marks and OUT from 2 km before the turn on
  const bool soon = m <= kArSoonM;
  if (soon && !in.hideGulls && marks > 8 && in.arTurned < 128 && gone < 128 && !(jc.beside && at <= 28)) arGulls(c, z, right, flat, in.arReal ? 255 - in.arPhase : in.arPhase, way, split && bends, (256 - 2 * (in.arTurned > gone ? in.arTurned : gone)) * marks / 256, turns ? (kArF * 0.42_q / z).v / 256 * open / 256 : 0, in.turnSign && !in.passKind && !right ? (split ? 33 : 37) : 30);   // (the ground runs towards the car, their light onwards)
  if (soon && p.turn == T_EXIT_R && !((jc.ic || jc.down) && at <= 20)) text(c, FS, 222, 96, "OUT", WHITE);   // v3.2: low, clear of the marks when they are near (at 0 m they lay over it)
  if (soon && p.turn == T_EXIT_L && !((jc.ic || jc.down) && at <= 20)) textRight(c, FS, 54, 96, "OUT", WHITE);
}
inline bool arLineHas(const Inputs &in, bool road) { return in.credit || (road && (in.road[0] || in.dong[0])) || (in.song[0] && !in.hideSong); }
// 상허니 (2026-12-30 18:31 "도로명 노래제목이 하단에 흐르도록 선택할 수 있게 해줘. 번갈아 나오게"): the row of the screen without a route, now for the
// directions too (drawAr). y0: from there on the picture goes out softly for it
inline void arLine(Canvas &c, const Inputs &in, bool road, int y0, bool date = false) {
  // v4.6 (the owner, 2026-12-26 19:13: "정차 안심주행의 노래제목은 도로명, 동네명과 번갈아가면서 나오게 해줘"): one row, the title for 6 s and
  // "road · neighbourhood" for 4, a line too long for the row as long as it takes to run through once. A new song comes at once
  alignas(8) static u32 t0, was;
  alignas(8) static int turn;                      // 0 the song, 1 the place
  const pipart::Font &f = in.credit ? pipart::kFont_song : pipart::kFont_songm;   // v4.4: the credit whole in the row, without running
  const char *place = 0;
  char line[170];
  if (road && (in.road[0] || in.dong[0])) {
    u32 k = 0;
    for (const char *g = in.road; *g && k + 1 < sizeof line; g++) line[k++] = *g;
    if (in.road[0] && in.dong[0] && k + 4 < sizeof line) { line[k++] = ' '; line[k++] = (char)0xC2; line[k++] = (char)0xB7; line[k++] = ' '; }
    for (const char *g = in.dong; *g && k + 1 < sizeof line; g++) line[k++] = *g;
    line[k] = 0;
    place = line;
  }
  if (in.credit) { place = kCredit; g_creditSeen = true; }
  const char *song = in.song[0] && !in.hideSong && !in.credit ? in.song : 0;
  // 상허니 (2027-01-02 19:05 "안심주행 미니맵에 도로명과 노래제목이 번갈아 나오는데 날짜와 시간도 추가로 번갈아 나오게 해줘"): the third: "01.02 토 19:05", 4 s
  char when[24]; const bool day = date && !in.hideDate && !in.credit && in.dateMo > 0 && in.dateD > 0;
  if (day) {
    static const char *const kWd[7] = { "일", "월", "화", "수", "목", "금", "토" };
    u32 k = 0; const auto two = [&](int v) { when[k++] = (char)('0' + v / 10 % 10); when[k++] = (char)('0' + v % 10); };
    two(in.dateMo); when[k++] = '.'; two(in.dateD); when[k++] = ' ';
    if (in.weekday >= 0 && in.weekday < 7) { for (const char *g = kWd[in.weekday]; *g; g++) when[k++] = *g; when[k++] = ' '; }
    two(in.clockH); when[k++] = ':'; two(in.clockM); when[k] = 0;
  }
  u32 h = 0;
  for (const char *g = song ? song : ""; *g; g++) h = h * 131u + (u8)*g;
  if (h != was) { was = h; turn = 0; t0 = g_drawNow; }
  const int room = 198, note = songW(f, "\xe2\x99\xaa ");
  const auto takes = [&](const char *t, int w, u32 least) -> u32 {
    (void)t;
    const u32 run = w > room ? kScrollHoldMs + (u32)(w + kScrollGap) * 1000u / kScrollPxS : 0;
    return run > least ? run : least;
  };
  const char *const it[3] = { song, place, day ? when : 0 }; const int many = (song != 0) + (place != 0) + day;
  if (many > 1 && it[turn]) {
    const u32 d = turn ? takes(it[turn], songW(f, it[turn]), 4000) : takes(song, note + songW(f, song), 6000);
    if (g_drawNow - t0 >= d) { do turn = (turn + 1) % 3; while (!it[turn]); t0 = g_drawNow; }
  } else if (many) for (int i = 0; i < 3 && !it[turn]; i++) { turn = (turn + 1) % 3; t0 = g_drawNow; }
  const char *say = it[turn];
  if (say) {
    const int y1 = y0 + 10, row = W * 4;
    for (int y = y0; y < H; y++)
      for (int x = 0; x < row; x++) { u8 &v = c.px[y * row + x]; v = y >= y1 ? 0 : (u8)(v * (y1 - y) / (y1 - y0 + 1)); }
    const u32 now = g_drawNow;
    if (many > 1) g_drawNow = now - t0;       // a long line begins at its beginning each time
    songLine(c, 40, 137, room, say, "", turn == 1 ? grey(ARDIM) : WHITE, (turn ? 0 : note) + songW(f, say) <= room, f, !turn);
    g_drawNow = now;
  }
}
// v4.1 (the owner, 2026-12-26 14:15: "AR운 잘 되고 있어 차선정도가 하단에 나오는게 좋겠어"; and before, 2026-12-25: "차선을 하단에 별도 표현할 경우에는
// AR은 차선까지 표현할 필요는 없어"): the lanes in a row of their own at the bottom, the same row as in the usual picture and by the same
// rules; nothing of them on the road any more but the own lane's two lines. The road goes out softly above the row
inline void drawAr(Canvas &c, const Inputs &in, const Plan &p) {
  arScene(c, in, p);
  if (in.passKind && in.passKind != J_OVER && in.passKind != J_UNDER && !in.limitOn && in.arLeave > -4 && in.arLeave < 4) {   // v4.4: J_OVER is the way itself (arClimb); nothing while it still swings out of a turn
          // v3.6: the phone is a step further on, the car still goes through it
    const Junc j = { 0, in.passKind, false, false, false };
    arStructure(c, j, Q(5) + Q(in.passCm) / 100 * kArMz, in.arPhase, CYAN, in.passKind == J_TUNNEL ? g_arPassAl : 256);
  }
  // v4.7: where the row comes or goes the way's lower end glides there (0.7 s on, 0.25 s back), it does not jump
  static int slip = 256; static u32 tSlip;
  const bool lanes = p.lanes > 0 && !in.hideLanes && !in.lanesBelow, line = (in.arLine || in.credit) && !lanes && arLineHas(in, true), row = lanes || line;   // the lanes in our picture need the same place: they go first
  static int from = 107;
  if (row) from = lanes ? 107 : 112;
  const u32 dt = g_drawNow - tSlip; tSlip = g_drawNow;
  if (dt == 0 || dt > 1000) slip = row ? 0 : 256;
  else if (row) { slip -= (int)dt * 256 / 250; if (slip < 0) slip = 0; }
  else { slip += (int)dt * 256 / 700; if (slip > 256) slip = 256; }
  if (slip >= 256) return;
  const int y0 = from + arSm(slip) * (147 - from) / 256, y1 = y0 + 10;
  for (int y = y0; y < H; y++)
    for (int x = 0; x < W; x++) {
      u8 *q = c.px + (y * W + x) * 4;
      const int k = y >= y1 ? 0 : (y1 - y) * 256 / (y1 - y0 + 1);
      for (int n = 0; n < 4; n++) q[n] = (u8)(q[n] * k / 256);
    }
  if (lanes) laneRow(c, in, p, 138, 129, false, 200);
  else if (line) arLine(c, in, true, y0);
}
// v4.5 (the owner, 2026-12-26 18:58: "정차 안심주행도 AR모드를 하게 되면 노래제목, 기어단수 정도만 표시되고 AR과 유사한 화면으로 방향만 표시되는 기능과
// 단속정보가 표시"; until then the AR mode without a route showed the usual screens): the same road, bending by the steering wheel, the cameras as in
// the directions; the gear where the turn's sign stands, the song's title in the lanes' row. Nothing else
inline void drawArIdle(Canvas &c, const Inputs &in, const Plan &p0) {
  Plan p = p0;
  p.turn = T_NONE; p.remainM = -1; p.haveEta = false; p.lanes = 0;
  alignas(8) static Inputs q;
  q = in;
  q.cpRouting = false; q.thenTurn = T_NONE; q.hideRoad = q.hideNext = q.hideEta = true; q.arReal = true; q.arLeave = 0;
  arScene(c, q, p);
  arLine(c, in, !in.hideRoad, 112);
  if (!in.hideGear) gearBox(c, in, 14, 10);
}
inline int songW(const pipart::Font &f, const char *s) { int w = 0; while (*s) w += songAdv(f, nextCp(s)); return (w + 63) >> 6; }


// ---- the mini map (v4.3) -------------------------------------------------------------------------------------------------------
// 상허니 (2026-12-31 09:55 "순정 미니맵처럼 만들어 졌으면 해", with two pictures of the factory's): what is to be driven next broad and cream, with a head
// where the turn is done; the way after it and the way behind two fine red lines; an orange disc where to turn; the car an orange triangle, its way always up;
// the other streets grey, going out softly away from the place that matters. Ours: the destination's flag. Only simple shapes: roads.. of minimap.h
const Col MCREAM = { 255, 232, 170, 0 }, MRED = { 222, 52, 34, 0 }, MORANGE = { 255, 120, 40, 0 }, MGREY = { 150, 146, 118, 0 }, MBLACK = { 0, 0, 0, 0 };
struct MapEye {
  int cx, cy, zoom, sn, cs; minimap::P o;                    // px; px x 4096 a metre; of the way that is up, x 4096
  ArPt at(minimap::P p) const {
    const int dx = p.x - o.x, dy = p.y - o.y, r = dx * cs - dy * sn, u = dx * sn + dy * cs;      // 0.1 m x 4096
    const auto px = [&](int v) { return (int)((long long)v * zoom >> 12) / 10; };                                 // px x 4096
    const ArPt q = { Q(cx) + Q::raw(px(r)), Q(cy) - Q::raw(px(u)) }; return q;
  }
};
inline void mapLine(Canvas &c, const ArPt *p, int n, Q w, Col col) {   // any number of points, twelve at a time
  for (int i = 0; i + 1 < n; i += 11) jLine(c, p + i, n - i < 12 ? n - i : 12, w, col, 255);
}
inline void mapDot(Canvas &c, ArPt p, Q r, Col col) {
  const int x = p.x.v >> 8, y = p.y.v >> 8, d = r.v >> 8; if (x < -400 || y < -400 || x > (W + 25) * 16 || y > 144 * 16) return;
  c.rrect(x - d, y - d, d * 2, d * 2, d, col, 255);
}
inline void mapWay(Canvas &c, const MapEye &e, const minimap::View &v, int a, int b, Q w, Col col, bool round) {   // the piece of the way from a to b
  alignas(8) static int mem[(streets::kPts + 2) * 2]; ArPt *const q = (ArPt *)mem; int n = 0;   // (an ArPt array would want a guard, which the unit's libc lacks)
  if (a < 0) a = 0; if (b > v.s[v.n - 1]) b = v.s[v.n - 1]; if (b - a < 5) return;
  Q off = 0.0_q; q[n++] = e.at(v.at(a));
  for (int i = 0; i < v.n; i++) if (v.s[i] > a + 15 && v.s[i] < b - 15) { const ArPt z = e.at(v.p[i]); if (arRoot(z.x - q[n - 1].x, z.y - q[n - 1].y) > 1.2_q) {
    if (n > 1) {                                                         // the point before lies all but on the line from the one before it: one piece, no seam between two
      const Q dx = z.x - q[n - 2].x, dy = z.y - q[n - 2].y, l = arRoot(dx, dy), ex = q[n - 1].x - q[n - 2].x, ey = q[n - 1].y - q[n - 2].y; Q o = l < 0.5_q ? 9.0_q : ex * (dy / l) - ey * (dx / l); if (o < 0) o = 0.0_q - o;
      off = off + o; if (o < 0.3_q && off < 0.7_q) { q[n - 1] = z; continue; } off = 0.0_q;
    }
    q[n++] = z;
  } }
  q[n++] = e.at(v.at(b));
  for (int i = 0; i + 1 < n; i++) {                                     // each piece for itself: as broad all along, also at a sharp corner; a little over its ends, no seam
    const Q dx = q[i + 1].x - q[i].x, dy = q[i + 1].y - q[i].y, l = arRoot(dx, dy); if (l < 0.3_q) continue; const Q g = round ? 0.7_q : 0.0_q, ex = dx / l * g, ey = dy / l * g;
    const ArPt z[2] = { { q[i].x - (i ? ex : 0.0_q), q[i].y - (i ? ey : 0.0_q) }, { q[i + 1].x + (i + 2 < n ? ex : 0.0_q), q[i + 1].y + (i + 2 < n ? ey : 0.0_q) } }; jLine(c, z, 2, w, col, 255);
  }
  // 상허니 (2027-01-02 13:27 "미니맵 안내 품질 높여"): a disc only at the ends and where the way bends by 8 degrees or more; one at each point made the edges wavy
  if (round) for (int i = 0; i < n; i++) {
    if (i && i + 1 < n) {
      const long long ax = q[i].x.v - q[i - 1].x.v >> 4, ay = q[i].y.v - q[i - 1].y.v >> 4, bx = q[i + 1].x.v - q[i].x.v >> 4, by = q[i + 1].y.v - q[i].y.v >> 4, x = ax * by - ay * bx, d = ax * bx + ay * by;
      if (d > 0 && (x < 0 ? -x : x) * 7 < d) continue;
    }
    mapDot(c, q[i], w / 2, col);
  }
}
// x0..y1: the room; everything else on the picture comes after it. true: there is a way on it
inline void mapCam(Canvas &c, ArPt z) {                               // a camera: a white disc with a red ring, as the limit's sign
  const Col dark = { 30, 30, 34, 0 }, white = { 255, 255, 255, 0 }; const Q x = z.x, y = z.y;
  mapDot(c, z, 12.5_q, MBLACK); mapDot(c, z, 11.5_q, RED); mapDot(c, z, 8.8_q, white);
  const int X = x.v >> 8, Y = y.v >> 8; if (X < -400 || Y < -400 || X > (W + 25) * 16 || Y > 144 * 16) return;
  c.rrect(X - 96, Y - 52, 128, 104, 24, dark, 255);
  const ArPt l[3] = { { x + 1.6_q, y }, { x + 6.2_q, y - 3.6_q }, { x + 6.2_q, y + 3.6_q } }; arFill(c, l, 3, dark, 255);
}
inline bool mapScene(Canvas &c, const minimap::Scene &m, int cx, int cy, int yEnd, int camM = -1) {
  const minimap::View &v = *m.v; MapEye e; e.cx = cx; e.cy = cy; e.zoom = m.zoom; e.o = m.car; e.sn = minimap::Mini::sin12(m.head); e.cs = minimap::Mini::sin12(m.head + 1440);
  const bool turn = m.line && v.spot >= 0 && ((v.out > v.spot ? v.out : v.spot) > m.s - 40 || v.then > m.s); const int px1 = 4096 * 10 / (m.zoom > 0 ? m.zoom : 1); const int out1 = v.out > v.spot ? v.out : v.spot; const bool two2 = v.then >= 0 && v.then - m.s < 92 * px1;   // the second turn in the room there is: the way through both
  const int past = two2 ? v.then : out1;
  const ArPt f = !m.line || m.kind == minimap::AHEAD ? e.at({ m.car.x + e.sn * (m.line ? 500 : 0) / 4096, m.car.y + e.cs * (m.line ? 500 : 0) / 4096 }) : e.at(v.at(turn ? v.spot : v.end));
  {  // the streets
    alignas(8) static int mem[512]; ArPt *const q = (ArPt *)mem;
    for (int i = 0; i < v.nr; i++) {
      const int a = v.rs[i], n = v.rs[i + 1] - a; int k = 0; bool in = false; Q x0 = Q(999), x1 = Q(-999), y0 = Q(999), y1 = Q(-999);
      for (int j = 0; j < n && k < 256; j++) { const ArPt z = e.at(v.rp[a + j]); if (z.x < x0) x0 = z.x; if (z.x > x1) x1 = z.x; if (z.y < y0) y0 = z.y; if (z.y > y1) y1 = z.y; if (j && j + 1 < n && arRoot(z.x - q[k - 1].x, z.y - q[k - 1].y) < 1.5_q) continue; q[k++] = z; }
      in = x1 > Q(-4) && x0 < Q(W + 4) && y1 > Q(-4) && y0 < Q(yEnd + 4) && x1 > f.x - 108 && x0 < f.x + 108 && y1 > f.y - 108 && y0 < f.y + 108;
      if (!in || k < 2) continue;
      mapLine(c, q, k, m.zoom < 1200 ? 3.2_q : 4.2_q, MGREY);
      if (v.rw[i]) for (int j = a; j + 1 < a + n; j++) {                  // 상허니 (2027-01-02 19:05): up to its other carriageway: one broad road
        const minimap::P &s0 = v.rq[j], &s1 = v.rq[j + 1]; if (s0.x == minimap::kAlone || s1.x == minimap::kAlone) continue;
        { const minimap::P &p0 = v.rp[j], &p1 = v.rp[j + 1]; const int l = streets::len(p1.x - p0.x, p1.y - p0.y), g = streets::len(s1.x - s0.x, s1.y - s0.y), d = streets::len(s0.x - p0.x, s0.y - p0.y) - streets::len(s1.x - p1.x, s1.y - p1.y); if (g * 2 < l || g > l * 2 || d > 60 || d < -60) continue; }   // they part here
        const ArPt z[4] = { e.at(v.rp[j]), e.at(v.rp[j + 1]), e.at(s1), e.at(s0) }; arFill(c, z, 4, MGREY, 255);
      }
    }
    // out softly from the place that matters: by the square of the way to it, a table instead of a root a pixel
    alignas(8) static u8 t[128]; alignas(8) static bool made; if (!made) { made = true; for (int i = 0; i < 128; i++) { const int d = (int)Canvas::isqrt((u32)i * 100u + 50), k = 294 - d * 256 / 92; t[i] = (u8)(k > 215 ? 215 : k < 0 ? 0 : k); } }
    const int fx = f.x.v >> 12, fy = f.y.v >> 12;
    for (int y = 0; y < H; y++) {
      const int g = y - 128 > 0 ? 0 : 256; (void)g; const int dy = (y - fy) * (y - fy);
      for (int x = 0; x < W; x++) {
        u8 *z = c.px + (y * W + x) * 4; if (!z[3]) continue;
        const int k = (dy + (x - fx) * (x - fx)) / 100, a = k > 127 ? 0 : t[k];
        z[0] = (u8)(z[0] * a >> 8); z[1] = (u8)(z[1] * a >> 8); z[2] = (u8)(z[2] * a >> 8); z[3] = a ? 255 : 0;
      }
    }
  }
  if (m.line) {
    const int px10 = 4096 * 10 / (m.zoom > 0 ? m.zoom : 1);              // 0.1 m a px (10 px: x 10 / 10)
    const int cut = turn && past + 30 * px10 < v.end ? past + 30 * px10 : v.end, from = m.s - 45 * px10;
    const auto two = [&](int a, int b) { mapWay(c, e, v, a, b, 7.0_q, MBLACK, true); mapWay(c, e, v, a, b, 5.0_q, MRED, true); mapWay(c, e, v, a, b + 3 * px10, 1.7_q, MBLACK, false); };
    two(from, m.s); if (cut < v.end) two(cut, v.end);
    mapWay(c, e, v, m.s, cut, 11.5_q, MBLACK, true); mapWay(c, e, v, m.s, cut, 9.0_q, MCREAM, true);   // 상허니 (2026-12-31 17:22 "주행선은 좀더 굵게 주행 화살표도 좀 더 크게"): 7 px, the head 13, the car 12.4 before
    if (cut < v.end || m.kind == minimap::AHEAD || m.kind == minimap::TURN) {          // its head
      const ArPt a = e.at(v.at(cut - 3 * px10)), b = e.at(v.at(cut)); Q dx = b.x - a.x, dy = b.y - a.y, l = arRoot(dx, dy); if (l < 0.3_q) l = 0.3_q; dx = dx / l; dy = dy / l;
      const ArPt h[3] = { { b.x + dx * 11, b.y + dy * 11 }, { b.x - dx - dy * 8.5_q, b.y - dy + dx * 8.5_q }, { b.x - dx + dy * 8.5_q, b.y - dy - dx * 8.5_q } }; arFill(c, h, 3, MCREAM, 255);
    }
    if (turn && v.then >= 0) { const ArPt z = e.at(v.at(v.then)); mapDot(c, z, 6.0_q, MCREAM); mapDot(c, z, 3.8_q, MBLACK); mapDot(c, z, 3.0_q, MORANGE); }   // the next one, smaller
    if (turn && v.out <= v.spot && v.spot > m.s - 40) { const ArPt z = e.at(v.at(v.spot)); mapDot(c, z, 8.0_q, MCREAM); mapDot(c, z, 5.4_q, MBLACK); mapDot(c, z, 4.6_q, MORANGE); }
  }
  if ((m.line && m.kind == minimap::END) || (!m.line && m.there && m.pin.x < (1 << 24))) {   // the destination's flag; v4.3: also without a way to it
      const ArPt z = e.at(m.line ? v.at(v.end) : m.pin); const int x = z.x.v >> 12, y = z.y.v >> 12;
      if (x > -10 && x < W + 10 && y > -5 && y < yEnd + 25) {
        mapDot(c, z, 5.5_q, MCREAM); mapDot(c, z, 3.2_q, MRED);
        const int s = x > W - 26 ? -1 : 1; const Col dark = { 40, 38, 32, 0 }, white = { 255, 250, 235, 0 };
        for (int j = y - 26; j < y - 3; j++) { c.put(x - 1, j, MCREAM, 65025); c.put(x, j, MCREAM, 65025); }
        for (int j = 0; j < 12; j++) for (int i = 0; i < 20; i++) c.put(s > 0 ? x + i : x - 1 - i, y - 26 + j, (i / 4 + j / 4) & 1 ? dark : white, 65025);
      }
  }
  if (m.line && camM >= 0 && m.s + camM * 10 <= v.s[v.n - 1] && m.s + camM * 10 <= v.end + 300) mapCam(c, e.at(v.at(m.s + camM * 10)));   // 상허니 (2026-12-31 17:23)
  {  // the car
    const Q x = Q(cx), y = Q(cy); const ArPt b[3] = { { x, y - 13.8_q }, { x + 10.4_q, y + 7.6_q }, { x - 10.4_q, y + 7.6_q } }, a[3] = { { x, y - 11 }, { x + 8.4_q, y + 6.3_q }, { x - 8.4_q, y + 6.3_q } };
    arFill(c, b, 3, MBLACK, 255); arFill(c, a, 3, MORANGE, 255);
  }
  return m.line;
}
inline void mapOut(Canvas &c, int x0, int y0, int x1, int y1) {       // a place for words: what lies there goes, softly over 6 px
  for (int y = y0 - 6 < 0 ? 0 : y0 - 6; y < y1 + 6 && y < H; y++) for (int x = x0 - 6 < 0 ? 0 : x0 - 6; x < x1 + 6 && x < W; x++) {
    const int a = x < x0 ? x0 - x : x >= x1 ? x - x1 + 1 : 0, b = y < y0 ? y0 - y : y >= y1 ? y - y1 + 1 : 0, d = a > b ? a : b, k = d * 256 / 7; u8 *z = c.px + (y * W + x) * 4;
    for (int n = 0; n < 4; n++) z[n] = (u8)(z[n] * k >> 8);
  }
}
// 상허니 (2027-01-02 19:05 "목적지까지 거리표시가 우측 하단에 나오다 보니 미니맵의 우회전 경로가 글자에 가려져서 안보였어 ... 우측 상단으로 바꿔도 문제가 없는지 확인해줘"): the
// metres at the top right; where the way or the destination lies there, at the first other place that is free, and they stay there until it is not. The
// places: 0 top right, 1 bottom right, 2 bottom left, 3 top left (not beside a camera's sign)
struct MapSpot { short x0, y0, x1, y1; };
inline int mapRoom(const minimap::Scene &m, int cx, int cy, const MapSpot *b, int n) {
  alignas(8) static int was; alignas(8) static u32 tWas; if (!tWas || g_drawNow - tWas > 2000 || was >= n) was = 0; tWas = g_drawNow ? g_drawNow : 1;
  MapEye e; e.cx = cx; e.cy = cy; e.zoom = m.zoom; e.o = m.car; e.sn = minimap::Mini::sin12(m.head); e.cs = minimap::Mini::sin12(m.head + 1440);
  int hit[4] = { 0, 0, 0, 0 }; const auto look = [&](ArPt z, int k, int by) { const int x = z.x.v >> 12, y = z.y.v >> 12; for (int i = 0; i < n; i++) if (x > b[i].x0 - k && x < b[i].x1 + k && y > b[i].y0 - k && y < b[i].y1 + k) hit[i] += by; };
  const minimap::View &v = *m.v; const int px1 = 4096 * 10 / (m.zoom > 0 ? m.zoom : 1);
  if (m.line) for (int s = m.s; s <= v.end + 9 * px1; s += 5 * px1) look(s <= v.end ? e.at(v.at(s)) : [&] { const ArPt a = e.at(v.at(v.end - 3 * px1)), z = e.at(v.at(v.end)); const ArPt q = { z.x + (z.x - a.x) * 3, z.y + (z.y - a.y) * 3 }; return q; }(), 6, 1);
  if (m.line && m.kind == minimap::END) look(e.at(v.at(v.end)), 20, 4);
  if (!m.line && m.there && m.pin.x < (1 << 24)) look(e.at(m.pin), 20, 4);
  if (!hit[was] || (was && hit[was] < 2 && hit[0])) return was;
  int o = was; for (int i = 0; i < n; i++) if (hit[i] < hit[o] || (hit[i] == hit[o] && i < o)) o = i;
  return was = o;
}
inline void mapNumber(Canvas &c, int xr, int base, int m, const pipart::Font &f, bool home, int xl = -1, bool top = false) {   // the metres, up to xr (xl >= 0: from there); home: they are the destination's; top: base is the upper edge
  char a[12]; const char *u = distStr(a, m); Run r[2] = { { a, &f, MCREAM, 2 }, { u, &FXS, MCREAM, 0 } }; const int w = runsW(r, 2), hw = home ? songW(pipart::kFont_songm, "\xeb\xaa\xa9\xec\xa0\x81\xec\xa7\x80") : 0;
  if (top) base += f.cap + (home ? 20 : 1);
  if (xl >= 0) xr = xl + (w > hw ? w : hw);
  mapOut(c, xr - (w > hw ? w : hw) - 2, base - f.cap - (home ? 21 : 2), xr + 8, base + 3);
  runs(c, r, 2, xr - w, base);
  if (home) songLine(c, xr - hw, base - f.cap - 6, hw + 4, "\xeb\xaa\xa9\xec\xa0\x81\xec\xa7\x80", "", grey(LANE), false, pipart::kFont_songm, false);
}
// in the usual and the AR mode, in their place while the turn or the destination is near: the map, the metres, the lanes
inline void drawMap(Canvas &c, const Inputs &in, const Plan &p) {
  const bool lanes = p.lanes > 0 && !in.hideLanes && !in.lanesBelow; const int bot = lanes ? 114 : 147;
  mapScene(c, *in.map, 144, lanes ? 98 : 124, bot);
  if (lanes) { mapOut(c, 0, 118, W, H); laneRow(c, in, p, 138, 129, false, 200); }
  if (in.limitOn) { mapOut(c, 0, 0, 14 + limitW(in) + 2, 60); limitBadge(c, in, 14, 5); }   // v4.3: near the destination a camera does not take the map away
  const bool home = in.map->there || in.map->kind == minimap::END;
  // 상허니 (2026-12-31 17:57 "우측 가려지는 부분 때문에 M 표시가 잘려"): at the bottom 266 and 141 before; the HUD's glass ends at seenTo()
  const int base = lanes ? 112 : 137, xr = lanes ? 256 : 236, h = home ? 42 : 24;
  const MapSpot at[4] = { { 198, 4, 268, (short)(6 + h) }, { (short)(xr - 68), (short)(base - h), (short)(xr + 4), (short)(base + 3) }, { (short)(lanes ? 12 : 38), (short)(base - h), (short)(lanes ? 84 : 110), (short)(base + 3) }, { 12, 4, 82, (short)(6 + h) } };
  const int k = mapRoom(*in.map, 144, lanes ? 98 : 124, at, in.limitOn ? 3 : 4);
  // 상허니 (the drive to 샛별 of 2026-12-31 played again, 13:50:34): the turn is driven, its map stands for 25 m more, and the metres beside it were the next step's already: none then
  if (!home && in.map->line && in.map->kind == minimap::TURN && in.map->v->spot >= 0 && p.remainM > (in.map->v->spot - in.map->s > 0 ? (in.map->v->spot - in.map->s) / 10 : 0) + 80) return;
  mapNumber(c, k == 1 ? xr : 266, k == 0 || k == 3 ? 5 : base, home ? in.map->left : p.remainM < 0 ? 0 : p.remainM, FM, home, k == 2 ? lanes ? 14 : 40 : k == 3 ? 14 : -1, k == 0 || k == 3);
}
// the mini map mode: the map all the way; the turn's sign and its metres at the left, the lanes or the street and the song in the row at the bottom
inline void drawMapMode(Canvas &c, const Inputs &in, const Plan &p, bool guide) {
  const bool lanes = guide && p.lanes > 0 && !in.hideLanes && !in.lanesBelow, date = !guide && !in.hideDate && in.dateMo > 0, words = !lanes && (date || arLineHas(in, !in.hideRoad)), row = lanes || words;
  const bool line = in.map && in.map->line, wide = !guide; const int bot = row ? 112 : 147;
  if (in.map) mapScene(c, *in.map, wide ? 144 : 176, line ? (row ? 98 : 124) : bot / 2 + 4 + ((row ? 98 : 124) - bot / 2 - 4) * in.map->low / 256, bot, in.camM);
  if (guide) mapOut(c, 0, 0, 82, H);
  const bool cam = in.limitOn;
  if (cam) { mapOut(c, 0, 0, 14 + limitW(in) + 2, 60); limitBadge(c, in, 14, 5); }
  // 상허니 (2026-12-31 17:18 "왼쪽에 표시되는 화살표는 일반모드와 동일한 규칙을 적용. 크기도 지금의 80%수준으로"): straight on until 1 km before the turn (500 m under
  // 50 km/h), as drawGuide; the metres are the turn's all the while
  alignas(8) static FarOff fo; static u32 tFar;
  const bool far = guide && p.fromCp && fo.step(!tFar || g_drawNow - tFar > 5000, p.turn, p.remainM, in.speed); if (guide) tFar = g_drawNow;
  const int turn = far ? (int)T_STRAIGHT : p.turn;
  alignas(8) static Inputs plain;
  if (far) { plain = in; plain.jHeld = false; plain.junc[0] = 0; plain.cpLanes = 0; plain.cpTurn = T_STRAIGHT; plain.destSide = 0; }
  if (guide && p.turn != T_NONE) {
    if (cam) {                                                         // the camera has the turn's place; the turn small at the right
      mapOut(c, 212, 0, W, 52); const int sm = turnMask(turn, true); c.mask(sm, 240, 18, WHITE, 255);
      if (p.remainM >= 0) arDist(c, 240, 50, p.remainM, FSD, WHITE, 1);
    } else {
      mainGlyph(c, far ? plain : in, turn, 17, 70, 14, 46, 0);
      if (p.remainM >= 0) { char b[12]; const char *u = distStr(b, p.remainM); const pipart::Font &f = p.remainM >= 1000 ? FS : FM; Run r[2] = { { b, &f, WHITE, 2 }, { u, &FXS, WHITE, 0 } }; runs(c, r, 2, 43 - runsW(r, 2) / 2, 92); }
    }
  }
  if (!guide && !in.hideGear) gearBox(c, in, 14, cam ? 70 : 10);
  if (guide && in.map && in.map->kind == minimap::END) {               // at the top right too; under the turn's small sign where a camera has the turn's place
    const int y = cam && p.turn != T_NONE ? 56 : 4, b = row ? bot - 4 : 137, r = row ? 256 : 236;
    const MapSpot at[3] = { { 204, (short)y, 268, (short)(y + 40) }, { (short)(r - 62), (short)(b - 38), (short)(r + 4), (short)(b + 3) }, { 88, (short)(b - 38), 152, (short)(b + 3) } };
    const int k = mapRoom(*in.map, 176, row ? 98 : 124, at, 3);
    mapNumber(c, k ? r : 266, k ? b : y + 1, p.turn == T_ARRIVE && p.remainM >= 0 ? p.remainM : in.map->left, FS, true, k == 2 ? 90 : -1, !k);
  }
  if (row) { mapOut(c, 0, 118, W, H); if (lanes) laneRow(c, in, p, 138, 129, false, 200); else arLine(c, in, !in.hideRoad, 112, date); }
}

// ---- one picture ----------------------------------------------------------------------------------------------------------------
const int kEdge = 2 * K;   // v3.8
inline Screen draw(u8 *rgba, const Inputs &in) {
  Canvas c; c.px = rgba; c.clear();
  const Plan p = decide(in);
  switch (p.screen) {
    case S_REVERSE: {
      drawReverse(c, in);
      // v2.4 (car 2026-12-21 23:09: the bottom ~25 px are under the HUD's red line): the whole reverse picture up 14 px, the rear
      // sensors' arcs above the line (the front arcs' top edge, empty space, goes)
      const int sh = 3 * K, row = W * 4;   // v2.4: 3 (all screens 3 px lower; this one stays about 3 px over the line); v3.1: 4 (the traced line is lower than first thought; the front arcs keep their top)
      for (int i = 0; i < (H - sh) * row; i++) rgba[i] = rgba[i + sh * row];
      for (int i = (H - sh) * row; i < H * row; i++) rgba[i] = 0;
      break;
    }
    case S_WARNING: drawWarning(c, in); break;
    case S_GUIDE:   if (in.mapMode && in.map) drawMapMode(c, in, p, true); else if (in.map && (!in.limitOn || in.map->there)) drawMap(c, in, p); else if (in.ar) drawAr(c, in, p); else drawGuide(c, in, p); break;
    case S_IDLE:    if (in.mapMode && in.map) drawMapMode(c, in, p, false); else if (in.idRoad) drawArIdle(c, in, p); else drawIdle(c, in); break;
    default:        if (in.idRoad) drawArIdle(c, in, p); else drawParked(c, in); break;
  }
  if (p.screen != S_REVERSE) {
    // v2.4 (the owner, car 2026-12-22 09:44: "3px로 전체적으로 내려서 맞추자"; the top row went dim): the whole picture 3 px lower,
    // its bottom about 3 px over the HUD's red line
    const int sh = 3 * K, row = W * 4;
    for (int i = H * row - 1; i >= sh * row; i--) rgba[i] = rgba[i - sh * row];
    for (int i = 0; i < sh * row; i++) rgba[i] = 0;
  }
  // v3.8 (the owner, 2026-12-27 14:06: "오른쪽 2px 상단 2px는 표시 안하는 영역으로 해줘"): nothing is shown in the two columns at the right and the two
  // rows at the top, on any screen (black = no light in the HUD). No word reaches them; the AR road that runs out of the picture ends there
  for (int i = 0; i < kEdge * W * 4; i++) rgba[i] = 0;
  for (int y = kEdge; y < H; y++)
    for (int i = (W - kEdge) * 4; i < W * 4; i++) rgba[y * W * 4 + i] = 0;
  return p.screen;
}

}  // namespace pipdraw
