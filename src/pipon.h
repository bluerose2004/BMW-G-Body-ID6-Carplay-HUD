// CPA_own v5.0: our own picture in the G30 windscreen HUD through the "IC High" picture-in-picture.
//
//   CPA_PIP_RUN=1 LD_PRELOAD=libcpprobe.so /bin/cat      (boot.sh, once a boot, only with the menu's kombi_pip; never returns)
//
// The plumbing (pip.h, pipscreen.h and the open / keep / close steps below) is NEXTHUD's, used here for personal, noncommercial use:
//   Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (https://github.com/Sq00ky/Supra-iDrive6-Android-Auto)
//   SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// The picture is ours: pipdraw.h with the baked atlas pipart.h (Inter / Pretendard glyphs, SIL OFL; the car and the arrows our own).
//
// What it reads (nothing of the car's is changed by reading):
//   /dev/shmem/carplaymenu-cds   the HMI plugin's CDS values (cpm.cpp cdsWrite, at a change, 10 a second at most): gear, RPM, speed,
//                                turn signal, parking sensors
//   /dev/shmem/cpa-pip.state     the mm-ipod worker's (rgkombi.cpp pipWrite): the iPhone's guidance, whether the BMW navigation guides
//   the unit's clock             date and time (KST)
// What it writes: /dev/shmem/cpa-pip.alive (its nowMs, 4 a second while it shows: the KOMBI worker's CarPlay arrows step aside),
//   /dev/shmem/cpa-pip.log (the USB log copy takes it).
// When it shows: the switch on, CarPlay connected (the state file fresh) and no BMW route (that route owns the guidance). Like
// NEXTHUD: a refused open is tried again after 10 s, 30 s, then every 5 minutes, after 6 in a row not again this boot.
// The guard (boot.sh): pip_try is made before this starts and removed by it after 60 s shown or 60 s alive; a boot that finds it
// still there makes pip_off and does not start it again (the menu, the USB update, the logs and the uninstall never depend on this).
#pragma once
#include "pip.h"
#include "pipscreen.h"
#include "pipdraw.h"
#include "roadkind.h"
#include "piprules.h"
#include "pipside.h"
#include "pipbelow.h"
#include "camlead.h"

extern "C" {
int open(const char *, int, ...);
long read(int, void *, unsigned long);
long write(int, const void *, unsigned long);
int unlink(const char *);
int snprintf(char *, unsigned long, const char *, ...);
}

