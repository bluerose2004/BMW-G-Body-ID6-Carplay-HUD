// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// rgkombi.cpp — part of librghook-kombi.so (with rghook.c built with RGHOOK_KOMBI): CarPlay directions to an Ethernet KOMBI (G-series,
// J29), from mm-ipod. The installer installs this variant as librghook.so when its probe (libcpprobe.so) finds the KOMBI; MOST cars get
// the plain librghook.so, without any of this.
//
// The KOMBI's route-guidance service (SOME/IP 0xB006, kombi.h) is driven from here, not from the menu plugin, so it works with the
// installer's HUD-only mode (no menu plugin; the default on iDrive 6, which is what the KOMBI cars have) as well as with the full one.
//   * rghook.c calls rgk_kick() after every route-guidance message; the first starts the worker thread (mm-ipod's own threads never
//     wait on the network).
//   * every 500 ms: the state from rg_view_get(), while "CarPlay directions in HUD" is on (carplaymenu/hud_guidance), into
//     kombi::Output (route graph, in-place updates, distance, lanes, cancel).
//   * gaps in the guidance keep the arrow (1.3.1): iOS sends route state 0 between a reroute and the new route and for a moment during
//     a route (mib2q-carplay-rgi: "periodically during active navigation"); each one cleared the KOMBI and drew the whole graph again,
//     the arrow and lane row going off and on. Now the arrow stays up to kGapMs, as NBT-AAD's grace_s (car-proven, 8 s), before the
//     cancel; Arrived (2), "CarPlay directions in HUD" off and a new session still end it at once. A maneuver whose own data has not
//     arrived yet (0x5201 names it before its 0x5202) is waited for up to kUnknownMs instead of drawing a straight arrow for it
//     (1.6.3: kUnknownHoldMs while an arrow is shown, which stays).
//   * the worker runs at priority 10 at most (it inherits the iAP2 reader thread's, and so did sloginfo): KOMBI frames are not urgent.
//   * mm-ipod lives for one CarPlay session (Connectivity starts it per session). A session that ends with an arrow shown would leave
//     it on the cluster, so while one is shown the file kMarker holds this process's pid, and a watcher (rg_watch_once in rghook.c,
//     outliving mm-ipod) waits for the pid to end and then runs libcpprobe.so with CPM_CLEAR=<pid>: the factory cancel, only if the
//     marker still names that pid (a new session's arrow is left alone). A new worker also clears a marker it finds before it draws.
//   * the BMW navigation wins: while it guides a route (seen in the system log, `sloginfo -w`, as NBT-AAD does) nothing is sent and
//     our state is forgotten without a cancel (the factory graph replaces ours); when its route ends, CarPlay's arrow comes back with a
//     whole graph. A CarPlay route started while a BMW route runs takes over (as NBT-AAD: the driver chose it).
// Test hooks (tests/test_rgkombi.py): RGHOOK_KOMBI=a.b.c.d:port, RGHOOK_CFG=<switch folder>, RGHOOK_MARKER=<file>, RGHOOK_NO_WATCH=1,
// RGHOOK_SLOG=<file> (read instead of sloginfo), RGHOOK_SLOG_SETTLE_MS.
// The menu plugin (hud.h) only draws on a MOST HUDTerminal, which a KOMBI car does not have: one sender.
#ifdef KOMBI_HOST
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <time.h>
#include <unistd.h>
#else
extern "C" {
char *getenv(const char *);
int getpid(void);
int snprintf(char *, unsigned long, const char *, ...);
int spawn(const char *, int, const int *, const void *, char *const *, char *const *);
int pipe(int *);
int open(const char *, int, ...);
int pthread_create(int *, const void *, void *(*)(void *), void *);
struct rgk_timespec {
  long sec, nsec;
};
int clock_gettime(int, struct rgk_timespec *);
}
#endif
#include "kombi.h"
#include "rgview.h"
#include "laneways.h"

#ifndef KOMBI_HOST
extern "C" {  // clang's EABI helpers for aligned block copies; QNX's libc.so.3 does not export them
__attribute__((visibility("hidden"))) void __aeabi_memcpy8(void *d, const void *s, __SIZE_TYPE__ n) {
  memcpy(d, s, n);
}
__attribute__((visibility("hidden"))) void __aeabi_memcpy4(void *d, const void *s, __SIZE_TYPE__ n) {
  memcpy(d, s, n);
}
__attribute__((visibility("hidden"))) void __aeabi_memcpy(void *d, const void *s, __SIZE_TYPE__ n) {
  memcpy(d, s, n);
}
__attribute__((visibility("hidden"))) void __aeabi_memclr8(void *p, __SIZE_TYPE__ n) {
  memset(p, 0, n);
}
__attribute__((visibility("hidden"))) void __aeabi_memclr4(void *p, __SIZE_TYPE__ n) {
  memset(p, 0, n);
}
__attribute__((visibility("hidden"))) void __aeabi_memclr(void *p, __SIZE_TYPE__ n) {
  memset(p, 0, n);
}
}
#endif

