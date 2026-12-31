// CPA_own v3.2 — the factory navigation's own warnings (speed camera, section check, "과속주의") read by the PiP process itself, for when no
// CarPlay runs (the owner, 2026-12-25 21:03: "카플레이 연결 안되어도 연결된거처럼 우리가 만든 화면이 나타나게"). The same reader as in
// rgkombi.cpp (Alert), which lives in CarPlay's process and so is not there without the iPhone. Taken over from NEXTHUD 1.0:
//   Required Notice: Copyright (c) 2026 nanaisu - NBT-AAD (PolyForm Noncommercial 1.0.0); see the notes in rgkombi.cpp.
// Read only: a tcpdump of the frames that go to the cluster anyway.
#pragma once
extern "C" {
int spawn(const char *, int, const int *, const void *, char *const *, char *const *);
int pipe(int *);
int fcntl(int, int, ...);
int getpid(void);
int close(int);
}
namespace pipal {
using pipon::u8;
using pipon::u32;
enum { kFGetfl_ = 3, kFSetfl_ = 4, kNonblock_ = 0x80 };   // QNX
inline void stampLog(const char *s) { pipon::logLine(s); }
inline void logLine(const char *f, const char *a, int v) { alignas(8) char m[160]; snprintf(m, sizeof m, f, a, v); pipon::logLine(m); }
inline const char *env(const char *) { return 0; }
inline bool exists(const char *p) { alignas(8) char t[4]; return pipon::readFile(p, t, sizeof t) >= 0; }
inline long rg_fd_read(int fd, void *b, unsigned long n) { return read(fd, b, n); }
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
  void stop() {                         // CarPlay is here: the KOMBI worker watches again (the pipe closed ends the tcpdump)
    if (fd >= 0) { close(fd); stampLog("pip: car warning watch handed back to CarPlay's side"); }
    init();
  }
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
    alignas(8) static int starts;      // each start is a process: a dozen in one drive is enough
    if (starts >= 12) { nextTry = now + 600000; return; }
    starts++;
    alignas(8) static char p[170];
    snprintf(p, sizeof p, "%s/kombi_alert_watch_off", cfg);
    const char *f = env("RGHOOK_ALERT");
    if (exists(p)) {
      if (!noted)
        stampLog("pip: car warning watch off (kombi_alert_watch_off)");
      noted = true;
      nextTry = now + 600000;
      return;
    }
    if (f) {  // tests: tcpdump -x lines from a file or a FIFO (not waited on)
      fd = open(f, 0);
      if (fd >= 0)
        fcntl(fd, kFSetfl_, fcntl(fd, kFGetfl_, 0) | kNonblock_);
      file = true;
      nextTry = now + 600000;
      return;
    }
#ifdef PIP_HOST
    nextTry = now + 600000;
#else
    int pp[2];
    if (pipe(pp) != 0) {
      nextTry = now + 60000;
      return;
    }
    fcntl(pp[0], kFSetfl_, fcntl(pp[0], kFGetfl_, 0) | kNonblock_);
    alignas(8) int map[3] = { -1, pp[1], -1 };
    alignas(8) static unsigned long long inherit[64];
    alignas(8) static char sc[900];
    snprintf(sc, sizeof sc,
             "E=/dev/shmem/cpa-pip-alert.err; M=%d; T=; for d in /usr/sbin /usr/bin /bin /sbin; do [ -x $d/tcpdump ] && T=$d/tcpdump; done; "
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
        stampLog("pip: car warning watch not started");
      noted = true;
      nextTry = now + 60000;
      return;
    }
    fd = pp[0];
    logLine("pip: car warning watch: tcpdump, read only (pid %s%d)", "", pid);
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
      snprintf(lb, sizeof lb, "pip: car warning countdown \"%s\" (unit %u, bar %d, %d of %d m)", g_alert.dist, unit, g_alert.bar, metres, g_alert.mMax);
      stampLog(lb);
    }
  }
  void seen(u32 now) {
    if (!seenAny) {
      seenAny = true;
      stampLog("pip: car warning watch works");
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
            snprintf(lb, sizeof lb, g_alert.on ? "pip: car warning now: \"%.100s\"" : "pip: car warning on: \"%.100s\"", t);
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
            snprintf(lb, sizeof lb, "pip: car warning ended after %u ms (its countdown: \"%s\", bar %d; %u rewrites under it)", now - g_alert.tOn,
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
      stampLog("pip: car warning without news for 300 s: taken as ended");
    }
    for (int rounds = 0; rounds < 32; rounds++) {
      alignas(8) static char t[512];
      long r = rg_fd_read(fd, t, sizeof t);
      if (r == 0 && !file) {
        close(fd);
        fd = -1;
        g_alert.live = g_alert.on = false;
        nextTry = now + 60000;
        stampLog("pip: car warning watch ended (no tcpdump?): again in 60 s");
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
}  // namespace pipal
