// libCarPlayMenu.so — native backend of the "CarPlay Advanced Settings" menu plugin (iDrive 5/6, HMI 006_017_006 and ID5_1703-490 Build 139).
// A native HMI plugin app, like libActiveSeating.so / libSecurityMenu.so.
//   pluginAppInfo = { u16 1, u16 0, name, vendor, u32 rhmiVersion 1, create, destroy }
//   create(IDispatcher&, const char* name, const Bundle& params, const Bundle& config) -> IPluginApp*
//   builds a bmw::PluginApp with the framework's constructor and gives it a copy of the vtable with onInit replaced,
//   to register the menu handlers (CarPlayMenu.xml). The entry button and the submenu come from the DescFile.
//   ABI mapped by the NBT-AAD project (github.com/Sq00ky/Supra-iDrive6-Android-Auto).
//
// Menu (CarPlayMenu.xml; raAction / raBoolModel; texts in texts.py):
//   CarPlay Advanced Settings
//     5 / 12   Full-screen CarPlay          MINI layout with a 1180 px CarPlay slot (pbwpatch.h), ln -sP, and the reads of the
//                                           CARPLAY_FULLSCREEN flag in CCarPlayActivity forced on (kFsCode): no coding needed
//                                           (BMW: the HMI's common layout, the whole screen; brandMini)
//     8 / 19   CarPlay directions in HUD    CarPlay maneuver (librghook) drawn on the cluster's HUDTerminal over MOST (hud.h)
//                                           (on an Ethernet KOMBI, G-series / J29: sent by librghook-kombi.so itself, src/rgkombi.cpp)
//     (144       Restart CarPlay            1.4.3 .. v1.5.01; taken out in v1.5.03: it ended CarPlay without a new session)
//     196 / 197  Restart head unit          v1.5.02: usb.sh reboot (by mm-ipod)
//     151 / 152, 155 / 156 Copy logs to USB, Install update from USB (v1.4; usb.sh)
//     Setup (v1.5: state 159; "Car and HUD type" and "Debug logs" moved in from the main menu)
//       120 > Car and HUD type (1.4.2)      124-128 / 129-133: Automatic / BMW 6WA cluster / BMW 6WB cluster / BMW 6WB cluster + HUD /
//                                           MINI = hud_car auto / 6wa / 6wb / 6wb_hud / mini (1.4.0; hud.h readCar: the layout, the
//                                           picture box and the windscreen-HUD copies chosen instead of detected);
//                                           163 / 164: MINI + HUD = mini_hud (ghackt 1.5.3, issue #45: the picture on both terminals)
//       80 > Debug logs (v1.3; "HUD effects" until v1.2): 147 / 148 CarPlay debug log, 108 / 109 HUD debug log. Fill (84 / 85),
//                                           Blink (88 / 89) and Effect colour (96-98 / 99-101) stay defined, without a row (v1.1)
//       (167 / 168 Show the next turn, hud_next, and 171 / 172 Shorten long street names, hud_street_fit: v1.5 .. v1.8.02, taken
//        out in v1.8.03 with what they did; the ids and file names stay unused)
//       v1.8.03 (the owner, 2026-12-09), on by default (the file present = off), hud.h reads them every 5 s (optRead):
//       230 / 231 HUD: arrival time instead of time left  hud_eta (v1.9.18; v1.8.03-v1.9.17: Time left before street name,
//                                                         hud_time_off, the street line's "0:14 · street", taken out)
//       234 / 235 Street name and drive time (off navi)  hud_offnavi_off: the position screen without a route
//       238 / 239 Compass (off navi)                     hud_compass_off: its compass and tape (v1.8.04: on its own too)
//       242 / 243 Song title on change                   hud_song_off: "♬ title - artist" for 5 s when the song changes
//       v1.9.05 had two more rows (250-257, texts 64 / 65: Quick redraw on a new turn, Scroll long street names); v1.9.06 takes
//       both out (the quick redraw is always on, the switch file hud_fast_off still stops it; the scroll is gone). Not used again.
//       (175 / 176 Lanes in cluster lane row, hud_lane_row: v1.5 test builds only, taken out with the lane row itself)
//                                           (ghackt 1.5.4's "Large lane arrows" is left out: our own lanes on a 6WB)
//     iDrive control
//       6 / 17   Enable knob tilts          carplay_tilt patch (src/tilt_006.json) in the HMI's memory
//       Touchpad
//         7 / 18   Enable touchpad          CarPlay's own touchpad (Connectivity's carplay.ini) + the hook on CCarPlayActivity::
//                                           handleTouchInput that the three below need; one finger goes to CarPlay's touchpad
//         46 / 47  Tap touchpad as click    a short one-finger tap = knob press (CarPlay's touchpad has no select)
//         Touchpad sensitivity              52-54 / 55-57: Low / Medium / High = touchpad_mm 100 / 175 / 250 (how far a slide moves)
//         30 / 32  Two fingers tap to back  a short two-finger tap = back, two-finger slides = tilts
//       61 / 62  Enable rotation as zoom    knob rotation = a pinch on a hidden two-finger CarPlay touchscreen (libcppinch.so, pinch.c)
//     (9       Restart to apply             taken out in v1.6: Restart head unit leaves safe mode and reboots)
// Test switches without a menu row (files in kCfgDir): media_gestures (two fingers: volume over MOST, hud.h, and track, iAP2PlaybackControl;
// only with "Enable touchpad" and without "Two fingers"), touchpad_tilts (one finger = tilts every kStep, as before 2026-11-12).
// The options are stored in kCfgDir (they survive an HMI restart). Addresses: per HmiMain3D build (kBuilds); every word is checked before
// it is written, so another HMI version only logs the error and changes nothing.
extern "C" {
void *malloc(__SIZE_TYPE__);
void free(void *);
void *memcpy(void *, const void *, __SIZE_TYPE__);
void *memset(void *, int, __SIZE_TYPE__);
int open(const char *, int, ...);
long write(int, const void *, unsigned long);
int close(int);
int unlink(const char *);
int mkdir(const char *, unsigned);
void *mmap(void *, unsigned long, int, int, int, long);
int munmap(void *, unsigned long);
int msync(void *, unsigned long, int);
int getpid(void);
int kill(int, int);
int snprintf(char *, unsigned long, const char *, ...);
long read(int, void *, unsigned long);
int pathmgr_symlink(const char *path, const char *symlink);
int pathmgr_unlink(const char *path);
int chmod(const char *, unsigned);
int spawnl(int, const char *, const char *, ...);
char *getenv(const char *);
long lseek(int, long, int);
int rename(const char *, const char *);
}
#define O_WRONLY 1
#define O_CREAT  0x100
#define O_APPEND 8
#define O_TRUNC  0x200

inline void *operator new(__SIZE_TYPE__, void *p) {
  return p;
}  // placement new
// clang calls these EABI helpers for memsets of aligned blocks; QNX libc.so.3 does not export them (the HMI refuses the plugin:
// "Unresolved symbols"). Local to the plugin.
extern "C" __attribute__((visibility("hidden"))) void __aeabi_memclr8(void *p, __SIZE_TYPE__ n) {
  memset(p, 0, n);
}
extern "C" __attribute__((visibility("hidden"))) void __aeabi_memclr4(void *p, __SIZE_TYPE__ n) {
  memset(p, 0, n);
}
extern "C" __attribute__((visibility("hidden"))) void __aeabi_memclr(void *p, __SIZE_TYPE__ n) {
  memset(p, 0, n);
}
extern "C" __attribute__((visibility("hidden"))) void __aeabi_memcpy8(void *d, const void *s, __SIZE_TYPE__ n) {
  memcpy(d, s, n);
}
extern "C" __attribute__((visibility("hidden"))) void __aeabi_memcpy4(void *d, const void *s, __SIZE_TYPE__ n) {
  memcpy(d, s, n);
}
extern "C" __attribute__((visibility("hidden"))) void __aeabi_memcpy(void *d, const void *s, __SIZE_TYPE__ n) {
  memcpy(d, s, n);
}

namespace bmw {
class IDispatcher;
class Bundle;
class Parcel;
template <typename T>
class BasicString {
public:
  BasicString(const T *s);
  ~BasicString();
  T *m_data;
};
enum RHMIInterfaceVersion {
  RHMI_INTERFACE_VERSION_1 = 1
};
// Delegate<bool, const Parcel&, void, void, void> -> the addHandler handler (object + stub)
template <typename R, typename A1, typename A2, typename A3, typename A4>
struct Delegate {
  void *object;
  R (*stub)(void *, A1);
};
typedef Delegate<bool, const Parcel &, void, void, void> ActionDelegate;
class PluginApp {
public:
  PluginApp(IDispatcher &disp, BasicString<char> name, unsigned major, unsigned minor, RHMIInterfaceVersion rhmi,
            const Bundle &params, const Bundle &config);              // _ZN3bmw9PluginAppC1E...
  void addHandler(unsigned actionId, const ActionDelegate &handler);  // _ZN3bmw9PluginApp10addHandlerEjRK...
  void updateModel(unsigned modelId, bool value);                     // _ZN3bmw9PluginApp11updateModelEjb
  bool onInit();                                                      // _ZN3bmw9PluginApp6onInitEv (base)
  unsigned char m_storage[0x200];
};
}  // namespace bmw