namespace {

typedef unsigned u32;
typedef unsigned short u16;
typedef unsigned char u8;
const char *const kCfg = "/var/opt/hmi/data/rw/carplaymenu";
const char *const kMarker = RG_KOMBI_MARKER;

// v3.7: weak - hud.h is in librghook-both.so only. In librghook-kombi.so this resolves to 0 and the NMEA is used alone.
extern "C" __attribute__((weak)) int rg_car_speed_kmh10(void);
extern "C" __attribute__((weak)) int rg_car_heading_deg10(void);

// The car's GPS whenever it is fresh, the phone's NMEA otherwise. Both are 0.1 km/h, -1 unknown.
static int speedKmh10(void) {
  if (rg_car_speed_kmh10) {
    int v = rg_car_speed_kmh10();
    if (v >= 0)
      return v;
  }
  return rg_speed_kmh10();
}

kombi::Output g_out;
kombi::SdTap g_sdTap;               // v3.5: the read-only service-discovery tap (kombi_sd_log)
static bool g_sdWanted = false;
static bool g_overlayTest = false;  // v4.1
static kombi::PipProbe g_pip;       // v4.2: the one-shot DisplaySink question
static kombi::ScreenProbe g_screen;  // v4.4: the one-shot, read-only Screen window question
static bool g_screenWanted = false;
static bool g_pipWanted = false;  // v4.1: do not stand aside, so the cluster's own answer can be seen
volatile int g_started;
const u32 kGapMs = 8000;      // guidance gap kept on the KOMBI (NBT-AAD grace_s)
const u32 kUnknownMs = 3000;  // a current maneuver without its data waited for
// 1.6.3 (J29 / A90 Supra, Google Maps and Apple Maps: wrong arrows, flickering): with an arrow shown, a maneuver without its data
// is waited for up to kUnknownHoldMs and the arrow shown stays meanwhile; until 1.6.2 it became straight on after kUnknownMs and
// the real arrow came back when the data did (straight on, then the turn: the wrong arrow, and a redraw more)
const u32 kUnknownHoldMs = 8000;

#ifdef KOMBI_HOST
u32 nowMs() {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (u32)(t.tv_sec * 1000 + t.tv_nsec / 1000000);
}
u32 daySec() {
  struct timespec t;
  clock_gettime(CLOCK_REALTIME, &t);
  return (u32)(t.tv_sec % 86400);
}
#else
u32 nowMs() {
  rgk_timespec t;
  clock_gettime(2 /* CLOCK_MONOTONIC */, &t);
  return (u32)(t.sec * 1000 + t.nsec / 1000000);
}
u32 daySec() {
  rgk_timespec t;
  clock_gettime(0 /* CLOCK_REALTIME */, &t);
  return (u32)t.sec % 86400;
}
#endif
// v2.9: the BMW navigation's place name. hud.h's posSeen decodes 52/00 fkt 0x27b into this file ("pos1", then one field a line,
// then a "." line): the province, the city and the district, as the navigation itself spells them. The file is written by the
// HUD-only menu's listener, which runs only with cluster=both - without it the file is not there and the place never shows.
// The last two fields where they fit (the HUD's cell holds about seven Hangul), else the last one alone.
static int placeGet(char *out, unsigned cap) {
  char b[480];
  int n = rg_file_read("/dev/shmem/carplaymenu-pos", b, (int)sizeof b - 1);
  if (n < 7 || b[0] != 'p' || b[1] != 'o' || b[2] != 's' || b[3] != '1' || b[4] != '\n')
    return 0;
  b[n] = 0;
  const char *f[8];
  unsigned fn = 0;
  for (int i = 5; i < n && fn < 8;) {
    int j = i;
    while (j < n && b[j] != '\n')
      j++;
    b[j] = 0;
    if (b[i] == '.' && !b[i + 1])
      break;
    if (b[i])
      f[fn++] = b + i;
    i = j + 1;
  }
  if (!fn)
    return 0;
  unsigned k = 0;
  if (fn >= 2) {
    for (const char *q = f[fn - 2]; *q && k + 1 < cap; q++)
      out[k++] = *q;
    if (k + 1 < cap)
      out[k++] = ' ';
  }
  for (const char *q = f[fn - 1]; *q && k + 1 < cap; q++)
    out[k++] = *q;
  out[k] = 0;
  return k ? 1 : 0;
}
u32 utcSec() {  // v2.5: the head unit's clock, whole UTC seconds; 0 = not set
#ifdef KOMBI_HOST
  struct timespec t;
  if (clock_gettime(CLOCK_REALTIME, &t) != 0 || t.tv_sec < 1500000000L)
    return 0;
  return (u32)t.tv_sec;
#else
  rgk_timespec t;
  if (clock_gettime(0 /* CLOCK_REALTIME */, &t) != 0 || t.sec < 1500000000L)
    return 0;
  return (u32)t.sec;
#endif
}
// 1.6.3: the KOMBI's lines carry the head unit's time of day (UTC), so that what the cluster and the HUD showed can be lined up
// with what was sent (the J29 / A90 Supra's speed limit sign: see Output::showManeuver)
void stampLog(const char *s) {
  char b[260];
  u32 d = daySec();
  snprintf(b, sizeof b, "%02u:%02u:%02u UTC %s", d / 3600, d / 60 % 60, d % 60, s);
  rg_log_line(b);
}

// v1.9.01 G series only (the G30 owner's "D1" trace of what goes to the KOMBI and back), with debug_log; observation only. At most
// 12000 lines a session.
static u32 d1Count = 0;
static bool d1Allowed() {
  if (!rg_debug_log()) return false;
  if (d1Count >= rg_g30_value(CC_D1)) {
    if (d1Count == rg_g30_value(CC_D1)) { ++d1Count; stampLog("D1 LIMIT reached; later diagnostic events omitted"); }
    return false;
  }
  ++d1Count;
  return true;
}
static void d1Log(const char *msg) {
  char b[1100];
#ifdef KOMBI_HOST
  struct timespec t = {};
  clock_gettime(CLOCK_REALTIME, &t);
  u32 utc = (u32)t.tv_sec % 86400, ms = (u32)t.tv_nsec / 1000000;
#else
  rgk_timespec t = {};
  clock_gettime(0, &t);
  u32 utc = (u32)t.sec % 86400, ms = (u32)t.nsec / 1000000;
#endif
  snprintf(b, sizeof b, "D1 %02u:%02u:%02u.%03u UTC mono_ms=%u %s", utc/3600, utc/60%60, utc%60, ms, nowMs(), msg);
  rg_log_line(b);
}
static void d1Context(const char *event, u32 idx, u32 metres, u32 lanes, u32 pos, u32 m0, u32 span) {
  if (!d1Allowed()) return;
  char b[220];
  snprintf(b, sizeof b, "CTX %s idx=%u metres=%u lanes=%u pos=%u anchor_m0=%u span=%u", event, idx, metres, lanes, pos, m0, span);
  d1Log(b);
}
// v2.5: a frame's UTF-16BE string as UTF-8. The street, the song's line and the time in front of it all ride in these, and up to
// v2.0 the trace showed none of them: method 3 was left out of the hex dump on purpose.
static int d1Text(const u8 *b, u32 len, char *o, u32 cap, int *unit) {
  if (unit) *unit = -1;
  for (u32 i = 18; i + 1 < len; i++) {
    if (b[i] != 0xfe || b[i + 1] != 0xff) continue;
    u32 k = 0;
    for (u32 q = i + 2; q + 1 < len && k + 4 < cap; q += 2) {
      unsigned c = ((unsigned)b[q] << 8) | b[q + 1];
      if (!c) { if (unit && q + 2 < len) *unit = (int)b[q + 2]; break; }
      if (c < 0x80) o[k++] = (char)c;
      else if (c < 0x800) { o[k++] = (char)(0xc0 | (c >> 6)); o[k++] = (char)(0x80 | (c & 63)); }
      else { o[k++] = (char)(0xe0 | (c >> 12)); o[k++] = (char)(0x80 | ((c >> 6) & 63)); o[k++] = (char)(0x80 | (c & 63)); }
    }
    o[k] = 0;
    return 1;
  }
  o[0] = 0;
  return 0;
}
static void d1Build(const char *line) {  // v2.5: kombi.h's one line a maneuver
  if (!d1Allowed()) return;
  d1Log(line);
}
static void d1Frame(const char *event, u16 method, u16 sess, const u8 *body, u32 len) {
  if (!d1Allowed()) return;
  char b[900];
  unsigned type = 0, idx = 0;
  const bool tx = event[0]=='T' && body;
  if (tx) { type = kombi::modelType(body,len); idx = kombi::modelIndex(body,len); }
  int k = snprintf(b, sizeof b, "%s method=0x%04x session=%u len=%u type=%u idx=%u", event, (unsigned)method, (unsigned)sess, len, type, idx);
  if (tx && method == 9 && type == 17 && len >= 30)
    k += snprintf(b+k, sizeof b-k, " position_m=%u", kombi::f64ToU(body+22));
  if (tx && (method == 3 || method == 2) && type == 3) {  // v2.5: the street, a song's line, the time in front of it
    char s[160];
    if (d1Text(body, len, s, sizeof s, 0))
      k += snprintf(b+k, sizeof b-k, " text=[%s]", s);
  }
  if (tx && method == 10 && type == 29 && len >= 31) {    // v2.5: the distance the cluster shows, its unit and the red bar
    char s[32]; int u = -1;
    if (d1Text(body, len, s, sizeof s, &u))
      k += snprintf(b+k, sizeof b-k, " dist_text=[%s] dist_unit=%d bar=%u", s, u, body[22]);
  }
  if (tx && method == 10 && type == 29 && len >= 31)
    k += snprintf(b+k, sizeof b-k, " maneuver_pos_m=%u", kombi::f64ToU(body+23));
  if (tx && method == 10 && type == 15 && len >= 58)
    k += snprintf(b+k, sizeof b-k, " lane_ref_bytes=%u", kombi::getU32(body+54));
  if (tx && method == 9 && type == 33 && len > 30)
    k += snprintf(b+k, sizeof b-k, " guidance_state_byte=%u", (unsigned)body[30]);
  // Only navigation control/model frames; no road-name text frames. Bounded hex prefix.
  if (tx && (method==9 || method==10 || method==16)) {
    const char *hex="0123456789abcdef";
    u32 lim=len>256?256:len;
    k += snprintf(b+k,sizeof b-k," hex%s=",lim<len?"_prefix":"");
    for (u32 i=0;i<lim && k+2<(int)sizeof b;i++) {b[k++]=hex[body[i]>>4]; b[k++]=hex[body[i]&15];}
    b[k]=0;
  } else if (!tx && body && len >= 16) {
    snprintf(b+k,sizeof b-k," reply_type=0x%02x reply_code=0x%02x",(unsigned)body[14],(unsigned)body[15]);
  }
  d1Log(b);
}

const char *env(const char *n) {
  const char *v = getenv(n);
  return v && *v ? v : 0;
}
bool exists(const char *path) {
  char b[4];
  return rg_file_read(path, b, sizeof b) >= 0;
}
// v2.5: the car's time zone, for the arrival clock only. hud.h learns it from the cluster's clock on MOST, which a G series does
// not send, so this is only what a MOST install may have left behind; otherwise Korea, as usb.sh assumes.
void readCarTz() {
  char s[32] = "";
  int n = rg_file_read("/dev/shmem/carplaymenu-tz", s, sizeof s - 1);
  if (n <= 0)
    return;
  s[n] = 0;
  if (s[0] != 'C' || s[1] != 'A' || s[2] != 'R' || (s[3] != '-' && s[3] != '+'))
    return;
  int sign = s[3] == '-' ? 1 : -1, h = 0, m = 0, i = 4;
  while (s[i] >= '0' && s[i] <= '9')
    h = h * 10 + (s[i++] - '0');
  if (s[i] == ':') {
    i++;
    while (s[i] >= '0' && s[i] <= '9')
      m = m * 10 + (s[i++] - '0');
  }
  int v = sign * (h * 60 + m);
  if (v >= -720 && v <= 840)
    kombi::g_carTzMin = v;
}
void logLine(const char *fmt, const char *a = "", int n = 0) {
  char b[200];
  snprintf(b, sizeof b, fmt, a, n);
  stampLog(b);
}

// ---- the BMW navigation's routes, from the system log -------------------------------------------------------------------------
// NBT-AAD's FactoryRouteWatch (nav_core.cpp; NavNBTEvoController / MapViewer lines, car-seen on a J29 2026-10-31): "RouteGuidanceStarted"
// = a route is active; it ends with "disable route: routeId N" for the route shown since that start ("NaviRouteVisibleInMap
// sourceHandle = N"). A start is followed ~1 s later by a disable of the OLD preview route, so a bare disable does not end it. Lines in
// the first settle ms after the log opens are its backlog dump and are skipped.
const char *findStr(const char *s, const char *p) {
  for (; *s; s++) {
    u32 i = 0;
    while (p[i] && s[i] == p[i])
      i++;
    if (!p[i])
      return s;
  }
  return 0;
}
struct RouteWatch {
  bool active, haveFirst;
  u32 tFirst, settleMs;
  char route[24];
  void reset() {
    active = haveFirst = false;
    route[0] = 0;
  }
  void release() {
    active = false;
    route[0] = 0;
  }
  void line(const char *s, u32 now) {
    if (!haveFirst) {
      haveFirst = true;
      tFirst = now;
    }
    if (now - tFirst < settleMs)
      return;
    {  // v6.2 (car 2026-12-21 20:36: the head unit restarted by itself, and every log just stopped): a process that dies, a
       // watchdog or a reset says so in the system log first. Those lines go into this log as they come (20 a minute at most), so
       // the next copy shows what went down
      static const char *const kBad[] = { "SIGSEGV", "SIGBUS", "SIGABRT", "SIGILL", "SIGKILL", "terminated", "died", "dumper",
                                          "Watchdog", "watchdog", "WATCHDOG", "Pathology", "pathology", "out of memory", "OOMM",
                                          "Reset", "reset", "RESET", "crash", "Crash", "abort", "Abort", "restart", "Restart" };
      alignas(8) static u32 tMin, nMin;
      for (const char *k : kBad)
        if (findStr(s, k)) {
          if (now - tMin >= 60000) { tMin = now; nMin = 0; }
          if (++nMin <= 20) {
            alignas(8) static char b[230];
            snprintf(b, sizeof b, "kombi: slog: %.200s", s);
            for (char *q = b; *q; q++) if (*q == '\n' || *q == '\r') *q = ' ';
            stampLog(b);
          }
          break;
        }
    }
    if (findStr(s, "RouteGuidanceStarted")) {
      active = true;
      route[0] = 0;
      return;
    }
    static const char kVis[] = "NaviRouteVisibleInMap sourceHandle = ", kDis[] = "disable route: routeId ";
    const char *p = findStr(s, kVis);
    if (p && active) {
      p += sizeof kVis - 1;
      u32 n = 0;
      while (p[n] >= '0' && p[n] <= '9' && n + 1 < sizeof route) {
        route[n] = p[n];
        n++;
      }
      if (n)
        route[n] = 0;
      return;
    }
    p = findStr(s, kDis);
    if (p && active && route[0]) {
      p += sizeof kDis - 1;
      u32 n = 0;
      while (route[n] && p[n] == route[n])
        n++;
      if (!route[n] && !(p[n] >= '0' && p[n] <= '9'))
        release();
    }
  }
};
// `sloginfo -w` on a pipe (QNX spawn: its stdout = the pipe, non-blocking on our side), or RGHOOK_SLOG's file (tests). Ends with
// mm-ipod (the next write gets SIGPIPE). Restarted 10 s after it ended; no sloginfo: logged once, tried again every 60 s.
struct Slog {
  int fd;
  bool file, noted;
  u32 nextTry;
  u32 n;
  char buf[512];
  RouteWatch w;
  void init() {
    fd = -1;
    file = false;
    noted = false;
    nextTry = 0;
    n = 0;
    w.reset();
    const char *ms = env("RGHOOK_SLOG_SETTLE_MS");
    w.settleMs = 3000;
    if (ms) {
      u32 v = 0;
      while (*ms >= '0' && *ms <= '9')
        v = v * 10 + (u32)(*ms++ - '0');
      w.settleMs = v;
    }
  }
  void start(u32 now) {
    const char *f = env("RGHOOK_SLOG");
    if (f) {
      fd = open(f, 0);
      file = true;
      if (fd < 0)
        nextTry = now + 1000;
      return;
    }
#ifdef KOMBI_HOST
    if (!noted) {
      stampLog("kombi: no system log on this host: no BMW-route yield");
      noted = true;
    }
    nextTry = now + 60000;
#else
    int p[2];
    if (pipe(p) != 0) {
      nextTry = now + 60000;
      return;
    }
    fcntl(p[0], kombi::kFSetfl, fcntl(p[0], kombi::kFGetfl, 0) | kombi::kNonblock);
    int map[3] = { -1, p[1], -1 };  // the child's stdin and stderr closed, stdout the pipe
    static u8 inherit[512];         // struct inheritance, all zero: defaults
    static char a0[] = "sloginfo", a1[] = "-w";
    static char *const argv[] = { a0, a1, 0 };
    static char *const envp[] = { (char *)"PATH=/bin:/usr/bin:/proc/boot", 0 };
    static const char *const kPaths[] = { "/usr/bin/sloginfo", "/bin/sloginfo", "/proc/boot/sloginfo" };
    int pid = -1;
    for (u32 i = 0; i < 3 && pid == -1; i++)
      pid = spawn(kPaths[i], 3, map, inherit, argv, envp);
    close(p[1]);
    if (pid == -1) {
      close(p[0]);
      if (!noted) {
        stampLog("kombi: sloginfo not started: no BMW-route yield (do not start a BMW route while CarPlay guides)");
        noted = true;
      }
      nextTry = now + 60000;
      return;
    }
    fd = p[0];
    logLine("kombi: BMW-route watch: sloginfo -w (pid %s%d)", "", pid);
#endif
  }
  // reads what is there; false = nothing more for now
  void poll(u32 now) {
    if (fd < 0) {
      if ((int)(now - nextTry) >= 0)
        start(now);
      if (fd < 0)
        return;
    }
    for (int rounds = 0; rounds < 64; rounds++) {
      char t[256];
      long r = rg_fd_read(fd, t, sizeof t);
      if (r == 0 && !file) {  // sloginfo ended
        close(fd);
        fd = -1;
        nextTry = now + 10000;
        w.haveFirst = false;
        stampLog("kombi: sloginfo ended: the BMW-route watch restarts in 10 s");
        return;
      }
      if (r <= 0)
        return;  // nothing waiting (or the end of the test file)
      for (long i = 0; i < r; i++) {
        if (t[i] == '\n') {
          buf[n] = 0;
          w.line(buf, now);
          n = 0;
        } else if (n + 1 < sizeof buf)
          buf[n++] = t[i];
      }
    }
  }
};

// v5.0 (the owner, 2026-12-20: "PIP 우리꺼 만들어"): our PiP runs as a process of its own (pipon.h, started by boot.sh) and draws
// the HUD from what this worker knows: the iPhone's guidance (rg_view) and whether the BMW navigation guides. Written to
// /dev/shmem/cpa-pip.state ("key=value" lines, "end" last; t= this worker's nowMs) when it changes and once a second anyway, only
// while the menu's kombi_pip is set. The PiP writes its own nowMs to /dev/shmem/cpa-pip.alive while it shows: fresh (10 s) = our
// KOMBI arrows step aside (as for a BMW route, no cancel: its route start replaces ours). The plumbing follows NEXTHUD's
// (rgkombi.cpp nhWrite / nhAlive, Copyright (c) 2026 nanaisu - NBT-AAD, PolyForm Noncommercial 1.0.0).
alignas(8) const char kPipState[] = "/dev/shmem/cpa-pip.state";
alignas(8) const char kPipAlive[] = "/dev/shmem/cpa-pip.alive";
alignas(8) u32 g_pipGen;  // how often our arrows stepped aside after drawing: the PiP takes maneuver 0 back
// v5.7: the factory navigation's own warnings (speed camera, section check, "과속주의"), ported from NEXTHUD 1.0 (Copyright (c) 2026
// nanaisu - NBT-AAD, PolyForm Noncommercial; its kombi.h AlertState / rgkombi.cpp Alert, tried in a G30 in many drives). The BMW
// navigation sends the warning to the KOMBI as SOME/IP 0xB006 method 0x0D with a UTF-16 text, and the same message with an empty
// text when it goes. A read-only tcpdump of the frames to the KOMBI sees it. What NEXTHUD found in the car and is kept here:
//   * while a warning shows, anything sent into the guidance area is taken and not drawn, or makes the HUD blink: nothing goes;
//   * after it ends the area stays blank until a whole graph (a route start) is sent; one sent within 1 s of the end is taken and
//     not drawn either: the redraw goes 3 s after the end (G30-2.5);
//   * a warning without news for 5 min counts as ended.
struct AlertState { bool live, on; u32 endAt, ends, tOn, rewrites, regs; char text[96]; int bar; char dist[16]; int m, mMax; };  // v2.3: bar, dist; v2.5: metres
alignas(8) AlertState g_alert;
const u32 kAlertSettleMs = 1000, kAlertRedrawMs = 3000, kAlertMaxMs = 300000;
struct Alert {
  int fd;
  bool noted, seenAny, file;
  u32 nextTry, tLast;
  u32 ln, pn, need;
  char line[256];
  u8 pkt[300];
  void init() {
    fd = -1;
    noted = seenAny = file = false;
    nextTry = tLast = 0;
    ln = pn = need = 0;
    g_alert.live = g_alert.on = false;
    g_alert.ends = 0;
    g_alert.text[0] = 0;
  }
  __attribute__((noinline)) void start(u32 now, const char *cfg) {
    alignas(8) static char p[170];
    snprintf(p, sizeof p, "%s/kombi_alert_watch_off", cfg);
    const char *f = env("RGHOOK_ALERT");
    if (exists(p)) {
      if (!noted)
        stampLog("kombi: car warning watch off (kombi_alert_watch_off)");
      noted = true;
      nextTry = now + 600000;
      return;
    }
    if (f) {  // tests: tcpdump -x lines from a file or a FIFO (not waited on)
      fd = open(f, 0);
      if (fd >= 0)
        fcntl(fd, kombi::kFSetfl, fcntl(fd, kombi::kFGetfl, 0) | kombi::kNonblock);
      file = true;
      nextTry = now + 600000;
      return;
    }
#ifdef KOMBI_HOST
    nextTry = now + 600000;
#else
    int pp[2];
    if (pipe(pp) != 0) {
      nextTry = now + 60000;
      return;
    }
    fcntl(pp[0], kombi::kFSetfl, fcntl(pp[0], kombi::kFGetfl, 0) | kombi::kNonblock);
    alignas(8) int map[3] = { -1, pp[1], -1 };
    alignas(8) static unsigned long long inherit[64];
    alignas(8) static char sc[900];
    snprintf(sc, sizeof sc,
             "E=/dev/shmem/kombi_alert.err; M=%d; T=; for d in /usr/sbin /usr/bin /bin /sbin; do [ -x $d/tcpdump ] && T=$d/tcpdump; done; "
             "if [ -z \"$T\" ]; then echo $M no tcpdump >> $E; exit 0; fi; echo $M started $(date -u) >> $E; "
             "$T -p -n -l -x -s 300 -i vlan73 'dst host 160.48.199.96 and tcp[13] & 8 != 0' < /dev/null 2>> $E & P=$!; "
             "sleep 3; if kill -0 $P 2>/dev/null; then echo $M tcpdump running >> $E; else echo $M tcpdump ended at once >> $E; fi; "
             "while kill -0 $M 2>/dev/null && kill -0 $P 2>/dev/null; do sleep 3; done; kill $P 2>/dev/null; echo $M ended $(date -u) >> $E",
             (int)getpid());
    alignas(8) static char a0[] = "ksh";
    alignas(8) static char a1[] = "-c";
    alignas(8) static char *argv[] = { a0, a1, sc, 0 };
    alignas(8) static char e0[] = "PATH=/bin:/usr/bin:/sbin:/usr/sbin:/proc/boot";
    alignas(8) static char *const envp[] = { e0, 0 };
    alignas(8) static const char kKsh[] = "/bin/ksh";
    int pid = spawn(kKsh, 3, map, inherit, argv, envp);
    close(pp[1]);
    if (pid == -1) {
      close(pp[0]);
      if (!noted)
        stampLog("kombi: car warning watch not started");
      noted = true;
      nextTry = now + 60000;
      return;
    }
    fd = pp[0];
    logLine("kombi: car warning watch: tcpdump, read only (pid %s%d)", "", pid);
#endif
  }
  static u32 be(const u8 *p, u32 n) {
    u32 v = 0;
    for (u32 i = 0; i < n; i++)
      v = v << 8 | p[i];
    return v;
  }
  static int text(const u8 *b, u32 n, char *o, u32 cap) {
    for (u32 i = 4; i + 1 < n; i++) {
      if (b[i] != 0xfe || b[i + 1] != 0xff)
        continue;
      u32 len = be(b + i - 4, 4);
      if (len < 2 || len > 512)
        continue;
      u32 end = i + len < n ? i + len : n, k = 0;
      int chars = 0;
      for (u32 j = i + 2; j + 1 < end; j += 2) {
        u32 c = (u32)b[j] << 8 | b[j + 1];
        if (!c)
          break;
        if (c != ' ')
          chars++;
        if (c == '\n' || c == '\r')
          c = ' ';
        if (c < 0x80 && k + 1 < cap)
          o[k++] = (char)c;
        else if (c < 0x800 && c >= 0x80 && k + 2 < cap) {
          o[k++] = (char)(0xc0 | c >> 6);
          o[k++] = (char)(0x80 | (c & 0x3f));
        } else if (c >= 0x800 && k + 3 < cap) {
          o[k++] = (char)(0xe0 | c >> 12);
          o[k++] = (char)(0x80 | (c >> 6 & 0x3f));
          o[k++] = (char)(0x80 | (c & 0x3f));
        }
      }
      o[k] = 0;
      return chars;
    }
    return -1;
  }
  // v2.5 (car 2026-12-22: the countdown came as "450", "20" with no unit, and its bar was 0 every time): the unit byte after the
  // text (1 km, 5 m, as in kombi.h's own type-29 model), the metres, and the furthest of this warning for a bar of our own
  __attribute__((noinline)) static void countdown(const u8 *b, u32 n) {
    u32 unit = 255;
    for (u32 i = 4; i + 1 < n; i++)
      if (b[i] == 0xfe && b[i + 1] == 0xff) {
        u32 len = be(b + i - 4, 4);
        if (len >= 2 && len <= 64 && i + len < n) unit = b[i + len];
        break;
      }
    int v = 0, frac = 0, k = 0;
    const char *p = g_alert.dist;
    for (; *p >= '0' && *p <= '9' && k < 5; p++, k++) v = v * 10 + (*p - '0');
    if (!k) return;
    if (*p == '.' && p[1] >= '0' && p[1] <= '9') frac = p[1] - '0', p += 2;
    // v4.2: a section check's distance may carry its own unit ("200 m", "1.2 km"): read it, whatever the unit byte says
    while (*p == ' ') p++;
    const bool km = *p == 'k' || (*p != 'm' && (unit == 1 || frac));
    const int metres = km ? v * 1000 + frac * 100 : v;
    if (!*p) {  // no unit in the text itself
      u32 i = (u32)(p - g_alert.dist);
      if (km && i + 3 < sizeof g_alert.dist) g_alert.dist[i++] = 'k';
      if (i + 2 < sizeof g_alert.dist) g_alert.dist[i++] = 'm';
      g_alert.dist[i] = 0;
    }
    if (metres > g_alert.mMax || metres > g_alert.m + 100) g_alert.mMax = metres;  // further than before: the next camera
    g_alert.m = metres;
    alignas(8) static u32 logs;
    if (logs < 60) {
      logs++;
      alignas(8) static char lb[120];
      snprintf(lb, sizeof lb, "kombi: car warning countdown \"%s\" (unit %u, bar %d, %d of %d m)", g_alert.dist, unit, g_alert.bar, metres, g_alert.mMax);
      stampLog(lb);
    }
  }
  void seen(u32 now) {
    if (!seenAny) {
      seenAny = true;
      stampLog("kombi: car warning watch works");
    }
    g_alert.live = true;
    tLast = now;
  }
  __attribute__((noinline)) void packet(u32 now) {
    const u8 *b = pkt;
    u32 n = pn;
    if (n < 20 || (b[0] >> 4) != 4 || b[9] != 6)
      return;
    u32 ih = (b[0] & 15) * 4;
    if (ih + 20 > n)
      return;
    u32 th = (u32)(b[ih + 12] >> 4) * 4, at = ih + th;
    while (at + 16 <= n) {
      const u8 *m = b + at;
      u32 sid = be(m, 2), mid = be(m + 2, 2), len = be(m + 4, 4), mt = m[14];
      if (len < 8)
        break;
      u32 bn = len - 8 < n - at - 16 ? len - 8 : n - at - 16;
      if (sid == 0xb006 && mid == 0x0001 && mt <= 1 && be(m + 8, 2) == 0x0001) {   // v6.1: the factory navigation makes its instance (piprules::Retake)
        g_alert.regs++;
        if (g_alert.regs <= 20) stampLog("kombi: the factory navigation registered on the KOMBI");
      }
      if (sid == 0xb006 && mt == 0 && mid == 0x0a && be(m + 8, 2) == 0x0001 && g_alert.on)
        g_alert.rewrites++;
      // v2.3 (the owner, 2026-12-21: "단속구간 정보를 최대한 전부…순정에서 오는 정보를 동일하게 합쳐서"): the countdown under the
      // warning, a type-29 model (kombi.h: byte 21 the type, 22 the bar in %, then the distance's text)
      if (sid == 0xb006 && mt == 0 && mid == 0x0a && g_alert.on && bn > 23 && m[16 + 21] == 29) {
        alignas(8) static char d[16];
        if (m[16 + 22] <= 100) g_alert.bar = m[16 + 22];
        if (text(m + 16, bn, d, sizeof d) > 0) {
          u32 i = 0;
          for (; d[i] && i + 1 < sizeof g_alert.dist; i++) g_alert.dist[i] = d[i];
          g_alert.dist[i] = 0;
          countdown(m + 16, bn);
        }
      }
      if (sid == 0xb006 && mt == 0 && mid == 0x0d) {
        alignas(8) static char t[96];
        int c = text(m + 16, bn, t, sizeof t);
        if (c >= 0) {
          seen(now);
          alignas(8) static char lb[160];
          if (c > 0) {
            snprintf(lb, sizeof lb, g_alert.on ? "kombi: car warning now: \"%.100s\"" : "kombi: car warning on: \"%.100s\"", t);
            if (!g_alert.on) {
              g_alert.tOn = now;
              g_alert.bar = -1;
              g_alert.dist[0] = 0;
              g_alert.m = g_alert.mMax = 0;
              g_alert.rewrites = 0;
            }
            u32 i = 0;
            for (; t[i] && i + 1 < sizeof g_alert.text; i++) g_alert.text[i] = t[i];
            g_alert.text[i] = 0;
            g_alert.on = true;
            stampLog(lb);
          } else if (g_alert.on) {
            g_alert.on = false;
            g_alert.endAt = now;
            g_alert.ends++;
            snprintf(lb, sizeof lb, "kombi: car warning ended after %u ms (its countdown: \"%s\", bar %d; %u rewrites under it)", now - g_alert.tOn,
                     g_alert.dist, g_alert.bar, g_alert.rewrites);
            stampLog(lb);
          }
        }
      } else if (sid == 0xb006 && mt == 0 && (mid == 0x09 || mid == 0x0a) && g_alert.on) {
        seen(now);  // the BMW navigation's countdown under its warning: news of it
      }
      at += 8 + len;
    }
  }
  __attribute__((noinline)) void lineIn(u32 now) {
    line[ln] = 0;
    const char *q = line;
    while (*q == ' ' || *q == '\t')
      q++;
    if (q == line) {
      if (pn && need != 0xffffffffu)
        packet(now);
      pn = need = 0;
      return;
    }
    if (q[0] != '0' || q[1] != 'x')
      return;
    while (*q && *q != ':')
      q++;
    if (*q)
      q++;
    for (;;) {
      while (*q == ' ')
        q++;
      auto hex = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; };
      int h = -1, l = -1;
      if (!*q || (h = hex(q[0])) < 0 || (l = hex(q[1])) < 0)
        break;
      if (pn < sizeof pkt)
        pkt[pn++] = (u8)(h << 4 | l);
      q += 2;
    }
    if (!need && pn >= 4) {
      need = be(pkt + 2, 2);
      if (need > 280)
        need = 280;
    }
    if (need && pn >= need) {
      packet(now);
      pn = 0;
      need = 0xffffffffu;
    }
  }
  __attribute__((noinline)) void poll(u32 now, const char *cfg) {
    if (fd < 0) {
      if ((int)(now - nextTry) >= 0)
        start(now, cfg);
      if (fd < 0)
        return;
    }
    if (g_alert.on && now - tLast >= kAlertMaxMs) {
      g_alert.on = false;
      g_alert.endAt = now;
      g_alert.ends++;
      stampLog("kombi: car warning without news for 300 s: taken as ended");
    }
    for (int rounds = 0; rounds < 32; rounds++) {
      alignas(8) static char t[512];
      long r = rg_fd_read(fd, t, sizeof t);
      if (r == 0 && !file) {
        close(fd);
        fd = -1;
        g_alert.live = g_alert.on = false;
        nextTry = now + 60000;
        stampLog("kombi: car warning watch ended (no tcpdump?): again in 60 s");
        return;
      }
      if (r <= 0)
        return;
      for (long i = 0; i < r; i++) {
        if (t[i] == '\n') {
          lineIn(now);
          ln = 0;
        } else if (ln + 1 < sizeof line)
          line[ln++] = t[i];
      }
    }
  }
};
// v5.6 (car 2026-12-21: the BMW route was cancelled at 09:07, yet the CarPlay arrows stayed away until 09:18): the HMI's CDS
// navigation.guidanceStatus (1 while the factory nav guides, 0 once it is cancelled or ends, seen in the 09:22 menu.log) is the
// final word on "no BMW route". -1 = not known (no file or no line, or older than 10 s)
__attribute__((noinline)) int cdsGuidance(u32 now) {
  alignas(8) static char b[40001];
  alignas(8) static u32 tRead, tSeen;
  alignas(8) static int val = -1;
  if (tRead && now - tRead < 1000)
    return tSeen && now - tSeen < 10000 ? val : -1;
  tRead = now;
  int n = rg_file_read("/dev/shmem/carplaymenu-cds", b, (int)sizeof b - 1);
  if (n <= 0)
    return tSeen && now - tSeen < 10000 ? val : -1;
  b[n] = 0;
  const char *k = "navigation.guidanceStatus ";
  for (const char *l = b; *l;) {
    u32 i = 0;
    while (k[i] && l[i] == k[i]) i++;
    if (!k[i]) {
      const char *q = l + i;
      while (*q && *q != '\n' && *q != ':') q++;
      if (*q == ':') {
        int v = q[1] - '0';
        if (v >= 0 && v <= 9) {
          if (v != val) stampLog(v ? "kombi: CDS: the factory nav guides (guidanceStatus 1)" : "kombi: CDS: no factory route (guidanceStatus 0)");
          val = v;
          tSeen = now;
        }
      }
      break;
    }
    while (*l && *l != '\n') l++;
    if (*l) l++;
  }
  return tSeen && now - tSeen < 10000 ? val : -1;
}
__attribute__((noinline)) bool pipOn(u32 now, const char *cfg) {
  alignas(8) static u32 tRead;
  alignas(8) static bool read, on;
  if (!read || now - tRead >= 2000) {
    alignas(8) static char p[170];
    snprintf(p, sizeof p, "%s/kombi_pip", cfg);
    bool o = exists(p);
    if (read && o != on)
      stampLog(o ? "kombi: PiP on (menu)" : "kombi: PiP off (menu)");
    on = o;
    read = true;
    tRead = now;
  }
  return on;
}
// v2.1 (the owner: "순정내비 우선"): with pip_bmw_first a factory route always owns the HUD, CarPlay started before or after it
__attribute__((noinline)) bool bmwFirst(u32 now, const char *cfg) {
  alignas(8) static u32 tRead;
  alignas(8) static bool read, on;
  if (!read || now - tRead >= 2000) {
    alignas(8) static char p[170];
    snprintf(p, sizeof p, "%s/kombi_pip_bmw_first", cfg);
    bool o = exists(p);
    if (read && o != on)
      stampLog(o ? "kombi: factory navigation first (menu)" : "kombi: factory navigation first off: a CarPlay route owns the HUD (menu)");
    on = o;
    read = true;
    tRead = now;
  }
  return on;
}
__attribute__((noinline)) void pipWrite(u32 now, const char *cfg, bool got, bool have, const rg_view *v, bool bmw, bool fnav) {
  if (!pipOn(now, cfg))
    return;
  alignas(8) static char buf[1600], prev[1600], out[1640];
  alignas(8) static u32 tLast;
  int n = snprintf(buf, sizeof buf, "bmw=%d\nfnav=%d\nfnav_reg=%u\nhave=%d\nknown=%u\ntype=%u\nangle=%d\nside=%u\ndist=%u\nunits=%u\nnl=%u\nlanes=",
                   bmw ? 1 : 0, fnav ? 1 : 0, g_alert.regs, have ? 1 : 0, got ? v->known : 0, got ? v->type : 0, got ? v->angle : 0, got ? v->side : 0,
                   got ? v->dist : 0, got ? v->units : 0, got ? (v->nl > 8 ? 8 : v->nl) : 0);
  for (u32 i = 0; got && i < v->nl && i < 8 && n > 0 && (u32)n + 16 < sizeof buf; i++)
  {  // v5.8: every direction of the lane ("1.0.0,90": straight and right, drive straight), so its arrows can be TMAP's
    int ways[3];   // v3.6: with the way to drive (laneways.h)
    const int nw = laneWays(v->lanes[i].hl, v->lanes[i].ang, v->lanes[i].na, ways);
    n += snprintf(buf + n, sizeof buf - (u32)n, "%u.%d.%d", v->lanes[i].status, v->lanes[i].hl, ways[0]);
    for (int q = 1; q < nw && n > 0 && (u32)n + 8 < sizeof buf; q++)
      n += snprintf(buf + n, sizeof buf - (u32)n, ",%d", ways[q]);
    if (n > 0 && (u32)n + 2 < sizeof buf) buf[n++] = ' ', buf[n] = 0;
  }
  if (n > 0 && (u32)n + 40 < sizeof buf)
    n += snprintf(buf + n, sizeof buf - (u32)n, "\neta=%u\ngen=%u\n", got ? v->eta : 0, g_pipGen);
  if (n > 0 && (u32)n + 200 < sizeof buf) {  // v5.8: the manoeuvre's own words (TMAP: "분기점", "고가차도 진입"), its exit, the route state
    alignas(8) static char rd[128];
    u32 k = 0;
    for (; got && v->road[k] && k + 1 < sizeof rd; k++) rd[k] = v->road[k] == '\n' || v->road[k] == '\r' ? ' ' : v->road[k];
    rd[k] = 0;
    n += snprintf(buf + n, sizeof buf - (u32)n, "road=%s\nroadfb=%u\nrs=%u\n", rd, got ? (u32)v->roadfb : 0, got ? v->rs : 0);
  }
  if (n > 0 && (u32)n + 160 < sizeof buf) {  // v6.0: the route left, and the next manoeuvre (type, angle, side, metres after this one)
    alignas(8) static char nr[64];
    u32 k = 0;
    for (; got && v->has_next && v->next_road[k] && k + 1 < sizeof nr; k++) nr[k] = v->next_road[k] == '\n' ? ' ' : v->next_road[k];
    nr[k] = 0;
    n += snprintf(buf + n, sizeof buf - (u32)n, "rem=%u\nnx=%u\nntype=%u\nnangle=%d\nnside=%u\nnstep=%u\nnroad=%s\n", got ? v->rem : 0,
                  got ? v->has_next : 0, got ? v->next_type : 0, got ? v->next_angle : 0, got ? v->next_side : 0, got ? v->next_step : 0, nr);
  }
  {  // v5.3: the song now playing (rghook.c NowPlayingUpdate), one line each, no line breaks
    alignas(8) static char ti[96], ar[96];
    unsigned sq = 0;
    if (!rg_song(ti, ar, sizeof ti, &sq))
      ti[0] = ar[0] = 0;
    for (char *q = ti; *q; q++) if (*q == '\n' || *q == '\r') *q = ' ';
    for (char *q = ar; *q; q++) if (*q == '\n' || *q == '\r') *q = ' ';
    if (n > 0 && (u32)n + 240 < sizeof buf)
      n += snprintf(buf + n, sizeof buf - (u32)n, "song=%s\nartist=%s\nsongseq=%u\n", ti, ar, sq);
    // v5.7: the factory warning, as the KOMBI worker sees it (Alert): on, its text, and when the last one ended (0 = none yet)
    if (n > 0 && (u32)n + 200 < sizeof buf)
      n += snprintf(buf + n, sizeof buf - (u32)n, "warn=%d\nwarn_live=%d\nwarn_s=%s\nwarn_ago=%u\nwarn_bar=%d\nwarn_d=%s\n",
                    g_alert.on ? 1 : 0, g_alert.live ? 1 : 0, g_alert.on ? g_alert.text : "",
                    g_alert.ends ? (now - g_alert.endAt > 600000 ? 600000 : now - g_alert.endAt) : 0, !g_alert.on ? -1 : g_alert.bar > 0 ? g_alert.bar : g_alert.mMax > 0 ? (int)((u32)(g_alert.mMax - g_alert.m) * 100u / (u32)g_alert.mMax) : -1,
                    g_alert.on ? g_alert.dist : "");
  }
  if (n <= 0 || (u32)n + 40 >= sizeof buf)
    return;
  bool same = true;
  for (u32 i = 0; i <= (u32)n && same; i++)
    same = buf[i] == prev[i];
  if (same && now - tLast < 1000)
    return;
  if (!same && tLast && now - tLast < 250)
    return;
  if (tLast && now - tLast > 4000) {  // v2.5: the car's one close "no state for 15 s" (2026-12-22 18:34:22) had no trace of why
    alignas(8) static char lb[80];
    snprintf(lb, sizeof lb, "kombi: PiP state written late: %u ms since the last one", now - tLast);
    stampLog(lb);
  }
  memcpy(prev, buf, (u32)n + 1);
  snprintf(out, sizeof out, "t=%u\n%send\n", now, buf);
  rg_file_write(kPipState, out);
  tLast = now;
}
__attribute__((noinline)) bool pipAlive(u32 now) {
  alignas(8) static char b[24];
  alignas(8) static u32 lastT;
  const char *file = kPipAlive;
#ifdef KOMBI_HOST
  if (env("RGHOOK_PIP_ALIVE")) file = env("RGHOOK_PIP_ALIVE");  // tests
#endif
  int n = rg_file_read(file, b, sizeof b);
  u32 t = 0;
  for (int i = 0; i < n && b[i] >= '0' && b[i] <= '9'; i++)
    t = t * 10 + (u32)(b[i] - '0');
  if (n > 0 && t)
    lastT = t;
  // the file gone: the PiP closed on purpose (it removes it last): our arrows. v3.9: only when it stays gone for 1.2 s. On 12-23
  // 18:25:26 one tick found nothing and the next one a running PiP again (a PiP that closes needs 10 s to come back): the arrows were
  // drawn for one tick and the PiP had to start its route again, a blink of the HUD in the middle of a guidance
  alignas(8) static u32 goneT;
  if (n >= 0) {
    if (goneT)
      stampLog("kombi: the PiP's sign was unreadable for a moment: arrows kept back");
    goneT = 0;
  } else if (lastT) {
    if (!goneT)
      goneT = now ? now : 1;
    if ((int)(now - goneT) >= 1200)
      lastT = goneT = 0;
  }
  return lastT && (int)(now - lastT) < 10000;
}