namespace pipon {
using namespace pip;

const char *const kLog = "/dev/shmem/cpa-pip.log";
const char *const kAliveF = "/dev/shmem/cpa-pip.alive";
const char *const kArrowF = "/dev/shmem/carplaymenu-kombi.shown";   // RG_KOMBI_MARKER (rgview.h): the CarPlay arrows' mark
const char *const kStateF = "/dev/shmem/cpa-pip.state";
const char *const kCarF = "/dev/shmem/carplaymenu-cds";
const char *const kCfgDirs[2] = { "/var/opt/hmi/data/rw/carplaymenu", "/fs/sda1/opt/hmi/data/ID5/carplaymenu" };

struct alignas(8) Ts { long sec, nsec; };
alignas(8) int (*g_clock)(int, Ts *) = 0;
alignas(8) u32 g_logBytes;

u32 nowMs() {
  alignas(8) static Ts t;
  if (!g_clock || g_clock(2, &t))
    return 0;
  return (u32)t.sec * 1000u + (u32)t.nsec / 1000000u;
}
u32 epochSec() {
  alignas(8) static Ts t;
  if (!g_clock || g_clock(0, &t))
    return 0;
  return (u32)t.sec;
}
void sleepMs(u32 ms) { usleep(ms * 1000); }

// v3.2 (the owner, 2026-12-27: the PiP's log of the drive was gone after the update's restart): every line also goes to
// kCfgDirs/logs/cpa-pip.log on the disk. boot.sh turns it into .1 .. .4 at every boot (it also makes the folder), usb.sh copies them all.
// At kPipKeptMax the file becomes .old and a new one starts, so the newest lines are always there; six files, 3 MB at most.
const long kPipKeptMax = 512L * 1024;
alignas(8) long g_pipKept = -1;  // -1: size not known yet (a second run in the same boot goes on in the same file); -2: no more this boot
alignas(8) long (*g_keepSeek)(int, long, int) = 0;
alignas(8) int (*g_keepRename)(const char *, const char *) = 0;
void keepPip(const char *ts, u32 tn, const char *s, u32 n) {
  if (g_pipKept == -2)
    return;
  if (!g_keepRename) {  // through dlsym: the library asks the unit for nothing new at its start
    void *h = dlopen("libc.so.3", 2);
    g_keepSeek = h ? (long (*)(int, long, int))dlsym(h, "lseek") : 0;
    g_keepRename = h ? (int (*)(const char *, const char *))dlsym(h, "rename") : 0;
    if (!g_keepSeek || !g_keepRename) { g_pipKept = -2; return; }
  }
  alignas(8) char p[160], q[168];
  int fd = -1;
  for (int i = 0; i < 2 && fd < 0; i++) {
    snprintf(p, sizeof p, "%s/logs/cpa-pip.log", kCfgDirs[i]);
    fd = open(p, 0x109, 0666);  // O_WRONLY|O_CREAT|O_APPEND; no folder (an install under way): this line stays in RAM only
  }
  if (fd < 0)
    return;
  if (g_pipKept < 0) {
    const long z = g_keepSeek(fd, 0, 2 /* SEEK_END */);
    g_pipKept = z > 0 ? z : 0;
  }
  if (g_pipKept + (long)(tn + n + 1) > kPipKeptMax) {
    close(fd);
    snprintf(q, sizeof q, "%s.old", p);
    fd = g_keepRename(p, q) == 0 ? open(p, 0x301, 0666) : -1;
    if (fd < 0) { g_pipKept = -2; return; }  // cannot roll: nothing more on the disk this boot
    g_pipKept = 0;
  }
  if (tn)
    write(fd, ts, tn);
  write(fd, s, n);
  write(fd, "\n", 1);
  close(fd);
  g_pipKept += tn + n + 1;
}
void logLine(const char *s) {
  u32 n = 0;
  while (s[n])
    n++;
  alignas(8) char ts[24];
  int tn = 0;
  if (u32 e = epochSec()) {
    u32 d = (e + 9 * 3600) % 86400u;
    tn = snprintf(ts, sizeof ts, "%02u:%02u:%02u ", d / 3600u, d / 60u % 60u, d % 60u);
  }
  keepPip(ts, tn > 0 ? (u32)tn : 0, s, n);
  int flags = g_logBytes > 1024 * 1024 ? 0x301 : 0x109;  // O_WRONLY|O_CREAT|O_TRUNC past 1 MB, else O_APPEND
  if (flags == 0x301)
    g_logBytes = 0;
  int fd = open(kLog, flags, 0666);
  if (fd < 0)
    return;
  if (tn > 0)
    write(fd, ts, (unsigned long)tn);
  write(fd, s, n);
  write(fd, "\n", 1);
  close(fd);
  g_logBytes += n + 10;
}
int readFile(const char *path, char *buf, u32 cap) {
  int fd = open(path, 0);
  if (fd < 0)
    return -1;
  u32 n = 0;
  while (n + 1 < cap) {
    long r = read(fd, buf + n, cap - 1 - n);
    if (r <= 0)
      break;
    n += (u32)r;
  }
  close(fd);
  buf[n] = 0;
  return (int)n;
}
bool cfgHas(const char *name) {
  alignas(8) char p[160], b[4];
  for (int i = 0; i < 2; i++) {
    snprintf(p, sizeof p, "%s/%s", kCfgDirs[i], name);
    if (readFile(p, b, sizeof b) >= 0)
      return true;
  }
  return false;
}
void alive(u32 now) {  // 12 bytes written over the old (no truncation: the worker never reads an empty file)
  alignas(8) char b[16];
  snprintf(b, sizeof b, "%-11u\n", now ? now : 1);
  int fd = open(kAliveF, 0x101, 0666);
  if (fd < 0)
    return;
  write(fd, b, 12);
  close(fd);
}

// ---- the inputs ---------------------------------------------------------------------------------------------------------------------
int toInt(const char *&s) {
  int sign = 1, v = 0;
  if (*s == '-') { sign = -1; s++; }
  while (*s >= '0' && *s <= '9')
    v = v * 10 + (*s++ - '0');
  return sign * v;
}
// the value after "<key>" in a CDS line: its first number
const char *lineOf(const char *b, const char *key) {
  u32 k = 0;
  while (key[k]) k++;
  for (const char *l = b; *l;) {
    bool m = true;
    for (u32 i = 0; i < k && m; i++) m = l[i] == key[i];
    if (m && l[k] == ' ')
      return l + k + 1;
    while (*l && *l != '\n') l++;
    if (*l) l++;
  }
  return 0;
}
int firstNum(const char *v, int dflt) {
  if (!v) return dflt;
  while (*v && *v != '\n' && !(*v >= '0' && *v <= '9') && *v != '-') v++;
  if (!*v || *v == '\n') return dflt;
  return toInt(v);
}
int nums(const char *v, int *out, int max) {  // every number on the line, in order
  int n = 0;
  while (v && *v && *v != '\n' && n < max) {
    if ((*v >= '0' && *v <= '9') || (*v == '-' && v[1] >= '0' && v[1] <= '9')) {
      // a digit inside a key ("left1") is not a value: values come after ':'
      const char *q = v - 1;
      bool val = *q == ':' || *q == ' ' || *q == '[' || *q == ',';
      int x = toInt(v);
      if (val) out[n++] = x;
      continue;
    }
    v++;
  }
  return n;
}

struct Car { int steer, wheel; int gear, rpm, speed, signal, pdcStatus, parkBrake, guidance; int rear[8], front[8]; u32 t; bool any; char mmTitle[96], mmArtist[96]; int mmSource; char street[64], croad[64]; int tempX10, mode; bool tempOk; int cmS, headE4; int key; int nm; bool nmOk; int gLat, gLon; bool gOk; u32 spd; };
alignas(8) int g_arTurn;   // v3.5, 상허니: AR: this turn's arrow: 0 nothing chosen (with the chevrons off, as up to v3.4), 1 off, 2 on
alignas(8) bool g_noPark, g_noDate, g_noRoad, g_noLanes, g_noSong, g_noRpm, g_limitTest, g_low, g_lowIdle, g_noSport, g_sportFirst, g_noG, g_ar, g_noNext, g_noEta, g_noBar, g_noGear, g_arNoLanes, g_arNoGulls, g_arStill, g_arNoNext, g_arNoEta, g_arNoRoad, g_arNoReal, g_noLead, g_noSolo, g_arNoBend, g_idleAr, g_parkAr;  // v2.3: pip_limit_test  // v2.1: the menu's pip_lanes_off / pip_song_off / pip_rpm_off
// v3.6, 상허니: the lanes under our picture (pipbelow.h): the menu's switch, refused this session, the row as composed last
alignas(8) bool g_smallTurn;    // kombi_pip_turn_small, 상허니 (2026-12-31 05:34 "일반모드 경로안내 이번 화살표가 좀 큰거 같아 … 70%수준으로 줄일 수 있는 옵션")
alignas(8) bool g_below, g_belowNo, g_arLine;   // g_arLine: kombi_ar_line, 상허니 (2026-12-30 18:31)
alignas(8) int g_belowN, g_belowTake[8], g_belowNa[8], g_belowDir[8][3];
alignas(8) pipbelow::Pace g_belowPace;
inline bool belowOn() { return g_below && !g_belowNo; }
alignas(8) bool g_bmw;  // v5.5: a BMW route, held 90 s after its last sign (pipon::run)

// v5.4: a JSON string's value after "key": on this line, into d (UTF-8; \" \\ \/ and \uXXXX undone), "" when there is none
void jsonStr(const char *line, const char *key, char *d, u32 cap) {
  d[0] = 0;
  if (!line) return;
  u32 k = 0;
  while (key[k]) k++;
  for (const char *q = line; *q && *q != '\n'; q++) {
    if (*q != '"') continue;
    bool m = true;
    for (u32 i = 0; i < k && m; i++) m = q[1 + i] == key[i];
    if (!m || q[1 + k] != '"') continue;
    const char *v = q + 2 + k;
    while (*v == ' ' || *v == ':') v++;
    if (*v != '"') return;
    v++;
    u32 n = 0;
    while (*v && *v != '"' && *v != '\n' && n + 4 < cap) {
      if (*v == '\\' && v[1]) {
        v++;
        if (*v == 'u') {
          u32 c = 0;
          int i = 1;
          for (; i <= 4; i++) {
            char h = v[i];
            int x = h >= '0' && h <= '9' ? h - '0' : h >= 'a' && h <= 'f' ? h - 'a' + 10 : h >= 'A' && h <= 'F' ? h - 'A' + 10 : -1;
            if (x < 0) break;
            c = c * 16 + (u32)x;
          }
          if (i <= 4) { v++; continue; }
          v += 5;
          if (c < 0x80) d[n++] = (char)c;
          else if (c < 0x800) { d[n++] = (char)(0xC0 | c >> 6); d[n++] = (char)(0x80 | (c & 0x3F)); }
          else { d[n++] = (char)(0xE0 | c >> 12); d[n++] = (char)(0x80 | (c >> 6 & 0x3F)); d[n++] = (char)(0x80 | (c & 0x3F)); }
          continue;
        }
        d[n++] = *v == 'n' ? ' ' : *v;
        v++;
        continue;
      }
      d[n++] = *v++;
    }
    d[n] = 0;
    return;
  }
}
// v4.4: the number after "key": on this line, times scale (1 or 10000: up to four decimals kept); -1 when there is none
int keyNum(const char *line, const char *key, int scale) {
  u32 k = 0;
  while (key[k]) k++;
  for (const char *q = line; q && *q && *q != '\n'; q++) {
    if (*q != '"') continue;
    u32 i = 0;
    while (i < k && q[1 + i] == key[i]) i++;
    if (i < k || q[1 + k] != '"' || q[2 + k] != ':') continue;
    const char *v = q + 3 + k;
    while (*v == ' ') v++;
    if (*v < '0' || *v > '9') return -1;
    int n = 0;
    while (*v >= '0' && *v <= '9' && n < 20000) n = n * 10 + (*v++ - '0');
    if (scale == 1) return n;
    int f = 0, m = 1000;
    if (*v == '.')
      for (v++; m && *v >= '0' && *v <= '9'; v++, m /= 10) f += (*v - '0') * m;
    return n * 10000 + f;
  }
  return -1;
}
alignas(8) Car g_car;
alignas(8) pipside::Side g_side;   // v4.4: what stands beside the car
// every round, whatever is on the screen: what the side sensors saw on the way in is what the doors show in R
void sideStep(u32 now) {
  const Car &c = g_car;
  const bool pdc = c.any && (c.pdcStatus == 1 || c.gear == 2);
  pipside::In i;
  i.now = now;
  i.gear = c.gear;
  i.cmS = c.any ? c.cmS : -1;
  i.headE4 = c.headE4;
  i.front[0] = pdc ? c.front[0] : 255; i.front[1] = pdc ? c.front[7] : 255;
  i.rear[0] = pdc ? c.rear[0] : 255; i.rear[1] = pdc ? c.rear[7] : 255;
  g_side.step(i);
  // for the first drives: each value it worked with, and each time a point worked out came to the other sensor, said against seen
  alignas(8) static u32 lines, checks, tChk;
  alignas(8) static int last[10];
  if (g_side.check.on && checks < 200 && now - tChk >= 1000) {
    tChk = now;
    checks++;
    alignas(8) char m[140];
    snprintf(m, sizeof m, "pip: side check: %s %s: worked out %d cm, the sensor %d cm", g_side.check.side ? "right" : "left",
             g_side.check.end ? "rear" : "front", g_side.check.said, g_side.check.seen);
    logLine(m);
  }
  if (!pdc || lines >= 1200) return;
  const int cur[10] = { c.gear, c.cmS, c.headE4, i.front[0], i.front[1], i.rear[0], i.rear[1], g_side.door(0, 0), g_side.door(1, 0),
                        g_side.door(0, 1) * 1000 + g_side.door(1, 1) };
  bool same = true;
  for (int k = 0; k < 10; k++) { same = same && last[k] == cur[k]; last[k] = cur[k]; }
  if (same) return;
  lines++;
  alignas(8) char m[200];
  snprintf(m, sizeof m, "pip: side: t %u gear %d %d cm/s head %d front %d %d rear %d %d doors L %d %d R %d %d", now, cur[0], cur[1], cur[2],
           cur[3], cur[4], cur[5], cur[6], cur[7], g_side.door(0, 1), cur[8], g_side.door(1, 1));
  logLine(m);
}
alignas(8) bool g_carStale;
alignas(8) u32 g_carAt;  // v5.6: when the menu plugin last wrote the values (its clock is ours), 0 = never
// v2.5: "key":-1.23 (m/s2) on this line as hundredths of a g; under 0.03 g = 0, so a standing car does not post pictures
// v4.5: {"steeringWheel":{"angle":-6.3,"speed":65535.0,"error":0}}: tenths of a degree, + to the left; kNoSteer = none
const int kNoSteer = -100000;
int steerOf(const char *l) {
  const char *k = "\"angle\":";
  for (; l && *l && *l != '\n'; l++) {
    u32 i = 0;
    while (k[i] && l[i] == k[i]) i++;
    if (k[i]) continue;
    const char *q = l + i;
    const bool neg = *q == '-';
    if (neg) q++;
    if (*q < '0' || *q > '9') return kNoSteer;
    int v = 0;
    while (*q >= '0' && *q <= '9' && v < 10000) v = v * 10 + (*q++ - '0');
    v = v * 10 + (*q == '.' && q[1] >= '0' && q[1] <= '9' ? q[1] - '0' : 0);
    return v > 9000 ? kNoSteer : neg ? -v : v;    // 65535 = not valid; two and a half turns are the most
  }
  return kNoSteer;
}
bool accOf(const char *l, const char *key, int &out) {
  u32 k = 0;
  while (key[k]) k++;
  for (; *l && *l != '\n'; l++) {
    if (*l != '"') continue;
    u32 i = 0;
    while (i < k && l[1 + i] == key[i]) i++;
    if (i < k || l[1 + k] != '"' || l[2 + k] != ':') continue;
    const char *q = l + 3 + k;
    const bool neg = *q == '-';
    if (neg) q++;
    if (*q < '0' || *q > '9') return false;
    int v = 0;
    while (*q >= '0' && *q <= '9' && v < 100000) v = v * 10 + (*q++ - '0');
    if (v > 25) return false;
    v *= 100;
    if (*q == '.' && q[1] >= '0' && q[1] <= '9') {
      v += (q[1] - '0') * 10;
      if (q[2] >= '0' && q[2] <= '9') v += q[2] - '0';
    }
    v = (v * 100 + 490) / 981;
    out = v < 3 ? 0 : neg ? -v : v;
    return true;
  }
  return false;
}
// v2.6: the drive's highest G: from the switch-on (keyPosition to 10) to the next one, or until the menu's row is unticked. In memory
// only. A single bump in the road does not count: of two values one after the other the lower one is taken
struct GTop { int v, lat, lon, pt, pLat, pLon; };
alignas(8) GTop g_top;
void gTop(const Car &c, int keyWas) {
  if (g_noG || (keyWas != 10 && c.key == 10)) memset(&g_top, 0, sizeof g_top);
  if (g_noG || !c.gOk || c.mode < 1 || c.mode > 3) { g_top.pt = 0; return; }
  if (c.gLat == g_top.pLat && c.gLon == g_top.pLon) return;   // the same value read again
  const int t = (int)pipdraw::Canvas::isqrt((u32)(c.gLat * c.gLat + c.gLon * c.gLon));
  const bool now = t <= g_top.pt;                             // the lower of the two, and where it was
  const int lo = now ? t : g_top.pt;
  if (lo > g_top.v) { g_top.v = lo; g_top.lat = now ? c.gLat : g_top.pLat; g_top.lon = now ? c.gLon : g_top.pLon; }
  g_top.pt = t; g_top.pLat = c.gLat; g_top.pLon = c.gLon;
}
// v2.6: 0-100 km/h in SPORT PLUS. The car says its speed twice a second, in whole km/h: so the start and the 100 are both worked out
// between two values (cds.spd = when the speed changed, taken in the HMI as it came). A start is the first value over 4 km/h (creeping
// off the brake is none), put back along the line of the first two; lifting off, or slower than 8 km/h a second, ends it. In memory
// only; the best is the drive's
struct Zero100 {
  int st, last, best, v, peak; u32 t, t0; bool two;   // st as Inputs::zSt
  void off() { st = 0; two = false; }
  void step(bool on, int speed, u32 at) {
    if (!on) { off(); v = speed; t = at; return; }
    if (speed <= 4) { st = 1; two = false; v = speed; t = at; return; }
    if (at == t || speed == v) return;
    if (st == 1) {
      st = 2; two = false; peak = speed;
      t0 = at - (u32)speed * 50u;
    } else if (st == 2) {
      if (!two && speed > v) {
        two = true;
        u32 back = (u32)v * (at - t) / (u32)(speed - v);
        t0 = t - (back > 1000 ? 1000 : back);
      }
      if (speed > peak) peak = speed;
      const u32 run = at - t0;
      if (speed >= 100) {
        const int ms = (int)(t - t0) + (int)((u32)(100 - v) * (at - t) / (u32)(speed - v));
        last = ms;
        st = 3;
        if (!best || ms < best) { best = ms; st = 4; }
        alignas(8) char m[80];
        snprintf(m, sizeof m, "pip: 0-100 km/h: %d ms (best %d)", last, best);
        logLine(m);
      } else if (speed < peak - 2 || (run > 1500 && (u32)speed * 1000u < run * 8u)) off();
    }
    v = speed; t = at;
  }
};
alignas(8) Zero100 g_zero;
// v6.3, 상허니: the kind of road the car is on (roadkind.h), from where the head unit's navigation has it. The file is opened once, 40 s after our start
long rkRead(int f, void *p, unsigned long n) { return read(f, p, n); }
alignas(8) roadkind::Map g_roads;
// 상허니 (2026-12-31, v4.3): the mini map (minimap.h): the menu's rows for the usual and the AR mode, the mini map mode for the directions and for cruising
alignas(8) bool g_mapEnd, g_mapTurn, g_arMapEnd, g_arMapTurn, g_mapMode, g_idleMap;
alignas(8) minimap::Mini g_mini;
alignas(8) bool g_askAnew;   // the HUD to be asked for once more
bool mapAny() { return g_mapEnd || g_mapTurn || g_arMapEnd || g_arMapTurn || g_mapMode || g_idleMap; }
void mapSeen(int lon, int lat, bool fresh, u32 now) {
  if (!mapAny()) return;
  if (!g_mini.map.tried) {
    g_mini.map.tried = true;
    void *h = dlopen("libc.so.3", 2);
    long (*sk)(int, long, int) = h ? (long (*)(int, long, int))dlsym(h, "lseek") : 0;
    int f = -1;
    static const char *const kAt[] = { "/var/opt/hmi/data/rw/Plugins/CarPlayMenu/roadkind.bin", "/fs/sda1/opt/hmi/data/ID5/Plugins/CarPlayMenu/roadkind.bin" };
    for (int i = 0; i < 2 && f < 0; i++) f = open(kAt[i], 0);
    const roadkind::Io io = { f, rkRead, sk };
    if (!sk || !g_mini.begin(io)) { if (f >= 0) close(f); logLine("pip: mini map: no streets in the data file: the pictures stay as they are"); }
    else { alignas(8) char m[80]; snprintf(m, sizeof m, "pip: mini map: %u squares of streets", g_mini.map.n); logLine(m); }
  }
  if (g_mini.map.ok && fresh) g_mini.fix(lon, lat, now);
}
void roadSeen(const char *l, u32 now) {
  alignas(8) static u32 t0, was, tNew;
  alignas(8) static int said;
  if (!t0) t0 = now ? now : 1;
  if (!l || now - t0 < 40000) return;
  u32 v[3] = { 0, 0, 0 };
  for (int i = 0; i < 3; i++) { while (*l == ' ') l++; if (*l < '0' || *l > '9') return; while (*l >= '0' && *l <= '9') v[i] = v[i] * 10 + (u32)(*l++ - '0'); }
  if (!v[2]) return;
  if (!g_roads.tried) {
    g_roads.tried = true;
    void *h = dlopen("libc.so.3", 2);
    long (*sk)(int, long, int) = h ? (long (*)(int, long, int))dlsym(h, "lseek") : 0;
    int f = -1;
    static const char *const kAt[] = { "/var/opt/hmi/data/rw/Plugins/CarPlayMenu/roadkind.bin", "/fs/sda1/opt/hmi/data/ID5/Plugins/CarPlayMenu/roadkind.bin" };
    for (int i = 0; i < 2 && f < 0; i++) f = open(kAt[i], 0);
    const roadkind::Io io = { f, rkRead, sk };
    if (!sk || !g_roads.begin(io)) { if (f >= 0) close(f); logLine("pip: road kinds: no data file: every road is drawn as a plain one"); }
    else { alignas(8) char m[80]; snprintf(m, sizeof m, "pip: road kinds: %u squares of the map known", g_roads.n); logLine(m); }
  }
  { alignas(8) static u32 seen; mapSeen((int)v[0], (int)v[1], v[2] != seen, now); seen = v[2]; }   // v4.3
  if (!g_roads.ok) { pipdraw::g_roadKind = pipdraw::g_ev = 0; return; }
  if (v[2] != was) { was = v[2]; tNew = now; g_roads.step((int)v[0], (int)v[1]); }
  else if (now - tNew > 20000 && g_roads.kind && g_car.speed > 20) { g_roads.lost(); logLine("pip: road: the place stands still while the car drives: a plain road"); }
  if (g_roads.kind != said) {
    said = g_roads.kind;
    static const char *const kName[] = { "plain", "elevated", "underpass", "tunnel", "ramp" };
    alignas(8) char m[90]; snprintf(m, sizeof m, "pip: road: %s (link %u, margin %d)", kName[said], g_roads.nc ? g_roads.c[0].id : 0u, g_roads.margin); logLine(m);
  }
  pipdraw::g_roadKind = said;
  {  // v6.4: what comes next, its distance running on between two places by the car's speed
    alignas(8) static int evSaid;
    const int gone = g_car.speed > 0 ? (int)((u32)g_car.speed * 100u / 36u * 10u * (now - tNew > 3000 ? 3000u : now - tNew) / 1000u) : 0, cm = g_roads.evM * 100 - gone;
    const int e = cm > -1500 ? g_roads.ev : 0;
    if (e != evSaid) {
      static const char *const kNext[] = { "nothing", "up onto an elevated road", "down off it", "a way down leaves it", "into an underpass", "out of it", "into a tunnel", "out of it", "a ramp leaves", "the ramp parts", "the ramp joins the road", "a ramp comes in" };
      if (e) { alignas(8) char m[110]; snprintf(m, sizeof m, "pip: road ahead: %s, %d m, side %d (link %u)", kNext[e], cm / 100, g_roads.side, g_roads.nc ? g_roads.c[0].id : 0u); logLine(m); }
      evSaid = e;
    }
    pipdraw::g_ev = e; pipdraw::g_evSide = g_roads.side; pipdraw::g_evCm = cm;
  }
}
void readCar(u32 now) {
  alignas(8) static char b[40000];
  if (readFile(kCarF, b, sizeof b) <= 0)
    return;
  Car c = g_car;
  c.steer = (g_ar || g_idleAr || g_parkAr) && !g_arNoReal ? steerOf(lineOf(b, "driving.steeringWheel")) : kNoSteer;   // v4.5
  c.wheel = steerOf(lineOf(b, "driving.steeringWheel"));   // v4.9: for a turn's end, in every mode
  if (!c.any) c.cmS = -1;
  if (!c.any) c.guidance = -1;  // v5.6: no line yet = not known, never "no route"
  {  // v6.0 (the owner, 2026-12-21: "P 상태인데 N으로 인식"): the CDS gear is 3 in P (each start, 10:43 and 09:22 logs), 1 in N,
     // 2 in R, 5..12 the D gears. The code inside stays 1 P, 2 R, 3 N, 4 D, 5..12 D gears, so P and N trade places here
    const int raw = firstNum(lineOf(b, "driving.gear"), -1);
    if (raw >= 0) c.gear = raw == 3 ? 1 : raw == 1 ? 3 : raw;
  }
  {  // v3.3 (car 2026-12-23 08:34:37, "rpm이 고정된 상태"): the HMI stood still 58 s and its last RPM, gear and speed stayed on the HUD.
     // The file says when it was written (vehicle.time alone writes it every 5 s): older than 12 s = the values are not drawn
    const char *at = lineOf(b, "cds.at");
    u32 t = 0;
    while (at && *at == ' ') at++;
    while (at && *at >= '0' && *at <= '9') t = t * 10 + (u32)(*at++ - '0');
    g_carAt = t;
    const bool old = t && (int)(now - t) >= 12000;
    if (old != g_carStale) {
      alignas(8) char m[120];
      snprintf(m, sizeof m, old ? "pip: car values stopped %u ms ago: RPM, gear and signals hidden" : "pip: car values are back (%u ms old)", now - t);
      logLine(m);
    }
    g_carStale = old;
    if (old) {
      c.gear = 0; c.rpm = 0; c.speed = -1; c.signal = 0; c.pdcStatus = 0; c.cmS = -1;
      for (int i = 0; i < 8; i++) c.rear[i] = c.front[i] = 253;
      c.t = now;
      g_car = c;
      return;
    }
  }
  roadSeen(lineOf(b, "nav.pos"), now);   // v6.3
  c.rpm = firstNum(lineOf(b, "engine.RPMSpeed"), c.rpm);
  if (c.rpm >= 65535) c.rpm = 0;
  {  // v5.4: {"torque":-16}; 1023 and more = not valid
    const char *l = lineOf(b, "engine.torque");
    const int nm = firstNum(l, 9999);
    c.nmOk = l && nm > -1000 && nm < 1000;
    if (c.nmOk) c.nm = nm;
  }
  {  // v2.5: {"acceleration":{"lateral":-0.23,"longitudinal":0.18}} in m/s2 (65535 = not valid) -> hundredths of a g
    const char *l = lineOf(b, "driving.acceleration");
    int v[2];
    c.gOk = l && accOf(l, "lateral", v[0]) && accOf(l, "longitudinal", v[1]);
    if (c.gOk) { c.gLat = v[0]; c.gLon = v[1]; }
  }
  c.speed = firstNum(lineOf(b, "driving.speedActual"), c.speed);
  {
    const char *q = lineOf(b, "cds.spd");   // v2.6 (over 2^31 after 24 days: read as unsigned)
    u32 t = 0;
    while (q && *q && *q != '\n' && !(*q >= '0' && *q <= '9')) q++;
    while (q && *q >= '0' && *q <= '9') t = t * 10 + (u32)(*q++ - '0');
    c.spd = t;
  }
  {  // v5.0: {"keyPosition":{"terminalStatus":10,...}}
    const int k = keyNum(lineOf(b, "driving.keyPosition"), "terminalStatus", 1);
    if (k >= 0) c.key = k;
  }
  c.signal = firstNum(lineOf(b, "controls.turnSignal"), c.signal);
  c.pdcStatus = firstNum(lineOf(b, "sensors.PDCStatus"), c.pdcStatus);
  c.parkBrake = firstNum(lineOf(b, "driving.parkingBrake"), c.parkBrake);
  c.guidance = firstNum(lineOf(b, "navigation.guidanceStatus"), c.guidance);
  {  // v2.1: the outside temperature ({"temperatureExterior":-3.5}, in tenths) and the drive mode ({"mode":4})
    const char *t = lineOf(b, "sensors.temperatureExterior");
    while (t && *t && *t != '\n' && *t != ':') t++;
    if (t && *t == ':') {
      t++;
      const bool neg = *t == '-';
      if (neg) t++;
      if (*t >= '0' && *t <= '9') {
        int v = 0;
        while (*t >= '0' && *t <= '9' && v < 10000) v = v * 10 + (*t++ - '0');
        v *= 10;
        if (*t == '.' && t[1] >= '0' && t[1] <= '9') v += t[1] - '0';
        if (v < 900) { c.tempX10 = neg ? -v : v; c.tempOk = true; }
      }
    }
    const int md = firstNum(lineOf(b, "driving.mode35up"), -1);
    if (md >= 0 && md != c.mode) {
      alignas(8) char m[80];
      snprintf(m, sizeof m, "pip: car: driving.mode35up %d (was %d)", md, c.mode);
      logLine(m);
      c.mode = md;
    }
  }
  {  // v5.5: what these values really do, for the next version (the owner's drive of 2026-12-21: no turn signal, no factory song)
    alignas(8) static int lg = -99, ls = -99, lp = -99, lgu = -99;
    alignas(8) static char lmm[140];
    if (c.gear != lg || c.signal != ls || c.parkBrake != lp || c.guidance != lgu) {
      alignas(8) char m[140];
      snprintf(m, sizeof m, "pip: car: gear %d, turnSignal %d, parkingBrake %d, guidanceStatus %d, %d km/h", c.gear, c.signal, c.parkBrake,
               c.guidance, c.speed);
      logLine(m);
      lg = c.gear; ls = c.signal; lp = c.parkBrake; lgu = c.guidance;
    }
    const char *mm = lineOf(b, "entertainment.multimedia");
    alignas(8) char cur[140];
    u32 k = 0;
    while (mm && mm[k] && mm[k] != '\n' && k + 1 < sizeof cur) { cur[k] = mm[k]; k++; }
    cur[k] = 0;
    bool same = true;
    for (u32 i = 0; i <= k && same; i++) same = cur[i] == lmm[i];
    if (!same) {
      memcpy(lmm, cur, k + 1);
      alignas(8) char m[180];
      snprintf(m, sizeof m, "pip: car: entertainment.multimedia = %s", k ? cur : "(none)");
      logLine(m);
    }
  }
  {  // v4.4: {"GPSExtendedInfo":{"altitude":52,"heading":156.0938,"quality":395,"speed":38}}: cm/s and degrees
    const char *g = lineOf(b, "navigation.GPSExtendedInfo");
    const int sp = keyNum(g, "speed", 1), hd = keyNum(g, "heading", 10000);
    c.cmS = sp >= 0 && hd >= 0 ? sp : -1;
    // v3.3: this car's GPS heading grows to the LEFT (anticlockwise): beside its own track of 2026-12-21, track + heading = 360 in all 13
    // places compared, every direction. Taken for a compass's until v3.2, so the AR road bent the wrong way. Turned round here, once for all
    if (hd >= 0) c.headE4 = hd ? 3600000 - hd : 0;
  }
  int v[8];
  if (nums(lineOf(b, "sensors.PDCRangeRear2"), v, 8) == 8) memcpy(c.rear, v, sizeof v);
  if (nums(lineOf(b, "sensors.PDCRangeFront2"), v, 8) == 8) memcpy(c.front, v, sizeof v);
  {  // v5.4: the factory player's song (CDS entertainment.multimedia: title, artist, album, source)
    const char *mm = lineOf(b, "entertainment.multimedia");
    jsonStr(mm, "title", c.mmTitle, sizeof c.mmTitle);
    jsonStr(mm, "artist", c.mmArtist, sizeof c.mmArtist);
    // v6.0: the neighbourhood the car is in (CDS currentPositionDetailedInfo: street "가온동", city "동구")
    jsonStr(lineOf(b, "navigation.currentPositionDetailedInfo"), "street", c.street, sizeof c.street);
    // v6.0b: its houseNumber is the road the car is on ("별종로", "충무로"; 12-20/21 menu logs), with or without a route
    jsonStr(lineOf(b, "navigation.currentPositionDetailedInfo"), "houseNumber", c.croad, sizeof c.croad);
    // v5.6 (car 2026-12-21): source 24 = USB with its title; 130 = CarPlay, whose title is " " (the iPhone's comes from mm-ipod);
    // 0 = none. A title of spaces only is no title
    const char *so = mm ? mm : "";
    while (*so && *so != '\n' && !(so[0] == 's' && so[1] == 'o' && so[2] == 'u' && so[3] == 'r' && so[4] == 'c' && so[5] == 'e')) so++;
    c.mmSource = (*so == 's') ? firstNum(so, 0) : 0;
    bool blank = true;
    for (const char *q = c.mmTitle; *q && blank; q++) blank = *q == ' ';
    if (blank || c.mmSource == 130) c.mmTitle[0] = c.mmArtist[0] = 0;
  }
  c.t = now;
  c.any = true;
  gTop(c, g_car.any ? g_car.key : 10);
  if (g_car.any && g_car.key != 10 && c.key == 10) memset(&g_zero, 0, sizeof g_zero);
  g_zero.step(c.mode == 2 && c.key == 10 && !g_noSport && c.spd, c.speed, c.spd);
  g_car = c;
}

struct State { u32 t; int bmw, have, known, type, angle, side, dist, nl, gen, warn, warnLive, fnavReg; u32 eta, songSeq, warnAgo; int laneSt[8], laneAng[8], laneNa[8], laneDir[8][3], laneHl[8], roadfb, rs; char song[96], artist[96], road[128], nroad[64]; u32 rem; int nx, ntype, nangle, nside, nstep; int fnav; char warnS[48]; int warnBar; char warnD[16]; };
alignas(8) State g_st;
// 상허니 (the drive to 해솔 of 2027-01-01 played again, 11:41:05; the one to 샛별, 13:45:08): TMAP tells its next step first and the metres to it after that, 20 ms
// later as a rule, 2 s once when the head unit stood still: "arrival, 0 m" with 7.7 km to go. Until then the metres are those told with the step before (nstep)
void newStep(State &s) {
  alignas(8) static State w; alignas(8) static int own;      // the state as it came; the new step's metres, 0: its own are there
  const auto one = [](const char *a, const char *b) { u32 i = 0; while (i < 60 && a[i] && a[i] == b[i]) i++; return i >= 60 || a[i] == b[i]; };
  const bool same = w.have && w.type == s.type && one(w.road, s.road);
  if (!s.have || !s.known) own = 0;
  else if (!same) own = w.have && w.nx && w.ntype == s.type && one(w.nroad, s.road) && w.dist <= 60 && s.dist <= w.dist && w.nstep > s.dist + 100 ? w.nstep : 0;
  else if (own && s.dist > w.dist + 30) own = 0;
  w = s;
  if (own) s.dist = own;
}
bool readState() {
  alignas(8) static char b[2200];
  if (readFile(kStateF, b, sizeof b) <= 0)
    return false;
  State s;
  memset(&s, 0, sizeof s);
  bool end = false;
  for (const char *l = b; *l;) {
    const char *q = l;
    while (*q && *q != '=' && *q != '\n') q++;
    if (*q == '=') {
      const char *v = q + 1;
      u32 kl = (u32)(q - l);
      auto is = [&](const char *k) { u32 i = 0; while (k[i] && i < kl && k[i] == l[i]) i++; return i == kl && !k[i]; };
      if (is("t")) s.t = (u32)toInt(v);
      else if (is("bmw")) s.bmw = toInt(v);
      else if (is("fnav")) s.fnav = toInt(v);
      else if (is("fnav_reg")) s.fnavReg = toInt(v);
      else if (is("have")) s.have = toInt(v);
      else if (is("known")) s.known = toInt(v);
      else if (is("type")) s.type = toInt(v);
      else if (is("angle")) s.angle = toInt(v);
      else if (is("side")) s.side = toInt(v);
      else if (is("dist")) s.dist = toInt(v);
      else if (is("nl")) s.nl = toInt(v);
      else if (is("gen")) s.gen = toInt(v);
      else if (is("eta")) s.eta = (u32)toInt(v);
      else if (is("songseq")) s.songSeq = (u32)toInt(v);
      else if (is("warn")) s.warn = toInt(v);
      else if (is("warn_live")) s.warnLive = toInt(v);
      else if (is("warn_bar")) s.warnBar = toInt(v);
      else if (is("warn_d")) { u32 k = 0; while (v[k] && v[k] != '\n' && k + 1 < sizeof s.warnD) { s.warnD[k] = v[k]; k++; } s.warnD[k] = 0; }
      else if (is("warn_s")) { u32 k = 0; while (v[k] && v[k] != '\n' && k + 1 < sizeof s.warnS) { s.warnS[k] = v[k]; k++; } s.warnS[k] = 0; }
      else if (is("warn_ago")) s.warnAgo = (u32)toInt(v);
      else if (is("roadfb")) s.roadfb = toInt(v);
      else if (is("rs")) s.rs = toInt(v);
      else if (is("rem")) s.rem = (u32)toInt(v);
      else if (is("nx")) s.nx = toInt(v);
      else if (is("ntype")) s.ntype = toInt(v);
      else if (is("nangle")) s.nangle = toInt(v);
      else if (is("nside")) s.nside = toInt(v);
      else if (is("nstep")) s.nstep = toInt(v);
      else if (is("nroad")) { u32 i = 0; while (v[i] && v[i] != '\n' && i + 1 < sizeof s.nroad) { s.nroad[i] = v[i]; i++; } s.nroad[i] = 0; }
      else if (is("song") || is("artist") || is("road")) {
        char *d = is("song") ? s.song : is("road") ? s.road : s.artist;
        u32 i = 0;
        while (v[i] && v[i] != '\n' && i + 1 < sizeof s.song) { d[i] = v[i]; i++; }
        d[i] = 0;
      }
      else if (is("lanes")) {
        for (int i = 0; i < 8 && *v >= '0' && *v <= '9'; i++) {
          s.laneSt[i] = toInt(v); if (*v == '.') v++;
          s.laneHl[i] = toInt(v); if (*v == '.') v++;   // hl: the direction to drive in it, 1000 = none
          s.laneAng[i] = toInt(v);
          s.laneDir[i][0] = s.laneAng[i]; s.laneNa[i] = 1;
          while (*v == ',' && s.laneNa[i] < 3) { v++; s.laneDir[i][s.laneNa[i]++] = toInt(v); }  // v5.8
          while (*v == ' ') v++;
        }
      }
    } else if (q - l == 3 && l[0] == 'e' && l[1] == 'n' && l[2] == 'd')
      end = true;
    while (*l && *l != '\n') l++;
    if (*l) l++;
  }
  if (!end)
    return false;
  newStep(s);
  g_st = s;
  return true;
}

// iAP2 maneuver -> the picture's turn, through the KOMBI worker's own mapping (kombi.h direction)
// v5.8 (the owner, 2026-12-21: "화살표 모양이 티맵과 다른 거"): the arrow by the iPhone's own manoeuvre type, as Korean navigation
// draws it. TMAP on 12-21 sent 1 left, 2 right, 3 straight, 12 arrival, 49 / 50 with "분기점" (TMAP's move-over arrow; slight in
// Apple's list, which became a bent slight arrow before), so a type 49 / 50 whose words name a fork, junction or exit is the fork;
// Apple Maps' own slight turns stay slight. Korea drives on the right: a U-turn is to the left, ramps leave to the right.
bool hasWord(const char *s, const char *w) {
  for (; *s; s++) {
    u32 i = 0;
    while (w[i] && s[i] == w[i]) i++;
    if (!w[i]) return true;
  }
  return false;
}
int turnOfRaw(int type, int angle, int side, const char *road);
int turnOf(const State &s) { return turnOfRaw(s.type, s.angle, s.side, s.road); }
int turnOfRaw(int type, int angle, int side, const char *road) {  // v6.0: also for the next manoeuvre
  using namespace pipdraw;
  // 상허니 (2026-12-31 14:33 "우측 2시방향인데 옆길로 표현되었고"): "나래 오거리 / 다온IC", 50: the IC is where to, the turn is at a crossing in the town
  const bool fork = !jTown(road) && (hasWord(road, "분기") || hasWord(road, "JC") || hasWord(road, "IC") || hasWord(road, "출구") ||
                    hasWord(road, "진출") || hasWord(road, "램프") || hasWord(road, "고속도로"));
  const bool lht = side == 1;
  const int a = angle;
  struct { int type, angle, side; } s = { type, angle, side };
  switch (s.type) {
    case 1: case 20: return T_LEFT;
    case 2: case 21: return T_RIGHT;
    case 4: case 18: case 26: return T_UTURN;
    case 10: case 12: case 24: case 25: case 27: return T_ARRIVE;
    case 13: case 52: return T_FORK_L;
    case 14: case 53: return T_FORK_R;
    // v5.8b (the owner's photo, 11:39): TMAP's 49 "분기점" is "move over to the left, then straight on", not a Y
    case 49: return fork ? T_KEEP_L : T_SLIGHT_L;
    case 50: return fork ? T_KEEP_R : T_SLIGHT_R;
    case 47: return T_SHARP_L;
    case 48: return T_SHARP_R;
    case 22: return T_EXIT_L;
    case 23: return T_EXIT_R;
    case 8: return (a ? a < 0 : lht) ? T_EXIT_L : T_EXIT_R;
    case 9: return (a ? a < 0 : lht) ? T_SLIGHT_L : T_SLIGHT_R;
    case 6: case 7: case 19:
    default:
      if (s.type == 6 || s.type == 7 || s.type == 19 || (s.type >= 28 && s.type <= 46))
        return a < -20 ? T_ROUND_L : a > 20 ? T_ROUND_R : T_ROUND_S;
      break;
  }
  switch (kombi::direction((u32)s.type, s.angle, (u32)s.side)) {  // 0 / 3 / 5 and newer types: by the exit angle
    case kombi::kLeft: return T_LEFT;
    case kombi::kRight: return T_RIGHT;
    case kombi::kHalfLeft: return T_SLIGHT_L;
    case kombi::kHalfRight: return T_SLIGHT_R;
    case kombi::kTightLeft: return T_SHARP_L;
    case kombi::kTightRight: return T_SHARP_R;
    case kombi::kUturnLeft: case kombi::kUturnRight: return T_UTURN;
    default: return T_STRAIGHT;
  }
}

// days since 1970-01-01 -> y m d (Howard Hinnant's civil_from_days), weekday 0 = Sunday
void civil(u32 days, int &y, int &m, int &d, int &wd) {
  wd = (int)((days + 4) % 7);
  u32 z = days + 719468, era = z / 146097, doe = z - era * 146097;
  u32 yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  u32 doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  u32 mp = (5 * doy + 2) / 153;
  d = (int)(doy - (153 * mp + 2) / 5 + 1);
  m = (int)(mp < 10 ? mp + 3 : mp - 9);
  y = (int)(yoe + era * 400 + (m <= 2));
}

alignas(8) bool g_fast, g_songGuide, g_gShown;  // v2.5: g_gShown: the G circle is on the picture: 5 a second, as a scrolling title
alignas(8) u32 g_total;  // v6.0: the route's length for its bar
alignas(8) unsigned g_songKey;
// v3.0: the way moves as the car does. The phone gives its distance to the metre, once a second; the car its speed and its heading, once a
// second too (GPSExtendedInfo). Between them the distance is reckoned on with the speed: over 2699 of this car's own updates (logs of
// 12-21 .. 25) the picture was 10 m behind just before the next one, reckoned on it is 1.5 m off (medians)
// v3.5 (the owner, 2026-12-27 09:02: "더 부드럽고 실제 움직임과 유사하면서", 09:24: "만들어줘"): the car's speed between two of the GPS's (once a
// second). In one gear the revs and the speed go together, and the revs come five times a second: v = v0 * rpm / rpm0. While the gear changes,
// at low revs (the converter slips) or without them: on from the last value as it was changing. Never further from the last value than
// 3.5 m/s2 allow, and the picture's own speed follows softly, so no value makes it leap
struct SpeedNow {
  int v0, r0, g0, acc, out; u32 t0, t;              // cm/s, rpm, the gear, cm/s2, what the picture goes by; when
  int step(int cmS, int kmh, int rpm, int gear, bool still, u32 now) {
    const u32 dt = t && now - t < 1500 ? now - t : 0;
    const bool fresh = !t || dt == 0;
    t = now;
    const int in = cmS >= 0 ? cmS : kmh > 0 ? kmh * 28 : 0;
    if (still || in <= 0) { v0 = r0 = g0 = acc = 0; t0 = now; return out = 0; }
    const u32 age = now - t0;
    if (fresh || in != v0 || age >= 1300 || gear != g0) {
      if (fresh || in != v0) {
        const int a = fresh || age < 300 || age > 3000 || !v0 ? 0 : (in - v0) * 1000 / (int)age;
        acc = a > 350 ? 350 : a < -600 ? -600 : a;
      } else if (gear == g0) acc = 0;                // the same value again: the speed is steady
      if (fresh || in != v0 || age >= 1300) t0 = now;
      v0 = in; r0 = rpm; g0 = gear;
    }
    const int s = (int)(now - t0 > 1000 ? 1000 : now - t0);
    int v = v0 + acc * s / 1500;
    if (gear >= 5 && gear == g0 && rpm >= 1000 && r0 >= 1000) v = (int)((u32)v0 * (u32)rpm / (u32)r0);
    const int up = v0 + 40 + s * 35 / 100, lo = v0 - 40 - s * 60 / 100;
    v = v > up ? up : v < lo ? lo : v < 0 ? 0 : v;
    if (fresh || !out) out = v;
    else out += (v - out) * (int)dt / (int)(dt + 180);
    return out;
  }
};
// v6.1: 1/10000 degrees a metre for each degree of the steering wheel: worked out it was 168 (v4.7), but over the eight whole turns of 2026-12-29 the wheel
// gave 507 degrees and the heading 689 (74 %; single ones 53 .. 93 %). 210: three quarters of what is missing, so that none runs far ahead of the car
const int kSteerTurn = 210;
struct ArMove {
  static constexpr int kBack = 6;
  bool full;                                     // the turn is driven, four fifths of a right angle
  int rate, eased, fin;                          // v3.3: 1/100 degree a second; turned, gliding; 0..256 the turn's end
  int leave;                                     // v3.5: what was left of the last turn when the next one came, 1/16, + right; it runs out
  // v4.5, 상허니 (2026-12-28 23:04 "고가 올라갔는데 회전이 아닌데도 회전 표시가 된게 문제"): the side the step now guided turns to (+1 right, -1 left,
  // 0 straight on) and that of the one before: what the car turns while "straight on over the bridge" is guided is no turn just driven
  int side, sideWas; bool side45;   // side45 (v4.7): only half to the side
  int past;                                      // v3.3: cm driven since d came to 0
  int corr, half;                                // v3.5: what is still to be put right of the phone's distance, cm; the bend on its way, 1/256 degree
  int wave; u32 ph;                              // v3.5: from wave to wave, cm (0: 1700); where the first one is, 1/65536 of it
  int d, lastTo, want, bend, vCm; u32 t, tTo, tNew; int head, turned, turnAt; u32 tHead;   // d, ph in cm
  int back[kBack]; u32 tBack; int nBack;         // v4.3: the heading of the last 5 s, one a second (1/100 degree, unwrapped), and how many are known
  bool wheelOver;                                // v5.0: the wheel is turned over now: the turn goes on, whatever the heading says
  bool before;                                   // v4.9: what the wheel turned last was a bend or a turn before the one guided
  int quick;                                     // v4.9: the steering wheel says the turn is driven: +1 a right one, -1 a left one, 0 not yet
  int spun;                                      // v4.7: what the car has turned by its steering wheel since the last heading, 1/100 degree
  int course;                                    // v4.3: the heading unwrapped, 1/100 degree
  // v4.2 (the owner, 2026-12-27 17:31: "핸들이 좌우로 180도 돌아가면 90도 꺾이게 해주고 10도까지는 움직임이 없게 ... 180도 까지 비율에 맞게"): the wheel's angle
  // (1/10 degree, + left) to the road's, 1/16 degree, + right: nothing up to 20, then in proportion to 90 degrees at 360, no more beyond (v4.3, 18:20: "180도 기준으로 하지 말고
  // 360°를 기준으로 하고 20° 까지는 화살표가 움직이지 않게"; v4.2: 10 and 180). In all
  // three AR screens. (v4.5 .. v3.7 leaned the road aside by px, by two curves)
  // 상허니 (2026-12-30 11:19 "핸들각도는 지금도 좀 과하게 반영되어져. 감도를 70수준으로"): seven tenths of that at every angle: 28 degrees at 180, 63 at 360, the 90 only at
  // 506. The turn's end (kSteerTurn) is measured by the car and stays
  static int wheelBend(int tenths) {
    const int x = tenths < 0 ? -tenths : tenths, q = x <= 200 ? 0 : (x - 200) * 1440 / 3400 * 7 / 10, p = q > 1440 ? 1440 : q;
    return tenths < 0 ? p : -p;
  }
  bool calm;                                     // cruising and parked: it follows a little slower
  void step(int to, int cmS, int kmh, int headE4, bool still, u32 now, int steer = kNoSteer) {   // to: the phone's metres, -1 none
    const u32 dt = t && now - t < 1500 ? now - t : 0;
    t = now;
    vCm = cmS >= 0 ? cmS : kmh > 0 ? kmh * 28 : 0;
    const int go = still ? 0 : (int)((u32)vCm * dt / 1000u);
    // v3.3: from one wave to the next 6.8 drawn = 17 m of road. v3.5: the faster, the wider apart: 17 m up to 60 km/h, 34 m from 120 on. At
    // 100 km/h the car makes 3.5 m a picture: waves 17 m apart leapt by a fifth and more of their distance, and from some speed on would seem to
    // stand or to run back. It changes slowly (1.5 m a second), so that nobody sees the far ones move
    if (!wave) wave = 1700;
    { const int k = vCm * 36 / 1000, to_ = k <= 60 ? 1700 : k >= 120 ? 3400 : 1700 + (k - 60) * 1700 / 60, most = (int)dt * 150 / 1000;
      wave = to_ > wave + most ? wave + most : to_ < wave - most ? wave - most : to_; }
    ph = (ph + (u32)go * 65536u / (u32)wave) & 65535u;
    if (to < 0) { d = -1; lastTo = -1; }
    else if (d < 0 || lastTo < 0 || to - lastTo > 5 || to * 100 - d > 4000 || d - to * 100 > 4000) { { const int l = d == 0 && past < 4000 && t && sideWas > 0 ? done(true) : 0, r = d == 0 && past < 4000 && t && sideWas < 0 ? done(false) : 0;
        if (l > 40) leave = (256 - l) * 16; else if (r > 40) leave = -(256 - r) * 16; }
      d = to * 100; lastTo = to; tTo = tNew = now; turned = rate = eased = fin = corr = 0; if (bend * want >= 0 && full) bend = half = want = 0; full = false; }
    else {
      if (now - tTo < 2500) d -= go;             // no news for long: it waits
      // v3.5: the phone's metres come once a second, 10 to 17 at a time; what they put right was done in one picture and seen as a jerk. Now it is
      // spread over about a second, and it never takes the road backwards: while the car goes, at least a third of its way is seen
      if (to != lastTo) { corr = (to * 100 - d) * 2 / 5; lastTo = to; tTo = now; }
      int c = corr * (int)dt / (int)(dt + 450);
      if (c > go * 2 / 3) c = go * 2 / 3;
      d += c; corr -= c;
      if (d < 0) d = 0;
    }
    sideWas = side;
    past = d != 0 ? 0 : past + go > 100000 ? 100000 : past + go;
    // the heading: how fast it turns is how much the road bends here
    if (headE4 != head) {
      int dh = (headE4 - head) / 100;            // 1/100 degree
      if (dh > 18000) dh -= 36000;
      if (dh < -18000) dh += 36000;
      const u32 gap = now - tHead > 2400 ? 1000 : now - tHead < 300 ? 300 : now - tHead;   // the same for long: it changed within the last second
      if (tHead) {
        const int r = dh * 1000 / (int)gap;      // 1/100 degree a second
        course += dh;
        // v3.3 (the owner, 2026-12-25 23:36: "안내 화살표가 회전을 좀 자연스럽게"; his drive of 12-21 played again): every degree counts, at any
        // speed. Until now those under 9 km/h and those after a gap of 1.6 s were lost: the way lay to the side long after the turn was driven
        if (d >= 0 && d < 7000) { turned += dh; rate = r; }
      }
      head = headE4; tHead = now; spun = 0;
    } else if (now - tHead > 1600) rate = 0;
    bendStep(now);
    if (d < 0 || d >= 7000) turned = rate = eased = fin = 0;
    // v4.9: two turns close together: the first one's degrees were counted for the second as well, and it was over before it began
    if (steer != kNoSteer && d > 0 && (d > 2000 || before)) { turned = 0; if (quick == 0) fin = 0; }
    {  // the heading comes once a second: between two of them it goes on as it went, and the picture glides after it
      const u32 since = now - tHead;
      // v4.7: by the steering wheel where it is known (it comes five times a second): the way turns with the car from the first moment on, not in the
      // heading's steps of a second. Wheelbase 2.975 m, about 20 of the wheel for 1 of the tyres when it is far over: 0.0168 degrees a metre for each
      const bool wheel = steer != kNoSteer;
      if (wheel && !still && since < 1600) { const int a = steer < 0 ? -steer : steer; if (a > 150) spun -= vCm * steer / 100 * kSteerTurn / 1000 * (int)dt / 1000; }
      if (d > 2000 || before) spun = 0;
      if (spun > 4500) spun = 4500; if (spun < -4500) spun = -4500;
      const int est = turned + (wheel ? spun : rate * (int)(since > 1000 ? 1000 : since) / 1000 * 3 / 4);
      eased += (est - eased) * (int)dt / (int)(dt + 220);
      const int t = turned < 0 ? -turned : turned, r = rate < 0 ? -rate : rate;
      if (!wheelOver && d < 2000 && t > (side45 ? 2500 : 5000) && r < 700) fin = fin + (int)dt * 256 / 900 > 256 ? 256 : fin + (int)dt * 256 / 900;   // the car goes straight again: so does the way, within a second
      if (quick && d < 3000) fin = fin + (int)dt * 256 / 350 > 256 ? 256 : fin + (int)dt * 256 / 350;   // v4.9: at once, still gliding
    }
    leave -= leave * (int)dt / (int)(dt + 380);
    if (leave > -64 && leave < 64) leave = 0;
    const bool wheel = steer != kNoSteer;
    if (wheel) want = to >= 0 && now - tNew < 2500 ? 0 : wheelBend(steer);
    const int a = want * 16;                     // 1/256 degree
    // v3.5: in two steps, so that it begins as softly as it ends; as late as before in all
    const int lag = calm ? wheel ? 330 : 650 : wheel ? 220 : 500;
    half += (a - half) * (int)dt / (int)(dt + lag);
    bend += (half - bend) * (int)dt / (int)(dt + lag);
  }
  // v4.3 (the owner, 2026-12-26 18:20: "직진하고 있는데 ... 좌우로 왔다 갔다 하고 있어"): the road ahead bent at every step of the heading. It
  // comes in steps of 1.4 degrees, and on a straight road it goes back and forth between two of them (his drives of 12-26: 315, 309,
  // 315 ... every few seconds); one step was drawn as a bend of 15 px, two as 30. Now the bend is what the heading has turned in all
  // over the last 5 seconds, less 7 degrees: a step back and forth, a lane change and the road's own unevenness add up to nothing,
  // a real curve goes on turning and shows
  void bendStep(u32 now) {
    if (!nBack || now - tBack >= 1000) {
      if (!nBack || now - tBack > 3000) nBack = 0;       // the first, or a gap: from here on
      for (int i = kBack - 1; i > 0; i--) back[i] = back[i - 1];
      back[0] = course; tBack = now;
      if (nBack < kBack) nBack++;
    }
    int net = nBack > 1 ? course - back[nBack - 1] : 0;
    // v4.4 (the owner, 18:42: "굽은길이 도로 이동되는 각도보다 적게 휘었어"): nothing up to 7 degrees, the whole turning from 21 on. His
    // drives of 12-26 again: straight roads stay still (0 swings in 9 minutes), the bends lean three times as far as in v4.3
    { const int a = net < 0 ? -net : net, b = a <= 700 ? 0 : a < 2100 ? (a - 700) * 3 / 2 : a; net = net < 0 ? -b : b; }
    if (nBack > 2 && (net > 0 ? course - back[2] <= 0 : course - back[2] >= 0)) net = 0;   // no longer turning that way for 2 s: the road is straight again
    {  // px at the far end, by how sharp the bend is (degrees a metre), pressed together towards 110: radius 1000 m 26, 300 m 55, 190 m 68
      const int q = net / (kBack - 1) * 297 / (vCm + 60), a = q < 0 ? -q : q, v = 110 * a / (a + 55);
      want = q < 0 ? -v : v;
      want = want > 74 ? 74 : want < -74 ? -74 : want;
    }
    want = want * (calm ? 4 : 6);                // px of old at the horizon to 1/16 degree (154 px a radian)
    if (vCm <= 420 || now - tNew < 2500 || now - tHead > 6000) want = 0;   // under 15 km/h the car turns on the spot; straight after a turn: the rest of it is no bend of the road
    if (now - tNew < 2500) nBack = 0;
  }
  int phase() const { return 255 - (int)(ph >> 8); }                // v3.5
  int bendNow() const { const int b = (bend + (bend < 0 ? -8 : 8)) / 16; return d >= 0 && d < 7000 ? b * d / 7000 : b; }   // 1/16 degree
  int done(bool right, int whole = 8000) const {                   // of a right angle, 0..256; the first 9 degrees are only the lane's (v4.3; 6 until then)
    const int q = (right ? eased : -eased) - 900;
    if (d < 0 || (q <= 0 && quick != (right ? 1 : -1))) return 0;
    const int v = (q > 0 ? q * 256 / whole : 0) + fin;
    return v > 256 ? 256 : v;
  }
};
alignas(8) ArMove g_move;
// v4.9, 상허니 (2026-12-29 09:11 "회전하고 나면 화면 전환이 3초 정도 딜레이가 발생하고 있어"): the turn's end was read from the car's heading alone. It comes once a second,
// late, and the turn counted as driven only when it had stood still for 1.6 s, and then the picture took 0.9 s more. The steering wheel comes five times a
// second: turned over for the turn and then let back = the turn is driven. The heading must agree (a part of the angle), so that a lane change,
// a bend or the wheel turned at a standstill is none. Without the wheel's value everything is as before
struct TurnEnd {
  int st;                 // 0 none, 1 the wheel is over, 2 it is back (for 6 s)
  int dir, peak;          // +1 right, -1 left; the wheel's most, 1/10 degree
  int byWheel, byHead;    // turned since it went over, 1/100 degree, + right: worked out from the wheel; by the heading
  int head; u32 t, tEnd; bool known;
  int back;               // v4.0 of 12-30 evening: cm driven since the wheel came back
  int cur;                // the wheel now, 1/10 degree, without its side
  int hHead, hCm, hStr;   // since the guided turn was reached: turned (1/100 degree, + right), cm driven, the last of them with the wheel straight
  bool ring;              // since then the wheel was over to the left: in a roundabout's ring
  // 상허니 (2027-01-02 14:42 "1월 1일 해솔항 시장 갈때 회전교차로 돌때 느렸어"): a roundabout's end was read from nothing but 60 m or 12 s, as no angle is the same in two of
  // them. Round it the wheel is to the left; out of it, and 8 m straight on, it is driven. Where the wheel never went left (out at the first street): 40 m on
  bool ringOver(bool gone) const { return gone && hStr >= 800 && hCm >= (ring ? 2000 : 4000); }
  void passed() { st = 0; back = hHead = hCm = hStr = 0; ring = false; }
  bool at;                // when the wheel came back the guided turn was passed or 10 m off at most: a bend shortly before it is not it
  void step(int vCm, int headE4, bool still, int steer, bool here, u32 now) {
    const u32 dt = t && now - t < 1500 ? now - t : 0;
    t = now;
    if (known && headE4 != head) { int dh = (headE4 - head) / 100; if (dh > 18000) dh -= 36000; if (dh < -18000) dh += 36000; if (st) byHead += dh; if (here) hHead += dh; }
    head = headE4; known = true;
    if (steer == kNoSteer) { passed(); return; }
    const int a = steer < 0 ? -steer : steer, way = steer < 0 ? 1 : -1;
    cur = a;
    const int cm = still ? 0 : vCm * (int)dt / 1000;
    if (!here) { hHead = hCm = hStr = 0; ring = false; }
    else { if (steer >= 250 && !still) ring = true; hCm += cm; hStr = a <= 150 ? hStr + cm : 0; }
    back = st == 2 ? back + cm : 0;
    if (st == 2 && still) tEnd += dt;           // v5.0: standing in the middle of a turn is no time gone by
    if (st == 2 && now - tEnd > 6000) st = 0;
    // v5.0, 상허니 (2026-12-29 09:41 "핸들을 풀었다가 다시 꺽는 경우도 있잖아"): let back in the middle of a turn and turned over again: the degrees go on being added, as
    // long as the guided turn is not let go. Past the middle to the other side for a moment at a turn's end does not wipe them either
    const bool much = byWheel * dir >= 2500 || byHead * dir >= 2500;
    if (st == 1 && way != dir && a >= 450) { st = 2; tEnd = now; at = here; }
    if (a >= 450 && !still && !(st == 2 && way != dir && at && much && now - tEnd < 1500)) {
      if (st == 0 || way != dir || (st == 2 && !at && now - tEnd > 1500)) { byWheel = byHead = peak = 0; dir = way; }   // else: the same turn goes on
      st = 1;
    }
    if (st == 1) {
      if (a > peak) peak = a;
      if (!still) byWheel -= vCm * steer / 100 * kSteerTurn / 1000 * (int)dt / 1000;
      if (a <= (peak / 4 > 300 ? peak / 4 : 300) || (way != dir && a > 0)) { st = 2; tEnd = now; at = here; }
    }
  }
  // need: 1/100 degree. v5.0: well past it (a quarter more): at once; only just: when the wheel has stayed back for 0.9 s
  // v4.0 of 2026-12-30, 상허니 (his drive, 08:37:17, 나래 오거리): a turn "to the left" that is only half a right angle never came to need: the arrow stood for 61 m and
  // 5.3 s though the wheel had been straight for 3.7 of them. gone: the phone is at the next step already; with that, 30 km/h and the wheel back for
  // 1.5 s, 25 degrees are enough. Slower, the wheel may only be let go in the middle of the turn (v5.0)
  bool over(int side, int need, u32 now, int vCm = 0, bool gone = false) const {
    const int w = byWheel * dir, h = byHead * dir;
    // v4.0, 상허니 (2026-12-30 19:08 "아직도 회전정보가 회전을 다했는데도 안풀리고 유지되는 현상이 있어"), the phone at the next step already:
    // 18:24:55, half right at 35 km/h: the wheel never went over by 45 degrees, the turn was not seen at all and stood for 61 m. Such a one is done when the car
    // has turned a little and goes straight for 6 m, has turned by 40 degrees, or is 35 m on and straight for 10 of them
    if (gone && side && need <= 2500) {
      const int t = hHead * side;
      if ((t >= 1500 && hStr >= 600) || t >= 4000 || (hCm >= 3500 && hStr >= 1000)) return true;
    }
    // 20:16 "회전 후 핸들이 꺾여 있으면 회전이 직진으로 한참 안바뀌더라구": the road goes on bending, or the wheel comes back slowly: until now it had to be back first. The car's
    // own heading says it: turned nearly all of it: done whatever the wheel does; most of it with the wheel on its way back; or half of it, 30 m on
    if (gone && side && need > 2500) {
      const int b = side == dir ? h : 0, t = hHead * side > b ? hHead * side : b;
      if (t >= (need > 6000 ? 15000 : 7800) || (t >= need && cur * 10 <= peak * 6) || (need <= 6000 && t >= 4000 && cur * 2 <= peak && hCm >= 3000)) return true;
    }
    // 18:23:27, a crossing of 45 degrees: the wheel had been back for 2.4 s, but at 28 km/h the rule below did not look: the way driven since counts, not the speed
    if (gone && side && side == dir && st == 2 && at && need <= 6000 && w >= 1500 && ((h >= 4000 && back >= 1000) || (h >= 2500 && back >= 1200))) return true;
    return st == 2 && at && side && side == dir && h * 5 >= need * 2 && (w >= need * 5 / 4 || h >= need * 5 / 4 || ((w >= need || h >= need) && now - tEnd >= 900) ||
           (gone && need <= 6000 && vCm >= 830 && h >= 2500 && w >= 1500 && now - tEnd >= 1500));
  }
};
alignas(8) TurnEnd g_turnEnd;
alignas(8) int g_asideM;                            // v4.7: how long a way off to the side is held (piprules), 0: as any turn
alignas(8) bool g_onBridge;                         // v4.5
// v5.6, 상허니 (2026-12-29 18:25 "고가도로 달리던 중에 내려간거니까 도로달리다가 내려간거처럼 나와야해. 그런데 고가도로 옆길로 나오더라구"): whether the car is on the bridge was worked
// out with the AR picture only; the usual mode never knew it and drew the way down as the way past the bridge. Now one rule for both
struct Bridge {
  int up, was, lastK, lastCm; u32 t;                 // cm driven on it (0: not on one); the distance before; the structure ahead and cm to it
  // usual mode: is the step onto a bridge done with this picture? kind: the structure guided to now (not beside the way), left: m to the turn
  bool enters(int kind, int left) {
    const bool e = lastK == pipdraw::J_OVER && lastCm < 4500 && kind != pipdraw::J_OVER && left >= 0;
    if (left < 0) lastK = 0;
    else if (kind && left <= 300) { lastK = kind; lastCm = left * 100; }
    else if (!(kind && kind == lastK)) lastK = 0;
    return e;
  }
  // from its foot on for 1200 m, or until the next step is done; another structure ends it
  bool step(bool foot, bool passing, bool other, int left, int cmS, bool halt, u32 now) {
    const u32 dt = t && now - t < 1500 ? now - t : 0;
    t = now;
    if (foot && !up) up = 1;
    if (up && !halt) up += (int)((u32)cmS * dt / 1000u);
    if (left < 0 || up > 120000 || (!passing && was >= 0 && left > was + 50) || other) up = 0;
    was = left;
    return up && left >= 0 && up / 100 + left < 1200;
  }
};
alignas(8) Bridge g_bridge;
alignas(8) SpeedNow g_speed;
alignas(8) bool g_arFast;                           // v3.5: the AR road moves: eight pictures a second
// v3.5: eight pictures a second cost some 12 % of one core by his logs of 12-26 (15 ms each). Should they take longer (24 ms and more on the
// average of the last ones: the unit is busy with something else), it is five a second again for a minute
// v5.0, 상허니 (2026-12-29 09:43 "CPU 부하를 고려하고 부드럽게 움직이는 부분도 부하정도를 고려해서 안전범위로 수정해줘. 오류, 중단되거나 재부팅 되지 않게"): the eight a second
// had never come (compose() cleared the mark after inputs() had set it): every drive until v4.9 ran at some 4.5 a second, 4 to 8 % of one core, 10.2 at
// most in 142 minutes of logs. That stays the pace. Only the last metres before a turn and the turn itself go at some six a second. And what a picture costs is
// watched on every one of them, not only on those: 24 ms on the average: no faster ones; 45 ms: two and a half a second. A step back after a quiet minute
struct ArPace {
  int avg, level; u32 since;                         // 1/16 ms; 0 as it should be, 1 no faster ones, 2 sparing; since when
  bool ok(u32 now) { if (level && now - since >= 60000) { level--; since = now; } return !level; }
  bool took(u32 ms, u32 now) {                       // true: a level more
    avg += ((int)(ms > 200 ? 200 : ms) * 16 - avg) / 16;
    const int l = avg >= 45 * 16 ? 2 : avg >= 24 * 16 ? 1 : 0;
    if (l && l >= level) since = now;                // still slow: the minute begins again
    if (l <= level) return false;
    level = l;
    return true;
  }
};
alignas(8) ArPace g_arPace;
inline int arSpeed(const Car &c, bool halt, u32 now) { return g_speed.step(g_carStale ? 0 : c.cmS, g_carStale ? 0 : c.speed, c.rpm, c.gear, halt, now); }
alignas(8) CamLead g_camLead;   // v3.8, 상허니 (camlead.h)
const int kLeadM = 20;
// v4.3 (the owner, 2026-12-26 18:23: "50km 이상 고속에서만 적용하고 30km 이하에서는 적용되지 않도록 속도에 따라 단계적으로"): the 20 m ahead by the
// speed: none up to 30 km/h, all from 50 on, in between in step with it. It follows with the way driven (half of it at the most) and
// 3 m a second, so that braking before a turn never makes the distance grow by leaps. In cm
int leadCm(int kmh, int cmS, u32 now) {
  alignas(8) static u32 t;
  alignas(8) static int v;
  if (g_noLead) { t = 0; return v = 0; }
  const int k = kmh <= 30 ? 0 : kmh >= 50 ? 20 : kmh - 30, want = kLeadM * 100 * k / 20;
  const u32 dt = t ? now - t : 0;
  if (!t || dt > 3000) v = want;
  else {
    const int most = (int)((u32)((cmS > 0 ? cmS : 0) / 2 + 300) * dt / 1000u);
    v = want > v + most ? v + most : want < v - most ? v - most : want;
  }
  t = now ? now : 1;
  return v;
}
void inputs(pipdraw::Inputs &in, u32 now) {
  in.clear();
  const Car &c = g_car;
  const int leadNow = g_carStale ? 0 : leadCm(c.speed, c.cmS, now);   // v4.3
  in.gear = c.gear;
  in.tempX10 = c.tempX10; in.tempKnown = c.tempOk; in.driveMode = c.mode;
  in.lanesBelow = belowOn();
  g_belowN = 0;
  in.hideLanes = g_noLanes; in.hideSong = g_noSong; in.hideRpm = g_noRpm || g_carStale;
  in.low = g_low; in.lowIdle = g_lowIdle;
  in.hideDate = g_noDate; in.hideRoad = g_noRoad;
  if (g_limitTest && g_st.warn && g_st.warnLive) {  // v2.3: the limit from the warning's words ("50 km/h구간"); none for "과속주의"
    const char *w = g_st.warnS;
    while (*w && !(*w >= '0' && *w <= '9')) w++;
    int v = 0;
    while (*w >= '0' && *w <= '9' && v < 1000) v = v * 10 + (*w++ - '0');
    in.limitKmh = v >= 10 && v <= 200 ? v : 0;
    // v2.3 (the owner: "단속구간 정보를 최대한 전부"): the rest of the words (the number and "km/h" taken out: "구간", "과속주의"),
    // the countdown's distance and its bar, all as the factory sends them
    in.limitOn = true;
    u32 k = 0;
    for (const char *q = g_st.warnS; *q && k + 1 < sizeof in.limitLabel;) {
      if (*q >= '0' && *q <= '9') { q++; continue; }
      if ((q[0] == 'k' || q[0] == 'K') && (q[1] == 'm' || q[1] == 'M') && q[2] == '/' && (q[3] == 'h' || q[3] == 'H')) { q += 4; continue; }
      if (*q == ' ' && (k == 0 || in.limitLabel[k - 1] == ' ')) { q++; continue; }
      in.limitLabel[k++] = *q++;
    }
    while (k && in.limitLabel[k - 1] == ' ') k--;
    in.limitLabel[k] = 0;
    // v4.2 (the owner, 2026-12-23: "단속구간에 구간 글자 없애줘"): the sign and the distance say it
    const char *gu = "구간";
    u32 e = 0;
    while (gu[e] && in.limitLabel[e] == gu[e]) e++;
    const bool zone = !gu[e] && !in.limitLabel[e];
    if (zone) in.limitLabel[0] = 0;
    // v4.2: a section check. The factory sends "N km/h구간" for a limit, but in a section check the bare "90km/h" is the AVERAGE speed
    // so far, with the distance left as its countdown (NEXTHUD's G30 record, G30-2.6: "the average speed and the distance left,
    // \"90km/h\" / \"200 m\"" - Copyright (c) 2026 nanaisu - NBT-AAD, PolyForm Noncommercial; not seen in this car's logs yet). Its
    // limit is not in it: the last "N km/h구간" at most a minute before, held through the section; otherwise no sign
    {
      alignas(8) static int lim, secLim, logged;
      alignas(8) static u32 tLim, tSec;
      if (zone && in.limitKmh > 0) { lim = in.limitKmh; tLim = now; tSec = 0; }  // the next average belongs to this limit
      if (!k && in.limitKmh > 0) {
        if (!tSec || now - tSec > 60000) secLim = tLim && now - tLim <= 60000 ? lim : 0;
        tSec = now ? now : 1;
        in.limitAvg = in.limitKmh;
        in.limitKmh = secLim;
        if (logged != in.limitAvg) {
          logged = in.limitAvg;
          alignas(8) char m[120];
          snprintf(m, sizeof m, "pip: section check: average %d km/h, limit %d (0 = not known), left %s", in.limitAvg, secLim, g_st.warnD);
          logLine(m);
        }
      }
    }
    k = 0;
    for (const char *q = g_st.warnD; *q && k + 1 < sizeof in.limitDist; q++) in.limitDist[k++] = *q;
    in.limitDist[k] = 0;
    g_camLead.step(in.limitDist, g_noLead ? 0 : kLeadM);   // v3.8; v3.9, 상허니 (21:34 "속도가 30킬로 미만이어도 카메라만 줄여줘"): at any speed
    in.limitBar = g_st.warnBar >= 0 && g_st.warnBar <= 100 ? g_st.warnBar : -1;
  } else g_camLead.reset();
  {
    alignas(8) static piprules::CamAt cam;
    in.camM = cam.at(now, in.limitOn && (in.limitKmh > 0 || in.limitAvg > 0) && in.limitDist[0] ? in.limitDist : 0, g_noLead ? 0 : kLeadM, c.cmS > 0 ? c.cmS : c.speed > 0 ? c.speed * 28 : 0);
  }
  in.rpm = (c.rpm + 25) / 50 * 50;  // the number in 50s: RPM alone does not post a picture 10 times a second
  {  // v5.8: the numbers for certain, from the owner's round through the modes (2026-12-24 12:40, pip.log): 1 SPORT, 2 SPORT PLUS,
     // 3 SPORT INDIVIDUAL, 4 COMFORT, 5 COMFORT PLUS, 7 ECO PRO, 8 ECO PRO PLUS, 9 ECO PRO INDIVIDUAL. What v5.4 below took was wrong:
     // SPORT itself (1) had no gauge
     // v5.4: the sport gauge. driving.mode35up: 4 COMFORT, 2 and 3 SPORT / SPORT PLUS, 9 ECO PRO (NEXTHUD's G30 log, v3.36 - Copyright (c)
     // 2026 nanaisu - NBT-AAD, PolyForm Noncommercial; this car: 4 -> 2 at the owner's
     // switch to SPORT, 2026-12-24 08:32): 2 and 3 are both sport here.
     // The torque comes in Nm (negative while the engine brakes: 0 here); PS = Nm x rpm / 7023.5
    in.sport = !g_noSport && c.mode >= 1 && c.mode <= 3;
    in.plus = in.sport && c.mode == 2;
    if (g_carStale) g_zero.off();
    if (in.plus) {
      in.zSt = g_zero.st; in.zBest = g_zero.best;
      in.zMs = g_zero.st == 2 ? (int)(now - g_zero.t0) / 100 * 100 : g_zero.last;
    }
    if (in.sport && !g_carStale) {
      const int nm = c.nm < 0 ? 0 : c.nm;
      in.spRpm = in.rpm;
      if (c.nmOk) { in.spNm = nm; in.spPs = (int)((u32)nm * (u32)(c.rpm < 0 ? 0 : c.rpm) / 7024u); }
      if (c.gOk && !g_noG) { in.gOk = true; in.gLat = c.gLat; in.gLon = c.gLon; in.gMax = g_top.v; in.gMaxLat = g_top.lat; in.gMaxLon = g_top.lon; }  // v2.5, v2.6
    }
  }
  in.speed = c.speed;
  in.turnSignal = c.signal >= 0 && c.signal <= 3 ? c.signal : 0;
  in.sigLit = now % 700u < 380u;  // the lamp's beat, about the cluster's
  in.pdcOn = c.gear == 2 || c.pdcStatus == 1;
  memcpy(in.pdcRear, c.rear, sizeof in.pdcRear);
  memcpy(in.pdcFront, c.front, sizeof in.pdcFront);
  for (int s = 0; s < 2; s++) for (int r = 0; r < 2; r++) in.door[s][r] = g_side.door(s, r);
  const State &s = g_st;
  const State &g = s;
  in.cpConnected = s.t != 0;
  {  // v5.7: every timing rule in piprules.h (reverse, guidance gaps, the turn passed at 0 m, dwell, the signal's beat)
    alignas(8) static piprules::Rules rules;
    piprules::In ri;
    ri.now = now;
    ri.gear = c.gear;
    ri.speed = g_car.any ? c.speed : -1;
    ri.signal = c.signal >= 0 && c.signal <= 3 ? c.signal : 0;
    ri.pdcStatus = c.pdcStatus;
    ri.noPark = g_noPark;
    ri.sportFirst = in.sport && g_sportFirst;
    ri.holdM = g_ar && !g_arNoReal && !g_arStill ? g_asideM : 0;
    const bool arReal = g_ar && !g_arNoReal && !g_arStill;
    const bool inRing = rules.rTurn == pipdraw::T_ROUND_R || rules.rTurn == pipdraw::T_ROUND_L || rules.rTurn == pipdraw::T_ROUND_S;
    ri.turnDone = arReal && g_move.full && !inRing && now - g_move.t < 1000;   // v3.0; 상허니 (2027-01-02): not in a roundabout, where the car turns that far on its way round
    alignas(8) static u32 tOver;                 // v4.9
    {
      const bool halt = g_carStale || c.speed <= 0;
      g_turnEnd.step(c.cmS > 0 ? c.cmS : c.speed > 0 ? c.speed * 28 : 0, c.headE4, halt, g_carStale ? kNoSteer : c.wheel, rules.holding || (rules.haveRoute && rules.rDist <= 10), now);
      const int way = rules.haveRoute ? pipdraw::jWay(rules.rTurn) : -1;
      const bool u = rules.rTurn == pipdraw::T_UTURN;
      const int side = u ? -1 : way < 0 || way == 2 ? 0 : way > 2 ? 1 : -1;
      const bool plain = u || rules.rTurn == pipdraw::T_RIGHT || rules.rTurn == pipdraw::T_LEFT || rules.rTurn == pipdraw::T_SHARP_R || rules.rTurn == pipdraw::T_SHARP_L ||
                         ((rules.rTurn == pipdraw::T_SLIGHT_R || rules.rTurn == pipdraw::T_SLIGHT_L) && !g_onBridge);
      const bool over = inRing ? g_turnEnd.ringOver(rules.holding) : plain && g_turnEnd.over(side, u ? 13000 : way == 1 || way == 3 ? 2500 : 6000, now, c.cmS > 0 ? c.cmS : c.speed > 0 ? c.speed * 28 : 0, rules.holding);
      if (!over) tOver = 0; else if (!tOver) tOver = now ? now : 1;
      g_move.quick = over ? side : 0;
      g_move.wheelOver = g_turnEnd.st == 1;
      g_move.before = g_turnEnd.st == 2 && !g_turnEnd.at && now - g_turnEnd.tEnd < 1300;
      // the AR picture glides to its end first (0.35 s); the usual one has nothing to glide
      if (over && (!arReal || now - tOver > 450)) ri.turnDone = true;
      // 상허니 (the drive to 샛별 of 2026-12-31, 13:38:28): told to the right he drove to the left: the arrow stood for 6.3 s and 60 m more. Turned off the other way is done too
      if (rules.holding && plain && !u && !inRing && side && g_turnEnd.over(-side, 6000, now, c.cmS > 0 ? c.cmS : c.speed > 0 ? c.speed * 28 : 0, true)) ri.turnDone = true;
    }
    int nearCm = 999;
    for (int i = 0; i < 8; i++) {
      if (c.rear[i] > 0 && c.rear[i] < 250 && c.rear[i] < nearCm) nearCm = c.rear[i];
      if (c.front[i] > 0 && c.front[i] < 250 && c.front[i] < nearCm) nearCm = c.front[i];
    }
    ri.pdcMinCm = nearCm;
    {
      int f = 999;
      for (int i = 0; i < 8; i++) if (c.front[i] > 0 && c.front[i] < 250 && c.front[i] < f) f = c.front[i];
      ri.pdcFrontCm = f;
    }
    ri.route = s.have && s.known && !g_bmw && s.t && piprules::ageMs(now, s.t) < 5000;
    {  // v6.0b (the owner, 2026-12-21: "20:16분에 경로를 종료 했어. hud에는 바로 반영 안되네"): TMAP's end of a route is route state 0
       // with no destination and nothing after it (12-21 11:54 log, the last 0x5201); the gaps of 8 s (the worker) and 3 s (dwell)
       // held the guidance screen up to 11 s more. Route state 0 for 1.5 s now ends it at once
      alignas(8) static u32 tRs0;
      if (s.t && s.rs == 0 && s.have) { if (!tRs0) tRs0 = now ? now : 1; }
      else tRs0 = 0;
      ri.routeEnded = tRs0 && now - tRs0 >= 1500;
      if (ri.routeEnded) ri.route = false;
    }
    ri.turn = ri.route ? turnOf(s) : 0;
    ri.dist = s.dist;
    ri.songKey = g_songKey;
    piprules::Out ro = rules.step(ri);
    if (ro.released) {                           // v4.9: this turn is done with; the next one needs its own
      static char b[200];
      snprintf(b, sizeof b, "pip: turn %d passed: held %u ms, %u m; %s; turned %d by the wheel, %d by the heading; wheel %d, back %u ms; since the turn %d, straight %d m", ro.releasedTurn, (unsigned)ro.heldMs, (unsigned)ro.heldM,
               tOver ? "the wheel" : ri.turnDone ? "the heading" : "time or way", g_turnEnd.byWheel / 100, g_turnEnd.byHead / 100, g_turnEnd.peak / 10, g_turnEnd.st == 2 ? (unsigned)(now - g_turnEnd.tEnd) : 0u, g_turnEnd.hHead / 100, g_turnEnd.hStr / 100);
      logLine(b);
      g_turnEnd.passed(); g_move.quick = 0; tOver = 0;
    }
    static const int kMap[4] = { pipdraw::S_PARKED, pipdraw::S_IDLE, pipdraw::S_GUIDE, pipdraw::S_REVERSE };
    in.forceScreen = kMap[ro.screen & 3];
    in.parked = ro.screen == piprules::R_PARKED;
    in.turnSignal = ro.signal;
    in.sigLit = ro.sigLit;
    g_fast = ro.fast;
    g_gShown = (in.gOk || in.zSt == 2) && (ro.screen == piprules::R_PARKED || ro.screen == piprules::R_IDLE);
    g_songGuide = ro.songOnGuide;
    if (!ro.route) g_total = 0;
    const bool arOn = g_ar && ro.screen == piprules::R_GUIDE;   // v2.7
    in.ar = arOn;
    in.hideNext = g_noNext; in.hideEta = g_noEta; in.hideBar = g_noBar; in.hideGear = g_noGear; in.smallTurn = g_smallTurn;
    if (arOn) {   // v2.9: its own list
      in.hideLanes = g_arNoLanes; in.hideGulls = g_arNoGulls; in.turnSign = g_arTurn == 2 || (!g_arTurn && g_arNoGulls); in.hideNext = g_arNoNext; in.hideEta = g_arNoEta; in.hideRoad = g_arNoRoad; in.arLine = g_arLine;
    }
    if (arOn) g_fast = false;   // no lamp on that picture
    {  // v6.0b: the road the car is on and the neighbourhood, on every screen that has room (CDS)
      u32 k = 0;
      for (const char *q = c.croad; *q && k + 1 < sizeof in.road; q++) in.road[k++] = *q;
      in.road[k] = 0;
      k = 0;
      for (const char *q = c.street; *q && k + 1 < sizeof in.dong; q++) in.dong[k++] = *q;
      in.dong[k] = 0;
    }
    if (ro.route && !g_bmw) {
      in.cpRouting = true;
      in.onBridge = g_onBridge;
      in.cpTurn = ro.turn;
      in.destSide = g.type == 24 ? -1 : g.type == 25 ? 1 : 0;   // v4.4
      // v3.1 (the owner, 2026-12-25 20:39: "실제 들어오는 정보보다 항상 20m 먼저 적용해줘"): the turns' distances 20 m ahead of the phone's, the number
      // and the picture alike, in both modes. Not a camera's: at its 0 the driver would speed up in front of it. The rules above (which
      // turn is shown, when it is passed) go on by the phone's own distance
      const int lead = leadNow / 100;
      {  // v4.3: the manoeuvre's own words, for the junction's shape; only while the turn shown is the one they came with
        u32 k = 0;
        if (g.road[0] && !g.roadfb && !ro.held && ro.turn == turnOf(g))
          for (; g.road[k] && k + 1 < sizeof in.junc; k++) in.junc[k] = g.road[k];
        in.junc[k] = 0;
      }
      in.cpRemainM = ro.dist > lead ? ro.dist - lead : ro.dist < 0 ? ro.dist : 0;
      {  // v4.7: braking, the lead shrinks: the number went up again (12, 13, 14 m) while the car came nearer. It only counts down within a step
        alignas(8) static int shown = -1, raw = -1, turn = -1;
        if (turn == ro.turn && raw >= 0 && ro.dist >= 0 && ro.dist <= raw && shown >= 0 && in.cpRemainM > shown) in.cpRemainM = shown;
        shown = in.cpRemainM; raw = ro.dist; turn = ro.turn;
      }
      // v6.0 (the owner, 2026-12-21): the next turn under "다음", the route done as a bar, the road and the neighbourhood
      if (g.nx) {
        in.thenTurn = turnOfRaw(g.ntype, g.nangle, g.nside, g.nroad);
        // 상허니 (2027-01-02 07:22, a reader of the café: the phone says "3.3 km, then 452 m", the HUD said 3.3 and 3.8 km): from this turn to the next one, as
        // the phone's own list; until then from the car
        in.thenM = (int)g.nstep > 0 ? (int)g.nstep : 0;
      }
      {
        // the longest route left since the route began is its length; a new route starts the bar again (g_total = 0 below)
        if (g.rem > g_total) g_total = g.rem;
        in.routeLeftM = (int)g.rem;
        in.progress = g_total > 0 && g.rem <= g_total && g_total < 4000000u ? (int)((g_total - g.rem) * 1000u / g_total) : -1;  // 32-bit: no __aeabi_uldivmod on the unit
      }

      int nl = g.nl > 8 ? 8 : g.nl;
      in.cpLanes = nl;
      if (!in.hideLanes) for (int i = 0; i < nl; i++) {   // v3.6: for the row under the picture
        g_belowTake[i] = g.laneSt[i] >= 1; g_belowNa[i] = g.laneNa[i];
        { int d[3] = { 0, 0, 0 }; if (g.laneNa[i] > 0) g_belowNa[i] = pipdraw::laneOne(g.laneDir[i], g.laneNa[i], g.laneHl[i], d);   // v4.8
          for (int k = 0; k < 3; k++) g_belowDir[i][k] = d[k]; }
        g_belowN = nl;
      }
      for (int i = 0; i < nl; i++) {
        if (g.laneSt[i] >= 1)
          in.cpLaneMask |= (pipdraw::u16)(1u << i);
        in.cpLaneNa[i] = g.laneNa[i];
        in.cpLaneHl[i] = g.laneHl[i];
        for (int k = 0; k < 3; k++) in.cpLaneDir[i][k] = g.laneDir[i][k];
      }
      {  // v4.7, 상허니 (2026-12-28 23:56 "교차로 회전할 때 화면이 전환되는 느낌을 받는데"): TMAP goes on to its next step 10 m before the junction. The turn was
         // held at 0 m, but its lanes went and with them the row, the lines and the paving's shape, all in one picture. They stay until it is driven,
         // and what the phone tells now is what comes after it: "다음" stays too
        alignas(8) static int n, turn = -1, na[8], hl[8], dir[8][3]; alignas(8) static pipdraw::u16 mask;
        const int told = turnOf(g);
        if (ro.dist == 0 && ro.held && turn == ro.turn) {
          in.cpLanes = in.hideLanes ? 0 : n; in.cpLaneMask = mask;
          for (int i = 0; i < 8; i++) { in.cpLaneNa[i] = na[i]; in.cpLaneHl[i] = hl[i]; for (int k = 0; k < 3; k++) in.cpLaneDir[i][k] = dir[i][k]; }
          if (g.dist > 0) { in.thenTurn = told; in.thenM = (int)g.dist; }
        } else {
          turn = ro.turn; n = in.cpLanes; mask = in.cpLaneMask;
          for (int i = 0; i < 8; i++) { na[i] = in.cpLaneNa[i]; hl[i] = in.cpLaneHl[i]; for (int k = 0; k < 3; k++) dir[i][k] = in.cpLaneDir[i][k]; }
        }
      }
      {  // v5.7, 상허니 (2026-12-29 18:25): TMAP does not say "onto the bridge" as a step of its own here: "가온 네거리 / 가온 고가차도" (the junction / where to), then
         // "가온 고가차도 / 솔중로", off to the right. The turn before led onto it: the car is on it (18:12, by its altitude: 56 m, 65 m, 59 m), the way goes down
        alignas(8) static char was[64];
        alignas(8) static bool onto;
        if (in.junc[0]) {
          bool other = false;
          for (u32 i = 0; i < sizeof was && !other; i++) { other = was[i] != in.junc[i]; if (!was[i] || !in.junc[i]) break; }
          if (other) { onto = pipdraw::ontoBridge(was, in.junc); memcpy(was, in.junc, sizeof was); was[sizeof was - 1] = 0; }
        }
        if (onto) in.onBridge = true;
      }
      {  // 상허니 (2026-12-31 14:33, log 13:53:48): the next step, straight on, has the same name: this turn leads to it
        const char *a = in.junc, *b = g.nroad; while (*a && *a != '/' && *a == *b) { a++; b++; }
        while (*a == ' ') a++; while (*b == ' ') b++;
        in.intoIt = g.nx && ro.dist >= 0 && a != in.junc && (!*a || *a == '/') && (!*b || *b == '/') && pipdraw::jWay(turnOfRaw(g.ntype, g.nangle, g.nside, g.nroad)) == 2 && pipdraw::jWay(ro.turn) != 2;
      }
      {  // v6.4: what the map has where the phone's step is (60 m either way, from 350 m on): held until the next step. The phone's own words go first (junctionOf)
        alignas(8) static int turn = -1, dist, kind; alignas(8) static bool beside, down;
        if (ro.turn != turn || ro.dist > dist + 40 || ro.dist < 0) { turn = ro.turn; kind = 0; beside = down = false; }
        dist = ro.dist;
        const int e = pipdraw::g_ev, off = pipdraw::g_evCm / 100 - ro.dist, way = pipdraw::jWay(ro.turn);
        const int sd = way == 3 || ro.turn == pipdraw::T_EXIT_R ? 1 : way == 1 || ro.turn == pipdraw::T_EXIT_L ? 2 : 0;
        if (e && !kind && !down && ro.dist >= 0 && ro.dist <= 350 && off > -60 && off < 60) {
          const bool other = sd && sd == pipdraw::g_evSide;                      // to the side of the other road: past the structure, or down off it
          if (e == pipdraw::V_UP) { kind = pipdraw::J_OVER; beside = other; }
          else if (e == pipdraw::V_UIN) { kind = pipdraw::J_UNDER; beside = other; }
          else if (e == pipdraw::V_TIN && !other) kind = pipdraw::J_TUNNEL;
          else if (other && pipdraw::g_roadKind == pipdraw::R_OVER && (e == pipdraw::V_BR || e == pipdraw::V_DOWN || e == pipdraw::V_OFF)) down = true;
          if (kind || down) { alignas(8) char m[100]; snprintf(m, sizeof m, "pip: the phone's step in %d m by the map: %s%s", ro.dist, down ? "down off the elevated road" : kind == pipdraw::J_OVER ? "elevated road" : kind == pipdraw::J_UNDER ? "underpass" : "tunnel", beside ? ", past it" : ""); logLine(m); }
        }
        in.mapJ = kind; in.mapBeside = beside; in.mapDown = down;
      }
      {  // v4.3: while a turn is driven the phone already tells the next: its junction stays with it
        alignas(8) static pipdraw::Junc last;
        alignas(8) static int lastTurn = -1;
        if (in.junc[0]) { last = pipdraw::junctionOf(in); lastTurn = ro.turn; }
        else if (ro.turn == lastTurn && ro.dist >= 0 && ro.dist <= 20) { in.jRoads = last.roads; in.jKind = last.kind; in.jBeside = last.beside; in.jIc = last.ic; in.jDown = last.down; in.jHeld = true; }
        else lastTurn = -1;
      }
    }
  }
  {  // v5.3: the song; a new one is "fresh" for 6 s: shown on the guidance screen too. v5.4: two sources, the iPhone's (CarPlay)
     // and the factory player's (CDS entertainment.multimedia, USB / radio / Bluetooth): the one that changed last is shown
    alignas(8) static u32 seenSeq, tFresh, tCp, tMm;
    alignas(8) static bool seen;
    alignas(8) static char lastMm[96];
    if (s.song[0] && (!seen || s.songSeq != seenSeq)) {
      if (seen) tFresh = now ? now : 1;
      seenSeq = s.songSeq;
      seen = true;
      tCp = now ? now : 1;
    }
    bool mmNew = false;
    for (u32 i = 0; i < sizeof lastMm && !(mmNew = lastMm[i] != c.mmTitle[i]) && c.mmTitle[i]; i++) {}
    if (mmNew) {
      memcpy(lastMm, c.mmTitle, sizeof lastMm);
      if (c.mmTitle[0]) {
        tMm = now ? now : 1;
        tFresh = tMm;
        alignas(8) char b[160];
        snprintf(b, sizeof b, "pip: factory song: %s / %s", c.mmTitle, c.mmArtist);
        logLine(b);
      }
    }
    const bool useMm = c.mmTitle[0] && (!s.song[0] || tMm > tCp);
    memcpy(in.song, useMm ? c.mmTitle : s.song, sizeof in.song);
    memcpy(in.artist, useMm ? c.mmArtist : s.artist, sizeof in.artist);
    (void)tFresh;
    in.songFresh = g_songGuide;
    {  // v5.7: the key the rules watch (title + artist); a blank title is no change
      unsigned k = 0;
      for (const char *q = in.song; *q; q++) k = k * 131u + (unsigned char)*q;
      for (const char *q = in.artist; *q; q++) k = k * 131u + (unsigned char)*q;
      g_songKey = in.song[0] ? (k ? k : 1) : 0;
    }
  }
  if (!in.ar && !in.sport && ((g_idleAr && in.forceScreen == pipdraw::S_IDLE) || (g_parkAr && in.forceScreen == pipdraw::S_PARKED))) {   // v4.5
    const bool halt = g_carStale || in.speed <= 0;
    g_move.calm = true;
    g_move.step(-1, arSpeed(c, halt, now), g_carStale ? 0 : c.speed, c.headE4, halt, now, c.steer);
    in.idRoad = true;
    in.hideRoad = g_arNoRoad;   // v4.6: the AR list's own row
    in.arPhase = g_arStill ? 0 : g_move.phase(); in.arWave = g_arNoReal || g_arStill ? 0 : g_move.wave;
    in.arBend = g_arNoReal ? 0 : g_move.bendNow();
    if (!halt && !g_arStill) g_gShown = true;
  }
  if (!in.ar) {  // v5.6: the usual mode (Bridge)
    const int left = in.cpRouting ? in.cpRemainM : -1;
    const pipdraw::Junc j = pipdraw::junctionOf(in);
    const int kind = j.beside ? 0 : j.kind;
    const bool foot = g_bridge.enters(kind, left);
    g_onBridge = g_bridge.step(foot, foot, kind != 0, left, c.speed > 0 ? c.speed * 1000 / 36 : 0, g_carStale || in.speed <= 0, now);
  }
  if (in.ar) {  // v2.7: the arrows run only where it matters (arRuns), as fast as the car up to 60; otherwise the picture stands still and
                // costs what the usual one does
    const int left = in.cpRouting ? in.cpRemainM : -1;
    const bool halt = g_carStale || in.speed <= 0;
    g_move.calm = false;
    { const int w = in.cpRouting ? pipdraw::jWay(in.cpTurn) : -1; g_move.side = w < 0 || w == 2 ? 0 : w > 2 ? 1 : -1; g_move.side45 = w == 1 || w == 3; }
    g_move.step(left, arSpeed(c, halt, now), g_carStale ? 0 : c.speed, c.headE4, halt, now, c.steer);
    if (!g_arNoReal && !g_arStill) {   // v3.0: as the car moves
      in.arReal = true;
      // v3.3: the number leads by 20 m, as he asked; the way is drawn where the road really turns, or it bends before the junction does
      const int lead = leadNow, on = g_move.d > 0 ? g_move.d + lead : g_move.past < lead ? lead - g_move.past : 0;
      in.arM = left >= 0 && left < 1000 ? on / 100 : -1;
      {  // v3.6: the phone goes on to its next step 10 to 25 m before a tunnel's mouth or a bridge: what the car is about to go through was gone in
         // one picture. It stays and is driven through at the car's own speed: a bridge 5 m on, a tunnel's lamps 70
        alignas(8) static int lastK, lastCm, k, cm;
        alignas(8) static u32 tP;
        const pipdraw::Junc j = pipdraw::junctionOf(in);
        const u32 dt = tP && now - tP < 1500 ? now - tP : 0;
        tP = now;
        if (k) { cm -= halt ? 0 : (int)((u32)g_move.vCm * dt / 1000u); if (cm < (k == pipdraw::J_TUNNEL ? -7000 : k == pipdraw::J_OVER ? -pipdraw::kArClimbCm : -500)) k = 0; }
        if (left < 0) lastK = k = 0;
        else if (j.kind && !j.beside && left <= 300) {
          if (lastK && lastCm < 4500 && on > lastCm + 3000) { k = lastK; cm = lastCm; }   // v4.2: one right after the other: the first was gone in one picture, never driven through
          lastK = j.kind; lastCm = on;
        }
        else { if (lastK && lastCm < 4500) { k = lastK; cm = lastCm; } lastK = 0; }
        {  // v4.0, 상허니 (2026-12-30 20:13): a bridge the map alone knows of: gone in one picture at its foot. It is driven up as one the phone names
          alignas(8) static int upCm;
          if (pipdraw::g_ev == pipdraw::V_UP) upCm = pipdraw::g_evCm > 0 ? pipdraw::g_evCm : 1;
          else { if (upCm && upCm < 2500 && !k && left >= 0 && !(j.kind && left <= 300)) { k = pipdraw::J_OVER; cm = upCm; } upCm = 0; }
        }
        in.passKind = k; in.passCm = cm;
        {  // v4.5: on a bridge still? From its foot on for 1200 m, or until the next step is done; a way off to the side on it goes down (junctionOf)
          g_onBridge = g_bridge.step(k == pipdraw::J_OVER, k, j.kind && k != pipdraw::J_OVER, left, g_move.vCm, halt, now);   // v5.6: Bridge
        }
        if (k && cm > (k == pipdraw::J_OVER ? -pipdraw::kArClimbCm * 3 / 4 : -500) && !(in.arM >= 0 && in.arM <= 60)) in.hideGulls = true;            // the next turn's marks wait until it is behind
      }
      in.arPhase = g_move.phase(); in.arWave = g_move.wave;
      in.arBend = g_arNoBend ? 0 : g_move.bendNow();
      in.arLeave = g_move.leave / 16;   // v3.5
      in.arPast = g_move.past > lead ? (g_move.past - lead) / 100 : 0;
      const int tn = in.cpTurn;
      {  // v4.7: by the highest speed on this step, so that braking for the exit does not close it again
        alignas(8) static int fast, turn = -1, dist;
        if (tn != turn || left > dist + 50 || left > 300) { fast = 0; turn = tn; }
        dist = left;
        const int kmh = g_move.vCm * 36 / 1000; if (kmh > fast) fast = kmh;
        const int s8 = fast * 100 / 36, off = fast * 7 / 10;
        in.arFrom = s8 > 290 ? 290 : s8 < 90 ? 90 : s8; in.arOff = off > 85 ? 85 : off < 55 ? 55 : off;
      }
      g_asideM = 0;
      const bool aside = tn == pipdraw::T_EXIT_R || tn == pipdraw::T_EXIT_L || tn == pipdraw::T_FORK_R || tn == pipdraw::T_FORK_L || tn == pipdraw::T_KEEP_R || tn == pipdraw::T_KEEP_L;
      if (tn == pipdraw::T_RIGHT || tn == pipdraw::T_LEFT || tn == pipdraw::T_SHARP_R || tn == pipdraw::T_SHARP_L) in.arTurned = g_move.done(tn == pipdraw::T_RIGHT || tn == pipdraw::T_SHARP_R);
      // v4.7: a turn to the side only (a junction with a slanting road): driven at some 45 degrees. A U-turn and a roundabout: by the car's turning, or 35 m
      // on. Until then they stood there for 60 m and the straight way followed in one picture
      if ((tn == pipdraw::T_SLIGHT_R || tn == pipdraw::T_SLIGHT_L) && !in.onBridge) { const pipdraw::Junc j = pipdraw::junctionOf(in); if (!j.beside && !j.down) in.arTurned = g_move.done(tn == pipdraw::T_SLIGHT_R, 3600); }
      const bool round = tn == pipdraw::T_ROUND_R || tn == pipdraw::T_ROUND_L || tn == pipdraw::T_ROUND_S;
      g_move.full = in.arTurned >= 250 || (tn == pipdraw::T_UTURN && (g_move.turned > 15000 || g_move.turned < -15000)) || (round && in.arPast >= 35) || (aside && in.arPast >= in.arOff);
      if (aside) g_asideM = in.arOff + 25;
      if (!halt && ((left >= 0 && left <= 1000) || in.arBend || pipdraw::arRuns(in, left))) g_gShown = true;
      if (!halt && left >= 0 && left <= 40) g_arFast = true;   // v5.0
    } else {
      alignas(8) static u32 tAr, ph;
      alignas(8) static int eased = -1;   // v2.9: 1/16 m
      const int to = in.cpRouting ? in.cpRemainM * 16 : -1;
      const u32 dt = tAr && now - tAr < 400 ? now - tAr : 0;
      tAr = now;
      if (!g_carStale && !g_arStill && pipdraw::arRuns(in, in.cpRouting ? in.cpRemainM : -1)) {
        ph += dt * (u32)(in.speed > 60 ? 60 : in.speed) * 4u;   // 60 km/h: 240000 a second of 262144 = 0.9 waves
        g_gShown = true;
        // the phone's distance comes in steps: the bend glides after it, about half a second behind; a jump (a new turn) is taken at once
        const int gap = to - eased;
        if (to < 0 || eased < 0 || gap > 16 * 16 || gap < -80 * 16) eased = to;
        else eased += gap * (int)dt / (int)(dt + 400);
      } else eased = to;
      in.arM = to >= 0 && to < 1000 * 16 ? eased / 16 : -1;
      in.arPhase = (int)(ph >> 10 & 255u);
    }
  }
  {  // 상허니 (2026-12-31, v4.3): the mini map: near the destination or a turn by the menu's rows, or all the way in its own mode
    const bool guide = in.forceScreen == pipdraw::S_GUIDE && in.cpRouting, idle = in.forceScreen == pipdraw::S_IDLE && !in.sport && !in.cpRouting;
    const bool all = guide ? g_mapMode : idle && g_idleMap, end = in.ar ? g_arMapEnd : g_mapEnd, turn = in.ar ? g_arMapTurn : g_mapTurn;
    const auto way = [](int t) { switch (t) { case pipdraw::T_RIGHT: case pipdraw::T_SHARP_R: return 90; case pipdraw::T_LEFT: case pipdraw::T_SHARP_L: return -90; case pipdraw::T_UTURN: return 180;
      case pipdraw::T_SLIGHT_R: case pipdraw::T_FORK_R: case pipdraw::T_KEEP_R: case pipdraw::T_EXIT_R: return 35; case pipdraw::T_SLIGHT_L: case pipdraw::T_FORK_L: case pipdraw::T_KEEP_L: case pipdraw::T_EXIT_L: return -35; } return 0; };
    // 상허니 (2027-01-02 07:31 "미니맵모드에서 회전과 회전교차로 방향 표시가 잘 안되. 교차로 진입에서 끝나더라구"): a roundabout was told to the map as "no turn"
    const auto said_ = [&way](int type, int angle, int turn) { return type == 6 || type == 7 || type == 19 || (type >= 28 && type <= 46) ? minimap::roundabout(angle, type >= 28 ? type - 27 : 0)
      // 상허니 (2027-01-02 13:59 "비스듬한 왼쪽길 값이 안와?"): at some junctions TMAP sends the way out's angle with the step (0x5202, 11): a left or right of its own angle then
      : (type == 1 || type == 2 || type == 47 || type == 48) && (angle < 0 ? -angle : angle) >= 20 && (angle < 0 ? -angle : angle) <= 150 && (angle < 0) == (type == 1 || type == 47) ? angle : way(turn); };
    minimap::Phone h = { guide && s.have && s.dist >= 0, said_(g.type, g.angle, turnOf(g)), s.dist, g.nx ? said_(g.ntype, g.nangle, turnOfRaw(g.ntype, g.nangle, g.nside, g.nroad)) : 0, g.nx ? g.nstep : -1, (int)(s.rem > 9999999u ? 9999999u : s.rem) };
    // 상허니 (2026-12-31 17:56): the phone ends its route at the destination and the directions stand a few seconds longer: the map too, not the AR picture once more
    alignas(8) static minimap::Phone hWas; if (h.route) hWas = h; else if (guide && g_mini.atEnd) h = hWas;
    const int cm = g_carStale || c.speed <= 0 ? 0 : c.cmS > 0 ? c.cmS : c.speed * 28, gps = c.headE4 >= 0 && c.headE4 <= 3600000 ? c.headE4 / 625 : -1;
    alignas(8) static int said = -1; alignas(8) static u32 worst;
    const u32 t0 = nowMs();
    const minimap::Scene *m = (guide && (all || end || turn)) || all ? g_mini.step(h, end, turn, all, cm, gps, now) : 0;
    if (!guide && !all) g_mini.rest();
    const u32 took = nowMs() - t0; if (took > worst) worst = took;
    in.map = m; in.mapMode = all;
    if (guide && !in.ar && !all && in.limitOn && in.limitKmh > 0 && in.speed > in.limitKmh) { g_gShown = true; g_arFast = true; }   // the arrow between red and white: 7 pictures a second
    if (m && cm > 0) { g_gShown = true; if (m->line && m->v->spot >= 0 && m->v->spot - m->s < 400) g_arFast = true; }
    const int kind = m ? m->kind : -1;
    if (kind != said) {                                                  // no place in the log
      static const char *const kName[] = { "none", "the streets only", "the way ahead", "the turn", "the destination" };
      alignas(8) char b[140]; snprintf(b, sizeof b, "pip: mini map: %s (step in %d m, destination %d m, %d looks, slowest %u ms)", kName[kind + 1], s.dist, h.rem, g_mini.solves, worst); logLine(b);
      said = kind; worst = 0;
    }
  }
  if (u32 e = epochSec()) {
    u32 k = e + 9 * 3600;  // KST
    u32 sec = k % 86400u;
    in.clockH = (int)(sec / 3600u);
    in.clockM = (int)(sec / 60u % 60u);
    int y, mo, d, wd;
    civil(k / 86400u, y, mo, d, wd);
    in.dateMo = mo; in.dateD = d; in.weekday = wd;
    if (s.eta > e && s.eta - e < 99u * 3600u) in.leftMin = (int)((s.eta - e + 59u) / 60u);   // v4.3: the time left, by the iPhone's arrival time
  }
}

// ---- the session (NEXTHUD's steps) ---------------------------------------------------------------------------------------------
struct ScreenApi {
  int (*screen_create_context)(void **, int);
  int (*screen_destroy_context)(void *);
  int (*screen_get_context_property_iv)(void *, int, int *);
  int (*screen_get_context_property_pv)(void *, int, void **);
  int (*screen_get_display_property_iv)(void *, int, int *);
  int (*screen_create_window)(void **, void *);
  int (*screen_destroy_window)(void *);
  int (*screen_create_window_buffers)(void *, int);
  int (*screen_set_window_property_iv)(void *, int, const int *);
  int (*screen_set_window_property_pv)(void *, int, void **);
  int (*screen_set_window_property_cv)(void *, int, int, const char *);
  int (*screen_get_window_property_iv)(void *, int, int *);
  int (*screen_get_window_property_pv)(void *, int, void **);
  int (*screen_get_buffer_property_iv)(void *, int, int *);
  int (*screen_get_buffer_property_pv)(void *, int, void **);
  int (*screen_post_window)(void *, void *, int, const int *, int);
  int (*screen_flush_context)(void *, int);
  bool load() {
    void *h = dlopen("libscreen.so.1", 2);
    if (!h) h = dlopen("libscreen.so", 2);
    if (!h) { logLine("pip: no libscreen.so.1"); return false; }
    struct Sym { const char *name; void **to; };
    const Sym syms[] = {
      { "screen_create_context", (void **)&screen_create_context }, { "screen_destroy_context", (void **)&screen_destroy_context },
      { "screen_get_context_property_iv", (void **)&screen_get_context_property_iv },
      { "screen_get_context_property_pv", (void **)&screen_get_context_property_pv },
      { "screen_get_display_property_iv", (void **)&screen_get_display_property_iv },
      { "screen_create_window", (void **)&screen_create_window }, { "screen_destroy_window", (void **)&screen_destroy_window },
      { "screen_create_window_buffers", (void **)&screen_create_window_buffers },
      { "screen_set_window_property_iv", (void **)&screen_set_window_property_iv },
      { "screen_set_window_property_pv", (void **)&screen_set_window_property_pv },
      { "screen_set_window_property_cv", (void **)&screen_set_window_property_cv },
      { "screen_get_window_property_iv", (void **)&screen_get_window_property_iv },
      { "screen_get_window_property_pv", (void **)&screen_get_window_property_pv },
      { "screen_get_buffer_property_iv", (void **)&screen_get_buffer_property_iv },
      { "screen_get_buffer_property_pv", (void **)&screen_get_buffer_property_pv },
      { "screen_post_window", (void **)&screen_post_window }, { "screen_flush_context", (void **)&screen_flush_context } };
    for (const Sym &s : syms) {
      *s.to = dlsym(h, s.name);
      if (!*s.to) {
        alignas(8) char b[96];
        snprintf(b, sizeof b, "pip: libscreen has no %s", s.name);
        logLine(b);
        return false;
      }
    }
    return true;
  }
};
alignas(8) ScreenApi g_api;
alignas(8) bool g_apiOk;
alignas(8) ScreenOutput<ScreenApi> g_out;
alignas(8) Session g_ss;

bool replayFrames() {
  alignas(8) static u8 b[512];
  for (u32 i = 0; i < T::phase_b_count; i++) {
    u32 n = 0;
    u16 m;
    alive(nowMs());
    if (!graphFrame(i, g_ss.handle, b, n, m) || !g_ss.call(m, b, n))
      return false;
  }
  return true;
}
// v3.6, 상허니: the lanes under our picture (pipbelow.h). After every route start of ours the row is sent again: the start empties it
bool belowSend(const kombi::Lanes &l) {
  return pipbelow::update(l, g_ss.handle, [](u32 i, u8 *b, u32 &n, u16 &m) { alive(nowMs()); return graphFrame(i, g_ss.handle, b, n, m); },
                          [](u16 m, const u8 *b, u32 n) { return g_ss.call(m, b, n); });
}
alignas(8) piprules::Anew g_anew;   // the instruments began the HUD anew
alignas(8) bool g_sinkSame, g_sinkBack;   // told by drain: the same HUD once more; back from the instrument display
bool replayRoute() {
  g_anew.own(nowMs());
  if (!replayFrames()) return false;
  // v5.7, 상허니 (2026-12-29 18:13 "차선 정보가 자꾸 사라졌다 나타나"): the start empties the row, and it waited its second like a new one, twice at every warning of the
  // car (log 18:12:24..34: six times in ten seconds). The same row goes again at once behind the start
  if (g_belowPace.sent.n && !g_belowNo) {
    alignas(8) static kombi::Lanes w;
    w = g_belowPace.sent;
    if (!belowSend(w)) {
      if (g_ss.broken) return false;
      memset(&g_belowPace.sent, 0, sizeof g_belowPace.sent); g_belowPace.any = false;   // belowStep tries once more, and gives up by its own rule
    }
  }
  return true;
}
// v5.8: maneuver 0's block alone, in place, the row as it stands within it: our picture's hold back from the car's warning (piprules::Repair).
// false: not taken
alignas(8) piprules::Repair g_repair;
bool repairPart() {
  alignas(8) static kombi::Lanes w;
  w = g_belowPace.sent;
  if (g_belowNo) w.n = 0;
  return belowSend(w);
}
// once a round while our picture shows; false: the connection is gone
bool belowStep(u32 now) {
  if (g_belowNo) return true;
  alignas(8) static kombi::Lanes w;
  w.n = 0;
  if (g_below && g_belowN > 0 && !pipbelow::row(w, g_belowN, g_belowTake, g_belowDir, g_belowNa)) w.n = 0;
  if (!g_belowPace.due(now, w)) return true;
  const u32 t0 = nowMs();
  if (!belowSend(w)) {
    if (g_ss.broken) return false;
    g_belowNo = true;
    logLine("pip: lanes under the picture: refused by the instrument: into our picture again until the next start");
    return true;
  }
  g_belowPace.took(now, w);
  alignas(8) char b[120];
  u32 k = (u32)snprintf(b, sizeof b, "pip: lanes under the picture%s: %u sent (%u ms):", g_ar ? " (AR)" : "", w.n, nowMs() - t0);
  for (u32 i = 0; i < w.n && k + 12 < sizeof b; i++) {
    k += (u32)snprintf(b + k, sizeof b - k, " %s%u", w.kind[i] == kombi::kLaneTake ? "*" : "", w.arrow[i]);
    for (u32 q = 0; q < w.extraCount[i] && k + 6 < sizeof b; q++) k += (u32)snprintf(b + k, sizeof b - k, "+%u", w.extra[i][q]);
  }
  logLine(b);
  return true;
}
void closeAll(bool cancel) {
  g_belowPace.reset();
  if (cancel)
    g_ss.stop();
  else {  // a BMW route owns the guidance now: only our ends closed
    if (g_ss.gFd >= 0) close(g_ss.gFd);
    if (g_ss.udpFd >= 0 && g_ss.localPort) g_ss.sd(0);
    if (g_ss.udpFd >= 0) close(g_ss.udpFd);
    if (g_ss.sinkFd >= 0) close(g_ss.sinkFd);
    g_ss.gFd = g_ss.udpFd = g_ss.sinkFd = -1;
  }
  g_out.close();
  unlink(kAliveF);
}
bool openAll(u32 now) {
  alive(now);  // the KOMBI worker steps aside first (its tick is 500 ms)
  sleepMs(700);
  if (!g_apiOk) g_apiOk = g_api.load();
  if (!g_apiOk) return false;
  g_out.init(&g_api, sleepMs);
  if (!g_out.inspect()) { logLine("pip: Screen refused"); g_out.close(); return false; }
  Config c;
  c.g30();
  g_ss.init(c);
  alive(nowMs());
  if (!g_ss.connectSink()) { logLine("pip: no DisplaySink from the cluster"); closeAll(false); return false; }
  alignas(8) char b[96];
  snprintf(b, sizeof b, "pip: newDisplaySink: %s (selection %u)", g_ss.sink == kHudSink ? "HUD 277x160" : "instrument display 620x313", g_ss.sel);
  logLine(b);
  // v3.7: the instrument display is served too (closed until v3.6, so with a map view in the instrument at the start nothing came)
  g_out.profile = kMetaHudMap;
  alive(nowMs());
  if (!g_ss.startGuidance() || !g_out.create()) { logLine("pip: guidance or the window refused"); closeAll(true); return false; }
  return true;
}
bool drain(int fd, bool sink) {
  for (int rounds = 0; rounds < 16; rounds++) {
    alignas(8) u8 h[16];
    long r = g_ss.s.recv_(fd, h, 16, kMsgPeek | kMsgDontwait);
    if (r == 0) return false;
    if (r < 16) return true;
    u32 len = get32(h + 4);
    if (len < 8 || len > 1000000) return false;
    u32 total = len + 8, first = total < 2048 ? total : 2048;
    alignas(8) static u8 m[2048], junk[512];
    if (!g_ss.recvAll(fd, m, first)) return false;
    for (u32 left = total - first; left;) {
      u32 k = left > sizeof junk ? (u32)sizeof junk : left;
      if (!g_ss.recvAll(fd, junk, k)) return false;
      left -= k;
    }
    if (!sink || g_ss.cookie(m, total)) continue;
    u32 se = 0;
    Sink k2 = total <= 2048 ? parseSink(m, total, 0, 0, &se) : kNoSink;
    if (k2 == kNoSink) continue;
    if (k2 != g_ss.sink)
      logLine(k2 == kHudSink ? "pip: newDisplaySink again: HUD 277x160 (selection 0)" : "pip: newDisplaySink again: instrument display 620x313 (selection 1)");
    if (k2 == kHudSink) (g_ss.sink == kHudSink ? g_sinkSame : g_sinkBack) = true;
    g_ss.sink = k2;
    g_ss.sel = se;
    alignas(8) u8 p[18];
    completion(p, se);
    if (!g_ss.sendAll(fd, p, 18)) return false;
  }
  return true;
}

// the picture: pipdraw's RGBA into the HUD's BGRA (the HUD adds light: black is see-through)
alignas(8) u32 g_drawMs, g_draws, g_postMs, g_posts, g_maxDraw;  // the load, logged once a minute
alignas(8) u8 g_rgba[pipdraw::W * pipdraw::H * 4];
alignas(8) u8 g_hud[kHudW * kHudH * 4];
alignas(8) piprules::Credit g_credit;
u32 compose(u32 now, int &screen) {
  alignas(8) static pipdraw::Inputs in;
  g_arFast = false;                              // v5.0: before inputs(), which sets it
  inputs(in, now);
  in.credit = g_credit.wants(now, g_car.rpm > 0 || g_car.speed > 0);
  pipdraw::g_creditSeen = false;
  pipdraw::g_drawNow = now;
  pipdraw::g_drawScrolled = false;
  screen = (int)pipdraw::draw(g_rgba, in);
  u32 h = 2166136261u;
  for (u32 i = 0; i < (u32)kHudW * kHudH; i++) {
    const u8 *s = g_rgba + i * 4;
    u8 *d = g_hud + i * 4;
    d[0] = s[2]; d[1] = s[1]; d[2] = s[0]; d[3] = 255;
    h = (h ^ (s[0] + (s[1] << 8) + (s[2] << 16))) * 16777619u;
  }
  return h;
}

// ---- v5.6: what the HMI does while the car's values stand still -----------------------------------------------------------------------
// The owner, 2026-12-24 11:23 ("만들어줘", to finding the cause of the stops). The values come through the HMI's bmw::Looper threads; every
// so often nothing comes for 42-60 s, then all of it at once, and the factory watchdog's notes of two restarts (12-21 20:36, 12-23 08:35)
// were taken inside such a stop: two Loopers spinning. Those notes say that they spin, not where. This process is not the HMI, so it
// can look: when the values are late it starts a shell of its own that writes down, by the unit's own pidin (read only), each HMI thread's
// state, last kernel call and the addresses it is at, and the libraries' places to read them by. On the disk, as a stop may end in a restart; "Copy logs to
// USB" takes it as cpa_stall.log. Nothing runs otherwise, only with the ignition on.
// v5.7 (the owner, 11:37: "원칙적으로 시스템에 부하는 주면 안되고, 저장공간이 꽉차면 안되"): at the start of a stop and once 25 s into it
// (then only where the threads are), at most 2 stops a start; the comparison with all well once a version, not once a start. The file
// holds 200 KB at most and one before it; with under 50 MB free on the disk (or df not saying) nothing is written at all
typedef int (*SpawnFn)(const char *, int, const int *, const void *, char *const *, char *const *);
struct Stall {  // when to look (the time rules alone, so the test can replay them)
  bool on = false, base = false;
  u32 t0 = 0, shots = 0, stops = 0;
  // 0 nothing, 1 the comparison, 2 a look into a stop, 3 it ended
  int step(u32 now, u32 at, bool ign, bool moving, u32 up, u32 &ms) {
    const u32 late = at && (int)(now - at) > 0 ? now - at : 0;
    ms = late;
    if (on) {
      if (late < 1000 || !ign) { on = false; ms = now - t0; return 3; }
      if (stops <= 2 && shots == 1 && late >= 28500) { shots++; return 2; }
      return 0;
    }
    // vehicle.time alone comes every 5 s; driving, the revs come several times a second
    if (at && ign && late >= (moving ? 3500u : 7500u) && late < 120000) {
      on = true; t0 = at; shots = 1; stops++;
      return stops <= 2 ? 2 : 0;
    }
    if (!base && at && ign && late < 1000 && up >= 150000) { base = true; return 1; }
    return 0;
  }
};
alignas(8) Stall g_stall;
void stallShot(const char *what, u32 ms, bool libs, bool once) {
  alignas(8) static SpawnFn sp;
  if (!sp) {
    void *h = dlopen("libc.so.3", 2);
    sp = h ? (SpawnFn)dlsym(h, "spawn") : nullptr;
  }
  alignas(8) static int map[3] = { -1, -1, -1 };
  alignas(8) static unsigned long long inherit[64];
  alignas(8) static char sc[1600];
  snprintf(sc, sizeof sc,
           "R=/dev/shmem/cpa-stall.run; [ -f $R ] && exit 0; echo 1 > $R; "
           "D=/var/opt/hmi/data/rw/carplaymenu; [ -d $D ] || D=/fs/sda1/opt/hmi/data/ID5/carplaymenu; mkdir -p $D/logs; F=$D/logs/cpa-stall.log; %s"
           "set -- $(df -k -P $D 2>/dev/null | grep -v ilesystem); [ \"${4:-0}\" -gt 51200 ] || { rm -f $R; exit 0; }; "
           "set -- $(ls -ld $F 2>/dev/null); [ \"${5:-0}\" -gt 200000 ] && mv -f $F $F.1; "
           "{ echo \"== CPA_own v4.5 %s: %u ms ==\"; date; "
           "T=/dev/shmem/cpa-stall.txt; pidin -p HmiMain3D -F \"%%b %%h %%p %%J %%B %%K\" > $T; echo \"-- threads\"; cat $T; "
           "echo \"-- backtrace\"; pidin -p HmiMain3D backtrace; "
           "pidin -p HmiMain3D regs >> $T; echo \"== done\" >> $T; %s date; echo \"== end ==\"; } >> $F 2>&1 < /dev/null; rm -f $R",
           once ? "B=$D/logs/cpa-stall.v59; [ -f $B ] && { rm -f $R; exit 0; }; echo 1 > $B; " : "", what, ms,
           libs ? "echo \"-- mem\"; pidin -p HmiMain3D mem | grep \"[.]so\";" : "");
  alignas(8) static char a0[] = "ksh", a1[] = "-c";
  alignas(8) static char *argv[] = { a0, a1, sc, 0 };
  alignas(8) static char e0[] = "PATH=/bin:/usr/bin:/sbin:/usr/sbin:/proc/boot";
  alignas(8) static char *const envp[] = { e0, 0 };
  alignas(8) static const char kKsh[] = "/bin/ksh";
  const int pid = sp ? sp(kKsh, 3, map, inherit, argv, envp) : -1;
  alignas(8) char m[120];
  snprintf(m, sizeof m, "pip: stall: %s, %u ms: %s", what, ms, pid == -1 ? "the look could not be started" : "the HMI's threads written down");
  logLine(m);
}
// v4.3 (the owner, 2026-12-26: "카플레이 연결되어 있지 않아도 메뉴에서 재시작하면 재시작이 되도록 해줘"): the menu's USB rows and "Restart head
// unit" ask through a file, and only mm-ipod, which lives with a CarPlay session, took it; the HMI may start nothing itself (car
// 17:43:15: pid -1). This process runs from the boot on, as root as mm-ipod does: it takes a request nobody has taken for 1.2 s. The
// file is removed first, and only who removed it starts usb.sh, so never two. usb.sh then does what it does for mm-ipod
bool usbDue(const char *c, u32 now, char *act) {
  if (c[0] != 'U' || c[1] != 'S' || c[2] != 'B' || c[3] != '1' || c[4] != ' ') return false;
  const char *q = c + 5;
  u32 ms = 0, nd = 0;
  for (; *q >= '0' && *q <= '9' && nd < 10; q++, nd++) ms = ms * 10 + (u32)(*q - '0');
  if (!nd || *q != ' ') return false;
  const u32 age = now - ms;
  if (age < 1200 || age >= 10000) return false;
  static const char *const kAct[6] = { "copy", "update", "reboot", "remove", "off", "back" };
  q++;
  for (int i = 0; i < 6; i++) {
    u32 k = 0;
    while (kAct[i][k] && q[k] == kAct[i][k]) k++;
    if (!kAct[i][k] && (!q[k] || q[k] == '\n')) { memcpy(act, kAct[i], k + 1); return true; }
  }
  return false;
}
void usbStep(u32 now) {
  alignas(8) static u32 tLast;
  if (now - tLast < 500) return;
  tLast = now;
  alignas(8) static const char kReqF[] = "/dev/shmem/carplaymenu-usbreq";
  const int fd = open(kReqF, 0);
  if (fd < 0) return;
  alignas(8) char b[48], act[8];
  const long n = read(fd, b, sizeof b - 1);
  close(fd);
  if (n <= 0) return;
  b[n] = 0;
  if (!usbDue(b, now, act)) return;
  alignas(8) static SpawnFn sp;
  if (!sp) {
    void *h = dlopen("libc.so.3", 2);
    sp = h ? (SpawnFn)dlsym(h, "spawn") : nullptr;
  }
  if (!sp || unlink(kReqF) != 0) return;   // mm-ipod took it just now
  alignas(8) static int map[3] = { -1, -1, -1 };
  alignas(8) static unsigned long long inherit[64];
  alignas(8) static char sc[160];
  snprintf(sc, sizeof sc, "exec /bin/ksh /var/opt/hmi/data/rw/Plugins/CarPlayMenu/usb.sh %s pip < /dev/null > /dev/null 2>&1", act);
  alignas(8) static char a0[] = "ksh", a1[] = "-c";
  alignas(8) static char *argv[] = { a0, a1, sc, 0 };
  alignas(8) static char e0[] = "PATH=/bin:/usr/bin:/sbin:/usr/sbin:/proc/boot";
  alignas(8) static char *const envp[] = { e0, 0 };
  alignas(8) static const char kKsh[] = "/bin/ksh";
  const int pid = sp(kKsh, 3, map, inherit, argv, envp);
  alignas(8) char m[120];
  snprintf(m, sizeof m, "pip: the menu asked without CarPlay: usb.sh %s: %s", act, pid == -1 ? "could not be started" : "started");
  logLine(m);
}
// v5.9: where the Loopers came from: pidin gives two or three addresses of each, not enough to tell whose work it is. From pidin's own
// lists (the thread's name, its pid, pc, lr and sp) the words on each Looper's stack that point into program code, by reading the
// process's memory file: read only, 1.5 KB a thread, four threads; the HMI is not stopped for it
long (*g_lseek)(int, long, int);
u32 hexOf(const char *s) {
  u32 v = 0;
  for (int i = 0; i < 8; i++) {
    const char c = s[i];
    const int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
    if (d < 0) break;
    v = v << 4 | (u32)d;
  }
  return v;
}
const char *findIn(const char *a, const char *end, const char *w) {
  for (; a < end && *a; a++) {
    u32 k = 0;
    while (w[k] && a + k < end && a[k] == w[k]) k++;
    if (!w[k]) return a;
  }
  return nullptr;
}
void stallLine(const char *s) {
  for (int i = 0; i < 2; i++) {
    alignas(8) char p[160];
    snprintf(p, sizeof p, "%s/logs/cpa-stall.log", kCfgDirs[i]);
#ifdef PIP_HOST
    const int fd = open(p, 0x401);
#else
    const int fd = open(p, 0x9);  // QNX O_WRONLY|O_APPEND: only where the shell made it
#endif
    if (fd < 0) continue;
    u32 n = 0;
    while (s[n]) n++;
    write(fd, s, n);
    write(fd, "\n", 1);
    close(fd);
    return;
  }
}
void stallStacks() {
  static const char *const kT = "/dev/shmem/cpa-stall.txt";
  alignas(8) static char b[40000];
  const int n = readFile(kT, b, sizeof b);
  if (n <= 0) return;
  const char *end = b + n;
  if (!findIn(end - (n < 40 ? n : 40), end, "== done")) return;  // still being written
  unlink(kT);
  if (!g_lseek) g_lseek = (long (*)(int, long, int))dlsym(dlopen("libc.so.3", 2), "lseek");
  if (!g_lseek) return;
  int seen = 0;
  for (const char *l = b; l < end && seen < 4;) {
    const char *e = l;
    while (e < end && *e != '\n') e++;
    if (findIn(l, e, "bmw::Looper")) {
      const char *q = l;
      while (*q == ' ') q++;
      const int tid = toInt(q);
      // the registers' block of this thread: "  397370  23 n/zipped/HmiMain3D"
      for (const char *r = e; r < end;) {
        const char *re = r;
        while (re < end && *re != '\n') re++;
        const char *w = r;
        while (*w == ' ') w++;
        if (*w >= '0' && *w <= '9' && findIn(w, re, "HmiMain3D")) {
          const int pid = toInt(w);
          while (*w == ' ') w++;
          if (*w >= '0' && *w <= '9' && toInt(w) == tid) {
            const char *blockEnd = findIn(re, end, "spsr:");
            const char *sp = blockEnd ? findIn(re, blockEnd, " sp:") : nullptr;
            const char *pc = blockEnd ? findIn(re, blockEnd, " pc:") : nullptr, *lr = blockEnd ? findIn(re, blockEnd, " lr:") : nullptr;
            if (sp && pc && lr) {
              seen++;
              alignas(8) static u32 st[384];
              alignas(8) static char m[700];
              alignas(8) char p[64];
              int k = snprintf(m, sizeof m, "-- stack of %d (sp %08x pc %08x lr %08x):", tid, hexOf(sp + 4), hexOf(pc + 4), hexOf(lr + 4));
              snprintf(p, sizeof p, "/proc/%d/as", pid);
              const int fd = open(p, 0);
              long got = -1;
              if (fd >= 0) {
                if (g_lseek(fd, (long)hexOf(sp + 4), 0) != -1) got = read(fd, st, sizeof st);
                close(fd);
              }
              if (got <= 0) snprintf(m + k, sizeof m - k, " not readable");
              for (u32 i = 0, c = 0; got > 0 && i < (u32)got / 4 && c < 48; i++)
                if ((st[i] >= 0x78000000u && st[i] < 0x7a000000u) || (st[i] >= 0x00100000u && st[i] < 0x02c00000u)) {
                  k += snprintf(m + k, sizeof m - k, " %x:%08x", i * 4, st[i]);
                  c++;
                }
              stallLine(m);
            }
            break;
          }
        }
        r = re + 1;
      }
    }
    l = e + 1;
  }
}
void stallStep(u32 now) {
  alignas(8) static u32 tUp;
  if (!tUp) tUp = now ? now : 1;
  alignas(8) static u32 tLook;
  if (tLook && now - tLook >= 2000 && now - tLook < 12000) stallStacks();  // the shell is through in about a second
  u32 ms = 0;
  const int r = g_stall.step(now, g_carAt, g_car.key == 10, g_car.speed > 0, now - tUp, ms);
  if (r == 1 || r == 2) tLook = now ? now : 1;
  if (r == 1) stallShot("all well", 0, true, true);
  else if (r == 2) stallShot("the values stopped", ms, g_stall.shots == 1, false);
  else if (r == 3) {
    alignas(8) char m[100];
    snprintf(m, sizeof m, "pip: stall: over after %u ms (stop %u of this start)", ms, g_stall.stops);
    logLine(m);
  }
}

}  // namespace pipon
#include "pipalert.h"
namespace pipon {
// v3.2 (the owner, 2026-12-25 21:03): without CarPlay too. The picture needs the KOMBI worker's state only for the iPhone's part; the rest
// (gear, revs, speed, sport, parking, the road's name, the radio's or the stick's song) comes from the HMI's file, there from the start.
// So with no state for 15 s (or never one) the PiP goes on by itself: a state of its own with no route, and the warnings read here.
//   opened  30 s after this process began (the cluster has its own start first), with the ignition on and values under 5 s old
//   kept    through a stop of the car's values of up to 2 minutes (seen: 42-60 s)
//   left    to the factory while it guides, and when the ignition goes off
alignas(8) pipal::Alert g_alertW;
alignas(8) bool g_soloWas;
bool soloWant(u32 now, u32 tStart, bool on, bool up) {
  const bool phone = g_st.t && !g_soloWas && piprules::ageMs(now, g_st.t) < 15000;
  if (!on || g_noSolo || phone || !g_car.any || !g_carAt || g_car.key != 10 || g_car.guidance == 1) return false;
  const int age = (int)(now - g_carAt);
  return up ? age < 120000 : age < 5000 && now - tStart >= 30000;
}
void soloState(u32 now, int gen) {
  if (!g_soloWas) { g_soloWas = true; g_alertW.init(); logLine("pip: no CarPlay: the picture goes by the car's own values"); }
  g_alertW.poll(now, kCfgDirs[0]);
  const pipal::AlertState &a = pipal::g_alert;
  memset(&g_st, 0, sizeof g_st);
  g_st.t = now; g_st.gen = gen < 0 ? 0 : gen;
  g_st.warnAgo = !a.ends ? 0 : now - a.endAt > 600000 ? 600000 : now - a.endAt;
  g_st.warn = a.on; g_st.warnLive = a.live; g_st.fnavReg = (int)a.regs; g_st.warnBar = -1;
  if (a.on) {
    u32 i = 0;
    for (; a.text[i] && i + 1 < sizeof g_st.warnS; i++) g_st.warnS[i] = a.text[i];
    for (i = 0; a.dist[i] && i + 1 < sizeof g_st.warnD; i++) g_st.warnD[i] = a.dist[i];
    g_st.warnBar = a.bar > 0 ? a.bar : a.mMax > 0 ? (int)((u32)(a.mMax - a.m) * 100u / (u32)a.mMax) : -1;
  }
}
void soloEnd(bool phone) {
  if (!g_soloWas) return;
  g_soloWas = false;
  g_alertW.stop();
  if (!phone) memset(&g_st, 0, sizeof g_st);
  logLine(phone ? "pip: CarPlay is here: its state again" : "pip: without CarPlay: ended");
}
void run() {
  g_log = logLine;
  if (!g_clock)
    g_clock = (int (*)(int, Ts *))dlsym(dlopen("libc.so.3", 2), "clock_gettime");
  if (!g_clock)
    return;
  logLine("pip: CPA_own PiP loop start (v4.5)");
  // v5.9 (the owner, 2026-12-24 12:56: "주행 끝에 종료 화면은 하지 말자"; the HUD goes dark with the ignition anyway): the ending screen of
  // v5.0..5.8, its way sums and their file are gone
  for (int i = 0; i < 2; i++) {
    alignas(8) char p[160];
    snprintf(p, sizeof p, "%s/kombi_pip_day", kCfgDirs[i]);
    unlink(p);
  }
  unlink(kAliveF);
  static const char *const kScreenName[5] = { "parked", "idle", "guide", "warning", "reverse" };
  bool up = false;
  for (int i = 0; i < 2 && !g_credit.st; i++) {   // v4.4: only where the map file is
    const int f = open(i ? "/fs/sda1/opt/hmi/data/ID5/Plugins/CarPlayMenu/roadkind.bin" : "/var/opt/hmi/data/rw/Plugins/CarPlayMenu/roadkind.bin", 0);
    if (f >= 0) { close(f); g_credit.begin(nowMs()); }
  }
  u32 nextTry = 0, fails = 0, seq = 0, lastHash = 0, tPost = 0, tRenew = 0, tCfg = 0, tShown = 0, postFails = 0;
  int genSeen = -1, lastScreen = -1;
  bool on = false, cfgRead = false, guardCleared = false, clockSaid = false;
  const u32 tStart = nowMs();
  for (;;) {
    // v3.5: while the AR road turns some 6 a second, if the unit has the time for it (g_arPace)
    const bool brisk = g_arPace.ok(nowMs());
    sleepMs(up ? (g_arPace.level == 2 ? 400 : g_arFast && brisk ? 140 : g_fast || pipdraw::g_drawScrolled ? 100 : 200) : 250);  // v5.2: 5 a second while it shows; v5.7: 10 while a lamp blinks (its beat on time)
    u32 now = nowMs();
    if (!clockSaid && epochSec() > 1600000000u) {  // v3.2: the log's start on the car's clock (it stands at 1970 at first): usb.sh
      clockSaid = true;                            // names the log by it, so a longer copy takes the shorter one's place
      const u32 d = (epochSec() + 9 * 3600) % 86400u;
      alignas(8) char m[64];
      snprintf(m, sizeof m, "pip: the car's clock %02u:%02u:%02u", d / 3600u, d / 60u % 60u, d % 60u);
      logLine(m);
    }
    if (!cfgRead || now - tCfg >= 2000) {
      bool o = cfgHas("kombi_pip");
      if (cfgRead && o != on) logLine(o ? "pip: on (menu)" : "pip: off (menu)");
      {
        const bool nl = cfgHas("kombi_pip_lanes_off"), ns = cfgHas("kombi_pip_song_off"), nr = cfgHas("kombi_pip_rpm_off"), lt = cfgHas("kombi_pip_limit_test");
        if (cfgRead && lt != g_limitTest) logLine(lt ? "pip: menu: speed-limit test on (our picture stays over the car's warnings)"
                                                     : "pip: menu: speed-limit test off (our picture waits for the car's warnings)");
        g_limitTest = lt;
        const bool lo = cfgHas("kombi_pip_low"), li = cfgHas("kombi_pip_low_idle");
        if (!cfgRead || lo != g_low || li != g_lowIdle) {
          alignas(8) char m[110];
          snprintf(m, sizeof m, "pip: menu: the date and the song: directions %s, parked and no route %s", lo ? "bottom" : "top", li ? "bottom" : "top");
          logLine(m);
        }
        g_low = lo; g_lowIdle = li;
        const bool nd = cfgHas("kombi_pip_date_off"), nw = cfgHas("kombi_pip_road_off");
        if (!cfgRead || nd != g_noDate || nw != g_noRoad) {
          alignas(8) char m[80];
          snprintf(m, sizeof m, "pip: menu: date and time %s, street name %s", nd ? "off" : "on", nw ? "off" : "on");
          logLine(m);
        }
        g_noDate = nd; g_noRoad = nw;
        const bool np = cfgHas("kombi_pip_park_off");
        if (!cfgRead || np != g_noPark) logLine(np ? "pip: menu: parking sensor screen off" : "pip: menu: parking sensor screen on");
        g_noPark = np;
        const bool sx = cfgHas("kombi_pip_sport_off"), sf = cfgHas("kombi_pip_sport_first");
        if (!cfgRead || sx != g_noSport || sf != g_sportFirst) {
          alignas(8) char m[100];
          snprintf(m, sizeof m, "pip: menu: sport gauge %s, with a route %s", sx ? "off" : "on", sf ? "the sport gauge" : "the directions");
          logLine(m);
        }
        g_noSport = sx; g_sportFirst = sf;
        const bool ng = cfgHas("kombi_pip_g_off");
        if (!cfgRead || ng != g_noG) logLine(ng ? "pip: menu: G in the sport gauge off" : "pip: menu: G in the sport gauge on");
        g_noG = ng;
        const bool ar = cfgHas("kombi_pip_ar") && !cfgHas("kombi_pip_map");   // v2.7
        if (!cfgRead || ar != g_ar) logLine(ar ? "pip: menu: directions: the road ahead (AR style)" : "pip: menu: directions: the usual picture");
        // 상허니 (2026-12-31 14:33 "HUD 표기가 안나왔어. 안내모드를 바꿔봐도 안나왔어"): the cluster may have let go of our picture and tells nobody. Another kind of
        // directions chosen in the menu now asks for the HUD anew as well (the whole route start, once)
        if (cfgRead && (ar != g_ar || cfgHas("kombi_pip_map") != g_mapMode)) g_askAnew = true;
        g_ar = ar;
        {  // v4.3: the mini map mode; it goes before the AR style where both files stand
          const bool mm = cfgHas("kombi_pip_map"), im = cfgHas("kombi_idle_map");
          if (!cfgRead || mm != g_mapMode || im != g_idleMap) { alignas(8) char m[100]; snprintf(m, sizeof m, "pip: menu: mini map mode: directions %s, no route %s", mm ? "on" : "off", im ? "on" : "off"); logLine(m); }
          g_mapMode = mm; g_idleMap = im;
        }
        {  // v3.1: cruising and parked: each chosen for itself (cpm.cpp setMode); nothing chosen yet: as the directions, as in v3.0
          const bool was = cfgHas("kombi_pip_ar") && !cfgHas("kombi_ar_idle_off");
          const bool ia = !cfgHas("kombi_idle_map") && (cfgHas("kombi_idle_ar") || (!cfgHas("kombi_idle_usual") && was)), pa = cfgHas("kombi_park_ar") || (!cfgHas("kombi_park_usual") && was);
          if (!cfgRead || ia != g_idleAr) logLine(ia ? "pip: menu: no route: the road ahead (AR style)" : "pip: menu: no route: the usual screen");
          if (!cfgRead || pa != g_parkAr) logLine(pa ? "pip: menu: parked: the road ahead (AR style)" : "pip: menu: parked: the usual screen");
          g_idleAr = ia; g_parkAr = pa;
        }
        {  // v3.5, 상허니: how far the AR way leans to the left (cpm.cpp setTilt): the tangent x 4096
          const int deg = cfgHas("kombi_ar_tilt_0") ? 0 : cfgHas("kombi_ar_tilt_10") ? 10 : cfgHas("kombi_ar_tilt_20") ? 20 : 15;
          const int tan = deg == 0 ? 0 : deg == 10 ? 722 : deg == 20 ? 1491 : 1097;
          if (!cfgRead || tan != pipdraw::g_arTilt) {
            alignas(8) char m[64];
            snprintf(m, sizeof m, "pip: menu: AR way leans %d degrees", deg);
            logLine(m);
          }
          pipdraw::g_arTilt = tan;
        }
        {  // v3.5, 상허니: this turn's arrow in the AR picture (cpm.cpp onArTurn)
          const int t = cfgHas("kombi_ar_turn_on") ? 2 : cfgHas("kombi_ar_turn_off") ? 1 : 0;
          if (!cfgRead || t != g_arTurn) logLine(t == 2 ? "pip: menu: AR: this turn's arrow on" : t == 1 ? "pip: menu: AR: this turn's arrow off" : "pip: menu: AR: this turn's arrow only without the chevrons");
          g_arTurn = t;
        }
        {  // v2.9: the two lists
          static const struct { const char *f; bool *v; } kRows[] = {
            { "kombi_pip_next_off", &g_noNext }, { "kombi_pip_eta_off", &g_noEta }, { "kombi_pip_bar_off", &g_noBar }, { "kombi_pip_gear_off", &g_noGear },
            { "kombi_ar_lanes_off", &g_arNoLanes }, { "kombi_ar_gulls_off", &g_arNoGulls }, { "kombi_ar_still", &g_arStill },
            { "kombi_ar_next_off", &g_arNoNext }, { "kombi_ar_eta_off", &g_arNoEta }, { "kombi_ar_road_off", &g_arNoRoad }, { "kombi_lead_off", &g_noLead }, { "kombi_solo_off", &g_noSolo }, { "kombi_ar_bend_off", &g_arNoBend }, { "kombi_ar_side_off", &pipdraw::g_arNoSide }, { "kombi_lanes_below", &g_below }, { "kombi_ar_line", &g_arLine }, { "kombi_pip_turn_small", &g_smallTurn },
            { "kombi_map_end", &g_mapEnd }, { "kombi_map_turn", &g_mapTurn }, { "kombi_ar_map_end", &g_arMapEnd }, { "kombi_ar_map_turn", &g_arMapTurn },
            { "kombi_white_text", &pipdraw::g_whiteText } };
          u32 mask = 0;
          alignas(8) static u32 last;
          for (u32 i = 0; i < sizeof kRows / sizeof kRows[0]; i++) { *kRows[i].v = cfgHas(kRows[i].f); if (*kRows[i].v) mask |= 1u << i; }
          // v4.5 (the owner, 18:55: "굽은길에서 휘어짐하고 실제 움직임에 맞춤을 합쳐줘"): one row for both
          g_arNoReal = g_arNoBend;
          if (!cfgRead || mask != last) {
            alignas(8) char m[370];
            snprintf(m, sizeof m, "pip: menu: items off %03x (usual next eta bar gear, AR lane gull move next eta road; 20 m lead; without CarPlay; AR as the car moves; AR lanes beside; lanes under the picture 4000 = on; AR road and song 8000 = on; the usual mode's turn at 70 %% 10000 = on; mini map: usual end 20000 turn 40000, AR end 80000 turn 100000 = on; grey words white 200000 = on)", mask);
            logLine(m);
          }
          last = mask;
        }
        if (!cfgRead || nl != g_noLanes || ns != g_noSong || nr != g_noRpm) {
          alignas(8) char m[100];
          snprintf(m, sizeof m, "pip: menu: lanes %s, song %s, RPM %s", nl ? "off" : "on", ns ? "off" : "on", nr ? "off" : "on");
          logLine(m);
        }
        g_noLanes = nl; g_noSong = ns; g_noRpm = nr;
      }
      on = o;
      cfgRead = true;
      tCfg = now;
    }
    // the guard: 60 s alive (shown or not) and this boot is not blamed for anything later
    if (!guardCleared && now - tStart >= 60000) {
      for (int i = 0; i < 2; i++) {
        alignas(8) char p[160];
        snprintf(p, sizeof p, "%s/pip_try", kCfgDirs[i]);
        unlink(p);
      }
      guardCleared = true;
      logLine("pip: 60 s without a fault: the boot guard is cleared");
    }
    readCar(now);
    sideStep(now);
    stallStep(now);
    usbStep(now);
    bool got = readState();
    bool phone;
    {  // v3.2: a state older than 15 s is no CarPlay
      phone = got && g_st.t && piprules::ageMs(now, g_st.t) < 15000;
      if (phone) soloEnd(true);
      else if (soloWant(now, tStart, on, up)) { soloState(now, genSeen); got = false; }
      else soloEnd(false);
    }
    const State &st = g_st;
    {  // v5.7: the worker (rgkombi.cpp) now says whose route it is from the HMI's guidance status, the one started last winning;
       // its word is taken as it is. Only without that status (no CDS) the v5.5 hold: a BMW sign held 90 s
      alignas(8) static u32 bmwUntil;
      bool cdsKnown = g_car.any && now - g_car.t < 10000 && g_car.guidance >= 0;
      bool b;
      if (g_soloWas) { b = false; bmwUntil = 0; }        // (soloWant has asked the guidance status)
      else if (cdsKnown && !phone && g_car.guidance == 1) { b = true; bmwUntil = 0; }   // v3.2: the factory guides and no iPhone is there: left without a cancel
      else if (cdsKnown) { b = got ? st.bmw != 0 : g_bmw; bmwUntil = 0; }
      else {
        if (got && st.bmw) bmwUntil = now + 90000;
        b = bmwUntil && (int)(bmwUntil - now) > 0;
      }
      if (b != g_bmw) logLine(b ? "pip: a BMW route: the guidance is the factory's" : "pip: no BMW route: the guidance is ours");
      g_bmw = b;
    }
    // v5.6: fresh is the last whole state's own time. v5.7 (NEXTHUD v3.72): opening needs it within 5 s, an open HUD stays through
    // a gap of up to 15 s (the route is hidden meanwhile by the rules' own gap), so a short stall does not close and open it again
    bool live = st.t && piprules::ageMs(now, st.t) < 5000;
    bool liveOpen = st.t && piprules::ageMs(now, st.t) < 15000;
    {
      alignas(8) static bool gapNoted;
      if (up && !live && liveOpen && !gapNoted) { logLine("pip: the state stopped (5 s): the HUD stays open up to 15 s"); gapNoted = true; }
      if (live) gapNoted = false;
    }
    bool want = on && (up ? liveOpen : live) && !g_bmw && fails < 6;
    if (up && !want) {
      logLine(!on ? "pip: closed: off (menu)" : g_bmw ? "pip: closed: a BMW route (no cancel)" : "pip: closed: no CarPlay state for 15 s, and not without it (switch, ignition, factory route)");
      closeAll(!g_bmw);
      up = false;
      continue;
    }
    if (!up) {
      if (!want || now < nextTry)
        continue;
      logLine("pip: opening");
      if (!openAll(now)) {
        fails++;
        nextTry = nowMs() + (fails < 2 ? 10000u : fails < 3 ? 30000u : 300000u);
        alignas(8) char b[96];
        snprintf(b, sizeof b, "pip: not opened (%u in a row)%s", fails, fails >= 6 ? ": not again this boot" : "");
        logLine(b);
        continue;
      }
      logLine("pip: open: the HUD is ours");
      up = true;
      fails = 0;
      lastHash = 0;
      g_repair.whole(nowMs());   // v5.8: opened with a whole start
      tPost = tRenew = tShown = nowMs();
      g_anew.opened(nowMs()); g_sinkSame = g_sinkBack = false;
      genSeen = st.gen;
      continue;
    }
    alive(now);
    bool leftArrow = false;
    {
      alignas(8) static piprules::LeftArrow la;
      if (la.look(now)) {
        const int fd = open(kArrowF, 0);
        if (fd >= 0) close(fd);
        leftArrow = la.step(now, fd >= 0);
        if (leftArrow) unlink(kArrowF);
      }
    }
    if ((genSeen >= 0 && st.gen > genSeen && st.t) || leftArrow) {  // the CarPlay arrows had drawn meanwhile: our route start again
      genSeen = st.gen;
      if (!replayRoute()) {
        logLine("pip: closed: the route start again was refused");
        closeAll(!g_ss.broken && !g_bmw);
        up = false; fails++; nextTry = now + 10000;
        continue;
      }
      logLine("pip: the CarPlay arrows had drawn: our route start again");
      lastHash = 0;
    }
    genSeen = st.gen;
    if (!drain(g_ss.sinkFd, true) || !drain(g_ss.gFd, false)) {
      logLine("pip: closed: the cluster ended a connection");
      closeAll(!g_bmw);
      up = false; fails++; nextTry = now + 10000;
      continue;
    }
    if (now - tRenew >= 10000) { g_ss.renew(); tRenew = now; }
    if (g_sinkSame) {
      g_sinkSame = false;
      alignas(8) static int said;
      const bool t = g_anew.told(now);
      if (said < 60) { said++; logLine(t ? "pip: newDisplaySink for the same HUD: the instruments began it anew" : "pip: newDisplaySink for the same HUD, just after a start of ours: left"); }
    }
    if (g_anew.step(now, st.fnavReg, st.warnLive && st.warn && live)) {
      logLine("pip: closed: the instruments began the HUD anew: opened again");
      closeAll(!g_bmw);
      alive(now);                                                    // the CarPlay arrows do not come in between
      up = false; nextTry = now + 500;
      continue;
    }
    {  // v5.7: the factory nav's warning (the worker's Alert, ported from NEXTHUD): its box owns the HUD while it shows, so nothing of
       // ours is posted (posts under it made the HUD blink); after it ends our route start again at 0.3 s and once more at 3 s
       // (NEXTHUD v3.5; G30 FULL-slim7: a graph within 1 s of the end could be taken and not drawn)
      alignas(8) static bool warnWas;
      alignas(8) static u32 tWarnEnd;
      alignas(8) static int redraws;
      bool w = st.warnLive && st.warn && live && !g_limitTest;   // v2.3: with the speed-limit test our picture stays
      if (g_limitTest && st.warnLive && st.warn && live) {
        alignas(8) static u32 tLog;
        if (now - tLog >= 5000) { tLog = now; alignas(8) char m[100]; snprintf(m, sizeof m, "pip: limit test: the car's warning [%s]: our picture stays", st.warnS); logLine(m); }
      }
      {  // v2.5 (car 2026-12-22: with the test on the factory box took the HUD at 18:45:25 and our picture never came back): the
         // factory writes its warning into maneuver 0's description, which holds our picture (NEXTHUD G30-3.10). So our route start
         // again 0.3 s and 3 s after a warning comes (the 18:36:42/45 pair held through the rest of that warning and its end), once
         // after its words change (at least 5 s apart: they flip; NEXTHUD v3.61), and 0.3 s and 3 s after it ends, as without the test
        const bool lw = g_limitTest && st.warnLive && st.warn && live;
        alignas(8) static piprules::Reclaim rc;
        const char *why = nullptr;
        bool go = rc.step(now, lw, st.warnS, g_limitTest, why);
        if (why) { alignas(8) char m[120]; snprintf(m, sizeof m, "pip: limit test: the car's warning [%s]: %s: our route start follows", rc.seen, why); logLine(m); }
        // v3.2: a factory route that starts (or ends) under our CarPlay route draws its own graph over our picture, as a warning does:
        // the same two route starts
        alignas(8) static piprules::Reclaim rf;
        const char *whyF = nullptr;
        bool goF = rf.step(now, st.fnav && live, "", true, whyF);
        // v6.1: the factory navigation made its instance on the KOMBI anew (method 1): from then on the HUD is its own, and nobody tells us; our
        // connections stay, we draw on and nothing is seen. Found by nexthud-aa (sunyruru, docs/design/hud-lost.md) in another G30's log. Our route
        // start a second later, one in 15 s at most
        alignas(8) static piprules::Retake rt;
        if (rt.step(now, st.fnavReg)) { goF = true; logLine("pip: the factory navigation registered anew: our route start follows"); }
        if (g_sinkBack) { g_sinkBack = false; goF = true; logLine("pip: the HUD again after the instrument display: our route start follows"); }
        if (g_askAnew) { g_askAnew = false; goF = true; logLine("pip: other directions chosen: our route start follows"); }
        alignas(8) static u32 tPlace;
        if (go && piprules::isPlace(rc.seen) && (!tPlace || now - tPlace >= 15000)) { tPlace = now ? now : 1; goF = true; logLine("pip: a saved place of the factory navigation: our whole route start"); }
        if (whyF) logLine(st.fnav ? "pip: a factory route under our CarPlay route: our route start follows" : "pip: the factory route under ours ended: our route start follows");
        const int what = goF ? piprules::Repair::kWhole : g_repair.step(now, go, rc.left > 0, rc.sect);
        if (goF) g_repair.whole(now);
        if (what == piprules::Repair::kPart && repairPart()) {
          logLine("pip: our picture's block again, in place");
          lastHash = 0;
        } else if (what != piprules::Repair::kNothing) {
          if (what == piprules::Repair::kPart) { logLine("pip: the block in place was not taken: the whole start"); g_repair.whole(now); }
          if (!replayRoute()) {
            logLine("pip: closed: the route start under the warning was refused");
            closeAll(!g_ss.broken && !g_bmw);
            up = false; fails++; rc.left = 0; nextTry = now + 10000;
            continue;
          }
          logLine("pip: our route start: the HUD is ours again");
          lastHash = 0;
        }
      }
      if (w && !warnWas) logLine("pip: the car's warning shows: our picture waits");
      if (!w && warnWas && !(g_limitTest && st.warn)) {  // v2.5: not when the test was just switched on under it (the block above does)
        tWarnEnd = now ? now : 1; redraws = 0; logLine("pip: the car's warning ended"); }
      warnWas = w;
      if (w) { alive(now); continue; }
      if (tWarnEnd && redraws < 2 && now - tWarnEnd >= (redraws ? 3000u : 300u)) {
        redraws++;
        if (!replayRoute()) {
          logLine("pip: closed: the route start after the warning was refused");
          closeAll(!g_ss.broken && !g_bmw);
          up = false; fails++; nextTry = now + 30000;
          continue;
        }
        logLine(redraws == 1 ? "pip: after the warning: our route start (0.3 s)" : "pip: after the warning: our route start again (3 s)");
        lastHash = 0;
        if (redraws >= 2) tWarnEnd = 0;
      }
    }
    int scr = 0;
    u32 t0 = nowMs();
    u32 h = compose(now, scr);
    u32 tDraw = nowMs() - t0;
    if (!belowStep(now)) {   // v3.6
      logLine("pip: closed: the cluster ended the guidance connection (lanes)");
      closeAll(!g_ss.broken && !g_bmw);
      up = false; fails++; nextTry = now + 10000;
      continue;
    }
    g_drawMs += tDraw; g_draws++;
    if (tDraw > g_maxDraw) g_maxDraw = tDraw;
    {
      static u32 tStat;
      if (!tStat) tStat = now;
      if (now - tStat >= 60000) {
        alignas(8) char b[160];
        // the loop wakes 10 times a second; busy = the share of the minute spent drawing and posting
        snprintf(b, sizeof b, "pip: load: %u pictures drawn (%u ms in all, longest %u ms), %u posted (%u ms in all): busy %u.%u %%",
                 g_draws, g_drawMs, g_maxDraw, g_posts, g_postMs, (g_drawMs + g_postMs) / 600, (g_drawMs + g_postMs) % 600 / 60);
        logLine(b);
        g_drawMs = g_draws = g_postMs = g_posts = g_maxDraw = 0;
        tStat = now;
      }
    }
    if (scr != lastScreen) {
      alignas(8) char b[96];
      snprintf(b, sizeof b, "pip: screen %s (gear %d, %d rpm, %d km/h, signal %d)", scr >= 0 && scr < 5 ? kScreenName[scr] : "?",
               g_car.gear, g_car.rpm, g_car.speed, g_car.signal);
      logLine(b);
      lastScreen = scr;
    }
    // v5.7 (NEXTHUD): a change goes at most every 250 ms while a lamp blinks, 400 ms otherwise; every 5 s anyway
    // v3.7: a change of the display goes at once, in its own size
    const bool ic = g_ss.sink == kClusterSink;
    static bool icLast;
    if (ic != icLast) { icLast = ic; lastHash = h + 1; tPost = now - 5000; }
    if ((h != lastHash && now - tPost >= (g_arFast && g_arPace.ok(now) ? 100u : g_fast ? 250u : pipdraw::g_drawScrolled || g_gShown ? 200u : 400u)) || now - tPost >= 5000) {   // v2.2: 5 a second while a line scrolls
      u32 t1 = nowMs();
      bool posted = g_out.presentRaw(g_hud, ++seq, ic);
      g_postMs += nowMs() - t1;
      if (g_arPace.took(nowMs() - t0, now)) logLine(g_arPace.level == 2 ? "pip: the pictures take very long: two and a half a second for a minute" : "pip: the pictures take long: none faster than 5 a second for a minute");
      g_posts++;
      if (!posted) {
        if (++postFails < 3) { logLine("pip: a post was refused: again"); continue; }
        logLine("pip: closed: three posts refused in a row");
        closeAll(!g_ss.broken && !g_bmw);
        up = false; fails++; nextTry = now + 10000;
        continue;
      }
      postFails = 0;
      if (pipdraw::g_creditSeen && g_credit.shown(now)) logLine("pip: the map data's credit: shown for 5 s");
      if (seq <= 3) logLine("pip: picture posted");
      lastHash = h;
      tPost = now;
    }
    (void)tShown;
  }
}

}  // namespace pipon