namespace {

typedef unsigned u32;
typedef unsigned short u16;
typedef unsigned char u8;

const char *const kLog = "/dev/shmem/carplaymenu.log";
// "Enable fullscreen": the MINI iDrive 5 layout with the wide CarPlay slot (pbwpatch.h), written to kCfgDir and linked over the original
// with a path-manager link (ln -sP). The HMI reads the layouts when it starts: applies at the next HMI start.
// The HMI reads /opt/hmi/data/ro/... (-ro=, starter.cfg) and /opt/hmi/data is a launcher link to the ID5 folder: boot.sh links both
// paths, and so does the plugin. Both links are removed before the original is read (with only one, it read its own copy, did not
// recognise it and deleted it: fullscreen worked every other start).
const char *const kSsmPaths[2] = { "/opt/hmi/data/ro/mini/id5/widget/generated/Spec_State_Merged.pbw",
                                   "/opt/hmi/ID5/data/ro/mini/id5/widget/generated/Spec_State_Merged.pbw" };
const char *const kSsmFs = "/var/opt/hmi/data/rw/carplaymenu/Spec_State_Merged.pbw";
// BMW (and BMW i, Rolls-Royce): their brand packages have no CarPlay state for iDrive 5, the HMI's common layout has it (pbwpatch.h,
// "BMW"). Its patched copy has a name of its own, so boot.sh links each file over its own two paths.
const char *const kSsmCommonPaths[2] = { "/opt/hmi/data/ro/common/widget/generated/Spec_State_Merged.pbw",
                                         "/opt/hmi/ID5/data/ro/common/widget/generated/Spec_State_Merged.pbw" };
const char *const kSsmCommonFs = "/var/opt/hmi/data/rw/carplaymenu/Spec_State_Merged-common.pbw";
const char *const kCfgDir = "/var/opt/hmi/data/rw/carplaymenu";  // one file per option, present = on
const char *const kRestart = "/dev/shmem/carplaymenu-restart";   // restart request (when restart.sh cannot run)

// v1.5.02: every line also goes to the same name in kCfgDir/logs (on the disk: /dev/shmem is gone after a reboot), at most kKeptMax
// bytes a boot (boot.sh turns the file into .1 .. .4 at every boot; usb.sh copies all five to the stick). Before /var is linked:
// the disk's own path, as boot.sh. 8 MB (512 KB at first: the HUD debug log's lines filled it in 5 minutes, car 2026-12-01; v1.5.03); five
// boots at most 40 MB of the ~400 MB free on /var.
const char *const kKeptLogs[2] = { "/var/opt/hmi/data/rw/carplaymenu/logs", "/fs/sda1/opt/hmi/data/ID5/carplaymenu/logs" };
// v2.3 (the owner, 2026-12-22: "용량이 부족해 지면 시스템 오류가 나니까 정리해야해"): 2 MB a file, then it rolls: the file
// becomes .old (the one before goes) and a new one starts, so the newest lines are always there and a boot holds at most 4 MB
const long kKeptMax = 2L * 1024 * 1024;
long g_keptBytes = -1;  // -1: not opened yet; then the file's size, kKeptMax + 1 once full
void writeLine(int fd, const char *s, int n) {
  long w = write(fd, s, n);
  (void)w;
  w = write(fd, "\n", 1);
  (void)w;
}
void keepLine(const char *s, int n) {
  if (g_keptBytes > kKeptMax)
    return;
  int fd = -1;
  for (int i = 0; i < 2 && fd < 0; i++) {
    char p[96];
    snprintf(p, sizeof p, "%s/carplaymenu.log", kKeptLogs[i]);
    fd = open(p, O_WRONLY | O_CREAT | O_APPEND, 0666);
    if (fd < 0 && g_keptBytes < 0) {  // the first line: the folder may not be there yet
      mkdir(kKeptLogs[i], 0777);
      fd = open(p, O_WRONLY | O_CREAT | O_APPEND, 0666);
    }
  }
  if (fd < 0)
    return;
  if (g_keptBytes < 0) {
    long sz = lseek(fd, 0, 2 /* SEEK_END */);
    g_keptBytes = sz > 0 ? sz : 0;
  }
  if (g_keptBytes + n + 1 > kKeptMax) {
    close(fd);
    fd = -1;
    for (int i = 0; i < 2 && fd < 0; i++) {
      char p[96], q[100];
      snprintf(p, sizeof p, "%s/carplaymenu.log", kKeptLogs[i]);
      snprintf(q, sizeof q, "%s.old", p);
      if (rename(p, q) == 0) fd = open(p, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    }
    if (fd < 0) { g_keptBytes = kKeptMax + 1; return; }   // could not roll: nothing more this boot (as before)
    static const char rolled[] = "CarPlayMenu: kept log reached 2 MB: the lines before are in carplaymenu.log.old";
    writeLine(fd, rolled, sizeof rolled - 1);
    writeLine(fd, s, n);
    g_keptBytes = (long)sizeof rolled + n + 1;
  } else {
    writeLine(fd, s, n);
    g_keptBytes += n + 1;
  }
  close(fd);
}
// v3.5: 240 characters until now, which cut a MOST dump at about 57 payload bytes. Long frames were being read truncated: the
// 171-byte destination list (52/00 ca8), the 114-byte address (d05), the 1952-byte icon transfer (810) all lost their tails, and
// the search for the factory navigation's lane data was reading short payloads without anyone noticing. dbgLine already builds up
// to 400 bytes and logT's own buffer is 1400, so this writer was the only limit. hud_log_other 0 still turns the dump off and
// hud_log_mb still bounds the file.
const int kLogLineMax = 1400;
void logLine(const char *s) {
  int n = 0;
  while (s[n] && n < kLogLineMax)
    n++;
  // v2.3: the RAM copy (/dev/shmem: the head unit's memory) rolls at 2 MB too
  static long ramBytes = -1;
  int fd = open(kLog, O_WRONLY | O_CREAT | O_APPEND, 0666);
  if (fd >= 0) {
    if (ramBytes < 0) { long sz = lseek(fd, 0, 2 /* SEEK_END */); ramBytes = sz > 0 ? sz : 0; }
    if (ramBytes + n + 1 > kKeptMax) {
      close(fd);
      fd = rename(kLog, "/dev/shmem/carplaymenu.log.old") == 0 ? open(kLog, O_WRONLY | O_CREAT | O_TRUNC, 0666) : -1;
      ramBytes = 0;
    }
  }
  if (fd >= 0) {
    writeLine(fd, s, n);
    ramBytes += n + 1;
    close(fd);
  }
  keepLine(s, n);
}

bool flagGet(const char *path) {
  int fd = open(path, 0);
  if (fd < 0)
    return false;
  close(fd);
  return true;
}
// Switch debug_log: the per-event lines (touchpad gestures, knob directions, HUD calls) only with it. Read once, on first use; also
// on the disk, as boot.sh's wrappers do, in case /var is not linked yet.
bool debugLog() {
  static int on = -1;
  if (on < 0)
    on = flagGet("/var/opt/hmi/data/rw/carplaymenu/debug_log") || flagGet("/fs/sda1/opt/hmi/data/ID5/carplaymenu/debug_log");
  return on;
}
// 상허니 (2027-01-02): what a guard has switched off comes back by itself: "off" stands for so many starts, counted in the file (flagSet writes the 1)
void flagSet(const char *path, bool on);
bool offStands(const char *path, int starts) {
  char c = '1';
  int fd = open(path, 0);
  if (fd < 0) return false;
  if (read(fd, &c, 1) != 1 || c < '1' || c > '8') c = '1';
  close(fd);
  if (c - '0' > starts) { unlink(path); return false; }
  fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0666);
  if (fd >= 0) { c++; long w = write(fd, &c, 1); (void)w; close(fd); }
  return true;
}
void dlogLine(const char *s) {  // logLine with debug_log only
  if (debugLog())
    logLine(s);
}
void flagSet(const char *path, bool on) {
  if (on) {
    int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if (fd >= 0) {
      long w = write(fd, "1", 1);
      (void)w;
      close(fd);
    }
  } else {
    unlink(path);
  }
}

#include "firstset.h"
// ---- options -----------------------------------------------------------------------------------------------------------------------
struct Option {
  const char *file;
  unsigned action, model;
  const char *label;
  bool on;
  bool inv;  // v1.8.03: the file says off (on by default)
};
// The files and ids of earlier versions stay (an update keeps what was on; loadOptions converts the old menu).
enum {
  OPT_FS,
  OPT_KNOB,
  OPT_PAD,
  OPT_TAP,
  OPT_TWO,
  OPT_ZOOM,
  OPT_HUD,
  OPT_FILL,
  OPT_BLINK,
  OPT_HUDDBG,
  OPT_DBG,  // v1.1: "CarPlay debug log" (debug_log) in HUD effects (v1.3: "Debug logs")
  OPT_TIME,     // v1.8.03: Setup > Time left before street name; v1.9.18: HUD: arrival time instead of time left (hud_eta)
  OPT_OFFNAVI,  // v1.8.03: Setup > Street name and drive time (off navi)
  OPT_COMPASS,  // v1.8.03: Setup > Compass (off navi)
  OPT_SONG,     // v1.8.03: Setup > Song title on change
  OPT_BITMAP,   // v1.9.16: Setup > HUD bitmap guidance
  // v3.8 (CPA_own): Setup rows for the idle display - what the cluster shows with no destination. One file per row; the KOMBI
  // worker (rgkombi.cpp) reads them when a CarPlay session starts, so a change needs the phone reconnected.
  OPT_IDLE,       // kombi_idle_off
  OPT_IDLEROAD,   // kombi_place_off
  OPT_IDLECLOCK,  // kombi_clock_off
  OPT_IDLEDATE,   // kombi_date_on
  OPT_IDLECOMP,   // kombi_compass_on
  OPT_IDLESONG,   // kombi_song_on
  OPT_SDLOG,      // kombi_sd_log
  OPT_IDLEPROBE,  // v3.9: kombi_idle_probe
  OPT_OVERLAY,    // v4.1: kombi_test_overlay
  OPT_PIPPROBE,   // v4.2: kombi_pip_probe
  OPT_SCRPROBE,   // v4.4: kombi_screen_probe
  OPT_NAVDUMP,    // v4.5: kombi_navdump (usb.sh reads it at "Copy logs to USB")
  OPT_PIP,        // v5.0: kombi_pip (boot.sh starts our PiP at the next boot); v2.1: always on, its row gone
  OPT_PIPLANE,    // v2.1: pip_lanes_off (the PiP reads it every 2 s)
  OPT_PIPSONG,    // v2.1: pip_song_off
  OPT_PIPRPM,     // v2.1: pip_rpm_off
  OPT_PIPBMW,     // v2.1: pip_bmw_first (the KOMBI worker: a factory route always owns the HUD)
  OPT_PIPLIMIT,   // v2.3: pip_limit_test (the PiP stays over the factory warnings, the limit in a small roundel)
  OPT_PIPLOW,     // v2.5: kombi_pip_low (the directions screen with the date and the song at the bottom)
  OPT_PIPLOWIDLE, // v3.0: kombi_pip_low_idle (the same for the parked and the no-route screen)
  OPT_PIPDATE,    // v4.1: kombi_pip_date_off (the date and the clock)
  OPT_PIPROAD,    // v4.1: kombi_pip_road_off (the road and the neighbourhood)
  OPT_PIPPARK,    // v4.5: kombi_pip_park_off (the parking sensor screen)
  OPT_PIPSPORT,   // v5.4: kombi_pip_sport_off (the sport gauge)
  OPT_PIPSPORTR,  // v5.4: kombi_pip_sport_first (the sport gauge also while a route runs)
  OPT_VOICE,      // v2.3: kombi_voice (CarPlay's spoken directions also without a destination; boot.sh reads it)
  OPT_PIPG,       // v2.5: kombi_pip_g_off (the G circle in the sport gauge)
  OPT_PIPAR,      // v2.7: kombi_pip_ar (the directions as a road ahead)
  // v2.9 (the owner, 2026-12-25 20:11: "AR모드와 일반 모드를 선택하게 하고 … 각 항목별로 켜고 끌 수 있게"): one list for each of the two
  OPT_PIPNEXT,    // v2.9: kombi_pip_next_off
  OPT_PIPETA,     // v2.9: kombi_pip_eta_off
  OPT_PIPBAR,     // v2.9: kombi_pip_bar_off
  OPT_PIPGEAR,    // v2.9: kombi_pip_gear_off
  OPT_ARLANE,     // v2.9: kombi_ar_lanes_off
  OPT_ARGULL,     // v2.9: kombi_ar_gulls_off
  OPT_ARMOVE,     // v2.9: kombi_ar_still
  OPT_ARNEXT,     // v2.9: kombi_ar_next_off
  OPT_ARETA,      // v2.9: kombi_ar_eta_off
  OPT_LEAD,      // v3.1: kombi_lead_off
  OPT_SOLO,      // v3.2: kombi_solo_off
  OPT_IDROAD,    // v3.1: kombi_idle_ar (v4.5: kombi_ar_idle_off, a row of the AR list)
  OPT_PARKROAD,  // v3.1: kombi_park_ar
  OPT_ARBEND,     // v4.3: kombi_ar_bend_off
  OPT_ARROAD,     // v2.9: kombi_ar_road_off
  OPT_ARSIDE,     // v3.5: kombi_ar_side_off
  OPT_BELOW,      // v3.6: kombi_lanes_below
  OPT_ARLINE,     // kombi_ar_line, 상허니 (2026-12-30 18:31)
  OPT_TURN70,     // kombi_pip_turn_small, 상허니 (2026-12-31 05:34)
  OPT_MAPEND,     // kombi_map_end, 상허니 (2026-12-31 10:33 "설정에서 미니맵 켜고 끄기가 되어야 해. 일반모드와 AR모드 모두")
  OPT_MAPTURN,    // kombi_map_turn
  OPT_ARMAPEND,   // kombi_ar_map_end
  OPT_ARMAPTURN,  // kombi_ar_map_turn
  OPT_PIPMAP,     // kombi_pip_map, 상허니 (2026-12-31 10:35 "안내모드에 미니맵 모드도 추가로"): the third of the directions' modes
  OPT_IDLEMAP,    // kombi_idle_map: the third of the modes without a route
  OPT_WHITE,      // kombi_white_text, 상허니 (2027-01-01 15:16)
  OPT_N
};
Option g_options[OPT_N] = {
  { "fullscreen", 5, 12, "Full-screen CarPlay", false },
  { "remap_knob", 6, 17, "Enable knob tilts", false },
  { "remap_touchpad", 7, 18, "Enable touchpad", false },
  { "tap_click", 46, 47, "Tap touchpad as click", false },
  { "two_finger", 30, 32, "Two fingers tap to back", false },
  { "knob_zoom", 61, 62, "Enable rotation as zoom", false },
  { "hud_guidance", 8, 19, "CarPlay directions in the HUD", false },
  { "hud_fill", 84, 85, "Fill toward the turn", false },
  { "hud_blink", 88, 89, "Blink near the turn", false },
  { "hud_debug", 108, 109, "HUD debug log", false },  // hud.h checks the file every 5 s: in the HMI and in mm-ipod (HUD-only)
  { "debug_log", 147, 148, "CarPlay debug log", false },  // v1.1: read when the CarPlay session starts (rghook) / the HMI starts
  // v1.8.03: on unless the file is there; hud.h reads them every 5 s (in mm-ipod with the HUD-only menu)
  { "hud_eta", 230, 231, "HUD: arrival time instead of time left", false },  // v1.9.18 (hud_time_off before: its row reused)
  { "hud_offnavi_off", 234, 235, "Street name and drive time (off navi)", true, true },
  { "hud_compass_off", 238, 239, "Compass (off navi)", true, true },
  { "hud_song_off", 242, 243, "Song title on change", true, true },
  { "hud_bitmap_off", 470, 471, "HUD bitmap guidance", true, true },  // v1.9.18: on by default (v1.9.16-17: hud_bitmap, off)
  // v3.8: ids 500.. , four apart (action, bool model, text model, checkbox); they share previewModel 474
  { "kombi_idle_off", 500, 501, "HUD: idle display (no destination)", true, true },
  { "kombi_place_off", 504, 505, "Idle: road name", true, true },
  { "kombi_clock_off", 508, 509, "Idle: clock", true, true },
  { "kombi_date_on", 512, 513, "Idle: date", false },
  { "kombi_compass_on", 516, 517, "Idle: compass", false },
  { "kombi_song_on", 520, 521, "Idle: song title", false },
  { "kombi_sd_log", 524, 525, "Ethernet signal log", false },
  { "kombi_idle_probe", 528, 529, "Idle: find the hide codes", false },
  { "kombi_test_overlay", 532, 533, "Test: draw over the BMW navigation", false },
  { "kombi_pip_probe", 536, 537, "Test: ask the cluster for a picture surface", false },
  { "kombi_screen_probe", 540, 541, "Test: ask whether a picture window can be made", false },
  { "kombi_navdump", 544, 545, "Test: copy the navigation program to USB with the logs", false },
  { "kombi_pip", 548, 549, "PiP: our picture in the HUD (test, from the next start)", false },
  // v2.1 (the owner, 2026-12-21: "설정에서 차선정보 표시, 노래제목 표시, RPM 정보 표시, 순정내비 우선 설정을 넣어줘")
  // v2.5: named kombi_* so that the installer carries them into the new settings folder at an update (it takes hud_* and
  // kombi_*; as pip_* every update put them back: car 2026-12-22, the speed-limit test off again after v2.4)
  { "kombi_pip_lanes_off", 556, 557, "PiP: lane information", true, true },
  { "kombi_pip_song_off", 560, 561, "PiP: song title", true, true },
  { "kombi_pip_rpm_off", 564, 565, "PiP: RPM", true, true },
  { "kombi_pip_bmw_first", 568, 569, "PiP: factory navigation first", false },
  { "kombi_pip_limit_test", 572, 573, "PiP: keep our picture during speed limits (test)", false },
  { "kombi_pip_low", 576, 577, "Directions: date and song at the bottom", false },
  { "kombi_pip_low_idle", 604, 605, "Parked, no route: date and song at the bottom", false },
  // v4.1 (the owner, 2026-12-23: "일자 시간 표시도 켜고 끌 수 있게 해주고 도로명 표시도 켜고 끌 수 있게 해줘")
  { "kombi_pip_date_off", 612, 613, "PiP: date and time", true, true },
  { "kombi_pip_road_off", 620, 621, "PiP: street name", true, true },
  { "kombi_pip_park_off", 628, 629, "PiP: parking sensor screen", true, true },
  // v5.4 (the owner, 2026-12-24: "스포츠 모드 시 경로 안내와 스포츠모드 표시를 설정에서 선택할 수 있게 해줘")
  { "kombi_pip_sport_off", 636, 637, "PiP: sport gauge", true, true },
  { "kombi_pip_sport_first", 644, 645, "SPORT with a route: sport gauge instead of directions", false },
  // v2.3 (the owner, 2026-12-24 22:32: "안심주행 안내음 패치 적용"): boot.sh links the changed copy of Connectivity at the next start
  { "kombi_voice", 654, 655, "CarPlay voice without a destination", false },
  // v2.5 (the owner, 2026-12-25 18:25: "스포츠모드에서는 G값도 보고 싶은데", 18:31: "난 A가 맘에 들어")
  { "kombi_pip_g_off", 664, 665, "PiP: G in the sport gauge", true, true },
  // v2.7 (the owner, 2026-12-25 19:34: "켜고 끌 수 있게 해서 만들어줘")
  { "kombi_pip_ar", 672, 673, "PiP: directions as a road ahead (AR style)", false },
  { "kombi_pip_next_off", 680, 681, "Usual directions: Next turn", true, true },
  { "kombi_pip_eta_off", 688, 689, "Usual directions: Time left", true, true },
  { "kombi_pip_bar_off", 696, 697, "Usual directions: Route progress bar", true, true },
  { "kombi_pip_gear_off", 704, 705, "Usual directions: Gear", true, true },
  { "kombi_ar_lanes_off", 712, 713, "AR directions: Lane information", true, true },
  { "kombi_ar_gulls_off", 720, 721, "AR directions: Floating chevrons", true, true },
  { "kombi_ar_still", 728, 729, "AR directions: Moving light", true, true },
  { "kombi_ar_next_off", 736, 737, "AR directions: Next turn", true, true },
  { "kombi_ar_eta_off", 744, 745, "AR directions: Time and distance left", true, true },
  { "kombi_lead_off", 798, 799, "Turn and camera distances up to 20 m ahead", true, true },
  { "kombi_solo_off", 806, 807, "PiP: also without CarPlay", true, true },
  { "kombi_idle_ar", 822, 823, "PiP: without a route as a road ahead (AR style)", false },
  { "kombi_park_ar", 846, 847, "PiP: parked as a road ahead (AR style)", false },
  { "kombi_ar_bend_off", 814, 815, "AR directions: Move as the car does, bends too", true, true },
  { "kombi_ar_road_off", 752, 753, "AR directions: Street name", true, true },
  { "kombi_ar_side_off", 2004, 2005, "AR directions: Lanes beside the way", true, true },   // v3.5, 상허니
  { "kombi_lanes_below", 2012, 2013, "Lanes in their factory place", false },   // v3.6, 상허니 (pipbelow.h); v6.9 no test any more (2026-12-30 08:10 "차선정보 시험은 정식 반영해줘")
  { "kombi_ar_line", 2060, 2061, "AR directions: Street name and song at the bottom", false },   // 상허니 (2026-12-30 18:31 "도로명 노래제목이 하단에 흐르도록 선택할 수 있게 해줘. 번갈아 나오게")
  { "kombi_pip_turn_small", 2070, 2071, "Usual directions: This turn's arrow at 70 %", false },   // 상허니 (2026-12-31 05:34 "일반모드 경로안내 이번 화살표가 좀 큰거 같아 … 70%수준으로 줄일 수 있는 옵션")
  // v4.3, 상허니 (2026-12-31 09:14 "목적지 도착 200미터 전에는 미니맵을 띄우고 싶어", 10:33, 10:35)
  { "kombi_map_end", 2080, 2081, "Usual directions: Mini map 300 m before the destination", false },
  { "kombi_map_turn", 2090, 2091, "Usual directions: Mini map before a turn", false },
  { "kombi_ar_map_end", 2100, 2101, "AR directions: Mini map 300 m before the destination", false },
  { "kombi_ar_map_turn", 2110, 2111, "AR directions: Mini map before a turn", false },
  { "kombi_pip_map", 2120, 2121, "PiP: directions on a mini map", false },
  { "kombi_idle_map", 2130, 2131, "PiP: without a route on a mini map", false },
  { "kombi_white_text", 2230, 2231, "PiP: grey words in white", false },   // 상허니 (2027-01-01 15:16 "회색글씨를 흰색으로 바꾸는 설정")
};
bool g_media, g_padTilts;  // test switches media_gestures, touchpad_tilts

// "Touchpad sensitivity": radio buttons for the touchpad's size in Connectivity's carplay.ini (touchpad_mm, iniwide.h kConnPad); the
// iPhone moves further per slide on a bigger pad (car 2026-11-12: 50 and 100 mm slow, 250 mm good).
struct Level {
  unsigned action, model;
  u32 mm;
  const char *label;
};
const Level kSens[3] = { { 52, 55, 100, "Low" }, { 53, 56, 175, "Medium" }, { 54, 57, 250, "High" } };  // High = the car's 250
const char *const kPadMm = "/var/opt/hmi/data/rw/carplaymenu/touchpad_mm";
u32 flagNum(const char *path, u32 def, u32 lo, u32 hi);
u32 padMm() {
  return flagNum(kPadMm, 250, 10, 1000);
}
int sensLevel(u32 mm) {
  return mm < 138 ? 0 : mm < 213 ? 1 : 2;
}  // a hand-written value shows as the nearest level

// "HUD effects > Effect colour": radio buttons for hud_colour, the fill / blink colour index (hud.h); F54 palette at night
// (hud_probe.sh colours, 2026-11-13): 5 orange, 3 grey, 4 white (the route's own colour)
struct Colour {
  unsigned action, model;
  u32 index;
  const char *label;
  int pad;
};
const Colour kColours[3] = { { 96, 99, 5, "Orange", 0 }, { 97, 100, 3, "Grey", 0 }, { 98, 101, 4, "White", 0 } };
const char *const kHudColour = "/var/opt/hmi/data/rw/carplaymenu/hud_colour";
int colourLevel() {
  u32 c = flagNum(kHudColour, 5, 0, 31);
  for (int k = 0; k < 3; k++)
    if (kColours[k].index == c)
      return k;
  return -1;
}

// "Car and HUD type" (1.4.0; in the main menu since 1.4.2): radio buttons for hud_car, which hud.h reads when it starts (readCar). The words and
// what each sets are in hud.h; Automatic keeps the detection.
struct CarType {
  unsigned action, model;
  const char *word, *label;
};
// MINI + HUD (mini_hud): 1.5.3, ghackt/Carplay-advanced-installer issue #45 (CPA_own: ids 163/164; upstream's 147/148 are our CarPlay debug log)
// BMW G series (g_series): v1.9.01, also writes kombi_g (the Ethernet KOMBI's G series changes, rgkombi.cpp / kombi.h); hud.h reads
// the word as Automatic
const int kNCars = 7;
// clang-format off
const CarType kCars[kNCars] = { { 124, 129, "auto", "Other (automatic)" },
                                { 125, 130, "6wa", "BMW 6WA cluster" },
                                { 126, 131, "6wb", "BMW 6WB cluster" },
                                { 127, 132, "6wb_hud", "BMW 6WB cluster + HUD" },
                                { 128, 133, "mini", "MINI" },
                                { 163, 164, "mini_hud", "MINI + HUD" },
                                { 246, 247, "g_series", "BMW G series (Ethernet cluster)" } };
// clang-format on
const char *const kHudCar = "/var/opt/hmi/data/rw/carplaymenu/hud_car";
// the radio button for the word in hud_car (no file or a word it does not know: Automatic)
int carLevel() {
  char w[16] = { 0 };
  int fd = open(kHudCar, 0);
  if (fd < 0)
    return 0;
  long n = read(fd, w, sizeof w - 1);
  close(fd);
  if (n < 0)
    n = 0;
  w[n] = 0;
  for (long i = 0; i < n; i++) {
    if (w[i] >= 'A' && w[i] <= 'Z')
      w[i] = (char)(w[i] - 'A' + 'a');
    if (w[i] == '-')
      w[i] = '_';
    if (w[i] == '\n' || w[i] == '\r' || w[i] == ' ')
      w[i] = 0;
  }
  for (int k = kNCars - 1; k > 0; k--) {
    const char *a = w, *b = kCars[k].word;
    while (*b && *a == *b)
      a++, b++;
    if (!*b && !*a)
      return k;
  }
  return 0;
}

void optPath(int i, char *buf, unsigned cap) {
  snprintf(buf, cap, "%s/%s", kCfgDir, g_options[i].file);
}
void loadOptions() {
  char p[128];
  for (int i = 0; i < OPT_N; i++) {
    optPath(i, p, sizeof p);
    g_options[i].on = g_options[i].inv ? !flagGet(p) : flagGet(p);
  }
  // v1.9.09: one "Debug log" row (Setup) for debug_log and hud_debug; a car with only one of them on gets both
  if (g_options[OPT_DBG].on != g_options[OPT_HUDDBG].on) {
    bool on = g_options[OPT_DBG].on || g_options[OPT_HUDDBG].on;
    mkdir(kCfgDir, 0777);
    for (int i = OPT_HUDDBG; i <= OPT_DBG; i++) {
      g_options[i].on = on;
      optPath(i, p, sizeof p);
      flagSet(p, on);
    }
  }
  snprintf(p, sizeof p, "%s/hud_lane_row", kCfgDir);  // v1.5: the cluster's lane row is gone (hud.h no longer reads it)
  unlink(p);
  snprintf(p, sizeof p, "%s/media_gestures", kCfgDir);
  g_media = flagGet(p);
  snprintf(p, sizeof p, "%s/touchpad_tilts", kCfgDir);
  g_padTilts = flagGet(p);
  // The menu of 2026-11-12 ("iDrive control"): every touchpad gesture needs "Enable touchpad", and a tap selects only with "Tap
  // touchpad as click". Switches from the menu before that keep doing what they did: once, on the first start with this plugin.
  snprintf(p, sizeof p, "%s/menu_v2", kCfgDir);
  if (!flagGet(p)) {
    mkdir(kCfgDir, 0777);
    char q[128];
    if ((g_options[OPT_TWO].on || g_media) && !g_options[OPT_PAD].on) {
      g_options[OPT_PAD].on = true;
      optPath(OPT_PAD, q, sizeof q);
      flagSet(q, true);
    }
    if (g_options[OPT_PAD].on) {
      g_options[OPT_TAP].on = true;
      optPath(OPT_TAP, q, sizeof q);
      flagSet(q, true);
    }
    flagSet(p, true);
    logLine("CarPlayMenu: switches of the old menu carried over (Enable touchpad / Tap touchpad as click)");
  }
  unlink(kRestart);
}

// ---- code patches in HmiMain3D ----------------------------------------------------------------------------------------------------
// The executable's text cannot be made writable: the page is replaced by a private anonymous copy.
// The words are written into the temporary copy before the swap, so the page is without code only during the mmap+memcpy.
struct Word {
  u32 addr, orig, neu;
};
// kTilt006 / kTilt1703 / kTilt1607 / kTilt1903 / kTilt1807: generated by build.sh from src/tilt_*.json
#include "out/tilt.inc"
// "Full-screen CarPlay" without the CARPLAY_FULLSCREEN coding. With it, variant 0x9C71 is set and CCarPlayActivity keeps it at +0x108
// (in the constructors, 0x43cd5c / 0x43ce68); with the flag it hides the side panel and sets IsCarPlayFullscreen in state 74001, which
// the MINI layout of fullscreenOn() uses for the 1180 px slot (the BMW common layout: the whole screen). The constructors run before
// the plugin loads, so the reads of the flag are what is forced "on": the six ldrb [rN, #0x108] in CCarPlayActivity and the variant
// query at 0x43c0c0 (blx -> mov r0, #1).
// clang-format off
const Word kFsCode[] = {
  { 0x43bbe0, 0xe5d00108, 0xe3a00001 },  // ldrb r0, [r0, #0x108] -> mov r0, #1
  { 0x43bbfc, 0xe5d00108, 0xe3a00001 },
  { 0x43c9ec, 0xe5d43108, 0xe3a03001 },  // ldrb r3, [r4, #0x108] -> mov r3, #1
  { 0x43d1f0, 0xe5d43108, 0xe3a03001 },
  { 0x43e4d0, 0xe5d43108, 0xe3a03001 },
  { 0x43e974, 0xe5d43108, 0xe3a03001 },
  { 0x43c0c0, 0xe12fff33, 0xe3a00001 },  // isVariantSet(0x9C71): blx r3 -> mov r0, #1
};
// The same seven places in ID5_1903-490-1837J Build 41 (issue #10): the getters, the reads in CCarPlayActivity and the variant query
// (movw r1, #0x9c71 before it). The fifth read is ldrb r3, [r5, #0x108] (the activity in r5, 006: r4), which is why the installer's
// scan (window f5) does not find the flag code in this build; mapped by hand from the stock file (sha256 027cf939...).
const Word kFsCode1903[] = {
  { 0x44d0dc, 0xe5d00108, 0xe3a00001 },  // ldrb r0, [r0, #0x108] -> mov r0, #1
  { 0x44d0f8, 0xe5d00108, 0xe3a00001 },
  { 0x44defc, 0xe5d43108, 0xe3a03001 },  // ldrb r3, [r4, #0x108] -> mov r3, #1
  { 0x44e770, 0xe5d43108, 0xe3a03001 },
  { 0x44fa40, 0xe5d53108, 0xe3a03001 },  // ldrb r3, [r5, #0x108] -> mov r3, #1
  { 0x44fee8, 0xe5d43108, 0xe3a03001 },
  { 0x44d5d0, 0xe12fff33, 0xe3a00001 },  // isVariantSet(0x9C71): blx r3 -> mov r0, #1
};
// The same seven places in ID5_1807-490-1809H Build 29 (BMW F11 retrofit, ghackt/Carplay-advanced-installer issue #2): 006_017_006's
// code moved by 0x2f28 (the last two reads by 0x2f40), all found by the installer's scan (f1..f7) and checked against the stock file
// (sha256 5e74cde5...); the variant query follows movw r1, #0x9c71 as in 006.
const Word kFsCode1807[] = {
  { 0x43eb08, 0xe5d00108, 0xe3a00001 },  // ldrb r0, [r0, #0x108] -> mov r0, #1
  { 0x43eb24, 0xe5d00108, 0xe3a00001 },
  { 0x43f914, 0xe5d43108, 0xe3a03001 },  // ldrb r3, [r4, #0x108] -> mov r3, #1
  { 0x440118, 0xe5d43108, 0xe3a03001 },
  { 0x441410, 0xe5d43108, 0xe3a03001 },
  { 0x4418b4, 0xe5d43108, 0xe3a03001 },
  { 0x43efe8, 0xe12fff33, 0xe3a00001 },  // isVariantSet(0x9C71): blx r3 -> mov r0, #1
};
// clang-format on

// ---- HMI builds ---------------------------------------------------------------------------------------------------------------------
// Addresses and offsets that depend on HmiMain3D. The build is chosen from version.txt; every word is still checked before it is written.
//   006_017_006  ID5_1803-510-1749MA Build 71
//   1703         ID5_1703-490-1650ZD Build 139 (NBTevo_M17345I, read from a car), mapped by matching functions with 006_017_006.
//                CCarPlayActivity::handleTouchInput 0x8f55cc and handleControllerInput 0x8f5e94 have the same code; CTouchData has one
//                more field before the finger list (list at +8/+0xc, origin at +0x1c, time at +0x18, each field 4 bytes later).
//                The CARPLAY_FULLSCREEN flag does not exist in this build's CCarPlayActivity (the getters return constants): "Full-screen
//                CarPlay" only changes the size, the layout's slot and side panel (names in strings; MINI pbw::patchFixed, BMW
//                pbw::patchCommon1703) and carplay.ini; no HMI word is written.
//   1607         ID5_1607-490-1610T Build 153 (NBTevo_ID5_1607_Release, BMW F20, read from a car; issue #8), mapped from 1703.
//                handleTouchInput 0x8b4d24 is restructured (each finger copied into the activity's own lists at +0xb8 / +0xc4 before
//                the send), but takes the same CTouchData (list +8/+0xc, origin +0x1c, 10-byte fingers) and has the same entry.
//                handleControllerInput 0x8b568c is 1703's code; the proxies of *(activity + 0xb0) sit 0xfc lower (controller +0x4d64,
//                playback +0x51b4, touchpad +0x4dd0, touchscreen +0x4e3c); the two send functions (0x1ec2a24 controller, 0x1ec2984
//                playback) are 0xa0 apart as in 1703 and serialise the same fields. No CARPLAY_FULLSCREEN flag. Its common layout
//                (202 KB) names everything by index (no LT_State_CarPlay string): pbw::patchCommon1607 widens the CarPlay state
//                (index 21238) as patchCommon1703 does (pbwBmw 3; tested in a BMW F20, 1.2.12), carplay.ini to 1440 / 1280. Its MINI
//                layout (17 KB) has no such state: a MINI of this build keeps the option off (pbw 0).
//   1903         ID5_1903-490-1837J Build 41 (NBTevo_ID5_1903_Release, head unit NBTevo_Q18491I; BMW F25 X3 issue #9, BMW F36 issue #10).
//                Found by the installer's scan and checked by hand against the stock HmiMain3D (sha256 027cf939...): handleTouchInput
//                0x44d53c and handleControllerInput 0x44e644 are 006's code (CTouchData +4/+8, origin +0x18), the proxies are 006's
//                (+0x4e60, +0x52b0), the send functions 0x2137d88 / 0x2137ce8; the controller send keeps "pressed" in r7 (tilt_1903.json).
//                It has 006's CARPLAY_FULLSCREEN flag (+0x108, kFsCode1903). Its common layout names its operands with strings (as
//                1703) but is already keyed on IsCarPlayFullscreen like 006's (pbw::hasFullscreenNamed): the flag is all it takes.
//   1807         ID5_1807-490-1809H Build 29 (NBTevo_ID5_1807_Release; BMW F11 NBT Evo retrofit, 6WB cluster with HUD;
//                ghackt/Carplay-advanced-installer issue #2). The installer's scan finds every place; checked by hand against the stock
//                HmiMain3D (sha256 5e74cde5...): handleTouchInput 0x43ef54 and handleControllerInput are 006_017_006's code moved by
//                0x2f28 (CTouchData +4/+8, time +0x14, origin +0x18; proxies +0x4e60 / +0x52b0), the send functions 0x1fd9fe4 /
//                0x1fd9f44 (0xa0 apart, the hook prologue push {r4-r8,fp,lr}; add fp,sp,#0x18 checked); "pressed" in r7 as in 1903
//                (tilt_1807.json). 006's CARPLAY_FULLSCREEN flag (+0x108, kFsCode1807). Its layouts and carplay.ini were not seen:
//                pbw 1 / pbwBmw 1 as 006 (the layout is checked, nothing written if it is not keyed on IsCarPlayFullscreen), ini 1
//                (iniwide.h only rewrites the narrow 900_540 / 800_480 sections and writes nothing if they are not there).
struct Build {
  const char *id, *tag;
  u32 touchFn, ctlSetFn, ctlProxy, playFn, playObj;  // see the touchpad hook below
  u32 tdFirst, tdEnd, tdTime, tdOrigin;  // CTouchData: finger list [first, end), time (ms), origin (1 screen, 2/3 touchpad)
  const Word *tilt;
  u32 tiltN;
  const Word *fs;
  u32 fsN;     // CARPLAY_FULLSCREEN flag reads forced on (0 = no flag)
  u32 pbw;     // MINI layout: 1 = pbw::patch (006, IsCarPlayFullscreen ?), 2 = pbw::patchFixed
  u32 pbwBmw;  // common layout (BMW): 1 = already "IsCarPlayFullscreen ? screenW" (pbw::hasFullscreen006 / hasFullscreenNamed,
               // nothing written),
               // 2 = pbw::patchCommon1703, 3 = pbw::patchCommon1607 (names as indices)
  u32 ini;     // 1 = carplay.ini full width too (iniwide.h: 1184 on the MINI, 1440 / 1280 on a BMW); 0 = layout only
};
// clang-format off
const Build kBuilds[] = {
  { "ID5_1803-510-1749MA Build 71", "006_017_006",
    /* touchFn, ctlSetFn, ctlProxy, playFn, playObj */ 0x43c02c, 0x1fd0d8c, 0x4e60, 0x1fd0cec, 0x52b0,
    /* tdFirst, tdEnd, tdTime, tdOrigin */             4, 8, 0x14, 0x18,
    /* tilt */ kTilt006, sizeof kTilt006 / sizeof kTilt006[0],
    /* fs */   kFsCode, sizeof kFsCode / sizeof kFsCode[0],
    /* pbw, pbwBmw, ini */ 1, 1, 1 },
  { "ID5_1703-490-1650ZD Build 139", "1703-490 Build 139",
    /* touchFn, ctlSetFn, ctlProxy, playFn, playObj */ 0x8f55cc, 0x20d9e50, 0x4e60, 0x20d9db0, 0x52b0,
    /* tdFirst, tdEnd, tdTime, tdOrigin */             8, 0xc, 0x18, 0x1c,
    /* tilt */ kTilt1703, sizeof kTilt1703 / sizeof kTilt1703[0],
    /* fs */   0, 0,                      // no CARPLAY_FULLSCREEN flag in this build
    /* pbw, pbwBmw, ini */ 2, 2, 1 },     // ini 1: the iPhone renders 1184 wide in the car (2026-11-12); 1180 kept it at "connecting"
  { "ID5_1607-490-1610T Build 153", "1607-490 Build 153",
    /* touchFn, ctlSetFn, ctlProxy, playFn, playObj */ 0x8b4d24, 0x1ec2a24, 0x4d64, 0x1ec2984, 0x51b4,
    /* tdFirst, tdEnd, tdTime, tdOrigin */             8, 0xc, 0x18, 0x1c,
    /* tilt */ kTilt1607, sizeof kTilt1607 / sizeof kTilt1607[0],
    /* fs */   0, 0,                      // no CARPLAY_FULLSCREEN flag in this build
    /* pbw, pbwBmw, ini */ 0, 3, 1 },     // common layout by index (patchCommon1607); the MINI layout has no CarPlay state
  { "ID5_1903-490-1837J Build 41", "1903-490 Build 41",
    /* touchFn, ctlSetFn, ctlProxy, playFn, playObj */ 0x44d53c, 0x2137d88, 0x4e60, 0x2137ce8, 0x52b0,
    /* tdFirst, tdEnd, tdTime, tdOrigin */             4, 8, 0x14, 0x18,
    /* tilt */ kTilt1903, sizeof kTilt1903 / sizeof kTilt1903[0],
    /* fs */   kFsCode1903, sizeof kFsCode1903 / sizeof kFsCode1903[0],
    /* pbw, pbwBmw, ini */ 1, 1, 0 },     // common layout keyed on IsCarPlayFullscreen (checked, nothing written); MINI: not seen;
                                          // ini 0: its carplay.ini is already 1440 / 1280 wide in every section (as 007's)
  { "ID5_1807-490-1809H Build 29", "1807-490 Build 29",
    /* touchFn, ctlSetFn, ctlProxy, playFn, playObj */ 0x43ef54, 0x1fd9fe4, 0x4e60, 0x1fd9f44, 0x52b0,
    /* tdFirst, tdEnd, tdTime, tdOrigin */             4, 8, 0x14, 0x18,
    /* tilt */ kTilt1807, sizeof kTilt1807 / sizeof kTilt1807[0],
    /* fs */   kFsCode1807, sizeof kFsCode1807 / sizeof kFsCode1807[0],
    /* pbw, pbwBmw, ini */ 1, 1, 1 },     // as 006_017_006, whose code it is
};
// clang-format on
const Build *g_build;  // 0 = unknown build: menu only, nothing is written into the HMI

const char *const kVersion = "/opt/hmi/ID5/data/ro/version.txt";
bool contains(const char *s, const char *w) {
  for (; *s; s++) {
    int k = 0;
    while (w[k] && s[k] == w[k])
      k++;
    if (!w[k])
      return true;
  }
  return false;
}
// build.tab: the installer's scan of an HMI build that is not in kBuilds (hmi_scan in carplay-advanced.sh, from HmiMain3D itself).
// It is used only when its first line ("hmi <version line>") is the running HMI's version line; every word is still compared with
// its expected original before it is written (patchWords), so a wrong scan changes nothing. Lines: "<name> <hex>" for the Build
// values, "tilt|fs <addr> <orig> <new>" for the patch words, "#" comments.
const char *const kBuildTab = "/var/opt/hmi/data/rw/Plugins/CarPlayMenu/build.tab";
Build g_tab;
Word g_tabTilt[40], g_tabFs[16];
char g_tabText[4096];

const char *hexWord(const char *p, u32 *out) {
  while (*p == ' ')
    p++;
  u32 n = 0;
  int k = 0;
  for (;; p++, k++) {
    int d = *p >= '0' && *p <= '9' ? *p - '0' : *p >= 'a' && *p <= 'f' ? *p - 'a' + 10 : -1;
    if (d < 0)
      break;
    n = n * 16 + (u32)d;
  }
  *out = n;
  return k ? p : 0;
}
u32 strLen(const char *s) {
  u32 n = 0;
  while (s[n])
    n++;
  return n;
}
bool startsWith(const char *s, const char *w) {
  while (*w)
    if (*s++ != *w++)
      return false;
  return true;
}
bool loadBuildTab(const char *version) {
  int fd = open(kBuildTab, 0);
  if (fd < 0)
    return false;
  long n = read(fd, g_tabText, sizeof g_tabText - 1);
  close(fd);
  if (n <= 0)
    return false;
  g_tabText[n] = 0;
  static const char *const kNames[] = { "touchFn",  "ctlSetFn", "ctlProxy", "playFn", "playObj", "tdFirst",
                                        "tdEnd",    "tdTime",   "tdOrigin", "pbw",    "pbwBmw",  "ini" };
  u32 *const fields[] = { &g_tab.touchFn, &g_tab.ctlSetFn, &g_tab.ctlProxy, &g_tab.playFn, &g_tab.playObj, &g_tab.tdFirst,
                          &g_tab.tdEnd,   &g_tab.tdTime,   &g_tab.tdOrigin, &g_tab.pbw,    &g_tab.pbwBmw,  &g_tab.ini };
  u32 seen = 0, nt = 0, nf = 0;
  bool hmiOk = false, bad = false;
  for (char *l = g_tabText; *l && !bad;) {
    char *e = l;
    while (*e && *e != '\n')
      e++;
    char *next = *e ? e + 1 : e;
    *e = 0;
    if (startsWith(l, "hmi ")) {
      const char *a = l + 4, *b = version;
      while (*a && *a == *b)
        a++, b++;
      hmiOk = !*a && !*b;
    } else if (startsWith(l, "tilt ") || startsWith(l, "fs ")) {
      bool tilt = l[0] == 't';
      Word w;
      const char *p = hexWord(l + (tilt ? 5 : 3), &w.addr);
      p = p ? hexWord(p, &w.orig) : 0;
      p = p ? hexWord(p, &w.neu) : 0;
      if (!p || (tilt ? nt >= sizeof g_tabTilt / sizeof g_tabTilt[0] : nf >= sizeof g_tabFs / sizeof g_tabFs[0]))
        bad = true;
      else if (tilt)
        g_tabTilt[nt++] = w;
      else
        g_tabFs[nf++] = w;
    } else if (*l && *l != '#') {
      u32 i = 0;
      while (i < sizeof kNames / sizeof kNames[0] && !(startsWith(l, kNames[i]) && l[strLen(kNames[i])] == ' '))
        i++;
      if (i == sizeof kNames / sizeof kNames[0] || !hexWord(l + strLen(kNames[i]), fields[i]))
        bad = true;
      else
        seen |= 1u << i;
    }
    l = next;
  }
  char b[240];
  if (bad || !hmiOk || seen != (1u << (sizeof kNames / sizeof kNames[0])) - 1) {
    snprintf(b, sizeof b, "CarPlayMenu: build.tab not used (%s)", bad ? "unreadable line" : !hmiOk ? "for another HMI build" : "values missing");
    logLine(b);
    return false;
  }
  g_tab.id = version;
  g_tab.tag = "scanned (build.tab)";
  g_tab.tilt = nt ? g_tabTilt : 0;
  g_tab.tiltN = nt;
  g_tab.fs = nf ? g_tabFs : 0;
  g_tab.fsN = nf;
  return true;
}

void detectBuild() {
  static char v[160];   // g_tab.id points here when build.tab is used
  int fd = open(kVersion, 0);
  long n = fd >= 0 ? read(fd, v, sizeof v - 1) : -1;
  if (fd >= 0)
    close(fd);
  if (n < 0)
    n = 0;
  v[n] = 0;
  for (long i = 0; i < n; i++)
    if (v[i] == '\n' || v[i] == '\r') {
      v[i] = 0;
      break;
    }
  g_build = 0;
  for (u32 i = 0; i < sizeof kBuilds / sizeof kBuilds[0]; i++)
    if (contains(v, kBuilds[i].id))
      g_build = &kBuilds[i];
  if (!g_build && loadBuildTab(v))
    g_build = &g_tab;
  char b[240];
  if (g_build)
    snprintf(b, sizeof b, "CarPlayMenu: HMI build %s (%s)", g_build->tag, v);
  else
    snprintf(b, sizeof b, "CarPlayMenu: HMI build '%s' unknown: menu only, nothing is patched", v);
  logLine(b);
}

#define PROT_RW              0x300
#define PROT_RWX             0x700
#define MAP_PRIV_ANON        0x80002
#define MAP_PRIV_ANON_FIXED  0x80012
#define MS_INVALIDATE_ICACHE 0x10

bool writePage(u32 pg, const Word *w, u32 n) {
  u8 *tmp = (u8 *)mmap(0, 0x1000, PROT_RW, MAP_PRIV_ANON, -1, 0);
  if ((long)tmp == -1) {
    logLine("CarPlayMenu: patch: mmap tmp failed");
    return false;
  }
  memcpy(tmp, (void *)pg, 0x1000);
  for (u32 i = 0; i < n; i++)
    if ((w[i].addr & ~0xfffu) == pg)
      *(u32 *)(tmp + (w[i].addr & 0xfff)) = w[i].neu;
  void *r = mmap((void *)pg, 0x1000, PROT_RWX, MAP_PRIV_ANON_FIXED, -1, 0);
  if ((long)r == -1) {
    munmap(tmp, 0x1000);
    logLine("CarPlayMenu: patch: mmap fixed failed");
    return false;
  }
  memcpy((void *)pg, tmp, 0x1000);
  munmap(tmp, 0x1000);
  msync((void *)pg, 0x1000, MS_INVALIDATE_ICACHE);
  return true;
}
// Checks all originals (a word that already has the new value counts as done); nothing is written if any differs.
bool patchWords(const char *name, const Word *w, u32 n) {
  char b[160];
  for (u32 i = 0; i < n; i++) {
    u32 cur = *(volatile u32 *)w[i].addr;
    if (cur != w[i].orig && cur != w[i].neu) {
      snprintf(b, sizeof b, "CarPlayMenu: %s: word at %x is %x, expected %x: other HMI build, nothing written", name, w[i].addr,
               cur, w[i].orig);
      logLine(b);
      return false;
    }
  }
  u32 done[16];
  u32 nd = 0;
  for (u32 i = 0; i < n; i++) {
    u32 pg = w[i].addr & ~0xfffu, k = 0;
    while (k < nd && done[k] != pg)
      k++;
    if (k < nd)
      continue;
    if (nd == 16 || !writePage(pg, w, n))
      return false;
    done[nd++] = pg;
  }
  snprintf(b, sizeof b, "CarPlayMenu: %s: %u words written", name, n);
  logLine(b);
  return true;
}

// ---- controller touchpad ("Enable touchpad" and its options) --------------------------------------------------------------------
// CCarPlayActivity::handleTouchInput (0x43c02c) gets the CTouchData of the controller's touchpad (origin 2/3) and sends it to CarPlay as
// CarPlayTouchPadInput. With "Enable touchpad" (OPT_PAD) the hook decides per gesture (from the first finger down to the last one up)
// what goes to CarPlay:
//   * one finger goes on to CarPlay's touchpad (declared in Connectivity's carplay.ini, iniwide.h); with the test switch touchpad_tilts it
//     scrolls instead: every kStep of slide from the anchor is a tilt in the dominant direction, already while moving, and the anchor
//     moves along. The tilt goes out through the same send handleControllerInput uses (CAuxIn_CarPlayControllerInput,
//     0x1fd0d8c: proxy, rotation, press, back, up, down, left, right, voice).
//   * "Tap touchpad as click" (OPT_TAP): a short one-finger tap = press (CarPlay's touchpad has no select).
//   * "Two fingers" (OPT_TWO): two-finger slides (their centre) = tilts, a short two-finger tap = back.
//   * test switch media_gestures (without "Two fingers"): two fingers up/down change the volume every kVolStep while sliding
//     (AudioMaster VolumeActual over MOST, hud.h); right/left, once per gesture, next/previous track (the
//     CAuxIn_iAP2PlaybackControl request to the iPhone that the HMI uses for the steering wheel's track buttons).
// Two fingers only become a slide if the centre moves more than the distance between them changes; otherwise it is a pinch and goes to
// CarPlay as a two-finger touchpad (original code + libcppinch.so in Connectivity; in the car the controller does not report the second
// finger's position, so this does not happen). Screen touches (origin 1) and the touchpad without "Enable touchpad" go to the original code.
// Per build (Build): touchFn = CCarPlayActivity::handleTouchInput(this, CTouchData**); ctlSetFn = CPxyAuxiliaryInput::
// CAuxIn_CarPlayControllerInput "Set", at *(activity + 0xb0) + ctlProxy (as in handleControllerInput); playFn =
// CAuxIn_iAP2PlaybackControl "StartResult"(u8 code), at *(activity + 0xb0) + playObj (CDevExternalDevicesSkipDevice: +0x52b0).
const int kStep = 64;     // slide per tilt, of 0..511
const int kVolStep = 40;  // vertical two-finger slide per volume step
const int kTrack = 90;    // horizontal two-finger slide to change track
const int kDecide = 24;   // movement before deciding between slide and pinch
const u32 kTapMs = 350;   // tap: shorter than this and without moving kDecide

typedef void (*TouchFn)(void *, void **);
typedef void (*CtlSetFn)(void *, u32 rot, u32 press, u32 back, u32 up, u32 down, u32 left, u32 right, u32 voice);
typedef int (*PlayFn)(void *, u32 code);
TouchFn g_touchOrig;
bool g_touchHooked;

struct Finger {
  bool on;
  int x0, y0, x, y;
};
Finger g_fingers[2];
enum Mode {
  M_NONE,
  M_ONE,
  M_UNDECIDED,
  M_PINCH,
  M_ARROWS,
  M_VOLUME,
  M_TRACK,
  M_PASS
};
struct Gesture {
  bool active;
  u32 t0;
  int maxF, first;
  bool moved;
  int travel;
  int ax, ay;
  Mode two;
  bool fwd;
  int dist0;
};  // first: id of the 1st finger
Gesture g_gesture;

void ctlSend(void *act, u32 rot, int dir, u32 on, u32 press = 0, u32 back = 0) {
  void *proxy = (void *)(*(u32 *)((u8 *)act + 0xb0) + g_build->ctlProxy);
  u32 d[4] = { 0, 0, 0, 0 };
  if (dir >= 0)
    d[dir] = on;
  ((CtlSetFn)g_build->ctlSetFn)(proxy, rot, press, back, d[0], d[1], d[2], d[3], 0);
}
void ctlDirection(void *act, int dir) {  // 0 up, 1 down, 2 left, 3 right
  static const char *const nm[4] = { "up", "down", "left", "right" };
  char b[80];
  snprintf(b, sizeof b, "CarPlayMenu: touchpad -> %s", nm[dir]);
  dlogLine(b);
  ctlSend(act, 0, dir, 1);
  ctlSend(act, 0, dir, 0);
}
void ctlButton(void *act, bool back) {
  dlogLine(back ? "CarPlayMenu: touchpad two-finger tap -> back" : "CarPlayMenu: touchpad tap -> select");
  if (back) {
    ctlSend(act, 0, -1, 0, 0, 1);
    ctlSend(act, 0, -1, 0, 0, 0);
  } else {
    ctlSend(act, 0, -1, 0, 1, 0);
    ctlSend(act, 0, -1, 0, 0, 0);
  }
}
void playControl(void *act, bool next) {  // track button: press (0x80 | code) and release (code); 2 next, 3 previous
  void *obj = (void *)(*(u32 *)((u8 *)act + 0xb0) + g_build->playObj);
  u32 c = next ? 2 : 3;
  dlogLine(next ? "CarPlayMenu: media gesture -> next track" : "CarPlayMenu: media gesture -> previous track");
  ((PlayFn)g_build->playFn)(obj, 0x80 | c);
  ((PlayFn)g_build->playFn)(obj, c);
}
void mediaVolume(int steps);  // hud.h: AudioMaster VolumeActual Increment / Decrement
int absInt(int v) {
  return v < 0 ? -v : v;
}
// direction of a slide (dx, dy): 0 up, 1 down, 2 left, 3 right
int dirOf(int dx, int dy) {
  return absInt(dx) > absInt(dy) ? (dx > 0 ? 3 : 2) : (dy > 0 ? 1 : 0);
}

void padWrite(const Finger *f);
// Calls the original code with each finger's state changed: from -> to (0 = all) — "move" becomes "down" in the first send of a gesture
// that starts in the middle, and all become "up" (3) when the gesture stops going to CarPlay.
void origWith(void *self, void **ref, u8 from, u8 to) {
  u8 *td = (u8 *)*ref, *e = *(u8 **)(td + g_build->tdEnd);
  u8 saved[2] = { 0, 0 };
  int k = 0;
  for (u8 *q = *(u8 **)(td + g_build->tdFirst); q && q + 10 <= e && k < 2; q += 10, k++) {
    saved[k] = q[7];
    if (!from || q[7] == from)
      q[7] = to;
  }
  g_touchOrig(self, ref);
  k = 0;
  for (u8 *q = *(u8 **)(td + g_build->tdFirst); q && q + 10 <= e && k < 2; q += 10, k++)
    q[7] = saved[k];
}

// The first event after the hook goes to the log with the start of the CTouchData, to check the build's offsets in a car.
void logTouchHeader(const u8 *td) {
  static bool done;
  if (done || !td)
    return;
  done = true;
  const u32 *w = (const u32 *)td;
  char b[200];
  snprintf(b, sizeof b, "CarPlayMenu: touch data (%s): %x %x %x %x %x %x %x %x", g_build->tag, w[0], w[1], w[2], w[3], w[4], w[5],
           w[6], w[7]);
  logLine(b);
}

// Test switch touch_log: the first 120 touchpad events after the HMI starts go to the log raw (origin, time, entry bytes), to read
// how the car's controller reports one and two fingers.
void logTouchRaw(const u8 *td) {
  static int left = -1;
  if (left < 0) {
    char p[128];
    snprintf(p, sizeof p, "%s/touch_log", kCfgDir);
    left = flagGet(p) ? 120 : 0;
  }
  if (left <= 0 || !td)
    return;
  left--;
  const u8 *f = *(u8 *const *)(td + g_build->tdFirst), *e = *(u8 *const *)(td + g_build->tdEnd);
  long n = (f && e > f) ? (long)(e - f) : 0;
  if (n > 48)
    n = 48;
  char b[200];
  int o = snprintf(b, sizeof b, "CarPlayMenu: touch raw org %u t %u n %ld:", *(const u32 *)(td + g_build->tdOrigin),
                   *(const u32 *)(td + g_build->tdTime), (long)((f && e > f) ? e - f : 0));
  for (long i = 0, k = 0; i < n && o < (int)sizeof b - 4; i++, k = k == 9 ? 0 : k + 1)  // a space before each 10-byte entry
    o += snprintf(b + o, sizeof b - o, "%s%02x", k ? "" : " ", f[i]);
  logLine(b);
}

void touchHook(void *self, void **ref) {
  u8 *td = ref ? (u8 *)*ref : 0;
  logTouchHeader(td);
  logTouchRaw(td);
  u32 origin = td ? *(u32 *)(td + g_build->tdOrigin) : 0;
  bool pad = g_options[OPT_PAD].on, tapClick = g_options[OPT_TAP].on, two = g_options[OPT_TWO].on, media = g_media && !two;
  if (!pad || (origin != 2 && origin != 3)) {
    g_touchOrig(self, ref);
    return;
  }
  u32 now = *(u32 *)(td + g_build->tdTime);  // time of the touch (ms), from the CTouchData
  Gesture &gesture = g_gesture;
  u8 *f = *(u8 **)(td + g_build->tdFirst), *e = *(u8 **)(td + g_build->tdEnd);
  int fingersBefore = g_fingers[0].on + g_fingers[1].on;  // fingers before this event: the last movement may come with the release
  // finger: u16 x, u16 y, u16 z, u8 type, u8 state (1 down, 2 move, 3 up), u8 id. In the car (HMI 1703, touch_log 2026-11-12) the
  // second finger comes without a position: x = y = z = 0xffff and the same id 0 as the first; it counts as finger 2 resting on finger 1
  // (the two-finger slide moves with the first one's point; a pinch cannot be measured).
  for (int k = 0; f && f + 10 <= e; f += 10, k++) {
    u32 id = f[8];
    int x = *(u16 *)f, y = *(u16 *)(f + 2);
    u8 st = f[7];
    bool blind = x == 0xffff && y == 0xffff;
    if (blind) {
      if (k == 0)
        continue;
      id = 1;
      x = g_fingers[0].x;
      y = g_fingers[0].y;
    }
    if (id > 1)
      continue;
    Finger &g = g_fingers[id];
    if (st == 1 || (st == 2 && !g.on)) {
      g.on = true;
      g.x0 = g.x = x;
      g.y0 = g.y = y;
    } else if (st == 2) {
      g.x = x;
      g.y = y;
    } else {
      g.on = false;
      g.x = x;
      g.y = y;
    }
  }
  int fingersDown = g_fingers[0].on + g_fingers[1].on;
  if (fingersDown && !gesture.active) {  // start of the gesture
    gesture.active = true;
    gesture.t0 = now;
    gesture.maxF = 0;
    gesture.moved = false;
    gesture.travel = 0;
    gesture.two = M_NONE;
    gesture.fwd = false;
    gesture.first = g_fingers[0].on ? 0 : 1;
    gesture.ax = g_fingers[gesture.first].x;
    gesture.ay = g_fingers[gesture.first].y;
  }
  bool oneMine = g_padTilts && !two;  // one finger: our tilts (touchpad_tilts); otherwise it goes to CarPlay as touchpad
  if (fingersDown > gesture.maxF) {
    gesture.maxF = fingersDown;
    if (fingersDown == 2) {  // the second finger came: anchor at the centre, starting distance for the pinch
      gesture.ax = (g_fingers[0].x + g_fingers[1].x) / 2;
      gesture.ay = (g_fingers[0].y + g_fingers[1].y) / 2;
      gesture.dist0 = absInt(g_fingers[0].x - g_fingers[1].x) + absInt(g_fingers[0].y - g_fingers[1].y);
      gesture.two = M_UNDECIDED;
      if (gesture.fwd) {
        origWith(self, ref, 0, 3);
        gesture.fwd = false;
      }  // the finger that went to CarPlay leaves; two fingers wait for the decision
    }
  }
  bool lift = fingersDown < fingersBefore;  // the final position of the finger that lifted still counts (an idle HMI merges events)
  if (gesture.maxF == 1 && (fingersDown == 1 || (lift && fingersBefore == 1))) {  // ---- one finger ----
    const Finger &a = g_fingers[gesture.first];
    gesture.travel =
        absInt(a.x - a.x0) + absInt(a.y - a.y0) > gesture.travel ? absInt(a.x - a.x0) + absInt(a.y - a.y0) : gesture.travel;
    if (oneMine) {
      int dx = a.x - gesture.ax, dy = a.y - gesture.ay;
      if (absInt(dx) >= kStep || absInt(dy) >= kStep) {
        ctlDirection(self, dirOf(dx, dy));
        gesture.ax = a.x;
        gesture.ay = a.y;
        gesture.moved = true;
      }
    } else {
      g_touchOrig(self, ref);
      gesture.fwd = fingersDown > 0;
    }
  } else if (gesture.maxF == 2 && (fingersDown == 2 || (lift && fingersBefore == 2))) {  // ---- two fingers ----
    int cx = (g_fingers[0].x + g_fingers[1].x) / 2, cy = (g_fingers[0].y + g_fingers[1].y) / 2, dx = cx - gesture.ax,
        dy = cy - gesture.ay;
    int dd = absInt(g_fingers[0].x - g_fingers[1].x) + absInt(g_fingers[0].y - g_fingers[1].y) - gesture.dist0;
    if (gesture.two == M_UNDECIDED && (absInt(dx) >= kDecide || absInt(dy) >= kDecide || absInt(dd) >= kDecide)) {
      bool slide = absInt(dx) + absInt(dy) > absInt(dd);
      if (!slide)
        gesture.two = M_PINCH;
      else if (two)
        gesture.two = M_ARROWS;
      else if (media)
        gesture.two = absInt(dx) > absInt(dy) ? M_TRACK : M_VOLUME;
      else
        gesture.two = M_PASS;
      gesture.moved = true;
      if (gesture.two == M_PINCH)
        dlogLine("CarPlayMenu: touchpad two fingers -> pinch to CarPlay");
      if (gesture.two == M_PASS)
        dlogLine("CarPlayMenu: touchpad two fingers -> passed to CarPlay");
    }
    if (gesture.two == M_PINCH || gesture.two == M_PASS) {
      if (gesture.fwd)
        g_touchOrig(self, ref);
      else if (!lift) {
        origWith(self, ref, 2, 1);
        gesture.fwd = true;
      }
    } else if (gesture.two == M_ARROWS) {
      if (absInt(dx) >= kStep || absInt(dy) >= kStep) {
        ctlDirection(self, dirOf(dx, dy));
        gesture.ax = cx;
        gesture.ay = cy;
      }
    } else if (gesture.two == M_VOLUME) {
      if (absInt(dy) >= kVolStep) {
        int n = dy / kVolStep;
        mediaVolume(-n);
        gesture.ay += n * kVolStep;
      }  // up (smaller y) = louder
    } else if (gesture.two == M_TRACK) {
      if (absInt(dx) >= kTrack) {
        playControl(self, dx > 0);
        gesture.two = M_NONE;
      }  // once per gesture
    }
  } else if (gesture.fwd)
    g_touchOrig(self, ref);              // a finger leaving a gesture that went to CarPlay
  if (!fingersDown && gesture.active) {  // ---- end of the gesture ----
    gesture.active = false;
    bool tap = !gesture.moved && now - gesture.t0 < kTapMs && gesture.travel < kDecide &&
               (gesture.two == M_UNDECIDED || gesture.two == M_NONE);
    if (tap && gesture.maxF == 2 && two)
      ctlButton(self, true);
    else if (tap && gesture.maxF == 1 && (tapClick || oneMine))
      ctlButton(self, false);  // CarPlay's touchpad has no select (car)
    if (gesture.fwd)
      gesture.fwd = false;
  }
  padWrite(g_fingers);  // both fingers for libcppinch.so (pinch in Connectivity)
}

// ---- knob directions ------------------------------------------------------------------------------------------------------------
// Up/down/left/right never reach the iPhone through the HMI's controller message: Connectivity turns it into a KnobEvent without
// directions (button type, rotation, pressed), and the knob HID has X/Y only with [KnobInput] NudgeSupport (iniwide.h). Found in the car
// (HMI ID5_1703-490) and the same in 006_017_006. So the send function (CAuxIn_CarPlayControllerInput "Set", g_build->ctlSetFn) is hooked:
// every direction there — the controller tilts once the carplay_tilt patch routes them here, and the touchpad gestures (ctlSend) —
// goes to /dev/shmem/carplaymenu-knob, where libcppinch.so in Connectivity turns it into CCarplayServiceMgr::setKnobEvt(..., x, y, 0)
// (src/pinch.c); the HMI's own call goes on with the directions cleared (they came out as "select" otherwise).
const char *const kKnob = "/dev/shmem/carplaymenu-knob";
void knobWrite(int x, int y, u32 released = 0) {  // struct knob in pinch.c; "ms" carries the flag: 1 = the direction x, y let go
  struct {
    u32 magic, seq, ms;
    int x, y;
  } r;
  static u32 seq;
  r.magic = 0x4b4e4231u;
  r.seq = ++seq;
  r.ms = released;
  r.x = x;
  r.y = y;
  int fd = open(kKnob, O_WRONLY | O_CREAT | O_TRUNC, 0666);
  if (fd < 0)
    return;
  long w = write(fd, &r, sizeof r);
  (void)w;
  close(fd);
}
CtlSetFn g_ctlOrig;
bool g_ctlHooked;
// A call without a direction after one is its release: written with the flag, so libcppinch can repeat a held tilt until then (its
// test switch knob_repeat); the direction goes with it, in case the press was overwritten before libcppinch read it (the touchpad
// sends both at once). The test switch ctl_log logs every call (to see what the controller sends while a tilt is held).
bool g_ctlHeld;
int g_ctlX, g_ctlY;
void controllerHook(void *proxy, u32 rot, u32 press, u32 back, u32 up, u32 down, u32 left, u32 right, u32 voice) {
  static int logLeft = -1;
  if (logLeft < 0) {
    char p[128];
    snprintf(p, sizeof p, "%s/ctl_log", kCfgDir);
    logLeft = flagGet(p) ? 200 : 0;
  }
  if (logLeft > 0) {
    logLeft--;
    char b[120];
    snprintf(b, sizeof b, "CarPlayMenu: ctl #%d rot=%d press=%u back=%u up=%u down=%u left=%u right=%u voice=%u", 200 - logLeft,
             (int)rot, press, back, up, down, left, right, voice);
    logLine(b);
  }
  if (up || down || left || right) {
    int x = right ? 1 : left ? -1 : 0, y = down ? 1 : up ? -1 : 0;
    knobWrite(x, y);
    g_ctlHeld = true;
    g_ctlX = x;
    g_ctlY = y;
    char b[64];
    snprintf(b, sizeof b, "CarPlayMenu: knob direction x=%d y=%d", x, y);
    dlogLine(b);
  } else if (g_ctlHeld) {
    knobWrite(g_ctlX, g_ctlY, 1);
    g_ctlHeld = false;
  }
  if (rot || press || back || voice || !(up || down || left || right))  // a direction alone is not passed on
    g_ctlOrig(proxy, rot, press, back, 0, 0, 0, 0, voice);
}
// Entry hook: the first two instructions (push {r4-r8,fp,lr}; add fp,sp,#0x18 in both builds) go to a trampoline.
bool installCtlHook() {
  if (g_ctlHooked)
    return true;
  if (!g_build) {
    logLine("CarPlayMenu: knob: unknown HMI build, not hooked");
    return false;
  }
  u32 fn = g_build->ctlSetFn, *p = (u32 *)fn;
  if (p[0] != 0xe92d49f0 || p[1] != 0xe28db018) {
    logLine("CarPlayMenu: knob: controller send not found (other HMI build), not hooked");
    return false;
  }
  u32 *t = (u32 *)mmap(0, 0x1000, PROT_RWX, MAP_PRIV_ANON, -1, 0);
  if ((long)t == -1) {
    logLine("CarPlayMenu: knob: mmap failed");
    return false;
  }
  t[0] = p[0];
  t[1] = p[1];
  t[2] = 0xe51ff004;
  t[3] = fn + 8;
  msync(t, 0x1000, MS_INVALIDATE_ICACHE);
  g_ctlOrig = (CtlSetFn)(void *)t;
  Word w[2] = { { fn, 0xe92d49f0, 0xe51ff004 }, { fn + 4, 0xe28db018, (u32)(void *)&controllerHook } };
  g_ctlHooked = patchWords("knob directions hook", w, 2);
  return g_ctlHooked;
}

bool installTouchHook() {
  if (g_touchHooked)
    return true;
  if (!g_build) {
    logLine("CarPlayMenu: touchpad: unknown HMI build, not hooked");
    return false;
  }
  const u32 kTouchFn = g_build->touchFn;
  u32 *p = (u32 *)kTouchFn;
  if (p[0] != 0xe92d4ff0 || p[1] != 0xe28db020 || *(u32 *)g_build->ctlSetFn != 0xe92d49f0 ||
      *(u32 *)g_build->playFn != 0xe92d4870) {
    logLine("CarPlayMenu: touchpad: handleTouchInput / controller send not found (other HMI build), not hooked");
    return false;
  }
  u32 *t = (u32 *)mmap(0, 0x1000, PROT_RWX, MAP_PRIV_ANON, -1, 0);  // trampoline: the 2 original instructions and the jump back
  if ((long)t == -1) {
    logLine("CarPlayMenu: touchpad: mmap failed");
    return false;
  }
  t[0] = p[0];
  t[1] = p[1];
  t[2] = 0xe51ff004;
  t[3] = kTouchFn + 8;  // ldr pc,[pc,#-4]
  msync(t, 0x1000, MS_INVALIDATE_ICACHE);
  g_touchOrig = (TouchFn)(void *)t;
  Word w[2] = { { kTouchFn, 0xe92d4ff0, 0xe51ff004 }, { kTouchFn + 4, 0xe28db020, (u32)(void *)&touchHook } };
  g_touchHooked = patchWords("touchpad hook", w, 2);
  return g_touchHooked;
}

}  // namespace
#include "pbwpatch.h"
#include "iniwide.h"
#include "hud.h"
extern "C" int pthread_detach(int);  // v1.5.03: was declared by cprestart.h (Restart CarPlay, taken out)
namespace {

bool touchAny() {
  return g_options[OPT_PAD].on;
}  // the touchpad options act only with "Enable touchpad"
// "Media gestures", volume: the same request as a volume control on MOST, AudioMaster (0x20/00) VolumeActual (0x200) Increment /
// Decrement with the number of steps (u8, like the Increment sends of the HMI's CPxyAudioMaster proxy), through hud.h's MOST client.
void mediaVolume(int steps) {
  if (!steps)
    return;
  char b[80];
  snprintf(b, sizeof b, "CarPlayMenu: media gesture -> volume %s%d", steps > 0 ? "+" : "", steps);
  dlogLine(b);
  if (!hud::volume(steps))
    logLine("CarPlayMenu: media gesture: AudioMaster not reachable on MOST");
}

// The size the iPhone draws comes from Connectivity's carplay.ini (section 750_480 on the MINI, 711_480 with display resolution 1; the same
// file in 006_017_006 and 1703): without changing it, the 750 px video would be stretched over the 1180 slot. A copy with both sections at
// 1184 (Width, PhysicalWidth 194; dstw 1180: the iPhone declines 1180, iniwide.h) is linked over it (ln -sP); Connectivity reads it when
// it starts (restart.sh restarts the CONN_MOCCA package; boot.sh makes the link again). On a BMW the sections are 900_540 (10.25") and
// 800_480 (8.8"), made 1440 x 540 and 1280 x 480: the whole screen, as the common layout's full-width slot.
const char *const kIni = "/opt/conn/data/carplay/carplay.ini";
const char *const kIniFs = "/var/opt/hmi/data/rw/carplaymenu/carplay.ini";
bool fsAvailable();
bool g_fsOk;  // fullscreenOn() put the wide layout in place (or the HMI's own full-width slot is there)
bool brandMini();
bool knobDirs() {
  return g_options[OPT_KNOB].on || touchAny();
}  // the knob directions are used (tilts or touchpad gestures)
bool needConn() {
  return knobDirs() || g_options[OPT_ZOOM].on;
}  // Connectivity with libcppinch.so (directions, rotation as zoom)
// Connectivity's working copy (ini::patchConn): what CarPlay reads, once, when Connectivity starts; boot.sh links the plugin's copy
// before that. The template copy below stays for the case Connectivity writes the working copy anew (coding change).
const char *const kConn = "/var/opt/conn/carplay/carplay.ini";
const char *const kConnFs = "/var/opt/hmi/data/rw/carplaymenu/carplay-conn.ini";
// a number in a test switch file (e.g. touchpad_mm "80"), def if absent or out of lo..hi
u32 flagNum(const char *path, u32 def, u32 lo, u32 hi) {
  int fd = open(path, 0);
  if (fd < 0)
    return def;
  char b[16];
  long n = read(fd, b, sizeof b - 1);
  close(fd);
  u32 v = 0;
  bool any = false;
  for (long i = 0; i < n && b[i] >= '0' && b[i] <= '9' && v < 100000; i++) {
    v = v * 10 + (u32)(b[i] - '0');
    any = true;
  }
  return any && v >= lo && v <= hi ? v : def;
}
bool connIniApply(bool wide, bool nudge, bool pad, bool ts) {
  pathmgr_unlink(kConn);  // reads Connectivity's own file
  if (!wide && !nudge && !pad && !ts) {
    unlink(kConnFs);
    logLine("CarPlayMenu: Connectivity's carplay.ini: original");
    return true;
  }
  int fd = open(kConn, 0);
  if (fd < 0) {
    unlink(kConnFs);
    logLine("CarPlayMenu: Connectivity's carplay.ini not there (yet)");
    return false;
  }
  const u32 cap = 64 * 1024;
  u8 *b = (u8 *)malloc(cap), *o = (u8 *)malloc(cap + 512);
  u32 n = 0, m = 0;
  long r;
  while (b && o && n < cap && (r = read(fd, b + n, cap - n)) > 0)
    n += (u32)r;
  close(fd);
  // the touchpad's size for the iPhone, which scales a slide by it ("Touchpad sensitivity"; 50 and 100 mm felt slow in the car, 250 better)
  u32 mm = padMm();
  char ps[200];
  snprintf(ps, sizeof ps, ini::kConnPad, mm, mm);
  // test switch screen_size "<width> <height> <mm wide> <mm high>" (with Full-screen): what the iPhone is told, for size tries
  char sw[24], sh[24], spw[32], sph[32];
  const char *scr[4] = { 0, 0, 0, 0 };
  char sl[64] = "";
  const char *ww = "Width=1184";  // the full-screen width patchConn used
  {
    u32 v[4] = { 0, 0, 0, 0 };
    int k = 0;
    int fd = open("/var/opt/hmi/data/rw/carplaymenu/screen_size", 0);
    if (fd >= 0) {
      char t[64];
      long r = read(fd, t, sizeof t - 1);
      close(fd);
      for (long j = 0; j < r && k < 4; j++)
        if (t[j] >= '0' && t[j] <= '9') {
          v[k] = v[k] * 10 + (u32)(t[j] - '0');
          if (j + 1 == r || t[j + 1] < '0' || t[j + 1] > '9')
            k++;
        }
    }
    if (k >= 1 && v[0] >= 320 && v[0] <= 4096) {
      snprintf(sw, sizeof sw, "Width=%u", v[0]);
      scr[0] = sw;
    }
    if (k >= 2 && v[1] >= 240 && v[1] <= 2160) {
      snprintf(sh, sizeof sh, "Height=%u", v[1]);
      scr[1] = sh;
    }
    if (k >= 3 && v[2] >= 50 && v[2] <= 1000) {
      snprintf(spw, sizeof spw, "PhysicalWidth=%u", v[2]);
      scr[2] = spw;
    }
    if (k >= 4 && v[3] >= 20 && v[3] <= 1000) {
      snprintf(sph, sizeof sph, "PhysicalHeight=%u", v[3]);
      scr[3] = sph;
    }
    if (wide && k)
      snprintf(sl, sizeof sl, " screen_size %u x %u, %u x %u mm", v[0], v[1], v[2], v[3]);
  }
  if (b && o && n < cap)
    m = ini::patchConn(b, n, o, wide, nudge, pad ? ps : 0, ts, scr, &ww);
  if (m) {
    int w = open(kConnFs, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (w < 0 || write(w, o, m) != (long)m)
      m = 0;
    if (w >= 0)
      close(w);
  }
  free(b);
  free(o);
  if (!m) {
    unlink(kConnFs);
    logLine("CarPlayMenu: Connectivity's carplay.ini: not the expected sections, left as it is");
    return false;
  }
  if (pathmgr_symlink(kConnFs, kConn) != 0) {
    logLine("CarPlayMenu: Connectivity's carplay.ini: ln -sP failed");
    return false;
  }
  char lb[220];
  snprintf(lb, sizeof lb, "CarPlayMenu: Connectivity's carplay.ini linked:%s%s%s%s%s%s%s (read when Connectivity starts)",
           wide ? " " : "", wide ? ww + 6 : "", wide ? " wide" : "", sl, nudge ? " NudgeSupport" : "", pad ? " touchpad" : "",
           ts ? " touchscreen" : "");
  logLine(lb);
  if (pad) {
    snprintf(lb, sizeof lb, "CarPlayMenu: touchpad for CarPlay: 0..511, %u x %u mm, primary input", mm, mm);
    logLine(lb);
  }
  return true;
}
// The copies of carplay.ini for what is switched on: 1184 wide (fullscreen, on builds with ini 1 or the test switch fullscreen_ini),
// NudgeSupport (knob directions) and, in the working copy, the touchpad ("Enable touchpad") and the hidden touchscreen that "Enable
// rotation as zoom" pinches on. Nothing: the originals again.
bool iniApply() {
  // only with the wide layout in place: a full-width picture in the stock slot would be cut off (e.g. a scanned build whose layout
  // pbwpatch.h does not know)
  bool wide = g_options[OPT_FS].on && fsAvailable() && g_fsOk &&
              (g_build->ini || flagGet("/var/opt/hmi/data/rw/carplaymenu/fullscreen_ini"));
  bool nudge = knobDirs();
  connIniApply(wide, nudge, touchAny(), g_options[OPT_ZOOM].on);
  pathmgr_unlink(kIni);  // reads the original
  if (!wide && !nudge) {
    unlink(kIniFs);
    logLine("CarPlayMenu: carplay.ini: original");
    return true;
  }
  int fd = open(kIni, 0);
  if (fd < 0) {
    logLine("CarPlayMenu: carplay.ini not found");
    return false;
  }
  const u32 cap = 64 * 1024;
  u8 *b = (u8 *)malloc(cap), *o = (u8 *)malloc(cap + 64);
  u32 n = 0, m = 0;
  long r;
  while (b && o && n < cap && (r = read(fd, b + n, cap - n)) > 0)
    n += (u32)r;
  close(fd);
  if (b && o && n < cap)
    m = ini::patch(b, n, o, wide, nudge, !brandMini());
  if (m) {
    int w = open(kIniFs, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (w < 0 || write(w, o, m) != (long)m)
      m = 0;
    if (w >= 0)
      close(w);
  }
  free(b);
  free(o);
  if (!m) {
    unlink(kIniFs);
    logLine("CarPlayMenu: carplay.ini: not the expected sections, left as it is");
    return false;
  }
  if (pathmgr_symlink(kIniFs, kIni) != 0) {
    logLine("CarPlayMenu: carplay.ini: ln -sP failed");
    return false;
  }
  char lb[120];
  snprintf(lb, sizeof lb, "CarPlayMenu: carplay.ini linked:%s%s (Connectivity reads it when it starts)",
           !wide         ? ""
           : brandMini() ? " 1184 wide"
                         : " full width (900_540 1440, 800_480 1280)",
           nudge ? " NudgeSupport" : "");
  logLine(lb);
  return true;
}

// Which layout has the CarPlay state: MINI's own (mini/id5, kSsmPaths) or the HMI's common one (BMW, BMW i, Rolls-Royce;
// kSsmCommonPaths). The launcher exports the coded brand to the processes it starts (sloginfo "StarterPlugin: ENV: HMI_BRAND=02" on
// the MINI; the others by the order of the coding's va_HMI_BRAND values: 00 BMW, 01 BMW i, 03 Rolls-Royce, 04 BMW M, 05 J29; only 02
// seen in a car). The folder alone does not say it: which brand packages a unit carries follows its part number (the smaller-screen
// parts carry the MINI one whatever the car). Without the variable, a unit with the MINI layout counts as a MINI (the behaviour
// before BMW support).
u8 g_brand;  // 0 = not looked up yet, 1 = MINI, 2 = other
bool brandMini() {
  if (!g_brand) {
    const char *v = getenv("HMI_BRAND");
    char b[120];
    if (v && v[0] == '0' && v[1] >= '0' && v[1] <= '5' && !v[2]) {
      g_brand = v[1] == '2' ? 1 : 2;
      snprintf(b, sizeof b, "CarPlayMenu: brand HMI_BRAND=%s: %s layout", v, g_brand == 1 ? "MINI" : "common (BMW)");
    } else {
      int fd = open(kSsmPaths[0], 0);
      if (fd < 0)
        fd = open(kSsmPaths[1], 0);
      if (fd >= 0)
        close(fd);
      g_brand = fd >= 0 ? 1 : 2;
      snprintf(b, sizeof b, "CarPlayMenu: brand: HMI_BRAND %s, %s layout", v ? "has an unknown value" : "not set",
               g_brand == 1 ? "MINI layout present: MINI" : "no MINI layout: common (BMW)");
    }
    logLine(b);
  }
  return g_brand == 1;
}
// The layout patch of this build for this car's brand (0 = none)
u32 fsLayout() {
  return !g_build ? 0 : brandMini() ? g_build->pbw : g_build->pbwBmw;
}
bool fsAvailable() {
  return fsLayout() != 0;
}
// MINI: writes kSsmFs from the original MINI layout and links both MINI paths (kSsmPaths) to it. BMW: the same with the common layout
// (kSsmCommonFs, kSsmCommonPaths), or on 006_017_006 only checks that the common layout already has the full-width slot. The original
// is read without the links, removed first; the other brand's links and copy go.
bool fullscreenLayout();
bool fullscreenOn() {
  g_fsOk = fullscreenLayout();
  return g_fsOk;
}
bool fullscreenLayout() {
  if (!fsAvailable()) {
    logLine("CarPlayMenu: fullscreen: not available on this HMI build, nothing changed");
    return false;
  }
  bool mini = brandMini();
  const char *const *paths = mini ? kSsmPaths : kSsmCommonPaths;
  const char *fs = mini ? kSsmFs : kSsmCommonFs;
  u32 kind = fsLayout();
  for (int i = 0; i < 2; i++) {
    pathmgr_unlink(kSsmPaths[i]);
    pathmgr_unlink(kSsmCommonPaths[i]);
  }
  unlink(mini ? kSsmCommonFs : kSsmFs);
  {  // made again every time from the original: a plugin update changes it (1703: + the panel)
    int fd = -1;
    for (int i = 0; i < 2 && fd < 0; i++)
      fd = open(paths[i], 0);
    if (fd < 0) {
      logLine(mini ? "CarPlayMenu: fullscreen: MINI layout not found" : "CarPlayMenu: fullscreen: common layout not found");
      return false;
    }
    const u32 cap = mini ? 256 * 1024 : 1024 * 1024;  // the common layout: 223 KB (006), 429 KB (1703), 453 KB (1903)
    u8 *b = (u8 *)malloc(cap), *o = (u8 *)malloc(cap + 256);
    u32 n = 0;
    long r;
    while (b && o && n < cap && (r = read(fd, b + n, cap - n)) > 0)
      n += (u32)r;
    close(fd);
    if (!mini && kind == 1) {  // 006 / 1903: the HMI's own full-width slot, nothing to write
      bool ok = b && o && n < cap && (pbw::hasFullscreen006(b, n) || pbw::hasFullscreenNamed(b, n));
      free(b);
      free(o);
      unlink(fs);
      logLine(ok ? "CarPlayMenu: fullscreen: common layout has the full-width slot (IsCarPlayFullscreen), no layout change"
                 : "CarPlayMenu: fullscreen: not the common iDrive 5 layout of this HMI build, nothing changed");
      return ok;
    }
    u32 m = (b && o && n < cap) ? (!mini       ? (kind == 3 ? pbw::patchCommon1607(b, n, o) : pbw::patchCommon1703(b, n, o))
                                   : kind == 2 ? pbw::patchFixed(b, n, o)
                                               : pbw::patch(b, n, o))
                                : 0;
    if (m) {
      int w = open(fs, O_WRONLY | O_CREAT | O_TRUNC, 0644);
      if (w < 0 || write(w, o, m) != (long)m)
        m = 0;
      if (w >= 0)
        close(w);
    }
    // a layout keyed on IsCarPlayFullscreen needs the HMI's flag code (kind 1), which the build table (or the scan) did not give
    bool keyed = !m && !mini && b && n < cap && pbw::hasFullscreenNamed(b, n);
    free(b);
    free(o);
    if (!m) {
      unlink(fs);
      logLine(keyed  ? "CarPlayMenu: fullscreen: the common layout is keyed on IsCarPlayFullscreen, but no CARPLAY_FULLSCREEN flag "
                       "code is known for this HMI build, nothing changed"
              : mini ? "CarPlayMenu: fullscreen: not the MINI iDrive 5 layout of this HMI build, nothing changed"
                     : "CarPlayMenu: fullscreen: not the common iDrive 5 layout of this HMI build, nothing changed");
      return false;
    }
    logLine("CarPlayMenu: fullscreen: wide CarPlay layout written");
  }
  int linked = 0;
  for (int i = 0; i < 2; i++)
    linked += pathmgr_symlink(fs, paths[i]) == 0;
  if (!linked) {
    logLine("CarPlayMenu: fullscreen: ln -sP failed");
    return false;
  }
  logLine("CarPlayMenu: fullscreen: layout linked (HMI reads it when it starts)");
  return true;
}
// "Add route guidance to HUD", part 1: the iPhone only sends guidance to an accessory that declares it in its iAP2 identification. That is
// done by librghook.so (src/rghook.c) inside mm-ipod, the iAP2 process Connectivity starts: it puts the route guidance messages and a
// RouteGuidanceDisplayComponent into IdentificationInformation, asks for StartRouteGuidanceUpdates and writes what arrives to
// /dev/shmem/carplaymenu-routeguidance. To get into mm-ipod whoever starts it, /opt/conn/bin/carplay/mm-ipod is shadowed (ln -sP) by a script
// that puts librghook.so in front of LD_PRELOAD (it passes the other write() calls on) and runs a copy of the original binary. Applies at mm-ipod's next start.
const char *const kMmipod = "/opt/conn/bin/carplay/mm-ipod";
const char *const kMmipodBin = "/var/opt/hmi/data/rw/carplaymenu/bin/mm-ipod";  // same name: slay/pidin find it
const char *const kMmipodWrap = "/var/opt/hmi/data/rw/carplaymenu/mm-ipod";
const char *const kRghook = "/var/opt/hmi/data/rw/Plugins/CarPlayMenu/librghook.so";
long fileSize(const char *path) {  // -1 = no such file (or not readable)
  int fd = open(path, 0);
  if (fd < 0)
    return -1;
  long n = lseek(fd, 0, 2 /* SEEK_END */);
  close(fd);
  return n;
}
long elfSize(const char *path) {  // the size of an ELF file; -1 = none, or not ELF (a script: another installer's wrapper)
  int fd = open(path, 0);
  if (fd < 0)
    return -1;
  u8 m[4] = { 0, 0, 0, 0 };
  long k = read(fd, m, 4);
  long n = k == 4 && m[0] == 0x7f && m[1] == 'E' && m[2] == 'L' && m[3] == 'F' ? lseek(fd, 0, 2 /* SEEK_END */) : -1;
  close(fd);
  return n;
}
// The copy is made as <to>.tmp, checked against the original's size and only then renamed into place (1.4.4). Until then it was
// written under its own name: a power cut during the copy (1-2 MB) left a cut binary that was never copied again (only a missing copy
// was), so mm-ipod or Connectivity could not start while the option stayed on.
bool copyFile(const char *from, const char *to, unsigned mode) {
  char tmp[160];
  snprintf(tmp, sizeof tmp, "%s.tmp", to);
  int in = open(from, 0);
  if (in < 0)
    return false;
  int out = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, mode);
  if (out < 0) {
    close(in);
    return false;
  }
  static u8 b[16384];
  long r, total = 0;
  bool ok = true;
  while ((r = read(in, b, sizeof b)) > 0) {
    if (write(out, b, (unsigned long)r) != r) {
      ok = false;
      break;
    }
    total += r;
  }
  long want = lseek(in, 0, 2 /* SEEK_END */);
  close(in);
  close(out);
  if (!ok || r < 0 || total != want || fileSize(tmp) != want) {
    unlink(tmp);
    return false;
  }
  chmod(tmp, mode);
  if (rename(tmp, to) != 0) {
    unlink(tmp);
    return false;
  }
  return true;
}
// A system binary shadowed (ln -sP) by a script that puts a library of ours in front of LD_PRELOAD and runs a copy of the original
// (same name, for slay/pidin/starter). Applies at the process's next start; boot.sh makes the link again at every boot.
struct Shadow {
  const char *sys, *bin, *wrap, *preload, *pre, *label;
};
const Shadow kRouteGuidanceShadow = {
  kMmipod, kMmipodBin, kMmipodWrap, kRghook, "[ -d /var/iap ] || mkdir -p /var/iap\n", "route guidance: mm-ipod"
};
// "Remap iDrive touch panel", two-finger pinch: libcppinch.so (src/pinch.c) in Connectivity replaces CarPlay's touchpad HID
// with a two-finger one; the second finger comes from the file touchHook writes (kPad).
const Shadow kConnectivityShadow = { "/opt/conn/bin/Connectivity",
                                     "/var/opt/hmi/data/rw/carplaymenu/bin/Connectivity",
                                     "/var/opt/hmi/data/rw/carplaymenu/Connectivity",
                                     "/var/opt/hmi/data/rw/Plugins/CarPlayMenu/libcppinch.so",
                                     "",
                                     "touchpad pinch: Connectivity" };
bool shadowOn(const Shadow &s) {
  char b[200];
  if (!flagGet(s.preload)) {
    snprintf(b, sizeof b, "CarPlayMenu: %s: %s missing in the plugin folder", s.label, s.preload);
    logLine(b);
    return false;
  }
  pathmgr_unlink(s.sys);  // reads the original, not its own script
  mkdir("/var/opt/hmi/data/rw/carplaymenu/bin", 0777);
  // The copy again when it is missing or not a binary, or when its size is not the original's (1.4.4): a copy cut by a power cut, or
  // one from before a software update of the head unit (an old binary with the new libraries) kept mm-ipod / Connectivity from
  // running. Only ever from an ELF original: a system path that is not one (another installer's script) leaves a good copy alone.
  long want = elfSize(s.sys), have = elfSize(s.bin);
  if (have < 0 || (want > 0 && have != want)) {
    if (want <= 0) {
      snprintf(b, sizeof b, "CarPlayMenu: %s: %s is not a binary%s", s.label, s.sys, have < 0 ? ": nothing to copy" : ": the copy kept");
      logLine(b);
      if (have < 0)
        return false;
    } else {
      if (have >= 0 || flagGet(s.bin)) {
        snprintf(b, sizeof b, "CarPlayMenu: %s: the copy (%ld bytes) is not the original (%ld bytes): copied again", s.label, have,
                 want);
        logLine(b);
      }
      if (!copyFile(s.sys, s.bin, 0755)) {
        snprintf(b, sizeof b, "CarPlayMenu: %s: binary not copied", s.label);
        logLine(b);
        return false;
      }
    }
  }
  // In the car /var is a link the launcher makes during boot: the wrapper uses the same files on the disk if it does not exist yet.
  const char *rw = "/var/opt/hmi/data/rw/";
  u32 rl = 0;
  while (rw[rl])
    rl++;
  const char *pre = s.preload, *bin = s.bin;
  bool rel = true;
  for (u32 k = 0; k < rl; k++)
    if (pre[k] != rw[k] || bin[k] != rw[k])
      rel = false;
  // 1.4.4: the process starts even when a file of ours is gone: without the library if it is missing, and the original binary from
  // the disk (/fs/sda0, not through this link) if the copy is missing (before, exec failed and CarPlay / Connectivity did not start).
  char sc[1024];
  int n;
  if (rel)
    n = snprintf(sc, sizeof sc,
                 "#!/bin/ksh\n# CarPlayMenu: %s with %s\nR=/var/opt/hmi/data/rw; [ -d $R ] || R=/fs/sda1/opt/hmi/data/ID5\n"
                 "%sL=$R/%s\nB=$R/%s\n[ -x $B ] || B=/fs/sda0%s\n[ -f $L ] && export LD_PRELOAD=$L${LD_PRELOAD:+:$LD_PRELOAD}\n"
                 "exec $B \"$@\"\n",
                 s.label, s.preload, s.pre, pre + rl, bin + rl, s.sys);
  else
    n = snprintf(sc, sizeof sc,
                 "#!/bin/ksh\n# CarPlayMenu: %s with %s\n%sL=%s\nB=%s\n[ -x $B ] || B=/fs/sda0%s\n"
                 "[ -f $L ] && export LD_PRELOAD=$L${LD_PRELOAD:+:$LD_PRELOAD}\nexec $B \"$@\"\n",
                 s.label, s.preload, s.pre, s.preload, s.bin, s.sys);
  int fd = n > 0 && n < (int)sizeof sc ? open(s.wrap, O_WRONLY | O_CREAT | O_TRUNC, 0755) : -1;
  if (fd < 0 || write(fd, sc, (unsigned long)n) != n) {
    if (fd >= 0)
      close(fd);
    snprintf(b, sizeof b, "CarPlayMenu: %s: wrapper not written", s.label);
    logLine(b);
    return false;
  }
  close(fd);
  chmod(s.wrap, 0755);
  if (pathmgr_symlink(s.wrap, s.sys) != 0) {
    snprintf(b, sizeof b, "CarPlayMenu: %s: ln -sP failed", s.label);
    logLine(b);
    return false;
  }
  snprintf(b, sizeof b, "CarPlayMenu: %s now loads %s (from its next start)", s.label, s.preload);
  logLine(b);
  return true;
}
void shadowOff(const Shadow &s) {
  pathmgr_unlink(s.sys);
  unlink(s.wrap);
  char b[160];
  snprintf(b, sizeof b, "CarPlayMenu: %s: original binary again (from its next start)", s.label);
  logLine(b);
}
bool routeGuidanceOn() {
  return shadowOn(kRouteGuidanceShadow);
}
// Connectivity with libcppinch.so: knob directions (tilts, touchpad gestures), rotation as zoom and the two-finger touchpad (pinch).
// The test switch no_pinch in kCfgDir only keeps the one-finger touchpad HID (the library reads it); the rest still needs the library.
bool connOn() {
  return shadowOn(kConnectivityShadow);
}
void routeGuidanceOff() {
  shadowOff(kRouteGuidanceShadow);
}

// Both touchpad fingers for libcppinch.so in Connectivity (struct pad in pinch.c), at every touchpad event.
const char *const kPad = "/dev/shmem/carplaymenu-pad";
void padWrite(const Finger *f) {
  struct {
    u32 magic, seq, ms;
    u16 x1, y1, x2, y2;
    u8 down1, down2, pad[2];
  } r;
  static u32 seq;
  r.magic = 0x50414432u;
  r.seq = ++seq;
  r.ms = hud::nowMs();
  r.x1 = (u16)f[0].x;
  r.y1 = (u16)f[0].y;
  r.x2 = (u16)f[1].x;
  r.y2 = (u16)f[1].y;
  r.down1 = f[0].on;
  r.down2 = f[1].on;
  r.pad[0] = r.pad[1] = 0;
  int fd = open(kPad, O_WRONLY | O_CREAT | O_TRUNC, 0666);
  if (fd < 0)
    return;
  long w = write(fd, &r, sizeof r);
  (void)w;
  close(fd);
}

void fullscreenOff() {
  g_fsOk = false;
  for (int i = 0; i < 2; i++) {
    pathmgr_unlink(kSsmPaths[i]);
    pathmgr_unlink(kSsmCommonPaths[i]);
  }
  unlink(kSsmFs);
  unlink(kSsmCommonFs);
  logLine("CarPlayMenu: fullscreen: original layout");
}

// Bootloop guard (boot.sh): boot.sh writes boot_pending at every boot; a boot counts as good once the HMI has run kStableS with the
// plugin, and then the file goes. Three failed boots in a row put boot.sh in safe mode (safe_mode): nothing below is applied, the menu
// only saves the switches. "Restart to apply" leaves safe mode, and its reboot does not count as a failed boot.
const char *const kBootPending = "/var/opt/hmi/data/rw/carplaymenu/boot_pending";
const char *const kSafeMode = "/var/opt/hmi/data/rw/carplaymenu/safe_mode";
const u32 kStableS = 60;
bool g_safe;
// 상허니 (2026-12-30 12:35 "카플레이에서 우리 프로그램 기능만 없애서 다른 프로그램을 설치하여 사용 할 수 있게 하고 설정 메뉴는 그대로 남겨 USB에 파일 넣고 업데이트 하면 복원"):
// usb.sh off made this file: boot.sh starts no picture and links nothing; here the menu stays, only saves the settings, and asks the car for the plain values alone (the speed: "only while standing")
const char *const kOff = "/var/opt/hmi/data/rw/carplaymenu/features_off";
bool g_off;
void *stableThread(void *) {
  for (u32 i = 0; i < kStableS * 2; i++)
    usleep(500000);
  unlink(kBootPending);
  logLine(g_safe ? "CarPlayMenu: boot guard: HMI up for a minute (safe mode stays until Restart to apply)"
                 : "CarPlayMenu: boot guard: HMI up for a minute, this boot counts as good");
  return 0;
}
void startStableTimer() {
  int t;
  if (pthread_create(&t, 0, stableThread, 0) == 0)
    return;
  unlink(kBootPending);  // no timer: the old rule (the plugin started)
  logLine("CarPlayMenu: boot guard: timer thread failed, boot counted as good now");
}

// Applied when the plugin loads (HMI start), from what was stored: hence "Restart to apply".
#ifdef CPM_HUD_ONLY
// The HUD-only menu (libCarPlayMenu-hud.so, installed as libCarPlayMenu.so by the turn-by-turn-only install, --hud): the same plugin
// with only "CarPlay directions in HUD", "HUD effects" and "Effect colour" in its menu (plugin/CarPlayMenu-hud.xml). It patches no HMI
// code and installs no hook, so any build will do. The directions are drawn from mm-ipod (librghook-most / -kombi, which read the same
// switch files when a CarPlay session starts), so every row applies at the next CarPlay connection. On iDrive 6 it shows only with the
// car coded for apps (A4A); without that the HMI never starts it and nothing else changes (boot.sh skips its bootloop guard: hud_only).
const bool kHudOnly = true;
#else
const bool kHudOnly = false;
#endif
inline bool inHudMenu(int i) {
  return i == OPT_HUD || i == OPT_DBG || i == OPT_TIME || i == OPT_OFFNAVI || i == OPT_COMPASS || i == OPT_SONG ||
         i == OPT_BITMAP || i >= OPT_IDLE;  // v3.8: the idle rows are a cluster thing: both menus; 상허니 (2027-01-02 21:21 "옵션이 선택 안됨"): all from there on, kombi_white_text came after the last named here
                                                                // v1.1: fill, blink
                                                                                                                 // and colour left
}

void applyAtStart() {
  char b[200];
  char p0[180];
  snprintf(p0, sizeof p0, "%s/kombi_debug_auto", kCfgDir);   // made at the first start of any CPA_own since v2.1 (below)
  const bool before = flagGet(p0);
  {  // v5.1 (the owner, 2026-12-20: "pip가 대체하면서 필요하지 않은 설정항목은 삭제"): rows gone from the menu. Their switches are
     // put back to the default once, so nothing hidden keeps running: the probes off, the KOMBI's own idle display as shipped
     // (road name and clock, the fallback when the PiP is not up). The MOST HUD's rows (an F series' HUDTerminal) do nothing on a G30.
    static const char *const kGone[] = { "kombi_idle_probe", "kombi_test_overlay", "kombi_pip_probe", "kombi_screen_probe",
                                         "kombi_idle_off", "kombi_place_off", "kombi_clock_off", "kombi_date_on", "kombi_compass_on",
                                         "kombi_song_on",
                                         "kombi_songcap" /* v5.8 (the owner: "지워"): the factory's song comes from the CDS since v5.6 */,
                                         // v2.1 (the owner: "설정화면에서 이더넷 신호기록, 시험, PIP 시험은 없어도 될 것 같아"): their rows gone
                                         "kombi_sd_log", "kombi_navdump" };
    for (const char *g : kGone) {
      char p[180];
      snprintf(p, sizeof p, "%s/%s", kCfgDir, g);
      if (unlink(p) == 0) {
        snprintf(b, sizeof b, "CarPlayMenu: v5.1: %s removed (its row is gone: the PiP replaces it)", g);
        logLine(b);
      }
    }
  }
  {  // v2.1: the PiP row is gone: our PiP is always on (boot.sh starts it while kombi_pip is there; its boot guard, pip_off, stays
     // as it was). The debug log is switched on once, so the logs hold what the analysis needs with no other setting (the owner:
     // "별도 수집 설정을 안하더라도 디버그 로그에 필요한 정보를 쌓게"); turning it off in the menu afterwards stays off
    char p[180];
    snprintf(p, sizeof p, "%s/kombi_pip", kCfgDir);
    if (!flagGet(p)) {
      int fd = open(p, 0x301, 0644);  // QNX O_WRONLY|O_CREAT|O_TRUNC
      if (fd >= 0) { close(fd); logLine("CarPlayMenu: v2.1: kombi_pip made: the PiP is always on (its row is gone)"); }
    }
    g_options[OPT_PIP].on = true;
    snprintf(p, sizeof p, "%s/kombi_debug_auto", kCfgDir);
    if (!flagGet(p)) {
      int fd = open(p, 0x301, 0644);
      if (fd >= 0) close(fd);
      const char *const kDbg[2] = { "debug_log", "hud_debug" };
      for (const char *d : kDbg) {
        char q[180];
        snprintf(q, sizeof q, "%s/%s", kCfgDir, d);
        int f2 = open(q, 0x301, 0644);
        if (f2 >= 0) close(f2);
      }
      g_options[OPT_DBG].on = g_options[OPT_HUDDBG].on = true;
      logLine("CarPlayMenu: v2.1: the debug log switched on once (it holds what the analysis needs)");
    }
  }
  {  // v3.5, 상허니 (2026-12-28 12:38); v4.7 (23:51 "별도로 설정이 되어 있으면 차에 저장된 설정값을 우선해"): the settings a new install starts with (firstset.h)
    const auto path = [](const char *f, char *q, unsigned n) { snprintf(q, n, "%s/%s", kCfgDir, f); };
    mkdir(kCfgDir, 0777);
    const int did = firstset::first(before, [&](const char *f) { char q[180]; path(f, q, sizeof q); return flagGet(q); },
                                    [&](const char *f) { char q[180]; path(f, q, sizeof q); flagSet(q, true); });
    if (did) {
      for (int i = 0; i < OPT_N; i++) { char q[180]; optPath(i, q, sizeof q); g_options[i].on = g_options[i].inv ? !flagGet(q) : flagGet(q); }
      g_options[OPT_PIP].on = true;
      logLine(did == 1 ? "CarPlayMenu: v4.7: the settings of this car kept as they are" : "CarPlayMenu: v4.7: a new install: the start settings written");
    }
  }
  if (kHudOnly) {
    snprintf(b, sizeof b, "CarPlayMenu: start (HUD-only menu): hud=%d fill=%d blink=%d colour=%u", g_options[OPT_HUD].on,
             g_options[OPT_FILL].on, g_options[OPT_BLINK].on, flagNum(kHudColour, 5, 0, 31));
    logLine(b);
    hud::g_log = logLine;
    hud::g_debug = debugLog;
    if (g_off) { logLine("CarPlayMenu: the features are switched off (features_off): the factory CarPlay; Install update from USB brings them back"); return; }
    hud::learnSetup();  // 1.4.9 (issue #13): the navigation's set-up, now, for mm-ipod's handles; only listens
    return;  // nothing else to apply: mm-ipod reads the switches when CarPlay connects
  }
  if (g_safe) {
    logLine("CarPlayMenu: SAFE MODE (boot.sh: 3 failed boots in a row): no switch applied; Restart to apply leaves safe mode");
    return;
  }
  snprintf(b, sizeof b, "CarPlayMenu: start: fullscreen=%d knob=%d touchpad=%d (%u mm) tap=%d two-finger=%d zoom=%d hud=%d%s%s",
           g_options[OPT_FS].on, g_options[OPT_KNOB].on, g_options[OPT_PAD].on, padMm(), g_options[OPT_TAP].on,
           g_options[OPT_TWO].on, g_options[OPT_ZOOM].on, g_options[OPT_HUD].on, g_media ? " media_gestures" : "",
           g_padTilts ? " touchpad_tilts" : "");
  logLine(b);
  if (debugLog())
    logLine("CarPlayMenu: debug_log: per-event lines on");
  hud::g_log = logLine;
  hud::g_debug = debugLog;
  if (g_options[OPT_HUD].on) {
    routeGuidanceOn();
    hud::enable(true);
  }  // the iPhone sends guidance (librghook) + drawing on the HUDTerminal (hud.h)
  if (g_options[OPT_FS].on && fsAvailable()) {
    fullscreenOn();  // the link goes away at a reboot: made again for the next HMI start
    if (g_build->fsN)
      patchWords("carplay_fullscreen (no CARPLAY_FULLSCREEN coding needed)", g_build->fs, g_build->fsN);
  } else if (g_options[OPT_FS].on)
    logLine("CarPlayMenu: fullscreen: not available on this HMI build");
  if (g_options[OPT_KNOB].on) {
    if (g_build)
      patchWords("carplay_tilt", g_build->tilt, g_build->tiltN);
    else
      logLine("CarPlayMenu: carplay_tilt: unknown HMI build");
  }
  if (touchAny())
    installTouchHook();
  if (knobDirs())
    installCtlHook();
  if (needConn())
    connOn();  // directions and zoom: Connectivity with libcppinch.so (its next start)
  iniApply();  // width, NudgeSupport, touchpad, touchscreen (Connectivity's next start)
  if (g_media && touchAny() && !g_options[OPT_TWO].on)
    hud::start();  // MOST client for the volume
}

// ---- menu handlers ------------------------------------------------------------------------------------------------------------------
bmw::PluginApp *g_app;

void setOpt(int i, bool on) {
  Option &o = g_options[i];
  o.on = on;
  char p[128];
  optPath(i, p, sizeof p);
  mkdir(kCfgDir, 0777);
  flagSet(p, o.inv ? !on : on);
  g_app->updateModel(o.model, on);
}
// What applies at once: the HUD drawing and "Tap touchpad as click" / "Two fingers" with the touchpad hook already installed (it reads the
// options at every touch). After "Restart to apply": full screen (layout read at the HMI start), controller tilts (patch at the plugin's
// start), the touchpad, the sensitivity and the zoom (carplay.ini and libcppinch.so, read when Connectivity starts) and the iPhone's
// guidance (mm-ipod with librghook.so).
bool toggle(int i) {
  bool on = !g_options[i].on;
  setOpt(i, on);
  if (g_off) { logLine("CarPlayMenu: a setting saved: the features are switched off, it counts once they are installed again"); return true; }
  if (g_safe) {  // saved only: applied after Restart to apply, which leaves safe mode
    char b[160];
    snprintf(b, sizeof b, "CarPlayMenu: %s -> %s (safe mode: applies after restart)", g_options[i].label, on ? "ON" : "OFF");
    logLine(b);
    return true;
  }
  if (i == OPT_TIME || i == OPT_OFFNAVI || i == OPT_COMPASS || i == OPT_SONG || i == OPT_BITMAP) {  // v1.8.03: the HUD reads them every 5 s
    char b[160];
    snprintf(b, sizeof b, "CarPlayMenu: %s -> %s (applies within 5 s)", g_options[i].label, on ? "ON" : "OFF");
    logLine(b);
    return true;
  }
  if (i == OPT_HUDDBG) {  // no restart: the HUD (here, or in mm-ipod with the HUD-only menu) sees the file within 5 s
    char b[200];
    snprintf(b, sizeof b, "CarPlayMenu: %s -> %s (HUDTerminal calls and answers go to %s)", g_options[i].label, on ? "ON" : "OFF",
             kHudOnly ? "/var/iap/rghook.log" : "this log");
    logLine(b);
    return true;
  }
  if (i == OPT_DBG) {  // v1.1: mm-ipod reads debug_log when a CarPlay session starts; this menu's own lines after a restart
    // v1.9.09 (the owner, 2026-12-13): one "Debug log" row for both logs: hud_debug (the HUD's calls, seen within 5 s) follows it
    {  // the file only: its model has no row (the HUD-only menu does not even define it)
      char q[128];
      g_options[OPT_HUDDBG].on = on;
      optPath(OPT_HUDDBG, q, sizeof q);
      flagSet(q, on);
    }
    char b[200];
    snprintf(b, sizeof b, "CarPlayMenu: %s -> %s (applies at the next CarPlay connection; the per-event lines go to /var/iap/rghook.log)",
             g_options[i].label, on ? "ON" : "OFF");
    logLine(b);
    return true;
  }
  if (kHudOnly) {  // the HUD-only menu: mm-ipod (route guidance and drawing) reads it all when CarPlay connects
    if (i == OPT_HUD) {
      if (on)
        routeGuidanceOn();
      else
        routeGuidanceOff();
    }
    char b[160];
    snprintf(b, sizeof b, "CarPlayMenu: %s -> %s (applies at the next CarPlay connection)", g_options[i].label, on ? "ON" : "OFF");
    logLine(b);
    return true;
  }
  bool now = i == OPT_HUD;
  if (i == OPT_FS) {
    if (on && !fsAvailable()) {
      setOpt(OPT_FS, false);
      fullscreenOn();
      return true;
    }  // logs why, the switch goes back to off
    if (on)
      fullscreenOn();
    else
      fullscreenOff();
    iniApply();
  }
  if (i == OPT_HUD) {
    if (on)
      routeGuidanceOn();
    else
      routeGuidanceOff();
    hud::enable(on);
  }
  if (i == OPT_FILL || i == OPT_BLINK) {  // read when the HUD starts
    char b[160];
    snprintf(b, sizeof b, "CarPlayMenu: %s -> %s (applies after restart)", g_options[i].label, on ? "ON" : "OFF");
    logLine(b);
    return true;
  }
  if (i == OPT_KNOB || i == OPT_PAD || i == OPT_TAP || i == OPT_TWO || i == OPT_ZOOM) {
    if ((i == OPT_TAP || i == OPT_TWO) && g_touchHooked)
      now = true;
    if (touchAny())
      installTouchHook();
    if (knobDirs())
      installCtlHook();
    if (needConn())
      connOn();
    else
      shadowOff(kConnectivityShadow);  // Connectivity and carplay.ini: after the restart
    iniApply();
  }
  char b[160];
  snprintf(b, sizeof b, "CarPlayMenu: %s -> %s%s", g_options[i].label, on ? "ON" : "OFF", now ? "" : " (applies after restart)");
  logLine(b);
  return true;
}
// "Touchpad sensitivity": one of the radio buttons; the others go off (the HMI does not do it for a plugin's models)
bool setSens(int k) {
  char v[16];
  int n = snprintf(v, sizeof v, "%u", kSens[k].mm);
  mkdir(kCfgDir, 0777);
  int fd = open(kPadMm, O_WRONLY | O_CREAT | O_TRUNC, 0666);
  if (fd >= 0) {
    long w = write(fd, v, (unsigned long)n);
    (void)w;
    close(fd);
  }
  for (int j = 0; j < 3; j++)
    g_app->updateModel(kSens[j].model, j == k);
  if (touchAny() && !g_safe)
    iniApply();  // the touchpad's size in Connectivity's carplay.ini
  char b[120];
  snprintf(b, sizeof b, "CarPlayMenu: Touchpad sensitivity -> %s (%u mm, applies after restart)", kSens[k].label, kSens[k].mm);
  logLine(b);
  return true;
}
bool setColour(int k) {
  char v[16];
  int n = snprintf(v, sizeof v, "%u", kColours[k].index);
  mkdir(kCfgDir, 0777);
  int fd = open(kHudColour, O_WRONLY | O_CREAT | O_TRUNC, 0666);
  if (fd >= 0) {
    long w = write(fd, v, (unsigned long)n);
    (void)w;
    close(fd);
  }
  for (int j = 0; j < 3; j++)
    g_app->updateModel(kColours[j].model, j == k);
  char b[120];
  snprintf(b, sizeof b, "CarPlayMenu: Effect colour -> %s (%u, applies after restart)", kColours[k].label, kColours[k].index);
  logLine(b);
  return true;
}
// (v1.9.16-v1.9.17 "HUD night colours": radio buttons 490-492 / 493-495 for hud_night_col; v1.9.18 the owner: the folder out, the
// night colours are the default "Orange and sky blue". Ids 480-513 and texts 109-117 not to be used again.)
bool onColOrange(void *, const bmw::Parcel &) {
  return setColour(0);
}
bool onColGrey(void *, const bmw::Parcel &) {
  return setColour(1);
}
bool onColWhite(void *, const bmw::Parcel &) {
  return setColour(2);
}
bool setCar(int k) {
  mkdir(kCfgDir, 0777);
  int fd = open(kHudCar, O_WRONLY | O_CREAT | O_TRUNC, 0666);
  if (fd >= 0) {
    unsigned long n = 0;
    while (kCars[k].word[n])
      n++;
    long w = write(fd, kCars[k].word, n);
    (void)w;
    close(fd);
  }
  {  // v1.9.01: kombi_g present only with BMW G series (read by mm-ipod at the next CarPlay connection)
    char kg[96];
    snprintf(kg, sizeof kg, "%s/kombi_g", kCfgDir);
    if (k == kNCars - 1) {
      int f = open(kg, O_WRONLY | O_CREAT | O_TRUNC, 0666);
      if (f >= 0) {
        long w = write(f, "1", 1);
        (void)w;
        close(f);
      }
    } else
      unlink(kg);
  }
  for (int j = kNCars - 1; j < kNCars; j++)  // v2.3: the list has the G series row only (the others' models are gone)
    g_app->updateModel(kCars[j].model, j == k);
  char b[160];
  snprintf(b, sizeof b, "CarPlayMenu: Car and HUD type -> %s (hud_car %s; %s)", kCars[k].label, kCars[k].word,
           kHudOnly ? "applies at the next CarPlay connection, or Restart head unit" : "applies after Restart to apply");
  logLine(b);
  return true;
}
bool onCar0(void *, const bmw::Parcel &) {
  return setCar(0);
}
bool onCar1(void *, const bmw::Parcel &) {
  return setCar(1);
}
bool onCar2(void *, const bmw::Parcel &) {
  return setCar(2);
}
bool onCar3(void *, const bmw::Parcel &) {
  return setCar(3);
}
bool onCar4(void *, const bmw::Parcel &) {
  return setCar(4);
}
bool onCar6(void *, const bmw::Parcel &) {
  return setCar(6);
}
bool onCar5(void *, const bmw::Parcel &) {
  return setCar(5);
}
bool onFullscreen(void *, const bmw::Parcel &) {
  return toggle(OPT_FS);
}
bool onKnob(void *, const bmw::Parcel &) {
  return toggle(OPT_KNOB);
}
bool onPad(void *, const bmw::Parcel &) {
  return toggle(OPT_PAD);
}
bool onTap(void *, const bmw::Parcel &) {
  return toggle(OPT_TAP);
}
bool onTwo(void *, const bmw::Parcel &) {
  return toggle(OPT_TWO);
}
bool onZoom(void *, const bmw::Parcel &) {
  return toggle(OPT_ZOOM);
}
bool onHud(void *, const bmw::Parcel &) {
  return toggle(OPT_HUD);
}
bool onFill(void *, const bmw::Parcel &) {
  return toggle(OPT_FILL);
}
bool onHudDbg(void *, const bmw::Parcel &) {
  return toggle(OPT_HUDDBG);
}
bool onBlink(void *, const bmw::Parcel &) {
  return toggle(OPT_BLINK);
}
bool onDbg(void *, const bmw::Parcel &) {
  return toggle(OPT_DBG);
}
bool onTime(void *, const bmw::Parcel &) {  // v1.8.03
  return toggle(OPT_TIME);
}
bool onOffNavi(void *, const bmw::Parcel &) {
  return toggle(OPT_OFFNAVI);
}
bool onCompass(void *, const bmw::Parcel &) {
  return toggle(OPT_COMPASS);
}
bool onSong(void *, const bmw::Parcel &) {
  return toggle(OPT_SONG);
}
bool onBitmap(void *, const bmw::Parcel &) {  // v1.9.16
  return toggle(OPT_BITMAP);
}
// v3.8: the idle-display rows. Each is a file the KOMBI worker reads when a CarPlay session starts.
bool onIdle(void *, const bmw::Parcel &) {
  return toggle(OPT_IDLE);
}
bool onIdleRoad(void *, const bmw::Parcel &) {
  return toggle(OPT_IDLEROAD);
}
bool onIdleClock(void *, const bmw::Parcel &) {
  return toggle(OPT_IDLECLOCK);
}
bool onIdleDate(void *, const bmw::Parcel &) {
  return toggle(OPT_IDLEDATE);
}
bool onIdleComp(void *, const bmw::Parcel &) {
  return toggle(OPT_IDLECOMP);
}
bool onIdleSong(void *, const bmw::Parcel &) {
  return toggle(OPT_IDLESONG);
}
bool onSdLog(void *, const bmw::Parcel &) {
  return toggle(OPT_SDLOG);
}
bool onIdleProbe(void *, const bmw::Parcel &) {
  return toggle(OPT_IDLEPROBE);
}
bool onOverlay(void *, const bmw::Parcel &) {
  return toggle(OPT_OVERLAY);
}
bool onScrProbe(void *, const bmw::Parcel &) {
  return toggle(OPT_SCRPROBE);
}
bool onPipOn(void *, const bmw::Parcel &) {
  // v5.0: ticked again = the driver wants it tried again: the boot guard's pip_off goes (boot.sh starts it at the next boot)
  if (!g_options[OPT_PIP].on) {
    char p[180];
    snprintf(p, sizeof p, "%s/pip_off", kCfgDir);
    if (unlink(p) == 0)
      logLine("CarPlayMenu: PiP: pip_off removed (ticked again)");
  }
  bool r = toggle(OPT_PIP);
  logLine(g_options[OPT_PIP].on ? "CarPlayMenu: PiP on: starts at the next start of the head unit"
                                : "CarPlayMenu: PiP off: the picture closes within 2 s, the CarPlay arrows come back");
  return r;
}
bool onNavDump(void *, const bmw::Parcel &) {
  return toggle(OPT_NAVDUMP);
}
bool onPipLane(void *, const bmw::Parcel &) {
  return toggle(OPT_PIPLANE);
}
bool onPipSong(void *, const bmw::Parcel &) {
  return toggle(OPT_PIPSONG);
}
bool onPipRpm(void *, const bmw::Parcel &) {
  return toggle(OPT_PIPRPM);
}
bool onPipBmw(void *, const bmw::Parcel &) {
  return toggle(OPT_PIPBMW);
}
bool onPipLowIdle(void *, const bmw::Parcel &) {
  return toggle(OPT_PIPLOWIDLE);
}
bool onPipDate(void *, const bmw::Parcel &) {
  return toggle(OPT_PIPDATE);
}
bool onPipRoad(void *, const bmw::Parcel &) {
  return toggle(OPT_PIPROAD);
}
bool onPipPark(void *, const bmw::Parcel &) {
  return toggle(OPT_PIPPARK);
}
void sportTorque();
void gAgain();
bool onPipSport(void *, const bmw::Parcel &) {
  const bool r = toggle(OPT_PIPSPORT);
  sportTorque();
  return r;
}
bool onPipSportRoute(void *, const bmw::Parcel &) {
  return toggle(OPT_PIPSPORTR);
}
// v2.9: two radio rows, the usual directions (760 / 761, a row of its own) and the AR style (672 / 673 = kombi_pip_ar)
const u32 kArUsualAct = 760, kArUsualModel = 761;
bool setAr(bool on, bool map = false) {   // v4.3: the mini map mode is the third
  setOpt(OPT_PIPMAP, map);
  setOpt(OPT_PIPAR, on);
  if (on) { void steerAgain(); steerAgain(); }   // v4.5: chosen anew: the steering wheel is tried again
  g_app->updateModel(kArUsualModel, !on && !map);
  logLine(map ? "CarPlayMenu: directions: mini map mode" : on ? "CarPlayMenu: directions: AR mode" : "CarPlayMenu: directions: usual mode");
  return true;
}
bool onPipAr(void *, const bmw::Parcel &) { return setAr(true); }
bool onPipUsual(void *, const bmw::Parcel &) { return setAr(false); }
bool onPipMap(void *, const bmw::Parcel &) { return setAr(false, true); }
bool onRowPIPNEXT(void *, const bmw::Parcel &) { return toggle(OPT_PIPNEXT); }
bool onRowPIPETA(void *, const bmw::Parcel &) { return toggle(OPT_PIPETA); }
bool onRowPIPBAR(void *, const bmw::Parcel &) { return toggle(OPT_PIPBAR); }
bool onRowPIPGEAR(void *, const bmw::Parcel &) { return toggle(OPT_PIPGEAR); }
bool onRowARLANE(void *, const bmw::Parcel &) { return toggle(OPT_ARLANE); }
bool arTurnNow();
bool onRowARGULL(void *, const bmw::Parcel &) {
  const bool r = toggle(OPT_ARGULL);
  g_app->updateModel(1997, arTurnNow());   // v3.5: this turn's arrow goes with it until it is chosen for itself
  return r;
}
bool onRowARMOVE(void *, const bmw::Parcel &) { return toggle(OPT_ARMOVE); }
bool onRowARSIDE(void *, const bmw::Parcel &) { return toggle(OPT_ARSIDE); }
bool onRowBELOW(void *, const bmw::Parcel &) { return toggle(OPT_BELOW); }
bool onRowWHITE(void *, const bmw::Parcel &) { return toggle(OPT_WHITE); }
bool onRowARLINE(void *, const bmw::Parcel &) { return toggle(OPT_ARLINE); }
bool onRowTURN70(void *, const bmw::Parcel &) { return toggle(OPT_TURN70); }
bool onRowMAPEND(void *, const bmw::Parcel &) { return toggle(OPT_MAPEND); }
bool onRowMAPTURN(void *, const bmw::Parcel &) { return toggle(OPT_MAPTURN); }
bool onRowARMAPEND(void *, const bmw::Parcel &) { return toggle(OPT_ARMAPEND); }
bool onRowARMAPTURN(void *, const bmw::Parcel &) { return toggle(OPT_ARMAPTURN); }
bool carStands();   // v5.1
bool onRowARNEXT(void *, const bmw::Parcel &) { return toggle(OPT_ARNEXT); }
bool onRowARETA(void *, const bmw::Parcel &) { return toggle(OPT_ARETA); }
bool onRowLEAD(void *, const bmw::Parcel &) { return toggle(OPT_LEAD); }
bool onRowSOLO(void *, const bmw::Parcel &) { return toggle(OPT_SOLO); }
// v3.1 (the owner, 2026-12-26 21:57: "주행모드 안심주행 정차 각각 AR모드 일반모드 선택되는거지?"): cruising without a route and standing in P
// choose for themselves, a radio pair each under the directions' own. The files: kombi_idle_ar / kombi_park_ar = AR, kombi_idle_usual /
// kombi_park_usual = usual; neither yet (the first start after v3.0): as it was, AR where the directions are and v3.0's "also parked and
// without a route" was not off
struct ModePair { int opt; u32 act, model; const char *usual, *name; };
const ModePair kModes[2] = {
  { OPT_IDROAD, 830, 831, "/var/opt/hmi/data/rw/carplaymenu/kombi_idle_usual", "without a route" },
  { OPT_PARKROAD, 838, 839, "/var/opt/hmi/data/rw/carplaymenu/kombi_park_usual", "parked" },
};
void steerAgain();
void modesInit() {
  for (int k = 0; k < 2; k++) {
    const ModePair &m = kModes[k];
    if (g_options[m.opt].on || flagGet(m.usual))
      continue;
    const bool on = g_options[OPT_PIPAR].on && !flagGet("/var/opt/hmi/data/rw/carplaymenu/kombi_ar_idle_off");
    g_options[m.opt].on = on;
    char p[128];
    optPath(m.opt, p, sizeof p);
    mkdir(kCfgDir, 0777);
    flagSet(on ? p : m.usual, true);
    snprintf(p, sizeof p, "CarPlayMenu: %s: %s mode, kept from before", m.name, on ? "AR" : "usual");
    logLine(p);
  }
}
bool setMode(int k, bool on, bool map = false) {   // map (v4.3): the third mode, without a route only
  const ModePair &m = kModes[k];
  if (!k) setOpt(OPT_IDLEMAP, map);
  flagSet(m.usual, !on);
  setOpt(m.opt, on);
  if (on) steerAgain();
  g_app->updateModel(m.model, !on && !map);
  char b[96];
  snprintf(b, sizeof b, "CarPlayMenu: %s: %s mode", m.name, map ? "mini map" : on ? "AR" : "usual");
  logLine(b);
  return true;
}
bool onIdleAr(void *, const bmw::Parcel &) { return setMode(0, true); }
bool onIdleUsual(void *, const bmw::Parcel &) { return setMode(0, false); }
bool onIdleMap(void *, const bmw::Parcel &) { return setMode(0, false, true); }
bool onParkAr(void *, const bmw::Parcel &) { return setMode(1, true); }
bool onParkUsual(void *, const bmw::Parcel &) { return setMode(1, false); }
// v3.5, 상허니 (2026-12-28 11:30 "15도 기울이면 어떨까?"): how far the AR way leans to the left, as the real road does seen from the seat. One file at
// most: kombi_ar_tilt_0 / _10 / _20; none = 15 degrees. pipon.h reads them every 2 s
struct Tilt { u32 act, model; const char *file, *name; };
const Tilt kTilts[4] = {
  { 1980, 1981, "/var/opt/hmi/data/rw/carplaymenu/kombi_ar_tilt_0", "0" },
  { 1984, 1985, "/var/opt/hmi/data/rw/carplaymenu/kombi_ar_tilt_10", "10" },
  { 1988, 1989, 0, "15" },
  { 1992, 1993, "/var/opt/hmi/data/rw/carplaymenu/kombi_ar_tilt_20", "20" },
};
int tiltNow() {
  for (int k = 0; k < 4; k++)
    if (kTilts[k].file && flagGet(kTilts[k].file))
      return k;
  return 2;
}
bool setTilt(int k) {
  mkdir(kCfgDir, 0777);
  for (int j = 0; j < 4; j++) {
    if (kTilts[j].file) flagSet(kTilts[j].file, j == k);
    g_app->updateModel(kTilts[j].model, j == k);
  }
  char b[80];
  snprintf(b, sizeof b, "CarPlayMenu: AR way leans %s degrees", kTilts[k].name);
  logLine(b);
  return true;
}
bool onTilt0(void *, const bmw::Parcel &) { return setTilt(0); }
bool onTilt10(void *, const bmw::Parcel &) { return setTilt(1); }
bool onTilt15(void *, const bmw::Parcel &) { return setTilt(2); }
bool onTilt20(void *, const bmw::Parcel &) { return setTilt(3); }
// v3.5, 상허니 (2026-12-28 11:37 "이번 화살표도 선택적으로 표시되게 해줘"): this turn's arrow in the AR picture. Until it is chosen here it is
// there while the chevrons are off, as before; then kombi_ar_turn_on or kombi_ar_turn_off
const char *const kArTurnOn = "/var/opt/hmi/data/rw/carplaymenu/kombi_ar_turn_on", *const kArTurnOff = "/var/opt/hmi/data/rw/carplaymenu/kombi_ar_turn_off";
const u32 kArTurnAct = 1996, kArTurnModel = 1997;
bool arTurnNow() { return flagGet(kArTurnOn) || (!flagGet(kArTurnOff) && !g_options[OPT_ARGULL].on); }
bool onArTurn(void *, const bmw::Parcel &) {
  const bool on = !arTurnNow();
  mkdir(kCfgDir, 0777);
  flagSet(kArTurnOn, on);
  flagSet(kArTurnOff, !on);
  g_app->updateModel(kArTurnModel, on);
  logLine(on ? "CarPlayMenu: AR: this turn's arrow -> ON" : "CarPlayMenu: AR: this turn's arrow -> OFF");
  return true;
}
bool onRowARBEND(void *, const bmw::Parcel &) { return toggle(OPT_ARBEND); }
bool onRowARROAD(void *, const bmw::Parcel &) { return toggle(OPT_ARROAD); }
bool onPipG(void *, const bmw::Parcel &) {
  const bool r = toggle(OPT_PIPG);
  if (g_options[OPT_PIPG].on)
    gAgain();
  return r;
}
bool onVoice(void *, const bmw::Parcel &) {
  const bool r = toggle(OPT_VOICE);
  logLine(g_options[OPT_VOICE].on ? "CarPlayMenu: voice without a destination: on from the next start of the head unit"
                                  : "CarPlayMenu: voice without a destination: off from the next start of the head unit");
  return r;
}
bool onPipLow(void *, const bmw::Parcel &) {
  return toggle(OPT_PIPLOW);
}
bool onPipLimit(void *, const bmw::Parcel &) {
  return toggle(OPT_PIPLIMIT);
}
bool onPipProbe(void *, const bmw::Parcel &) {
  return toggle(OPT_PIPPROBE);
}
bool onSensLow(void *, const bmw::Parcel &) {
  return setSens(0);
}
bool onSensMid(void *, const bmw::Parcel &) {
  return setSens(1);
}
bool onSensHigh(void *, const bmw::Parcel &) {
  return setSens(2);
}
// "Restart to apply" (action 9, restart.sh): taken out in v1.6; "Restart head unit" (196) leaves safe mode now and reboots by mm-ipod
// (usb.sh reboot, as in v1.5.02; no second way: bugfinderx 1.6.3's appreset followed by an ECU reset 5 s later was reported to
// reset the head unit's settings). The id stays unused.

// "Restart CarPlay" (action 144 / model 179 / text 32, 1.4.3, cprestart.h): taken out of the menu in v1.5.03. In the car (F33, wireless
// CarPlay, 2026-12-01) mm-ipod stopped as meant, but no new CarPlay session came in the next minutes (Connectivity waits for the
// iPhone to connect again): it only ended CarPlay. "Restart head unit" (196) does what it was for. The ids stay unused.

// v1.4: "Copy logs to USB" (action 151, model 152) and "Install update from USB" (action 155, model 156), right under "> Setup"
// in both menus: usb.sh in the plugin folder does the work (the logs to the stick's top folder; the newest CPA_own_v...
// folder on the stick installed, HUD-only). Asked of librghook in mm-ipod first (/dev/shmem/carplaymenu-usbreq, rghook.c
// usb_watch_step: mm-ipod may write the stick and install where the HMI may not); when nothing there takes it within 3 s (no
// CarPlay session) the plugin starts usb.sh itself. In a thread of its own, one at a time; usb.sh's result file decides the tick:
// on for 5 s after a success. Every step in /dev/shmem/carplaymenu.log, usb.sh's in /dev/shmem/carplaymenu-usb.log.
namespace usb {
const unsigned kActCopy = 151, kModelCopy = 152, kActUpdate = 155, kModelUpdate = 156;
// v1.5.02: "Restart head unit" (action 196, model 197): usb.sh reboot (the logs kept, then appreset or libcpreboot.so as the
// installer's restart). Asked of mm-ipod (root) first: the HMI's own reboot did not take (ghackt 1.4.1, "sysmgr_reboot returned").
const unsigned kActReboot = 196, kModelReboot = 197;
const char *const kOwnerKey = "/var/opt/hmi/data/rw/carplaymenu/owner.key";  // kept by the installer when the key matched
// v1.6.05: the Tests folder (pixel pattern 216/217, distance bar 221/222) taken out, its tests done; tools/tests_menu.py adds it again
// 216 / 217: v1.6.06-v1.6.08 Tests > Test: bar scale / bar range (out in v1.6.09: done, the bar's range is 229); v1.7.01: Test: HUD lane cell
const unsigned kActVersion = 207, kModelVersion = 209;  // v1.6: the main page's last row, the version (text 53 from VERSION); a press logs it
const char *const kScript = "/var/opt/hmi/data/rw/Plugins/CarPlayMenu/usb.sh";
const char *const kReq = "/dev/shmem/carplaymenu-usbreq";      // rghook.c RG_USB_REQ
const char *const kRes = "/dev/shmem/carplaymenu-usb.result";  // usb.sh: "run ...", then "ok ..." / "fail ..."
volatile int g_busy;
volatile int g_rebootQueued;  // v1.6: "Restart head unit" pressed while another one runs: done right after it
volatile unsigned g_runs;      // v1.6: runs started, so a finished run's tick is not taken off by an older one
// 0 nothing yet, 1 running, 2 ok, 3 failed; the line in line
int result(char *line, unsigned cap) {
  int fd = open(kRes, 0);
  if (fd < 0)
    return 0;
  long n = read(fd, line, cap - 1);
  close(fd);
  if (n <= 0)
    return 0;
  line[n] = 0;
  for (long i = 0; i < n; i++)
    if (line[i] == '\n')
      line[i] = 0;
  return line[0] == 'r' ? 1 : line[0] == 'o' ? 2 : line[0] == 'f' ? 3 : 0;
}
const unsigned kActRemove = 2040, kModelRemove = 2041;   // v5.1, 상허니: "Remove the program" (its own page): usb.sh remove
const unsigned kActOff = 2050, kModelOff = 2051;   // 상허니 (2026-12-30 12:35): "Only switch the features off": usb.sh off
const unsigned kActMapInfo = 2220, kModelMapInfo = 2221;   // v4.4, 상허니 (2027-01-01 07:05): the map data's licence, a row to read as "Version"
const unsigned kActBack = 2210, kModelBack = 2211;   // v4.4, 상허니 (2026-12-31 23:36 "4.4버전으로 이전버전으로 돌리기 기능은 만들자"): usb.sh back
const char *const kActs[6] = {"copy", "update", "reboot", "remove", "off", "back"};
const unsigned kModels[6] = {kModelCopy, kModelUpdate, kModelReboot, kModelRemove, kModelOff, kModelBack};
void *thread(void *a) {
  int kind = (int)(long)a;
again:
  unsigned run = __atomic_add_fetch(&g_runs, 1, __ATOMIC_ACQ_REL);
  if (kind == 2) {  // v1.6: "Restart to apply" is gone: a reboot asked for, not a failed boot, and out of safe mode
    g_rebootQueued = 0;
    unlink(kBootPending);
    if (g_safe) {
      unlink(kSafeMode);
      logLine("CarPlayMenu: leaving safe mode: the switches apply after the restart");
    }
  }
  bool up = kind == 1;
  const char *act = kActs[kind];
  unsigned model = kModels[kind];
  char m[200], line[160];
  unlink(kRes);
  char r[40];
  int k = snprintf(r, sizeof r, "USB1 %u %s\n", hud::nowMs(), act);
  int fd = open(kReq, O_WRONLY | O_CREAT | O_TRUNC, 0666);
  if (fd >= 0) {
    write(fd, r, (unsigned long)k);
    close(fd);
  }
  int st = 0;
  // v4.3 (the owner, 2026-12-26: "카플레이 연결되어 있지 않아도 메뉴에서 재시작하면 재시작이 되도록"): mm-ipod takes it within 0.3 s; without a
  // CarPlay session our own process, started by boot.sh at the boot as root, takes it after 1.2 s (pipon.h usbStep, or boot.sh's
  // own watcher where that process does not run): up to 9 s for it
  for (int t = 0; t < 45 && !(st = result(line, sizeof line)); t++)
    usleep(200000);
  if (!st) {
    unlink(kReq);
    usleep(400000);  // mm-ipod may have taken it just now: usb.sh then says so first
    st = result(line, sizeof line);
  }
  if (!st) {
    int pid = flagGet(kScript) ? spawnl(3 /* P_NOWAITO */, "/bin/ksh", "ksh", kScript, act, "hmi", (char *)0) : -1;
    snprintf(m, sizeof m, "CarPlayMenu: USB %s: taken by nobody (no CarPlay session, and our own process does not run?): usb.sh started here (pid %d)", act, pid);
    logLine(m);
    if (pid == -1) {
      logLine(flagGet(kScript) ? "CarPlayMenu: USB: usb.sh could not be started" : "CarPlayMenu: USB: usb.sh is not in the plugin folder");
      if (flagGet(kScript))  // v1.5.03: the HMI may not start it (car 2026-12-01, pid -1): say what works instead
        logLine(kind == 2 ? "CarPlayMenu: Restart head unit: not done: it needs a CarPlay connection (mm-ipod runs usb.sh); connect "
                            "CarPlay and press it again"
                          : "CarPlayMenu: USB: it needs a CarPlay connection (mm-ipod runs usb.sh); connect CarPlay and press it again");
      g_rebootQueued = 0;
      g_busy = 0;
      return 0;
    }
  } else
    logLine("CarPlayMenu: USB: usb.sh started (its own log says by whom: mm-ipod, or pip = without CarPlay)");
  // 100 ms a step. v1.6 (car, 2026-12-03: an update stuck at "installing" kept every row "busy" for 15 minutes): an update 3 min
  // (an install takes well under one; usb.sh goes on by itself and its log tells the rest), a copy 2 min, a reboot 3 min (it may
  // first wait 2 min for another run)
  for (unsigned t = 0, end = kind == 0 ? 1200u : 1800u; t < end; t++) {
    st = result(line, sizeof line);
    if (st >= 2)
      break;
    usleep(100000);
  }
  snprintf(m, sizeof m, "CarPlayMenu: USB %s: %s", act, st >= 2 ? line : "no answer from usb.sh");
  logLine(m);
  if (st < 2 && up)
    logLine("CarPlayMenu: USB update: the menu waits no longer; if usb.sh is stuck, \"Copy logs to USB\" still copies what it wrote "
            "and \"Restart head unit\" restarts after 2 more minutes without a line from it");
  if (kind != 2 && __atomic_exchange_n(&g_rebootQueued, 0, __ATOMIC_ACQ_REL)) {  // v1.6: the restart asked for meanwhile, now
    logLine("CarPlayMenu: Restart head unit: the one asked for meanwhile, now");
    kind = 2;
    goto again;
  }
  g_busy = 0;  // v1.6: the next press is taken at once (the tick's 5 s held every row "busy")
  if (kind != 2 && g_rebootQueued && !__atomic_exchange_n(&g_busy, 1, __ATOMIC_ACQ_REL)) {  // asked for just as this one ended
    g_rebootQueued = 0;
    logLine("CarPlayMenu: Restart head unit: the one asked for meanwhile, now");
    kind = 2;
    goto again;
  }
  if (st == 2 && g_app) {
    // v1.9.05 (the owner, 2026-12-11): "Install update from USB" and "Copy logs to USB" keep their tick (it goes with the row's
    // next press, which takes it off at once, or the restart); the copy's 1 s after usb.sh's "ok" (hu-omap has no sync: the owner
    // never had a copy cut short with no wait at all, the stick takes a moment to pull). The restart's for 5 s as before (the 5 s
    // had no other reason).
    if (kind == 0)
      usleep(1000000);
    if (g_runs != run)  // pressed again meanwhile: that run ticks
      return 0;
    g_app->updateModel(model, true);
    if (kind != 2)
      return 0;
    usleep(5000000);
    if (g_runs == run)
      g_app->updateModel(model, false);
  }
  return 0;
}
bool start(int kind) {
  unsigned model = kModels[kind];
  if (g_app)
    g_app->updateModel(model, false);  // on the HMI's thread: the tick off until it worked
  if (__atomic_exchange_n(&g_busy, 1, __ATOMIC_ACQ_REL)) {
    if (kind == 2) {  // v1.6: never lost: done as soon as the running one ends
      g_rebootQueued = 1;
      logLine("CarPlayMenu: Restart head unit: another one is running: the restart follows it");
      if (!__atomic_exchange_n(&g_busy, 1, __ATOMIC_ACQ_REL)) {  // it ended just now: started here
        g_rebootQueued = 0;
        goto go;
      }
      return true;
    }
    logLine("CarPlayMenu: USB: busy with the last one");
    return true;
  }
go:
  logLine(kind == 5 ? "CarPlayMenu: Go back to the version before" : kind == 4 ? "CarPlayMenu: Only switch the features off" : kind == 3 ? "CarPlayMenu: Remove the program" : kind == 1 ? "CarPlayMenu: Install update from USB" : kind == 2 ? "CarPlayMenu: Restart head unit" : "CarPlayMenu: Copy logs to USB");
  int t;
  if (pthread_create(&t, 0, thread, (void *)(long)kind) != 0) {
    g_busy = 0;
    logLine("CarPlayMenu: USB: thread failed");
  } else
    pthread_detach(t);
  return true;
}
bool onCopy(void *, const bmw::Parcel &) {
  return start(0);
}
bool onUpdate(void *, const bmw::Parcel &) {
  return start(1);
}
bool onReboot(void *, const bmw::Parcel &) {
  return start(2);
}
bool onRemove(void *, const bmw::Parcel &) {   // v5.1
  if (!carStands()) {   // it ends in a restart
    if (g_app)
      g_app->updateModel(kModelRemove, false);
    logLine("CarPlayMenu: Remove the program: the car moves: nothing done");
    return true;
  }
  return start(3);
}
bool onOff(void *, const bmw::Parcel &) {
  if (g_off || !carStands()) {   // it ends in a restart
    if (g_app)
      g_app->updateModel(kModelOff, g_off);
    logLine(g_off ? "CarPlayMenu: the features are switched off already: nothing done" : "CarPlayMenu: Only switch the features off: the car moves: nothing done");
    return true;
  }
  return start(4);
}
bool onMapInfo(void *, const bmw::Parcel &) {   // v4.4: a row to read (its description); a press does nothing
  if (g_app)
    g_app->updateModel(kModelMapInfo, false);
  return true;
}
bool onBack(void *, const bmw::Parcel &) {   // v4.4
  if (!carStands()) {   // it ends in a restart
    if (g_app)
      g_app->updateModel(kModelBack, false);
    logLine("CarPlayMenu: Go back to the version before: the car moves: nothing done");
    return true;
  }
  return start(5);
}
// v1.7.01: Tests > Test: HUD lane cell (action 216, model 217; v1.7.04: Test: lane alignment, v1.7.05: Test: lane cell), v1.7.02: Test: cluster lane row,
// v1.7.03: Test: cluster layers (action 221, model 222); the owner's
// menu only. They ask the HUD's drawing (hud.h alignTestStep / clusterTestStep, in mm-ipod with the HUD-only menu, else here) through
// the test channel; only where the installer kept the owner's key
// v1.7.09: the one row left (216 Test: lane cell and 226 Test: picture mask out, their tests done; aligntest / masktest / clustertest /
// lanerowtest still run from the test channel). v1.7.10: three rows (Test: lane probe out, its test done; probetest still runs from
// the test channel): 216 Test: quick, 221 Test: HUD texts, 226 Test: cluster lanes (hud.h scriptStep). v1.7.12: the one row 221
// Test: HUD text shift (216 and 226 out, their tests done; staletest / abtest / lanegallery still run from the test channel).
// v1.7.13: the row is Test: camera warning (camtest; shifttest still on the test channel). v1.8.01: Test: street texts (streettest).
// v1.8.02: Test: v1.8.02 (v1802test: the colon's fall-backs, a note in front of a song, the compass's bridges; streettest out)
// v1.9.06: Test: separators (septest: five separators after the time left; v1802test out)
// (221, model 222: v1.9.06 Test: separators, out in v1.9.14: done, kept as it was; septest still on the test channel)
const char *const kHudCmd = "/dev/shmem/carplaymenu-hudcmd";
bool askTest(unsigned model, const char *word, const char *name) {
  if (g_app)
    g_app->updateModel(model, false);
  char m[160];
  int k = open(kOwnerKey, 0);
  if (k < 0) {
    snprintf(m, sizeof m, "CarPlayMenu: Test: %s: no owner key, nothing done", name);
    logLine(m);
    return true;
  }
  close(k);
  unsigned n = 0;
  while (word[n])
    n++;
  int fd = open(kHudCmd, O_WRONLY | O_CREAT | O_TRUNC, 0666);
  bool ok = fd >= 0 && write(fd, word, n) == (long)n;
  if (fd >= 0)
    close(fd);
  snprintf(m, sizeof m, ok ? "CarPlayMenu: Test: %s: asked" : "CarPlayMenu: Test: %s: the request could not be written", name);
  logLine(m);
  return true;
}
// v1.9.09's Test: type 0 vs 4 (txtest, still on the test channel) and "Force transmission type 4" (226 / 216): out in v1.9.14, done
// (the owner, 2026-12-14: type 4 showed the same and gave nothing; the switch hud_tx stays the installer's --hud-tx)
// v1.9.12 (the owner, 2026-12-14): Test: bitmap ("bmtest", hud.h bmThread): which HUD and cluster cells take a C05 picture
// v2.0: the row is Test: picture swap ("bgswap", hud.h bgSwapTest); bmtest stays on the test channel
const unsigned kActTest5 = 440, kModelTest5 = 441;
bool onTest5(void *, const bmw::Parcel &) {
  return askTest(kModelTest5, "bgswap\n", "picture swap on the HUD (about 70 s, parked, no route, film the HUD)");
}
// v1.9.13 (the owner: one button each): Test: bitmap on the cluster ("bmtestk": the cluster's cells alone)
const unsigned kActTest6 = 450, kModelTest6 = 451;
bool onTest6(void *, const bmw::Parcel &) {
  // v2.0: the row is Test: sample screens ("demotest", hud.h demoGuide); bmtestk stays on the test channel
  return askTest(kModelTest6, "demotest\n", "sample screens on the cluster and the HUD (2 minutes, parked, no route, photos)");
}
// v1.9.14 (the owner: a test a thing to film): Test: headlights ("bmtestn": polygon and bitmap lanes, the lights, the HUD off and on)
const unsigned kActTest7 = 460, kModelTest7 = 461;
bool onTest7(void *, const bmw::Parcel &) {
  return askTest(kModelTest7, "bmtestn\n", "headlights (about 2 minutes, parked, no route, film the HUD, follow the street line)");
}
bool onVersion(void *, const bmw::Parcel &) {  // v1.6: shows the version (the row's text); a press only logs it
  if (g_app)
    g_app->updateModel(kModelVersion, false);
  logLine("CarPlayMenu: version CPA_own v" CPA_VERSION);
  return true;
}

}  // namespace usb

// (v1.5 test builds only: the Tests folder, actions 183 / 186 / 189, models 184 / 187 / 190; left out of the release, ids unused)

// own vtable: a copy of bmw::PluginApp's vtable with onInit replaced.
enum {
  kSlotOnInit = 22,
  kVtblSlots = 41
};  // vtable _ZTVN3bmw9PluginAppE = 0xac = 2 header + 41 slots
void *g_vtbl[2 + kVtblSlots];

// ---- v4.0: the car's own values from the head unit's Car Data Service (CDS) --------------------------------------------------
//
// Up to v3.10 this project held that the gear was out of reach: it is not on MOST, and three full drives (30,000 frames) carry no
// gear-shaped signal. That was the wrong place to look. The HMI's own plugin framework lets a plugin subscribe to CDS properties
// BY NAME - bmw::PluginApp::cdsAddPropertyChangedEventHandler - and the values arrive as JSON on the plugin thread. No socket, no
// sign-in, no certificate. It is the same call the open NBT EVO plugins use, and the NEXTHUD release for this very car (G30 ID6,
// PolyForm Noncommercial 1.0.0, the same licence as this project's base) shows it working: gear, drive mode, RPM, turn signals.
//
// This first version only COLLECTS AND DEFINES, which is what the driver asked for before anything is displayed. Nothing of the
// car is written, no picture is drawn, and the BMW navigation is not touched in any way. Every property that arrives is counted
// and its latest text kept; every few minutes a table goes to the log naming each one, how often it came and what it last said.
// A property this car never supplies shows as "-" and we learn that too. The values also go to /dev/shmem/carplaymenu-cds so a
// later version can read them from the KOMBI worker, as the road name already travels through carplaymenu-pos.
//
// BOTH framework calls are looked up with dlsym at run time. Linking them directly would make a firmware without them refuse the
// WHOLE plugin - which is exactly how the settings menu vanished in v3.2. If they are missing we log it and carry on.
// The file cds_off in the settings folder turns all of this off.
extern "C" void *dlopen(const char *, int);
extern "C" void *dlsym(void *, const char *);

// v3.3 (car 2026-12-23 08:35, a restart by itself): 90 properties until now, about 50 callbacks a second (acceleration, consumption,
// torque, the steering wheel ...: 78 % of them for values nobody read). The HMI's plugin thread stood still for 42-60 s now and then;
// with that flow its queue filled in about 20 s, the other processes' DSI sends to the HMI blocked, and TunerApp's DSISend passed its
// 30 s watchdog (12-21 20:35 NBTCarHU the same way). No such gap in the logs of 12-18 / 19, before this reader. So only what the
// HUD draws or decides with; vehicle.time (every 5 s) is the sign of life for the PiP.
const char *const kCdsProps[] = {
  "driving.gear", "driving.mode35up", "driving.speedActual", "engine.RPMSpeed",
  "engine.torque",               // v5.4: kCdsTq: asked for only when SPORT comes (sportTorque)
  "driving.acceleration",        // v2.5: kCdsG: m/s2, + accelerating, + turning right; the same way, after the torque (sportG)
  "driving.steeringWheel",       // v4.5: kCdsSt: only in AR mode, v5.0: and on a route (steerAsk)
  "controls.turnSignal", "driving.parkingBrake",
  "sensors.PDCStatus", "sensors.PDCRangeFront2", "sensors.PDCRangeRear2",
  "entertainment.multimedia", "navigation.guidanceStatus", "navigation.currentPositionDetailedInfo",
  "driving.keyPosition",         // v5.0: terminalStatus 10 = on (13 while starting), 9 then 6 = switched off; 10 through an auto stop
  "navigation.GPSExtendedInfo",  // v4.4: once a second: the speed in cm/s and the heading, for what stands beside the car (pipside.h)
  "vehicle.time",
};
const u32 kCdsN = sizeof kCdsProps / sizeof kCdsProps[0];
const u32 kCdsMode = 1, kCdsTq = 4, kCdsG = 5, kCdsSt = 6;
char g_cdsVal[kCdsN][400];  // v5.0: 400 (vehicle.fasStatus ran past 160: its lane change warning was cut)
u32 g_spdMs;   // v2.6: when the speed last changed: SPORT PLUS's 0-100 is worked out from these times
u32 g_cdsCount[kCdsN], g_cdsLogMs[kCdsN], g_cdsFirstMs[kCdsN];
u32 g_cdsNextInv;
bool g_cdsDone, g_cdsAny;

struct CdsDelegate {  // bmw::Delegate<bool, const bmw::BasicString<unsigned short>&, void, void, void>: object + stub
  void *object;
  bool (*stub)(void *, const void *);
};
typedef void (*CdsAddFn)(bmw::PluginApp *, bmw::BasicString<char> &, unsigned, const CdsDelegate &);
typedef void (*PostFn)(bmw::PluginApp *, void *, unsigned);
CdsAddFn g_cdsAdd;
typedef void (*CdsRemoveFn)(bmw::PluginApp *, bmw::BasicString<char> &);
CdsRemoveFn g_cdsRemove;   // v6.1 (cdsAskAgain)
PostFn g_cdsPost;
void *g_cdsRunVtbl[5];  // bmw::Runnable's vtable copied: [offset, typeinfo, D1, D0, run]
struct CdsRunObj {
  void **vptr;
};
CdsRunObj g_cdsRun;

const char *const kCdsTry = "/var/opt/hmi/data/rw/carplaymenu/cds_try";
const char *const kCdsOff = "/var/opt/hmi/data/rw/carplaymenu/cds_off";
const char *const kCdsFail1 = "/var/opt/hmi/data/rw/carplaymenu/cds_fail1", *const kCdsFail2 = "/var/opt/hmi/data/rw/carplaymenu/cds_fail2", *const kCdsLate = "/var/opt/hmi/data/rw/carplaymenu/cds_late";   // starts in a row that ended early
// the whole table out, so one table says which properties this car really has and what their values look like
void cdsInventory(u32 now) {
  static bool armed = true;
  if (armed) {            // thirty seconds of callbacks without a fault: the guard comes down
    armed = false;
    unlink(kCdsTry);
    unlink(kCdsFail1);
    unlink(kCdsFail2);
    unlink(kCdsLate);
    logLine("CarPlayMenu: CDS: survived its first 30 s; the safety guard is cleared");
  }
  char b[520];
  u32 live = 0;
  for (u32 i = 0; i < kCdsN; i++)
    if (g_cdsCount[i])
      live++;
  snprintf(b, sizeof b, "CarPlayMenu: CDS TABLE: %u of %u properties have ever arrived", live, kCdsN);
  logLine(b);
  for (u32 i = 0; i < kCdsN; i++) {
    snprintf(b, sizeof b, "CarPlayMenu: CDS   %-32s #%-6u %s", kCdsProps[i], g_cdsCount[i],
             g_cdsCount[i] ? g_cdsVal[i] : "- never");
    logLine(b);
  }
  (void)now;
}

// everything the car has said, for the KOMBI worker to read later; one line a property, "end" last so a half-written file is seen
void cdsWrite() {
  static char b[40000];
  int n = snprintf(b, sizeof b, "cds 1\ncds.at %u\ncds.spd %u\nnav.pos %u %u %u\n", hud::nowMs(), g_spdMs, hud::g_npLon, hud::g_npLat, hud::g_npMs);  // v3.3: when: the PiP hides what has stopped
  for (u32 i = 0; i < kCdsN && n > 0 && n < (int)sizeof b - 200; i++)
    if (g_cdsCount[i])
      n += snprintf(b + n, sizeof b - n, "%s %s\n", kCdsProps[i], g_cdsVal[i]);
  if (n > 0 && n < (int)sizeof b - 8)
    n += snprintf(b + n, sizeof b - n, "end\n");
  // v5.6: 0x301 = QNX O_WRONLY|O_CREAT|O_TRUNC. It was 0x601 (Linux values: QNX reads them as O_TRUNC|O_EXCL, no O_CREAT), so the
  // file was never made and the PiP never had a gear, an RPM, a speed, a turn signal or the factory song (car 2026-12-21)
  int fd = open("/dev/shmem/carplaymenu-cds", 0x301, 0644);
  if (fd < 0)
    return;
  write(fd, b, n > 0 ? (unsigned)n : 0u);
  close(fd);
}

void *cdsSym(const char *name);
// v3.8 (the watchdog's notes of 12-21 20:35, 21:18 and 12-23 08:35): each time two of the HMI's four bmw::Looper threads - the ones
// that run the plugins' callbacks, priority 11 - spun at 58-64 % of a core each, on a unit with two cores, for up to a minute. All
// that waited at priority 10 (17-29 threads: the HMI's own, TunerApp's and NBTCarHU's senders) was READY and none of it RUNNING, so
// whatever the two were waiting for could not run either, the radio's sender passed its 30 s and the unit restarted. A Looper that
// comes by here goes to 10, the priority of the rest of the HMI: then they take turns (round robin). For the calling thread only,
// until the HMI ends; getprio / setprio as in rghook.c (seen working in the car: "worker priority 15 -> 10").
// v3.9: and the other Loopers with it. The first evening with v3.8 showed one of the four lowered only after 8 minutes (the first value
// that happened to come by on it) and one never: two that had not been met yet could still have taken both cores. So the first
// callback looks through this process's threads by name, once. QNX: a pthread_t is the thread's number, and struct sched_param begins
// with sched_priority; all by dlsym, and without them it stays as in v3.8 (each thread for itself).
void looperPrioAll() {
  int (*name)(int, char *, int) = (int (*)(int, char *, int))cdsSym("pthread_getname_np");
  int (*get)(int, int *, void *) = (int (*)(int, int *, void *))cdsSym("pthread_getschedparam");
  int (*set)(int, int) = (int (*)(int, int))cdsSym("pthread_setschedprio");
  if (!name || !get || !set) {
    logLine("CarPlayMenu: Looper: no thread names here: each one when it comes by");
    return;
  }
  int seen = 0, low = 0;
  for (int t = 1; t <= 128; t++) {
    alignas(8) char n[104];
    alignas(8) int prm[32];
    int pol = 0;
    memset(n, 0, sizeof n);
    memset(prm, 0, sizeof prm);
    if (name(t, n, 100) != 0)
      continue;
    const char *want = "bmw::Looper";
    int i = 0;
    while (want[i] && n[i] == want[i])
      i++;
    if (want[i] || n[i])  // the whole name, nothing after it
      continue;
    seen++;
    if (get(t, &pol, prm) != 0 || prm[0] <= 10 || prm[0] > 12)
      continue;
    if (set(t, 10) == 0)
      low++;
  }
  char b[96];
  snprintf(b, sizeof b, "CarPlayMenu: Looper: %d callback threads found, %d lowered to priority 10", seen, low);
  logLine(b);
}
void looperPrio() {
  static int (*gp)(int), (*sp)(int, int);
  static bool looked;
  static u32 said;
  if (!looked) {
    looked = true;
    gp = (int (*)(int))cdsSym("getprio");
    sp = (int (*)(int, int))cdsSym("setprio");
    if (!gp || !sp)
      logLine("CarPlayMenu: Looper: getprio / setprio missing: priority left");
    looperPrioAll();
  }
  if (!gp || !sp)
    return;
  const int was = gp(0);
  if (was <= 10 || was > 12)  // 11 as seen; anything else is not the thread this is about
    return;
  sp(0, 10);
  if (said < 8) {
    said++;
    char b[96];
    snprintf(b, sizeof b, "CarPlayMenu: Looper: this callback thread's priority %d -> %d", was, gp(0));
    logLine(b);
  }
}

// v5.4: the torque for the sport gauge. About 4 values a second that nothing else reads (v3.3 took it out for its load), so it is asked
// for the first time SPORT comes with the gauge switched on, never in a drive without it; out of SPORT its values are dropped at the
// door. The framework has no known way to end a subscription, so it stays until the HMI ends. Asked for as at the start: posted to the
// plugin thread. A marker stands from the request until its first value: if the HMI did not survive it, the next start sees the marker,
// takes it away and leaves the torque out for that run (the gauge then shows the revs alone)
// v5.9: the stops of 42-60 s. The comparison of 2026-12-24 12:30 (cpa_stall.log) shows the four bmw::Looper threads each asleep with a
// limit of at most 60 s, and the stops never last longer than that: the values may be waiting for a Looper that nobody woke. So, once
// a stop is 30 s old, one empty message is posted to the plugin thread, the way the torque is asked for: if the values come at once,
// that is it, and it can be done after a few seconds instead. On our own once-a-second thread: if the call should hang, only that one
// hangs. At most three times a start; a marker stands during the call, and with one left over (the HMI did not survive it) never again
const char *const kWakeTry = "/var/opt/hmi/data/rw/carplaymenu/cds_wake_try";
volatile u32 g_cdsLast, g_wokeAt, g_cdsRegMs;
bool g_wakeRun, g_wakeBarred;
void cdsWatch(u32 now) {
  static u32 forLast, times;
  const u32 last = g_cdsLast;
  if (!last || !g_cdsPost || g_wakeBarred || last == forLast || (int)(now - last) < 30000 || now - last > 90000 || times >= 3)
    return;
  bool on = false;  // only with the ignition on
  for (const char *q = g_cdsVal[kCdsN - 3]; *q && !on; q++) {
    const char *w = "\"terminalStatus\":10,";
    u32 k = 0;
    while (w[k] && q[k] == w[k]) k++;
    on = !w[k];
  }
  forLast = last;
  if (!on)
    return;
  times++;
  char b[140];
  snprintf(b, sizeof b, "CarPlayMenu: CDS: nothing for %u ms: an empty message to the plugin thread", now - last);
  logLine(b);
  flagSet(kWakeTry, true);
  g_wokeAt = now ? now : 1;
  g_wakeRun = true;
  g_cdsPost(g_app, &g_cdsRun, 0);
  unlink(kWakeTry);
  logLine("CarPlayMenu: CDS: the empty message was taken");
}
const char *const kTqTry = "/var/opt/hmi/data/rw/carplaymenu/cds_torque_try";
bool g_cdsDone2, g_tqAsked, g_tqBarred, g_sportNow;
void sportTorque() {
  if (!g_sportNow || g_tqAsked || g_tqBarred || !g_cdsDone2 || !g_options[OPT_PIPSPORT].on || !g_cdsPost)
    return;
  g_tqAsked = true;
  flagSet(kTqTry, true);
  logLine("CarPlayMenu: CDS: SPORT: the torque is asked for");
  g_cdsPost(g_app, &g_cdsRun, 100);
}
// v2.5: the G values for the sport gauge's circle. They come 13-14 times a second (logs of 2026-12-20 .. 23) and were among those v3.3
// took out for their load, so: only when SPORT comes with the gauge and its G switched on, after the torque has come; every one that is
// not drawn is dropped at the door before anything is done with it (out of SPORT, G off, or under 180 ms after the last one kept:
// 5 a second at most). A marker as for the torque. And if the car's values stand still 12 s or more with the ignition on while G is
// coming, G is left out from the next start on (cds_g_stall) until its row in the menu is ticked again.
const char *const kGTry = "/var/opt/hmi/data/rw/carplaymenu/cds_g_try";
const char *const kGStall = "/var/opt/hmi/data/rw/carplaymenu/cds_g_stall";
bool g_gAsked, g_gBarred;
void sportG(u32 now) {
  static u32 since;
  if (g_off || !g_sportNow || g_gAsked || g_gBarred || !g_cdsDone2 || !g_options[OPT_PIPSPORT].on || !g_options[OPT_PIPG].on || !g_cdsPost)
    return;
  if (!since)
    since = now ? now : 1;
  if (!g_cdsCount[kCdsTq] && !g_tqBarred && now - since < 8000)
    return;  // one at a time: the torque's first value, or 8 s without one
  g_gAsked = true;
  flagSet(kGTry, true);
  logLine("CarPlayMenu: CDS: SPORT: the G values are asked for");
  g_cdsPost(g_app, &g_cdsRun, 100);
}
void gAgain() {  // the row ticked: tried again, from now on
  if (unlink(kGStall) == 0)
    logLine("CarPlayMenu: CDS: the G values may be asked for again (cds_g_stall removed)");
  g_gBarred = false;
}
// v4.5 (the owner, 2026-12-26 18:55: "안심주행에서도 AR같은 효과를 내는데, 핸들 각도에 따라 실제 움직임에 맞춰 표시되는 기능"): the steering wheel's angle,
// 0.1 degree, + to the left, 2 to 4 times a second while it moves (his drives of 12-22 and 23: over 1311 places it goes with how the car
// really turns, correlation 0.93). It was among those v3.3 took out for their load, so: asked for only in AR mode, dropped at the
// door once that is off, a marker and a stall note as for the G values
const char *const kStTry = "/var/opt/hmi/data/rw/carplaymenu/cds_st_try";
const char *const kStStall = "/var/opt/hmi/data/rw/carplaymenu/cds_st_stall";
bool g_stAsked, g_stBarred;
bool arAny() { return g_options[OPT_PIPAR].on || g_options[OPT_IDROAD].on || g_options[OPT_PARKROAD].on; }
// v5.0, 상허니 (2026-12-29 09:41 "어 모두 넣어줘"): and while the phone guides a route, whatever the mode: the wheel let back is a turn's end (pipon.h TurnEnd).
// With every screen the usual one the first bytes of the state mm-ipod writes for the HUD are looked at, once in 5 s (vehicle.time)
bool g_stRoute;
void routeLook() {
  g_stRoute = false;
  if (arAny()) return;                           // wanted anyway
  char b[64];
  const int fd = open("/dev/shmem/cpa-pip.state", 0);
  if (fd < 0) return;
  const int n = (int)read(fd, b, sizeof b - 1);
  close(fd);
  for (int i = 0; i + 6 <= n; i++)
    if (b[i] == '\n' && b[i + 1] == 'h' && b[i + 2] == 'a' && b[i + 3] == 'v' && b[i + 4] == 'e' && b[i + 5] == '=') { g_stRoute = i + 6 < n && b[i + 6] == '1'; return; }
}
bool steerWanted() { return arAny() || g_stRoute; }
void steerAsk() {
  if (g_off || g_stAsked || g_stBarred || !g_cdsDone2 || !steerWanted() || !g_cdsPost)
    return;
  g_stAsked = true;
  flagSet(kStTry, true);
  logLine("CarPlayMenu: CDS: the steering wheel's angle is asked for");
  g_cdsPost(g_app, &g_cdsRun, 100);
}
void steerAgain() {  // the row ticked: tried again, from now on
  if (unlink(kStStall) == 0)
    logLine("CarPlayMenu: CDS: the steering wheel may be asked for again (cds_st_stall removed)");
  g_stBarred = false;
}
bool ignitionOn() {
  for (const char *q = g_cdsVal[kCdsN - 3]; *q; q++) {
    const char *w = "\"terminalStatus\":10,";
    u32 k = 0;
    while (w[k] && q[k] == w[k]) k++;
    if (!w[k])
      return true;
  }
  return false;
}
// the CDS callback, on the plugin thread: the value's UTF-16 JSON as ASCII into its slot
bool cdsChanged(void *obj, const void *val) {
  looperPrio();
  u32 i = (u32)(unsigned long)obj;
  if (i >= kCdsN)
    return true;
  if (i == kCdsTq && !g_sportNow && g_cdsCount[i])
    return true;
  if (i == kCdsSt && g_cdsCount[i] && !steerWanted())
    return true;
  if (i == kCdsG && g_cdsCount[i]) {
    static u32 kept;
    const u32 t = hud::nowMs();
    if (!g_sportNow || !g_options[OPT_PIPG].on || t - kept < 180)
      return true;
    kept = t;
  }
  const u16 *p = val ? *(const u16 *const *)val : 0;  // BasicString's first member is its characters
  // v5.4: UTF-8, not ASCII: entertainment.multimedia carries the song's title in Korean (a control character stays '?', a
  // character past the BMP '?', and a value too long is cut on a character's boundary)
  char nv[400];
  u32 n = 0;
  for (u32 j = 0; p && p[j]; j++) {
    u32 c = p[j];
    u32 need = c < 0x80 ? 1 : c < 0x800 ? 2 : 3;
    if (n + need + 1 > sizeof nv)
      break;
    if (c < 0x20 || c == 0x7f || (c >= 0xD800 && c <= 0xDFFF)) {
      if (c >= 0xD800 && c <= 0xDBFF && p[j + 1]) j++;
      nv[n++] = '?';
    } else if (c < 0x80) {
      nv[n++] = (char)c;
    } else if (c < 0x800) {
      nv[n++] = (char)(0xC0 | c >> 6); nv[n++] = (char)(0x80 | (c & 0x3F));
    } else {
      nv[n++] = (char)(0xE0 | c >> 12); nv[n++] = (char)(0x80 | (c >> 6 & 0x3F)); nv[n++] = (char)(0x80 | (c & 0x3F));
    }
  }
  nv[n] = 0;
  bool same = true;
  for (u32 k = 0; k <= n; k++) {
    if (g_cdsVal[i][k] != nv[k])
      same = false;
    g_cdsVal[i][k] = nv[k];
  }
  u32 c = ++g_cdsCount[i];
  u32 now = hud::nowMs();
  if (c == 1)
    g_cdsFirstMs[i] = now ? now : 1;
  g_cdsAny = true;
  if (i == 2 && !same)
    g_spdMs = now;
  if (i == kCdsTq && c == 1) {
    unlink(kTqTry);
    logLine("CarPlayMenu: CDS: the torque comes");
  }
  if (i == kCdsG && c == 1) {
    unlink(kGTry);
    logLine("CarPlayMenu: CDS: the G values come");
  }
  if (i == kCdsSt && c == 1) {
    unlink(kStTry);
    logLine("CarPlayMenu: CDS: the steering wheel's angle comes");
  }
  if (i == kCdsN - 1) {  // vehicle.time: every 5 s
    routeLook();
    steerAsk();
  }
  if (g_sportNow && !g_gAsked && (i == kCdsTq || i == kCdsN - 1))  // vehicle.time: every 5 s
    sportG(now);
  if (i == kCdsMode) {  // {"mode":1} SPORT, 2 SPORT PLUS, 3 SPORT INDIVIDUAL (v5.8: pipon.h)
    const char *q = g_cdsVal[i];
    while (*q && !(*q >= '0' && *q <= '9')) q++;
    g_sportNow = *q >= '1' && *q <= '3' && !(q[1] >= '0' && q[1] <= '9');
    sportTorque();
  }
  {  // v3.3: the plugin thread stood still (vehicle.time alone comes every 5 s): how long, for the next analysis
    static u32 tLast;
    g_cdsLast = now;
    if (g_wokeAt) {
      char m[120];
      snprintf(m, sizeof m, "CarPlayMenu: CDS: the values are back %u ms after the empty message", now - g_wokeAt);
      g_wokeAt = 0;
      logLine(m);
    }
    if (tLast && now - tLast >= 12000) {
      char m[120];
      snprintf(m, sizeof m, "CarPlayMenu: CDS: the HMI's plugin thread gave nothing for %u ms", now - tLast);
      logLine(m);
      if (i != kCdsN - 3 && g_cdsCount[kCdsG] && g_sportNow && !g_gBarred && ignitionOn()) {  // (keyPosition itself: the car just switched on)
        g_gBarred = true;
        flagSet(kGStall, true);
        logLine("CarPlayMenu: CDS: that was with the G values coming: left out from the next start (cds_g_stall)");
      }
    }
    if (tLast && now - tLast >= 12000 && i != kCdsN - 3 && g_cdsCount[kCdsSt] && steerWanted() && !g_stBarred && ignitionOn()) {
      g_stBarred = true;
      flagSet(kStStall, true);
      logLine("CarPlayMenu: CDS: that was with the steering wheel's angle coming: left out from the next start (cds_st_stall)");
    }
    tLast = now;
  }
  // While we are still defining what each value is, every change is worth a line - but RPM and the pedals come many times a
  // second, so those are held to one a second. A value that never changes is logged once and then only in the table.
  // v3.3: one line in 10 s for the RPM and the speed (each line is two file writes on the HMI's plugin thread)
  const bool fast = i == 2 || i == 3 || i == kCdsTq || i == kCdsG || i == kCdsSt || i == kCdsN - 2;  // v4.4: and GPSExtendedInfo
  if ((!same || c == 1) && now - g_cdsLogMs[i] >= (fast ? 10000u : 1000u)) {
    g_cdsLogMs[i] = now;
    char b[520];
    snprintf(b, sizeof b, "CarPlayMenu: t=%u.%u CDS %s #%u = %s", now / 1000, now % 1000 / 100, kCdsProps[i], c, g_cdsVal[i]);
    logLine(b);
  }
  // v5.0: the switch-off (keyPosition, kCdsN - 3) at once: the HUD's light may go within a second
  // v5.0: the PiP (pipon.h, a process of its own) reads the car's values from this file: written at a change, at most every
  // 100 ms (RPM comes many times a second; a gear or a lamp lands with the next one)
  {
    static u32 tPipW;
    if (!same && (now - tPipW >= 200 || i == kCdsN - 1 || i == kCdsN - 3)) {  // v5.2: 5 a second, as the PiP draws
      tPipW = now;
      cdsWrite();
    }
  }
  if (!g_cdsNextInv)
    g_cdsNextInv = now + 30000;
  else if (now >= g_cdsNextInv) {
    g_cdsNextInv = now + 180000;
    cdsInventory(now);
    cdsWrite();
  }
  return true;
}

void cdsRegister() {
  { const u32 t = hud::nowMs(); g_cdsRegMs = t ? t : 1; }
  u32 ok = 0;
  for (u32 i = 0; i < kCdsN; i++) {
    if (i == kCdsTq || i == kCdsG || i == kCdsSt)
      continue;
    bmw::BasicString<char> nm(kCdsProps[i]);
    CdsDelegate dl;
    dl.object = (void *)(unsigned long)i;
    dl.stub = &cdsChanged;
    g_cdsAdd(g_app, nm, 0, dl);
    ok++;
  }
  char b[160];
  snprintf(b, sizeof b, "CarPlayMenu: CDS: %u properties registered; the table follows every 3 minutes", ok);
  logLine(b);
}
// v3.4: a guard for what is new in here. A marker stands until it has run 20 s. 상허니 (2027-01-02): found at a start, that one begins a minute late, which
// a short start never reaches; found again after that: off for this start and two more, then a minute late again. 0 = off, 1 = now, 2 = a minute late
int guardIn(const char *tryF, const char *onceF, const char *offF, const char *what) {
  char b[160];
  if (offStands(offF, 2)) {
    snprintf(b, sizeof b, "CarPlayMenu: %s: off at this start", what);
    logLine(b);
    return 0;
  }
  const bool once = flagGet(onceF);
  if (!flagGet(tryF)) return once ? 2 : 1;
  unlink(tryF);
  flagSet(once ? offF : onceF, true);
  snprintf(b, sizeof b, "CarPlayMenu: %s: the last start ended within its first 20 s: %s", what, once ? "off for this start and two more" : "a minute late this time");
  logLine(b);
  return once ? 0 : 2;
}
// The kick. NEXTHUD v1.5 (Copyright (c) 2026 nanaisu - NBT-AAD, PolyForm Noncommercial) found why the HMI stands still or restarts
// by itself: one of the four bmw::Looper threads all plugins share misses its wake-up (a fault of the factory code), the others spin.
// An empty job every 2 s wakes it again. Ours is that, on our once-a-second thread (no thread more), again each second until it ran.
const char *const kKickTry = "/var/opt/hmi/data/rw/carplaymenu/kick_try";
const char *const kKickOnce = "/var/opt/hmi/data/rw/carplaymenu/kick_once";
const char *const kKickOff = "/var/opt/hmi/data/rw/carplaymenu/kick_off";
void *g_kickVtbl[5];
CdsRunObj g_kick;
volatile u32 g_kickRan;
int g_kickOn;   // guardIn()
void kickRun(void *) { g_kickRan = g_kickRan + 1; }  // on a Looper: only counts
void kickStep(u32 now) {
  static u32 t0, sentAt, ranWas, tStat, worst, late, again;
  static bool waits, cleared;
  if (!g_kickOn || !g_cdsPost || !g_cdsDone2)
    return;
  static u32 tUp;
  if (!tUp) tUp = now ? now : 1;
  if (!t0 && g_kickOn == 2 && now - tUp < 60000) return;
  if (!t0) {
    t0 = tStat = now ? now : 1;
    flagSet(kKickTry, true);
  } else if (!cleared && now - t0 >= 20000) {
    cleared = true;
    unlink(kKickTry);
    unlink(kKickOnce);
  }
  if (waits && g_kickRan != ranWas) {
    waits = false;
    const u32 took = now - sentAt;  // seen once a second
    if (took > worst) worst = took;
    if (took >= 3000) {
      late++;
      char b[120];
      snprintf(b, sizeof b, "CarPlayMenu: Looper: the empty job ran only after %u ms (%u kicks more)", took, again);
      if (late <= 40) logLine(b);
    }
  }
  if (now - tStat >= 600000) {
    char b[100];
    snprintf(b, sizeof b, "CarPlayMenu: Looper: kicked every 2 s; the slowest %u ms, late %u times", worst, late);
    logLine(b);
    tStat = now;
    worst = 0;
  }
  if (!waits) {
    if (sentAt && now - sentAt < 1900)
      return;
    waits = true;
    sentAt = now;
    ranWas = g_kickRan;
    again = 0;
  } else if (again >= 60 && (again & 7)) {  // the head unit asleep: no pile of jobs
    again++;
    return;
  } else
    again++;
  g_cdsPost(g_app, &g_kick, 0);
}
int numIn(const char *s) {   // {"speedActual":15} -> 15, -1 = none
  while (*s && *s != ':') s++;
  if (*s != ':' || s[1] < '0' || s[1] > '9') return -1;
  int v = 0;
  for (s++; *s >= '0' && *s <= '9' && v < 100000; s++) v = v * 10 + (*s - '0');
  return v;
}
bool carStands() { const int v = numIn(g_cdsVal[2]); return v <= 0; }   // v5.1: 0, or never told
void cdsAskAgain(u32 now);
volatile bool g_cdsWait;   // cdsHow() == 2
void cdsLate(u32 now) {
  static u32 t0;
  if (!g_cdsWait) return;
  if (!t0) t0 = now ? now : 1;
  if (now - t0 < 60000) return;
  g_cdsWait = false;
  logLine("CarPlayMenu: CDS: a minute after the start: the car is read from now on");
  flagSet(kCdsTry, true);
  g_cdsPost(g_app, &g_cdsRun, 0);
}
void everySec(u32 now) {
  cdsLate(now);
  cdsWatch(now);
  cdsAskAgain(now);
  kickStep(now);
}
// v6.1: the values asked for anew. They are asked for once at the start; where they end for good while the engine runs, the empty message above does not
// bring them back and the gear, the signals and the sensors stayed away for the whole drive. As NEXTHUD v1.7.7 does it (cdsWatch, issue #26): the old
// handler off, a new one on, which also brings the value of the moment. Ours is slower and stops sooner: only after the empty message (30 s) and 15 s
// more without a value, the engine last seen running, two minutes apart, three times a start, and with the marker as for all that is asked in here
const char *const kAskTry = "/var/opt/hmi/data/rw/carplaymenu/cds_ask_try";
bool g_askBarred;
volatile bool g_askRun;
void cdsAskAgain(u32 now) {
  static u32 tAsk, times;
  // 상허니 (2027-01-02): also where not one value ever came (from the asking on), slower from the fourth time on instead of never again, and after two
  // minutes of silence whatever the engine did last: with the ignition on vehicle.time alone comes every 5 s
  const bool never = !g_cdsLast && g_cdsRegMs;
  const u32 last = never ? g_cdsRegMs : g_cdsLast;
  if (!last || !g_cdsPost || !g_cdsRemove || g_askBarred || g_askRun || (int)(now - last) < 45000 || (tAsk && now - tAsk < (times < 3 ? 120000u : 600000u))) return;
  if (!never && numIn(g_cdsVal[3]) < 300 && now - last < 120000) return;   // the engine's speed as last told
  bool on = never;
  for (const char *q = g_cdsVal[kCdsN - 3]; *q && !on; q++) {
    const char *w = "\"terminalStatus\":10,";
    u32 k = 0;
    while (w[k] && q[k] == w[k]) k++;
    on = !w[k];
  }
  if (!on) return;
  times++; tAsk = now;
  char b[120];
  snprintf(b, sizeof b, "CarPlayMenu: CDS: nothing for %u s: asked for anew (%u)", (now - last) / 1000, times);
  logLine(b);
  flagSet(kAskTry, true);
  g_askRun = true;
  g_cdsPost(g_app, &g_cdsRun, 0);
}
void cdsRunNoop(void *) {}
void cdsRunRun(void *) {  // the plugin thread, 1.5 s after onInit: the connector is up by then, as the open plugins do
  if (g_wakeRun) {  // v5.9
    g_wakeRun = false;
    char m[100];
    snprintf(m, sizeof m, "CarPlayMenu: CDS: the empty message ran after %u ms", hud::nowMs() - (g_wokeAt ? g_wokeAt : g_cdsLast));
    logLine(m);
  }
  if (!g_cdsDone) {
    g_cdsDone = true;
    cdsRegister();
    g_cdsDone2 = true;
  } else {  // v5.4
    if (g_askRun) {  // v6.1
      for (u32 i = 0; i < kCdsN; i++) {
        if (i == kCdsTq || i == kCdsG || i == kCdsSt) continue;   // they have rules of their own
        bmw::BasicString<char> nm(kCdsProps[i]);
        g_cdsRemove(g_app, nm);   // never two of the same
        CdsDelegate dl;
        dl.object = (void *)(unsigned long)i;
        dl.stub = &cdsChanged;
        g_cdsAdd(g_app, nm, 0, dl);
      }
      unlink(kAskTry);
      g_askRun = false;
      logLine("CarPlayMenu: CDS: asked for anew: done");
    }
    static bool once, onceG, onceS;
    if (g_stAsked && !onceS) {  // v4.5
      onceS = true;
      bmw::BasicString<char> nm(kCdsProps[kCdsSt]);
      CdsDelegate dl;
      dl.object = (void *)(unsigned long)kCdsSt;
      dl.stub = &cdsChanged;
      g_cdsAdd(g_app, nm, 0, dl);
    }
    if (g_gAsked && !onceG) {  // v2.5
      onceG = true;
      bmw::BasicString<char> nm(kCdsProps[kCdsG]);
      CdsDelegate dl;
      dl.object = (void *)(unsigned long)kCdsG;
      dl.stub = &cdsChanged;
      g_cdsAdd(g_app, nm, 0, dl);
    }
    if (g_tqAsked && !once) {
      once = true;
      bmw::BasicString<char> nm(kCdsProps[kCdsTq]);
      CdsDelegate dl;
      dl.object = (void *)(unsigned long)kCdsTq;
      dl.stub = &cdsChanged;
      g_cdsAdd(g_app, nm, 0, dl);
    }
  }
}
void *cdsSym(const char *name) {
  void *f = dlsym((void *)-2 /* RTLD_DEFAULT on QNX */, name);
  if (!f) {
    void *h = dlopen(0, 2);
    if (h)
      f = dlsym(h, name);
  }
  return f;
}
// The menu, the USB update, the logs and the uninstall have to survive anything this file does. This code runs inside the HMI, so
// a fault here is the one that takes them away - v3.2 proved it. Two guards stand in front of it.
//
// First, it is the LAST thing onInit does: every handler, model and menu row is already registered before a single CDS symbol is
// looked up, so even a hard fault here leaves a menu that was already built.
//
// Second, it disarms itself. A marker file is written before the first subscription and removed only once the plugin has been
// running with live callbacks for thirty seconds. If the plugin starts and finds the marker still there three times in a row, those starts did not
// survive: what then follows stands at cdsHow() below. The driver does not have to do anything, does
// not need SSH, and the menu is back on the next start of the car. Turning it on again is deleting cds_off from the menu's
// settings folder - and a reinstall or an uninstall clears it with everything else.
//
// 상허니 (log of 2027-01-01 17:41: no speed, no gear, no driving mode the whole evening, and no crash among the head unit's dumps; 2027-01-02 13:13 "차 정보
// 읽기가 안될 때 복구하는 방법은 없어?"): a start that ends within 30 s is mostly the ignition switched off again, so nothing in here is for good any more.
// One or two of them in a row change nothing. From the third on the car is read a minute after the start (cds_late), which a short start never reaches.
// Only where that too ends within 30 s it is off, for two starts, and then tried again a minute after the start. 30 s lived through clear it all; "Restart
// head unit" in the menu or an install (usb.sh) does too. 0 = not at this start, 1 = now, 2 = in a minute
int cdsHow() {
  const bool wasOff = flagGet(kCdsOff), tried = flagGet(kCdsTry);
  if (offStands(kCdsOff, 2)) {
    logLine("CarPlayMenu: CDS: off at this start (cds_off); tried again after two starts, or by Restart head unit in the menu");
    return 0;
  }
  unlink(kCdsTry);
  if (wasOff) {
    flagSet(kCdsLate, true);
  } else if (tried && flagGet(kCdsLate)) {
    flagSet(kCdsOff, true);
    logLine("CarPlayMenu: CDS: a start a minute late did not survive 30 s either: off for this start and two more (cds_off). The menu,");
    logLine("CarPlayMenu: CDS: the USB update, the logs and the uninstall are untouched.");
    return 0;
  } else if (tried) {
    const bool second = flagGet(kCdsFail1), third = flagGet(kCdsFail2);
    flagSet(third ? kCdsLate : second ? kCdsFail2 : kCdsFail1, true);
    logLine("CarPlayMenu: CDS: the last start ended within 30 s (the ignition?): on again");
  }
  if (!flagGet(kCdsLate)) return 1;
  logLine("CarPlayMenu: CDS: the last starts were short: the car is read in a minute (cds_late)");
  return 2;
}
void cdsStart(bmw::PluginApp *self) {
  const int how = cdsHow();
  if (!how) return;
  if (offStands(kWakeTry, 2)) {
    g_wakeBarred = true;
    logLine("CarPlayMenu: CDS: the last empty message was not survived: none at this start (cds_wake_try)");
  }
  hud::g_everySec = &everySec;
  if (flagGet(kTqTry)) {
    unlink(kTqTry);
    g_tqBarred = true;
    logLine("CarPlayMenu: CDS: the torque gave no value before the last end: left out until the next start");
  }
  if (flagGet(kGTry)) {
    unlink(kGTry);
    g_gBarred = true;
    logLine("CarPlayMenu: CDS: the G values had not come before the last end: left out until the next start");
  }
  if (flagGet(kStTry)) {  // v4.5
    unlink(kStTry);
    g_stBarred = true;
    logLine("CarPlayMenu: CDS: the steering wheel gave no value before the last end: left out until the next start");
  }
  if (offStands(kStStall, 5)) {
    g_stBarred = true;
    logLine("CarPlayMenu: CDS: the steering wheel is left out (cds_st_stall): tick its row again to try");
  }
  if (offStands(kGStall, 5)) {
    g_gBarred = true;
    logLine("CarPlayMenu: CDS: the G values are left out (cds_g_stall): tick their row again to try");
  }
  g_cdsAdd = (CdsAddFn)cdsSym("_ZN3bmw9PluginApp33cdsAddPropertyChangedEventHandlerERNS_11BasicStringIcEEjRKNS_8DelegateIbRKNS1_ItEEvvvEE");
  g_cdsPost = (PostFn)cdsSym("_ZN3bmw9PluginApp4postEPNS_8RunnableEj");
  g_cdsRemove = (CdsRemoveFn)cdsSym("_ZN3bmw9PluginApp36cdsRemovePropertyChangedEventHandlerERNS_11BasicStringIcEE");
  if (offStands(kAskTry, 2)) {   // the HMI did not survive it once: not for two starts
    g_askBarred = true;
    logLine("CarPlayMenu: CDS: asking anew is left out (cds_ask_try)");
  }
  void **base = (void **)cdsSym("_ZTVN3bmw8RunnableE");
  char b[200];
  snprintf(b, sizeof b, "CarPlayMenu: CDS: subscribe %s, post %s, Runnable vtable %s", g_cdsAdd ? "found" : "MISSING",
           g_cdsPost ? "found" : "MISSING", base ? "found" : "missing");
  logLine(b);
  if (!g_cdsAdd || !g_cdsPost)
    return;  // a firmware without them: the plugin still loads, nothing else changes
  if (base)
    memcpy(g_cdsRunVtbl, base, sizeof g_cdsRunVtbl);
  else
    g_cdsRunVtbl[0] = g_cdsRunVtbl[1] = 0;
  g_cdsRunVtbl[2] = (void *)&cdsRunNoop;
  g_cdsRunVtbl[3] = (void *)&cdsRunNoop;
  g_cdsRunVtbl[4] = (void *)&cdsRunRun;
  g_cdsRun.vptr = g_cdsRunVtbl + 2;
  memcpy(g_kickVtbl, g_cdsRunVtbl, sizeof g_kickVtbl);  // v3.4
  g_kickVtbl[4] = (void *)&kickRun;
  g_kick.vptr = g_kickVtbl + 2;
  g_kickOn = guardIn(kKickTry, kKickOnce, kKickOff, "Looper kick");
  if (how == 2) { g_cdsWait = true; return; }   // everySec, a minute from now
  flagSet(kCdsTry, true);     // cleared by the first table, 30 s of live callbacks later
  g_cdsPost(self, &g_cdsRun, 1500);
}

// ---- v4.4: the Screen window question on the HMI side, read-only ---------------------------------------------------------------
// The same three questions the mm-ipod side asks (kombi.h ScreenProbe), asked from inside the HMI, because the two processes may
// not have the same graphics rights and we need to know which one could ever own the PiP window. It creates a context, reads the
// display count and the two displays' sizes, and destroys the context. No window is made and no picture is posted.
// It carries the same self-disarming guard as the CDS collector: a marker before the first call, cleared right after the context
// is destroyed. If a start finds the marker still there, the probe switches itself off for good (screen_off) and the menu comes
// back on the next start of the car.
const char *const kScrTry = "/var/opt/hmi/data/rw/carplaymenu/screen_try";
const char *const kScrOff = "/var/opt/hmi/data/rw/carplaymenu/screen_off";

void screenProbeHmi(void) {
  char p[260];
  snprintf(p, sizeof p, "%s/kombi_screen_probe", kCfgDir);
  if (!flagGet(p))
    return;
  if (flagGet(kScrOff)) {
    logLine("CarPlayMenu: SCREEN (HMI): off (screen_off)");
    return;
  }
  if (flagGet(kScrTry)) {
    flagSet(kScrOff, true);
    unlink(kScrTry);
    logLine("CarPlayMenu: SCREEN (HMI): the last start did not survive the probe - it is off from now on (screen_off). The menu,");
    logLine("CarPlayMenu: SCREEN (HMI): the USB update, the logs and the uninstall are untouched. Delete screen_off to try again.");
    return;
  }
  void *lib = 0;
  const char *const kLibs[4] = { "libscreen.so.1", "libscreen.so", "/lib/graphics/libscreen.so.1",
                                 "/usr/lib/libscreen.so.1" };
  for (int i = 0; i < 4 && !lib; i++)
    lib = dlopen(kLibs[i], 2);
  if (!lib) {
    logLine("CarPlayMenu: SCREEN (HMI): libscreen not found: the HMI cannot reach Screen either");
    return;
  }
  typedef int (*CtxNew)(void **, int);
  typedef int (*CtxDel)(void *);
  typedef int (*GetIv)(void *, int, int *);
  typedef int (*GetPv)(void *, int, void **);
  CtxNew ctxNew = (CtxNew)dlsym(lib, "screen_create_context");
  CtxDel ctxDel = (CtxDel)dlsym(lib, "screen_destroy_context");
  GetIv ctxIv = (GetIv)dlsym(lib, "screen_get_context_property_iv");
  GetPv ctxPv = (GetPv)dlsym(lib, "screen_get_context_property_pv");
  GetIv dispIv = (GetIv)dlsym(lib, "screen_get_display_property_iv");
  int found = (ctxNew ? 1 : 0) + (ctxDel ? 1 : 0) + (ctxIv ? 1 : 0) + (ctxPv ? 1 : 0) + (dispIv ? 1 : 0);
  snprintf(p, sizeof p, "CarPlayMenu: SCREEN (HMI): libscreen opened, context calls resolved: %d of 5", found);
  logLine(p);
  if (!ctxNew || !ctxIv || !ctxPv || !dispIv)
    return;
  flagSet(kScrTry, true);
  void *ctx = 0;
  if (ctxNew(&ctx, 1) || !ctx) {
    logLine("CarPlayMenu: SCREEN (HMI): the context was refused: the HMI may not be allowed window management");
    unlink(kScrTry);
    return;
  }
  int count = 0;
  if (ctxIv(ctx, 59 /* DISPLAY_COUNT */, &count)) {
    logLine("CarPlayMenu: SCREEN (HMI): the display count could not be read");
  } else {
    snprintf(p, sizeof p, "CarPlayMenu: SCREEN (HMI): displays: %d", count);
    logLine(p);
    void *d[8];
    for (int i = 0; i < 8; i++)
      d[i] = 0;
    if (count >= 2 && !ctxPv(ctx, 60 /* DISPLAYS */, d) && d[0] && d[1]) {
      for (int i = 0; i < 2; i++) {
        int size[2];
        size[0] = size[1] = 0;
        if (dispIv(d[i], 40 /* SIZE */, size)) {
          snprintf(p, sizeof p, "CarPlayMenu: SCREEN (HMI): display %d: its size could not be read", i);
          logLine(p);
          continue;
        }
        snprintf(p, sizeof p, "CarPlayMenu: SCREEN (HMI): display %d is %d x %d", i, size[0], size[1]);
        logLine(p);
        if (i == 1)
          logLine(size[0] == 800 && size[1] == 480
                      ? "CarPlayMenu: SCREEN (HMI): display 1 is the 800 x 480 the PiP backing needs: the picture path is open"
                      : "CarPlayMenu: SCREEN (HMI): display 1 is NOT 800 x 480: the PiP backing would be refused");
      }
    } else if (count < 2) {
      logLine("CarPlayMenu: SCREEN (HMI): fewer than two displays: there is no display index 1 here");
    }
  }
  if (ctxDel)
    ctxDel(ctx);
  unlink(kScrTry);  // the probe came back: it is not blamed for anything that happens later
  logLine("CarPlayMenu: SCREEN (HMI): done; nothing was drawn and no window was made");
}

bool appOnInit(bmw::PluginApp *self) {
  typedef bool (*Stub)(void *, const bmw::Parcel &);
  static const Stub stubs[] = { onFullscreen, onKnob, onPad,    onTap, onTwo, onZoom,   onHud,
                                onFill,       onBlink, onHudDbg, onDbg, onTime, onOffNavi,
                                onCompass,    onSong, onBitmap,
                                onIdle,       onIdleRoad, onIdleClock, onIdleDate, onIdleComp, onIdleSong, onSdLog, onIdleProbe, onOverlay, onPipProbe,
                                onScrProbe, onNavDump, onPipOn, onPipLane, onPipSong, onPipRpm, onPipBmw, onPipLimit, onPipLow, onPipLowIdle, onPipDate, onPipRoad, onPipPark, onPipSport, onPipSportRoute, onVoice, onPipG, onPipAr, onRowPIPNEXT, onRowPIPETA, onRowPIPBAR, onRowPIPGEAR, onRowARLANE, onRowARGULL, onRowARMOVE, onRowARNEXT, onRowARETA, onRowLEAD, onRowSOLO, onIdleAr, onParkAr, onRowARBEND, onRowARROAD, onRowARSIDE, onRowBELOW, onRowARLINE, onRowTURN70, onRowMAPEND, onRowMAPTURN, onRowARMAPEND, onRowARMAPTURN, onPipMap, onIdleMap, onRowWHITE };
  // v1.9.06: one handler for every row of g_options (v1.9.05 added two rows and no handlers: they did nothing in the car)
  static_assert(sizeof stubs / sizeof stubs[0] == OPT_N, "a handler for every option row");
  static const Stub sens[3] = { onSensLow, onSensMid, onSensHigh };
  for (int i = 0; i < OPT_N; i++) {
    if (kHudOnly && !inHudMenu(i))
      continue;  // rows the HUD-only menu does not have
    bmw::ActionDelegate d;
    d.object = self;
    d.stub = stubs[i];
    self->addHandler(g_options[i].action, d);
  }
  for (int k = 0; k < 3 && !kHudOnly; k++) {
    bmw::ActionDelegate d;
    d.object = self;
    d.stub = sens[k];
    self->addHandler(kSens[k].action, d);
  }
  static const Stub cols[3] = { onColOrange, onColGrey, onColWhite };
  for (int k = 0; k < 3 && !kHudOnly; k++) {  // v1.1: the HUD-only menu has no Effect colour page
    bmw::ActionDelegate d;
    d.object = self;
    d.stub = cols[k];
    self->addHandler(kColours[k].action, d);
  }
  static const Stub cars[kNCars] = { onCar0, onCar1, onCar2, onCar3, onCar4, onCar5, onCar6 };
  for (int k = kNCars - 1; k < kNCars; k++) {  // v2.3: (the owner: "BMW G 시리즈 (이더넷 계기판) 항목만 남기고") one row
    bmw::ActionDelegate d;
    d.object = self;
    d.stub = cars[k];
    self->addHandler(kCars[k].action, d);
  }
  {  // v2.9: "usual mode", the other half of the AR row
    bmw::ActionDelegate d;
    d.object = self;
    d.stub = onIdleUsual;
    self->addHandler(kModes[0].act, d);  // v3.1
    d.stub = onParkUsual;
    self->addHandler(kModes[1].act, d);
    d.stub = onPipUsual;
    self->addHandler(kArUsualAct, d);
    d.stub = onArTurn;   // v3.5
    self->addHandler(kArTurnAct, d);
    static const Stub tilts[4] = { onTilt0, onTilt10, onTilt15, onTilt20 };   // v3.5
    for (int k = 0; k < 4; k++) {
      d.stub = tilts[k];
      self->addHandler(kTilts[k].act, d);
    }
  }
  {  // v1.4: both menus
    bmw::ActionDelegate d;
    d.object = self;
    d.stub = usb::onCopy;
    self->addHandler(usb::kActCopy, d);
    d.stub = usb::onUpdate;
    self->addHandler(usb::kActUpdate, d);
    d.stub = usb::onReboot;
    self->addHandler(usb::kActReboot, d);  // v1.5.02
    d.stub = usb::onRemove;
    self->addHandler(usb::kActRemove, d);  // v5.1
    d.stub = usb::onOff;
    self->addHandler(usb::kActOff, d);
    d.stub = usb::onBack;
    self->addHandler(usb::kActBack, d);  // v4.4
    d.stub = usb::onMapInfo;
    self->addHandler(usb::kActMapInfo, d);
    d.stub = usb::onVersion;
    self->addHandler(usb::kActVersion, d);  // v1.6
    d.stub = usb::onTest5;
    self->addHandler(usb::kActTest5, d);  // v1.9.12, the owner's Tests folder (no row in the other menu: never pressed there)
    d.stub = usb::onTest6;
    self->addHandler(usb::kActTest6, d);  // v1.9.13
    d.stub = usb::onTest7;
    self->addHandler(usb::kActTest7, d);  // v1.9.14
  }
  modesInit();
  bool ok = self->onInit();  // non-virtual call = the base implementation
  for (int i = 0; i < OPT_N; i++)
    if (!kHudOnly || inHudMenu(i))
      self->updateModel(g_options[i].model, g_options[i].on);
  self->updateModel(kArUsualModel, !g_options[OPT_PIPAR].on && !g_options[OPT_PIPMAP].on);
  for (int k = 0; k < 2; k++)
    self->updateModel(kModes[k].model, !g_options[kModes[k].opt].on && !(k == 0 && g_options[OPT_IDLEMAP].on));
  self->updateModel(kArTurnModel, arTurnNow());   // v3.5
  for (int k = 0, t = tiltNow(); k < 4; k++)
    self->updateModel(kTilts[k].model, k == t);   // v3.5
  int lv = sensLevel(padMm());
  for (int k = 0; k < 3 && !kHudOnly; k++)
    self->updateModel(kSens[k].model, k == lv);
  int cl = colourLevel();
  for (int k = 0; k < 3 && !kHudOnly; k++)
    self->updateModel(kColours[k].model, k == cl);
  int ct = carLevel();
  for (int k = kNCars - 1; k < kNCars; k++)
    self->updateModel(kCars[k].model, k == ct);
  self->updateModel(usb::kModelReboot, false);
  self->updateModel(usb::kModelCopy, false);
  self->updateModel(usb::kModelOff, g_off);
  self->updateModel(usb::kModelBack, false);
  self->updateModel(usb::kModelMapInfo, false);
  self->updateModel(usb::kModelUpdate, false);
  self->updateModel(usb::kModelVersion, false);
  logLine("CarPlayMenu: onInit, handlers registered");
  screenProbeHmi();  // v4.4: read-only, self-disarming; before CDS so CDS stays the last thing of all
  cdsStart(self);  // v4.0: LAST, so the menu is fully built before any of it runs
  return ok;
}

}  // namespace

extern "C" void *CarPlayMenu_create(bmw::IDispatcher &disp, const char *name, const bmw::Bundle &params,
                                    const bmw::Bundle &config) {
  void *obj = malloc(0x200);
  if (!obj)
    return 0;
  memset(obj, 0, 0x200);
  new (obj) bmw::PluginApp(disp, bmw::BasicString<char>(name ? name : "CarPlayMenu"), 1, 0, bmw::RHMI_INTERFACE_VERSION_1, params,
                           config);
  void **base = *reinterpret_cast<void ***>(obj);  // bmw::PluginApp's vtable (entry point)
  memcpy(g_vtbl, base - 2, sizeof(g_vtbl));        // [offset-to-top, typeinfo, 41 slots]
  g_vtbl[2 + kSlotOnInit] = reinterpret_cast<void *>(&appOnInit);
  *reinterpret_cast<void ***>(obj) = g_vtbl + 2;
  g_app = reinterpret_cast<bmw::PluginApp *>(obj);
  logLine("CarPlayMenu: create ok");
  detectBuild();
  loadOptions();
  g_safe = flagGet(kSafeMode);
  g_off = flagGet(kOff);
  applyAtStart();
  startStableTimer();  // boot.sh's bootloop guard: boot_pending goes after kStableS
  return obj;
}
extern "C" void CarPlayMenu_destroy(void *app) {
  if (!app)
    return;
  void **vt = *reinterpret_cast<void ***>(app);  // vtable[0] = complete destructor (~D1), without free
  reinterpret_cast<void (*)(void *)>(vt[0])(app);
  free(app);
}

struct pai {
  unsigned version;
  const char *name;
  const char *vendor;
  unsigned rhmi;
  void *create;
  void *destroy;
};
__attribute__((used, visibility("default"))) struct pai pluginAppInfo = {
  1, "CarPlay Advanced Settings", "CarPlay Advanced", 1, (void *)CarPlayMenu_create, (void *)CarPlayMenu_destroy
};