void *worker(void *) {
  kombi::g_log = stampLog;
  kombi::g_debug = rg_debug_log;
  {
    int was = rg_lower_priority(10);
    if (was > 10)
      logLine("kombi: worker priority %s%d -> 10", "", was);
  }
  g_out.init();
  g_sdTap.init();
  g_pip.init();
  g_screen.init("mm-ipod");
  const char *a = env("RGHOOK_KOMBI");
  u8 ip[4];
  u16 port;
  if (a && kombi::parseAddr(a, ip, port))
    g_out.c.init(ip, port, 3000);
  const char *cfg = env("RGHOOK_CFG"), *marker = env("RGHOOK_MARKER");
  if (!marker)
    marker = kMarker;
  char enabled[160];
  snprintf(enabled, sizeof enabled, "%s/hud_guidance", cfg ? cfg : kCfg);
  {
    char bn[120];
    snprintf(bn, sizeof bn, "kombi: CarPlay directions to the Ethernet KOMBI (SOME/IP 0xB006), from mm-ipod [%s]", kombi::kVersion);
    stampLog(bn);
  }
  kombi::g_song = rg_song;
  kombi::g_place = placeGet;      // v2.9: the navigation's place name
  kombi::g_speed = speedKmh10;      // v3.7: the car's own GPS first, the CarPlay NMEA behind it
  kombi::g_heading = rg_car_heading_deg10;  // v3.8: 0 in librghook-kombi.so (weak); compassLine() checks it  // v2.5: the song now playing, from rghook in this same mm-ipod
  kombi::g_utc = utcSec;    // the head unit's clock, for the time left
  readCarTz();
  {  // v1.9.01: kombi_g, the menu's car type "BMW G series (Ethernet cluster)" (cpm.cpp setCar), read once per CarPlay session
    char p[170];
    snprintf(p, sizeof p, "%s/kombi_g", cfg ? cfg : kCfg);
    kombi::gSeries() = exists(p);
    if (kombi::gSeries()) {
      kombi::lanesWithin() = 0;  // the lane row at any distance (kombi_lanes_within below still decides when it is there)
      kombi::g_d1_frame = d1Frame;
      kombi::g_d1_context = d1Context;
      kombi::g_d1_build = d1Build;  // v2.5
    }
  }
  {  // The street's width in the windscreen HUD (kombi.h fitRoad), read once per CarPlay session. kombi_road_ruler: a row of digits
     // instead of every street; kombi_road_max: how many of them the HUD showed whole, 8..60 (else kombi::kRoadDigits)
    char p[170], nb[16];
    snprintf(p, sizeof p, "%s/kombi_road_max", cfg ? cfg : kCfg);
    int n = rg_file_read(p, nb, sizeof nb);
    u32 val = 0;
    for (int q = 0; q < n && q < 3 && nb[q] >= '0' && nb[q] <= '9'; q++)
      val = val * 10 + (u32)(nb[q] - '0');
    kombi::g_roadDigits = val >= 8 && val <= 60 ? val : 0;
    if (kombi::g_roadDigits)
      logLine("kombi: street at most %s%d digits wide (kombi_road_max)", "", (int)val);
    // 1.6.1 (bugfinderx issue #3): kombi_lanes_within, the metres from the turn within which the lane row shows (0 = at any
    // distance, as until 1.6.0; else 100..5000; default 800)
    snprintf(p, sizeof p, "%s/kombi_lanes_within", cfg ? cfg : kCfg);
    n = rg_file_read(p, nb, sizeof nb);
    val = 0;
    int digits = 0;
    for (int q = 0; q < n && q < 4 && nb[q] >= '0' && nb[q] <= '9'; q++, digits++)
      val = val * 10 + (u32)(nb[q] - '0');
    if (digits && (val == 0 || (val >= 100 && val <= 5000))) {
      kombi::lanesWithin() = val;
      logLine("kombi: lane row %s%d m from the turn at most, 0 = any (kombi_lanes_within)", "", (int)val);
    }
    // v2.5 switches
    snprintf(p, sizeof p, "%s/kombi_song_off", cfg ? cfg : kCfg);
    kombi::songOff() = exists(p);
    snprintf(p, sizeof p, "%s/kombi_time_off", cfg ? cfg : kCfg);
    kombi::timeOff() = exists(p);
    snprintf(p, sizeof p, "%s/kombi_eta", cfg ? cfg : kCfg);
    kombi::etaMode() = exists(p);
    snprintf(p, sizeof p, "%s/kombi_bar_off", cfg ? cfg : kCfg);
    kombi::barOff() = exists(p);
    // v2.7 안심주행: off by default is the empty HUD of v2.6; the arrow's code is kombi_idle_dir (0..255, default 0 = no arrow)
    snprintf(p, sizeof p, "%s/kombi_idle_off", cfg ? cfg : kCfg);
    kombi::idleOff() = exists(p);
    snprintf(p, sizeof p, "%s/kombi_idle_every", cfg ? cfg : kCfg);
    {
      int n4 = rg_file_read(p, nb, sizeof nb);
      u32 v4 = 0;
      int dg4 = 0;
      for (int q = 0; q < n4 && q < 3 && nb[q] >= '0' && nb[q] <= '9'; q++, dg4++)
        v4 = v4 * 10 + (u32)(nb[q] - '0');
      if (dg4 && v4 >= 3 && v4 <= 600) {
        kombi::kIdleEveryMs = v4 * 1000u;
        logLine("kombi: idle turn %s%d s (kombi_idle_every)", "", (int)v4);
      }
    }
    snprintf(p, sizeof p, "%s/kombi_idle_parked", cfg ? cfg : kCfg);
    kombi::idleParked() = exists(p);
    snprintf(p, sizeof p, "%s/kombi_pip_probe", cfg ? cfg : kCfg);
    g_pipWanted = exists(p);
    snprintf(p, sizeof p, "%s/kombi_screen_probe", cfg ? cfg : kCfg);
    g_screenWanted = exists(p);
    snprintf(p, sizeof p, "%s/kombi_test_overlay", cfg ? cfg : kCfg);
    g_overlayTest = exists(p);
    if (g_overlayTest)
      logLine("kombi: OVERLAY TEST on: drawing continues while the BMW navigation guides%s%d", "", 0);
    snprintf(p, sizeof p, "%s/kombi_sd_log", cfg ? cfg : kCfg);
    g_sdWanted = exists(p);
    snprintf(p, sizeof p, "%s/kombi_idle_yield", cfg ? cfg : kCfg);
    {
      int n5 = rg_file_read(p, nb, sizeof nb);
      u32 v5 = 0;
      int dg5 = 0;
      for (int q = 0; q < n5 && q < 4 && nb[q] >= '0' && nb[q] <= '9'; q++, dg5++)
        v5 = v5 * 10 + (u32)(nb[q] - '0');
      if (dg5 && v5 >= 10 && v5 <= 1800) {
        kombi::g_idleYieldMs = v5 * 1000u;
        logLine("kombi: idle stands back %s%d s after a refusal (kombi_idle_yield)", "", (int)v5);
      }
    }
    // v3.8: one file per row of Setup > the idle display. Road and clock are on unless switched off; date, compass and song are
    // off unless switched on. kombi_idle_all stays as the one-file shortcut v3.5..v3.7 used.
    {
      kombi::IdleItems &it = kombi::idleItems();
      snprintf(p, sizeof p, "%s/kombi_place_off", cfg ? cfg : kCfg);
      it.place = !exists(p);
      snprintf(p, sizeof p, "%s/kombi_clock_off", cfg ? cfg : kCfg);
      it.clock = !exists(p);
      snprintf(p, sizeof p, "%s/kombi_date_on", cfg ? cfg : kCfg);
      it.date = exists(p);
      snprintf(p, sizeof p, "%s/kombi_song_on", cfg ? cfg : kCfg);
      it.song = exists(p);
      snprintf(p, sizeof p, "%s/kombi_compass_on", cfg ? cfg : kCfg);
      it.compass = exists(p);
      snprintf(p, sizeof p, "%s/kombi_idle_probe", cfg ? cfg : kCfg);
      kombi::idleProbe() = exists(p);
      if (kombi::idleProbe())
        logLine("kombi: hide probe on: %s%d candidates, 6 s each, the cell says which", "", (int)kombi::kProbeN);
      snprintf(p, sizeof p, "%s/kombi_idle_all", cfg ? cfg : kCfg);
      if (exists(p))
        it.date = it.song = true;
      logLine("kombi: idle items%s%d (1 road, 2 clock, 4 date, 8 song, 16 compass)", "",
              (int)((it.place ? 1 : 0) | (it.clock ? 2 : 0) | (it.date ? 4 : 0) |
                                               (it.song ? 8 : 0) | (it.compass ? 16 : 0)));
    }
    snprintf(p, sizeof p, "%s/kombi_place_off", cfg ? cfg : kCfg);
    kombi::placeOff() = exists(p);
    snprintf(p, sizeof p, "%s/kombi_idle_unit", cfg ? cfg : kCfg);
    {
      int n3 = rg_file_read(p, nb, sizeof nb);
      u32 v3 = 0;
      int dg3 = 0;
      for (int q = 0; q < n3 && q < 3 && nb[q] >= '0' && nb[q] <= '9'; q++, dg3++)
        v3 = v3 * 10 + (u32)(nb[q] - '0');
      if (dg3 && v3 <= 255) {
        kombi::g_idleUnit = (int)v3;
        logLine("kombi: idle distance unit byte %s%d (kombi_idle_unit)", "", (int)v3);
      }
    }
    snprintf(p, sizeof p, "%s/kombi_idle_dir", cfg ? cfg : kCfg);
    {
      int n2 = rg_file_read(p, nb, sizeof nb);
      u32 v2 = 0;
      int dg = 0;
      for (int q = 0; q < n2 && q < 3 && nb[q] >= '0' && nb[q] <= '9'; q++, dg++)
        v2 = v2 * 10 + (u32)(nb[q] - '0');
      if (dg && v2 <= 255) {   // v4.3: 0 and 255 draw no arrow at all, so the whole byte is allowed
        kombi::g_idleDir = (int)v2;
        logLine("kombi: idle arrow code %s%d (kombi_idle_dir)", "", (int)v2);
      }
    }
    {
      char v25[160];
      snprintf(v25, sizeof v25, "kombi: %s: song %s, time %s%s, distance bar %s", kombi::kVersion,
               kombi::songOff() ? "off" : "on", kombi::timeOff() ? "off" : "on",
               kombi::timeOff() ? "" : (kombi::etaMode() ? " (arrival clock)" : " (time left)"),
               kombi::barOff() ? "off" : "on");
      stampLog(v25);
      snprintf(v25, sizeof v25, "kombi: idle display (no destination) %s, arrow code %d, distance unit byte %d",
               kombi::idleOff() ? "off" : "on", kombi::g_idleDir, kombi::g_idleUnit);
      stampLog(v25);
      {
        char pl[96];
        int got = placeGet(pl, sizeof pl);
        snprintf(v25, sizeof v25, "kombi: navigation place name %s, now: %s", kombi::placeOff() ? "off" : "on",
                 got ? pl : "(none yet: needs cluster=both and a 27b from the navigation)");
        stampLog(v25);
        snprintf(v25, sizeof v25, "kombi: idle display while standing %s (speed now %s%d in 0.1 km/h, -1 = no GPS yet)",
                 kombi::idleParked() ? "kept on" : "goes after 10 s still", "", speedKmh10());
      }
      stampLog(v25);
    }
    snprintf(p, sizeof p, "%s/kombi_road_ruler", cfg ? cfg : kCfg);
    kombi::g_ruler = exists(p);
    if (kombi::g_ruler)
      stampLog("kombi: digits instead of the street (kombi_road_ruler): the count of whole ones in the HUD goes into "
               "kombi_road_max");
  }
  if (kombi::gSeries() && rg_g30_profile_valid()) kombi::lanesWithin() = rg_g30_value(CC_WITHIN);
  char mine[16];
  snprintf(mine, sizeof mine, "%d\n", (int)getpid());
  char old[16];
  if (rg_file_read(marker, old, sizeof old) > 0) {  // a session that ended with an arrow shown, and no watcher cleared it
    for (char *q = old; *q; q++)
      if (*q == '\n')
        *q = 0;
    // v4.3 (car 2026-12-31 15:26:16): the iPhone's first short session had drawn its arrows for a second, our PiP opened, and this cancel of the
    // next session took the guidance away under it: it drew on and nothing was seen. While the PiP lives it is only told to start its route again
    const bool pip = pipAlive(nowMs());
    if (pip) g_pipGen = nowMs() / 100;   // above any count of an earlier session
    bool ok = pip || g_out.c.cancel(g_out.g);
    if (pip) logLine("kombi: arrow of an earlier session (pid %s): the PiP has the HUD: no cancel, its route start follows", old);
    else logLine(ok ? "kombi: arrow of an earlier session (pid %s) cleared" : "kombi: arrow of an earlier session (pid %s) not cleared",
            old);
    if (ok)
      rg_file_unlink(marker);
  }
  if (kombi::gSeries()) {
    char msg[250];
    snprintf(msg,sizeof msg,"G30CC1 profile=%d lane=%u man=%u feed=%u worker=%u hold=%u away=%u graph=%u within=%u D1=%u D2=%u trace=%u b3=%u fallback=%u debug=%u",rg_g30_profile_valid(),rg_g30_value(CC_LANE),rg_g30_value(CC_MAN),rg_g30_value(CC_FEED),rg_g30_value(CC_WORKER),rg_g30_value(CC_HOLD),rg_g30_value(CC_AWAY),rg_g30_value(CC_GRAPH),kombi::lanesWithin(),rg_g30_value(CC_D1),rg_g30_value(CC_D2),rg_g30_value(CC_TRACE),rg_g30_value(CC_B3),rg_g30_value(CC_FALLBACK),rg_g30_value(CC_DEBUG));
    stampLog(msg);
  }
  bool watching = false, prevHave = false, yielded = false, lastNavOnMost = false, everActive = false, inGap = false, waiting = false;
  u32 lastActive = 0, waitSince = 0, waitIdx = 0;
  u32 traceIdx = ~0u, traceEpoch = ~0u, traceCount = 0;
  int traceAction = -1;
  u32 lateIdx = ~0u;
  static Slog slog;
  slog.init();
  static Alert alertWatch;  // v5.7
  alertWatch.init();
  for (;;) {
    usleep(kombi::gSeries() ? rg_g30_value(CC_WORKER)*1000 : 500000);  // G series: configured worker interval; other cars 500 ms
    rg_view v;
    u32 now = nowMs();
    bool on = exists(enabled), got = on && rg_view_get(&v), active = got && v.active;
    if (active) {
      lastActive = now;
      everActive = true;
    }
    // 1.4.6 (ghackt issue #5, G30 rghook.log: route state 1, 0, 3, 0, 3, 0, 3, 1, ... all through a route): Loading / Locating
    // within a route is the route going on, so it restarts the gap's 8 s too. Until 1.4.6 only Route Set did, the time in Loading
    // counted, and a route that kept going 0 / 3 / 0 was "ended" every few seconds: the arrow went off until the next maneuver.
    if (got && everActive && v.hold)
      lastActive = now;
    // a gap: not guiding now, but it was less than kGapMs ago and the route did not end (Arrived) or wait (Loading / Locating)
    bool gap = !active && got && everActive && !v.hold && v.rs != 2 && now - lastActive < kGapMs;
    bool have = active || gap;
    // within a route (a gap, or Loading / Locating after guidance): the arrow is kept and still updated from what the
    // iPhone sends (distance, the next maneuver), as while guiding (1.4.6); before, nothing was sent until Route Set came back
    bool within = gap || (got && everActive && v.hold && v.rs != 2);
    slog.poll(now);
    alertWatch.poll(now, cfg ? cfg : kCfg);  // v5.7: the factory warnings
    const int cdsNav = cdsGuidance(now);
    // v5.7: two routes at once (car 2026-12-21: the factory route resumed by itself at 08:47 under a TMAP drive). With the HMI's
    // guidanceStatus known, it alone says whether the factory guides
    alignas(8) static int cdsPrev = -1;
    alignas(8) static bool bmwWins = false;
    {
      // v3.2 (the owner, 2026-12-22 20:13: "순정내비 우선을 끄면 카플레이 화면이 나오도록"): no longer "the one started last". Factory
      // first (menu): a factory route always owns the HUD. Off: a CarPlay route does, whichever started first; a factory route only
      // from its start with no CarPlay route until one comes (else no directions at all would show)
      const bool first = bmwFirst(now, cfg ? cfg : kCfg), was = bmwWins;
      if (cdsNav == 0) bmwWins = false;
      else if (cdsNav == 1) bmwWins = first || (!have && (cdsPrev != 1 || bmwWins));
      if (cdsNav == 1 && (cdsPrev != 1 || was != bmwWins))
        stampLog(!bmwWins ? "kombi: a factory route and a CarPlay route: CarPlay owns the HUD (factory navigation first is off)"
                 : first ? "kombi: factory navigation first (menu): the factory route owns the HUD"
                         : "kombi: a factory route and no CarPlay route: the factory's owns the HUD");
      if (cdsNav >= 0) cdsPrev = cdsNav;
    }
    if (cdsNav >= 0 && !bmwWins && slog.w.active) {  // v5.6: sloginfo's start is stale, or a newer CarPlay route
      slog.w.release();
      stampLog("kombi: BMW-route yield released by the HMI's guidance status");
    }
    const bool mostRoute = cdsNav >= 0 ? bmwWins : rg_bmw_route_active();
    pipWrite(now, cfg ? cfg : kCfg, got, have, &v, slog.w.active || mostRoute, cdsNav == 1 && !mostRoute);  // v5.0: our PiP's state file
    bool started = have && !prevHave;
    prevHave = have;
    if (slog.w.active && started && !g_out.frNeedsClear && !g_out.frWaiting) {
      slog.w.release();
      stampLog("kombi: BMW-route yield released: a new CarPlay route");
    }
    // v3.2: sloginfo's "RouteGuidanceStarted" never came on the 2026-12-18 drive though the BMW navigation guided throughout, so
    // the progress frames it puts on MOST count as well. A CarPlay route the driver has just started still takes over.
    // v4.1: the one question the whole design turns on and that has never been asked of the car. We and the BMW navigation are
    // both clients of the same guidance service. If the KOMBI composites the two, the road name can sit beside its lanes and its
    // speed limit and nothing is lost. If it is last-writer-wins, we can take the whole display or none of it. The stand-aside
    // has hidden the answer since v3.2, so this switch lifts it for as long as the test runs.
    const bool navOnMost = mostRoute && !started && !g_out.frNeedsClear && !g_out.frWaiting && !g_overlayTest;
    if (navOnMost != lastNavOnMost) {
      lastNavOnMost = navOnMost;
      stampLog(navOnMost ? "kombi: BMW navigation seen guiding on MOST (52/00 467)" : "kombi: BMW navigation's MOST route gone");
    }
    if (slog.w.active || navOnMost) {  // the BMW navigation guides: its graph replaces ours, no cancel
      if (!yielded) {
        stampLog("kombi: BMW navigation route: CarPlay arrows step aside");
        g_out.reset();
        if (g_out.frNeedsClear || g_out.frWaiting) {
          g_out.frNeedsClear = g_out.frWaiting = false;
          g_out.frSpent = true;
          stampLog("FR-01: recovery abandoned for BMW route; no cancel sent");
        }
        g_out.c.closeFd();
        rg_file_unlink(marker);
        yielded = true;
      }
      continue;
    }
    if (yielded) {
      stampLog("kombi: BMW route ended: CarPlay arrows back");
      yielded = false;
    }
    {  // v5.0: our PiP draws the HUD (its alive file is fresh): nothing of ours goes to the KOMBI meanwhile
      alignas(8) static bool pipYielded;
      if (pipAlive(now)) {
        if (!pipYielded) {
          if (g_out.shown)
            g_pipGen++;
          stampLog("kombi: the PiP draws the HUD: CarPlay arrows step aside");
          g_out.reset();
          g_out.c.closeFd();
          rg_file_unlink(marker);
          pipYielded = true;
        }
        continue;
      }
      if (pipYielded) {
        stampLog("kombi: the PiP stopped: CarPlay arrows back");
        pipYielded = false;
      }
    }
    {  // v5.7 (NEXTHUD G30-2.0 / 2.5 / FULL-slim8, see Alert): the factory warning owns the guidance area while it shows; nothing of
       // ours goes (it made the HUD blink, or was taken and not drawn); 3 s after it ends the whole graph again (a route start)
      alignas(8) static bool held;
      alignas(8) static u32 redrawFor;
      if (g_alert.live && g_alert.on) {
        if (!held) {
          stampLog("kombi: the car's warning shows: CarPlay arrows wait");
          held = true;
        }
        continue;
      }
      if (held && g_alert.ends && now - g_alert.endAt < kAlertRedrawMs)
        continue;
      if (held) {
        held = false;
        if (redrawFor != g_alert.ends) {
          redrawFor = g_alert.ends;
          g_out.reset();  // the next send is a whole graph
          stampLog("kombi: the car's warning ended 3 s ago: CarPlay arrows as a route start");
        }
      }
    }
    if (g_out.frNeedsClear) {
      // Do not send a new graph before full cleanup of our partial graph.
      // Ownership was polled above; if observation is unavailable, fail closed.
      g_out.frNeedsClear = false;
      const bool alreadyTried = g_out.frSpent;
      g_out.frSpent = true;
      // A partial initial graph may already be visible: preserve our existing
      // watcher ownership marker until cancel is acknowledged.
      if (rg_file_write(marker, mine) != 0) {
        stampLog("FR-01: marker write failed; output stopped");
        g_out.c.closeFd();
        return 0;
      }
      if (!watching) { rg_watch_once(); watching = true; }
      if (slog.fd < 0) {
        stampLog("FR-01: BMW-route watch unavailable; no recovery packets sent");
        g_out.c.closeFd();
        return 0;
      }
      const bool ok = g_out.c.frCancelFull(g_out.g);
      g_out.reset();
      g_out.clearFailed = !ok;
      if (!ok) {
        stampLog("FR-01: full cancel FAILED; output stopped; marker retained");
        return 0;
      }
      rg_file_unlink(marker);
      if (alreadyTried) {
        stampLog("FR-01: retry budget exhausted; cleared; output stopped");
        return 0;
      }
      // Require a new valid distance update AFTER cleanup and a 5 s cooldown.
      rg_view fresh;
      g_out.frLastSeq = rg_view_get(&fresh) ? fresh.fr_update_seq : (got ? v.fr_update_seq : 0);
      g_out.frRetryAt = nowMs() + 5000;
      g_out.frWaiting = true;
      stampLog("FR-01: full cancel OK; waiting for fresh guidance and cooldown");
      continue;
    }
    if (g_out.frWaiting) {
      if (slog.fd < 0 || !active || v.rs != 1 || !v.known || (v.transition_pending && !v.transition_ready) ||
          !v.fr_update_seq || v.fr_update_seq == g_out.frLastSeq || !v.fr_update_ms ||
          now - v.fr_update_ms > 3000 || (!v.dist && !v.dist_s[0]) ||
          (int)(now - g_out.frRetryAt) < 0) continue;
      g_out.frWaiting = false;
      g_out.frRetrying = true;
      stampLog("FR-01: fresh guidance; one whole-graph recovery attempt");
    }
    if (kombi::gSeries() && rg_g30_value(CC_B3)) {
      // v1.9.03: preserve the bounded hold and late-send policy; do not clear on timeout.
      // Arrival, disabled HUD, reroute, BMW yield and ordinary ticks bypass this gate.
      int transition = got ? rg_transition_decide(&v, g_out.shown, g_out.lastIndex, g_out.lastEpoch) : RG_TRANS_PASS;
      if (rg_debug_log() && got && v.transition_pending && traceCount < rg_g30_value(CC_TRACE) &&
          (traceIdx != v.index || traceEpoch != v.lane_epoch || traceAction != transition)) {
        char message[200];
        snprintf(message, sizeof message, "B3-B3 TRACE mono_ms=%u idx=%u old_idx=%u age=%u ready=%u action=%d lanes=%u dist=%u shown=%u epoch=%u", now, v.index, g_out.lastIndex, v.transition_age, v.transition_ready, transition, v.nl, v.dist, (unsigned)g_out.shown, v.lane_epoch);
        stampLog(message);
        traceIdx = v.index; traceEpoch = v.lane_epoch; traceAction = transition; ++traceCount;
      }
      if (transition == RG_TRANS_LATE && lateIdx != v.index) {
        lateIdx = v.index;
        char m[120];
        snprintf(m, sizeof m, "B3-B3: v1.9.03 no proof for maneuver %u within %u ms: sent as it came (not cleared)", v.index, rg_g30_value(CC_HOLD));
        stampLog(m);
        g_out.lpResetProof();
      }
      if (transition == RG_TRANS_WAIT) { g_out.lpResetProof(); continue; }
      // A named new maneuver without its own data must not keep the previous lane row while waiting.
      if (got && g_out.shown && g_out.lastLanes.n && (!v.known || (within && !v.dist && !v.dist_s[0])) &&
          (v.index != g_out.lastIndex || v.lane_epoch != g_out.lastEpoch)) {
        g_out.clear();
        if (g_out.clearFailed) {
          stampLog("B3-B3: old maneuver cancel FAILED; stopping G-series output");
          return 0;
        }
        rg_file_unlink(marker);
        stampLog("LaneFix: cleared old maneuver while waiting for new data");
      }
    }
    if (!active) g_out.lpResetProof();
    if (!have && !within && got && v.hold && g_out.shown)
      continue;  // Loading / Locating between routes: keep the last arrow
    if (within) {
      if (!inGap && g_out.shown && rg_debug_log())
        logLine("kombi: guidance gap (route state %s%d): the arrow stays", "", (int)v.rs);
      inGap = true;
      if (!v.known || !g_out.shown || (!v.dist && !v.dist_s[0]))
        continue;  // nothing to update (or no distance: never a "0 m" from a no-route message): the KOMBI keeps what it shows
    } else {
      if (inGap && !active && g_out.shown)
        stampLog("kombi: guidance gap longer than 8 s: route ended");
      inGap = false;
    }
    if (active && !v.known) {  // the maneuver named before its data: wait a little rather than draw a straight arrow for it
      if (!waiting || waitIdx != v.index) {
        waiting = true;
        waitIdx = v.index;
        waitSince = now;
      }
      if (now - waitSince < (g_out.shown ? kUnknownHoldMs : kUnknownMs)) {
        g_out.lpResetProof();
        continue;
      }
    } else
      waiting = false;
    have = active || within;
    static kombi::Man m;
    if (have) {
      kombi::manOf(v, m);
      kombi::textApply(m, v.eta, now);  // v2.6: the street, or the time's turn, or a new song's title
    } else if (on && !kombi::idleOff() && kombi::gSeries() && rg_linked() && !kombi::idleStill(now)) {
      // v2.7 안심주행: no destination set. A live CarPlay session and the Ethernet KOMBI are both needed; the BMW navigation
      // guiding its own route already left this loop above, so nothing of ours can land on top of its graph.
      kombi::idleMan(m, now);
      have = true;
    } else
      memset(&m, 0, sizeof m);
    // v3.9: every step of a probe goes in the log, labelled, so the answer can be read out of the log afterwards as well as off
    // the glass. The driver does not open an SSH session for any of this: switch the row on in Setup, drive, copy the logs to USB.
    if (kombi::idleProbe()) {
      static int lastProbe = -1;
      int k = (int)((now / kombi::kProbeMs) % kombi::kProbeN);
      if (k != lastProbe) {
        lastProbe = k;
        char pb[96];
        snprintf(pb, sizeof pb, "kombi: PROBE %d of %u: dir=%u unit=%u", k + 1, (unsigned)kombi::kProbeN,
                 (unsigned)kombi::kProbes[k].dir, (unsigned)kombi::kProbes[k].unit);
        stampLog(pb);
      }
    }
    if (g_pipWanted) {              // v4.2: asks once, logs the answer, ends its own subscription
      g_pip.start(now);
      g_pip.poll(now);
    }
    if (g_screenWanted)             // v4.4: asks once whether this process can reach Screen; draws nothing
      g_screen.run();
    if (g_sdWanted) {
      g_sdTap.open();
      g_sdTap.poll();                 // v3.5: whatever service discovery announced since the last tick, as hex in the log
    } else if (g_sdTap.fd >= 0)
      g_sdTap.closeFd();
    g_out.idleFrame = have && !(active || within);   // v3.5: true only for 안심주행's own frame
    bool was = g_out.shown;
    g_out.tick(have, m, now);
    if (!have && was)
      rg_kombi_invalidate_lanes();  // G series: the route ended (after the gap's grace); nothing on other cars
    if (g_out.shown && !was) {
      rg_file_write(marker, mine);
      if (!watching) {
        rg_watch_once();
        watching = true;
      }
    }
    if (!g_out.shown && was && !g_out.clearFailed)
      rg_file_unlink(marker);
    if (g_out.failed) {
      stampLog("kombi: output off for this session");
      return 0;
    }
  }
  return 0;
}

}  // namespace

extern "C" void rgk_kick(void) {
  if (__atomic_exchange_n(&g_started, 1, __ATOMIC_ACQ_REL))
    return;
#ifdef KOMBI_HOST
  pthread_t t;
  if (pthread_create(&t, 0, worker, 0) != 0)
    stampLog("kombi: worker thread failed");
#else
  int t;
  if (pthread_create(&t, 0, worker, 0) != 0)
    stampLog("kombi: worker thread failed");
#endif
}
