// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// libcpprobe.so — the cluster from a shell on hu-omap, as LD_PRELOAD of /bin/cat (the constructor does the work and exits; the host
// command never runs). A freestanding LD_PRELOAD like reboot.c (no crt for a standalone binary in this toolchain).
//
//   LD_PRELOAD=libcpprobe.so /bin/cat                 the installer's detection: prints one line
//       "kombi=1"           the KOMBI's route-guidance port answers (160.48.199.96:30502): G-series / J29, CarPlay directions go there
//       "kombi=0 <reason>"  no Ethernet KOMBI: the MOST HUDTerminal path (F-series)
//     only a TCP connect, closed at once: nothing is sent to the KOMBI.
//   CPM_CLEAR=<pid> [CPM_KOMBI_MARKER=<file>] LD_PRELOAD=libcpprobe.so /bin/cat
//       librghook's watcher (rg_watch_once, rghook.c), after the mm-ipod <pid> has ended. For each marker that still names that pid an
//       arrow it showed may still be up, and goes: the KOMBI's (RG_KOMBI_MARKER): the factory cancel (kombi.h Client::cancel); the
//       MOST HUDTerminal's (RG_MOST_MARKER, librghook-most / -both): the factory's end-of-route state (hud.h drawClear, through our own
//       MOST client). Then the marker goes. Logged to /var/iap/rghook.log. A newer session's marker is left alone.
//   CPM_SYNC=1 LD_PRELOAD=libcpprobe.so /bin/cat
//       1.5.3 (ghackt/Carplay-advanced-installer issue #45: "Note: sync is not installed; no explicit filesystem flush will be
//       requested", and the phone app reset the ECU right after the install): libc's sync(), as libcpreboot.so does before its
//       reboot, then "synced". The installer's flush on a unit without the sync command. Nothing else runs (no probe, no network).
//   CPM_KOMBI_ADDR=a.b.c.d:port   another KOMBI address (tests)
#ifdef KOMBI_HOST
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#else
extern "C" {
char *getenv(const char *);
int open(const char *, int, ...);
long read(int, void *, unsigned long);
long write(int, const void *, unsigned long);
int unlink(const char *);
void _exit(int);
int snprintf(char *, unsigned long, const char *, ...);
void sync(void);
}
#endif
#include "kombi.h"
#include "rgview.h"
#ifndef KOMBI_HOST
#include "hud.h"  // the MOST client and drawClear (head unit only: the Mac tests cover the KOMBI part)
#include "pipon.h"  // v5.0: CPA_PIP_RUN=1, our PiP's loop (a process of its own, started by boot.sh)
#include "voice.h"  // v2.3: CPA_VOICE_IN / _OUT, the copy of Connectivity that speaks without a destination
#endif

// clang's EABI helpers for aligned block copies; QNX's libc.so.3 does not export them
extern "C" {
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
// v5.0: integer division for the PiP's picture code (NEXTHUD: the unit's libc has no __aeabi_uidiv), shift and subtract
__attribute__((visibility("hidden"))) unsigned long long __aeabi_uidivmod(unsigned n, unsigned d) {
  unsigned q = 0, r = 0;
  if (d)
    for (int i = 31; i >= 0; i--) {
      r = r << 1 | (n >> i & 1);
      if (r >= d) { r -= d; q |= 1u << i; }
    }
  return (unsigned long long)r << 32 | q;  // r0 = quotient, r1 = remainder (AAPCS 64-bit return)
}
__attribute__((visibility("hidden"))) unsigned __aeabi_uidiv(unsigned n, unsigned d) {
  return (unsigned)__aeabi_uidivmod(n, d);
}
__attribute__((visibility("hidden"))) unsigned long long __aeabi_idivmod(int n, int d) {
  bool neg = (n < 0) != (d < 0), nn = n < 0;
  unsigned long long u = __aeabi_uidivmod(nn ? 0u - (unsigned)n : (unsigned)n, d < 0 ? 0u - (unsigned)d : (unsigned)d);
  unsigned q = (unsigned)u, r = (unsigned)(u >> 32);
  if (neg) q = 0u - q;
  if (nn) r = 0u - r;
  return (unsigned long long)r << 32 | q;
}
__attribute__((visibility("hidden"))) int __aeabi_idiv(int n, int d) {
  return (int)(unsigned)__aeabi_idivmod(n, d);
}
}

namespace {

void out(int fd, const char *s) {
  unsigned long n = 0;
  while (s[n])
    n++;
  write(fd, s, n);
}

void target(kombi::Client &c) {
  c.init();
  const char *a = getenv("CPM_KOMBI_ADDR");
  unsigned char ip[4];
  unsigned short port;
  if (a && kombi::parseAddr(a, ip, port))
    c.init(ip, port, 3000);
}

void logLine(const char *m) {
  int lf = open("/var/iap/rghook.log", 0x109 /* O_WRONLY | O_CREAT | O_APPEND */, 0644);
  if (lf < 0)
    return;
  out(lf, m);
  out(lf, "\n");
  close(lf);
}

// the marker exists and names pid (its first line)
bool names(const char *marker, const char *pid) {
  char b[16] = { 0 };
  int fd = open(marker, 0);
  if (fd < 0)
    return false;  // cleared by the session itself, or by the next one
  long n = read(fd, b, sizeof b - 1);
  close(fd);
  if (n <= 0)
    return false;
  for (int i = 0; b[i]; i++)
    if (b[i] == '\n')
      b[i] = 0;
  unsigned k = 0;
  while (pid[k] && b[k] == pid[k])
    k++;
  return !pid[k] && !b[k];
}

// v4.3: our PiP shows (it writes its time into its file several times a second: the file changes): a cancel would take the HUD from it
bool pipLives() {
  const char *f = "/dev/shmem/cpa-pip.alive";
#ifdef KOMBI_HOST
  if (getenv("CPM_PIP_ALIVE")) f = getenv("CPM_PIP_ALIVE");  // tests
#endif
  char a[2][16] = {{0}, {0}};
  for (int i = 0; i < 2; i++) {
    int fd = open(f, 0);
    if (fd < 0)
      return false;
    long n = read(fd, a[i], 15);
    close(fd);
    if (n <= 0)
      return false;
    if (!i)
      usleep(1500000);
  }
  for (int i = 0; i < 15; i++)
    if (a[0][i] != a[1][i])
      return true;
  return false;
}

void clearKombi(const char *pid) {
  const char *marker = getenv("CPM_KOMBI_MARKER");
  if (!marker || !*marker)
    marker = RG_KOMBI_MARKER;
  if (!names(marker, pid))
    return;
  if (pipLives()) {  // the marker stays: the PiP sees it, takes it away and starts its route again (pipon.h)
    logLine("kombi: mm-ipod ended with an arrow shown: left to the PiP");
    return;
  }
  if (!names(marker, pid))  // taken meanwhile
    return;
  static kombi::Client c;
  static kombi::Graph g;
  target(c);
  g.init();
  bool ok = c.cancel(g);
  if (ok)
    unlink(marker);
  char m[160];
  snprintf(m, sizeof m, "kombi: mm-ipod %s ended with an arrow shown: %s", pid, ok ? "cleared" : "clear FAILED");
  logLine(m);
}

void clearMost(const char *pid) {
#ifndef KOMBI_HOST
  if (!names(RG_MOST_MARKER, pid))
    return;
  hud::g_log = logLine;
  hud::readCar();   // 1.5.3: the menu's car type first, so readInst makes the copies the sender made (MINI + HUD, 6WB + HUD)
  hud::readInst();  // the terminals and handles the sender drew with
  hud::readTx();    // and its transmission type (hud_tx, or the kept hud_tx_found; 1.5.2, issue #41)
  hud::loadKept();
  char m[160];
  bool ok = false;
  if (hud::dsiOpen()) {
    for (int i = 0; i < 80 && !(hud::g_registered && hud::g_host); i++)
      usleep(100000);  // 8 s for the client and the registry
    if (hud::g_registered && hud::g_host) {
      hud::drawClear();
      usleep(1000000);  // the cluster's answers
      ok = true;
      unlink(RG_MOST_MARKER);
    }
  }
  snprintf(m, sizeof m, "most: mm-ipod %s ended with an arrow shown: %s", pid, ok ? "cleared" : "clear FAILED (no MOST client)");
  logLine(m);
#else
  (void)pid;
#endif
}

#ifndef KOMBI_HOST
// v2.3: reads the car's own Connectivity, looks the branch up (voice.h) and writes the changed copy; the factory file is opened for
// reading only. <out>.tmp first, read back byte for byte, then renamed. libc by dlsym, so the library's import list stays as it was.
void voiceCopy(const char *in, const char *to, const char *pid) {
  char m[256], tmp[200];
  void *lc = dlopen("libc.so.3", 2);
  void *(*mal)(unsigned long) = (void *(*)(unsigned long))dlsym(lc, "malloc");
  long (*seek)(int, long, int) = (long (*)(int, long, int))dlsym(lc, "lseek");
  int (*ren)(const char *, const char *) = (int (*)(const char *, const char *))dlsym(lc, "rename");
  int (*mod)(const char *, unsigned) = (int (*)(const char *, unsigned))dlsym(lc, "chmod");
  int (*fsy)(int) = (int (*)(int))dlsym(lc, "fsync");
  if (!mal || !seek || !ren || !mod) {
    out(1, "voice=no libc functions missing\n");
    return;
  }
  int fd = open(in, 0);
  long n = fd >= 0 ? seek(fd, 0, 2) : -1;
  if (n <= 0x1000 || n > (long)voice::kMax || seek(fd, 0, 0) != 0) {
    if (fd >= 0)
      close(fd);
    out(1, "voice=no the factory file cannot be read\n");
    return;
  }
  unsigned char *b = (unsigned char *)mal((unsigned long)n);
  long have = 0, r = 1;
  while (b && have < n && (r = read(fd, b + have, (unsigned long)(n - have > 65536 ? 65536 : n - have))) > 0)
    have += r;
  close(fd);
  if (!b || have != n) {
    out(1, "voice=no the factory file was not read whole\n");
    return;
  }
  const char *why = "";
  bool done = false;
  const unsigned at = voice::find(b, (unsigned)n, &why, &done);
  if (pid) {  // v2.4: only look: in = our copy, pid = the running Connectivity
    unsigned w = 0;
    const unsigned va = at ? voice::vaddr(b, (unsigned)n, at) : 0;
    snprintf(tmp, sizeof tmp, "/proc/%s/as", pid);
    const int f = va ? open(tmp, 0) : -1;
    const bool ok = f >= 0 && seek(f, (long)va, 0) != -1 && read(f, &w, 4) == 4;
    if (f >= 0)
      close(f);
    snprintf(m, sizeof m, "in memory at 0x%x: %s (%08x)\n", va, !ok ? "not readable" : w == voice::kNop ? "changed" : "NOT changed", w);
    out(1, m);
    return;
  }
  if (!at || done) {
    snprintf(m, sizeof m, "voice=no %s\n", at ? "the file has the change already" : why);
    out(1, m);
    return;
  }
  b[at] = 0, b[at + 1] = 0, b[at + 2] = 0xa0, b[at + 3] = 0xe1;  // voice::kNop
  if (snprintf(tmp, sizeof tmp, "%s.tmp", to) >= (int)sizeof tmp)
    return;
  int o = open(tmp, 0x301 /* QNX: O_WRONLY | O_CREAT | O_TRUNC */, 0755);
  long w = 0;
  while (o >= 0 && w < n && (r = write(o, b + w, (unsigned long)(n - w > 65536 ? 65536 : n - w))) > 0)
    w += r;
  if (o >= 0) {
    if (fsy)
      fsy(o);
    close(o);
  }
  bool same = o >= 0 && w == n;
  if (same) {
    static unsigned char t[16384];
    long k = 0;
    int f = open(tmp, 0);
    while (f >= 0 && same && (r = read(f, t, sizeof t)) > 0) {
      for (long i = 0; i < r && same; i++)
        same = k + i < n && t[i] == b[k + i];
      k += r;
    }
    if (f >= 0)
      close(f);
    same = same && f >= 0 && k == n;
  }
  if (!same || mod(tmp, 0755) != 0 || ren(tmp, to) != 0) {
    unlink(tmp);
    out(1, "voice=no the copy could not be written\n");
    return;
  }
  snprintf(m, sizeof m, "voice=ok place 0x%x, %ld bytes\n", at, n);
  out(1, m);
}
#endif

__attribute__((constructor)) void cpProbe() {
#ifndef KOMBI_HOST
  const char *vi = getenv("CPA_VOICE_IN"), *vo = getenv("CPA_VOICE_OUT"), *vp = getenv("CPA_VOICE_PID");
  if (vi && *vi && ((vo && *vo) || (vp && *vp >= '0' && *vp <= '9'))) {
    voiceCopy(vi, vo, vp && *vp ? vp : nullptr);
    _exit(0);
  }
  const char *pr = getenv("CPA_PIP_RUN");
  if (pr && pr[0] == '1' && !pr[1]) {  // v5.0: our PiP's loop (pipon.h); returns only if the unit's clock cannot be read
    pipon::run();
    _exit(0);
  }
#endif
  const char *sy = getenv("CPM_SYNC");
  if (sy && sy[0] == '1' && !sy[1]) {  // 1.5.3: the installer's flush (no sync command on hu-omap)
    sync();
    out(1, "synced\n");
    _exit(0);
  }
  const char *pid = getenv("CPM_CLEAR");
  if (pid && *pid) {
    clearKombi(pid);
    clearMost(pid);
    _exit(0);
  }
  static kombi::Client c;
  target(c);
  out(1, c.probe(1500) ? "kombi=1\n" : "kombi=0 ");
  if (c.detail[0]) {
    out(1, c.detail);
    out(1, "\n");
  }
  _exit(0);
}

}  // namespace
