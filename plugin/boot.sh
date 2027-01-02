#!/bin/ksh
# CarPlay Advanced Settings (plugin CarPlayMenu): the links its switches need, made before the HMI starts.
#
# The switches are files in $D (the plugin writes them; this script only reads them). Two of them work through path-manager links
# (ln -sP), which the system forgets at every reboot, so this runs at every boot, before the HMI and before the CarPlay drivers:
#   one line at the top of /bin/start_screen.sh (carplay-advanced.sh install); the HMI process needs /dev/screen, which that script
#   creates, so the line always runs first
# It is also run by restart.sh ("Restart to apply"). Running it twice is harmless: a link is replaced, never a real file.
# In the car /var (-> /fs/sda1), /opt/hmi/data and the HMI's rw (-> ID5) are path-manager links the launcher makes AFTER
# /bin/start_screen.sh runs (seen on HMI ID5_1703-490), so at boot the switches are read from the disk itself; the links made here
# point there too. The disk is mounted long before (devb-sdmmc, fs-qnx6 /fs/sda1).
# v3.3: put here by NEXTHUD's update from USB ("version" is there and usb.sh, which it does not know, is not) and not yet the whole install: see update.sh
[ ! -f "${0%/*}/usb.sh" ] && [ -f "${0%/*}/version" ] && [ -f "${0%/*}/update.sh" ] && exec /bin/ksh "${0%/*}/update.sh" boot "$@"
D=${CPM_DIR:-/var/opt/hmi/data/rw/carplaymenu}          # CPM_DIR, CPM_PLUGIN_DIR, CPM_LOG: tests only
[ -d $D ] || D=/fs/sda1/opt/hmi/data/ID5/carplaymenu
rm -f $D/kombi_mirror $D/mirror_try 2>/dev/null   # v6.0: the cars beside are gone
PL=${CPM_PLUGIN_DIR:-${D%/carplaymenu}/Plugins/CarPlayMenu}
LOG=${CPM_LOG:-/dev/shmem/carplaymenu.log}
# v1.5.02: the logs kept on the disk ($D/logs): every line here, the plugin's (cpm.cpp) and usb.sh's go to the same name there too.
# At a boot (not while the HMI runs: the installer's relink) each turns into .1, the .1 into .2 ... .4: this boot and the four before.
K=$D/logs
# 상허니 (2026-12-30 12:35 "카플레이에서 우리 프로그램 기능만 없애서 다른 프로그램을 설치하여 사용 할 수 있게 하고 설정 메뉴는 그대로 남겨 USB에 파일 넣고 업데이트 하면 복원"):
# features_off (usb.sh off): no picture process and no link from here, so CarPlay and the HUD are the factory's; the menu, the logs and the USB rows stay
# (the watcher below takes them). An install takes the file away (carplay-advanced.sh)
OFF=; [ -f $D/features_off ] && OFF=1
BOOT=1
[ "$(pidin -p HmiMain3D 2>/dev/null | grep -c HmiMain3D)" != 0 ] && BOOT=
if [ -n "$BOOT" ] && mkdir -p $K 2>/dev/null; then
  for b in carplaymenu.log carplaymenu-usb.log carplaymenu-update.log cpa-pip.log; do  # v3.2: and the PiP's (pipon.h keepPip)
    for n in 3 2 1; do [ -f $K/$b.$n ] && mv -f $K/$b.$n $K/$b.$((n + 1)); done
    [ -f $K/$b ] && mv -f $K/$b $K/$b.1
  done
fi
log() { echo "CarPlayMenu: boot.sh: $*" >> $LOG; echo "CarPlayMenu: boot.sh: $*" >> $K/carplaymenu.log 2>/dev/null; }
on=; for f in fullscreen remap_knob remap_touchpad two_finger media_gestures hud_guidance; do [ -f $D/$f ] && on="$on $f"; done
log "start, switches in $D:${on:- none}"

# Bootloop guard. This script writes $D/boot_pending at every boot; the plugin deletes it once the HMI has run with it for a minute
# (kStableS in cpm.cpp), and "Restart to apply" deletes it before its reboot. Still there at the next boot = that boot failed (an HMI
# crash and watchdog reset, or a power cut within the first minute). $D/boot_strikes counts failed boots in a row:
#   * 3 in a row: SAFE MODE ($D/safe_mode): no links from here, and the plugin applies none of its switches (no code patches, no
#     hooks); the menu still works. It stays until "Restart to apply" (the plugin deletes safe_mode) or `rm $D/safe_mode`.
#   * 3 more in a row while in safe mode (the plugin itself is the problem): the plugin is disabled, its manifest renamed to
#     CarPlayMenu.manifest.disabled. Rename it back to enable it again.
# One failed boot alone changes nothing (before, it disabled the plugin at once).
# Only at boot: run while HmiMain3D is up (the installer's relink) it leaves the count and boot_pending alone.
guard() {
  n=0; [ -f $D/boot_strikes ] && read n < $D/boot_strikes
  case "$n" in [0-9]|[0-9][0-9]) ;; *) n=0 ;; esac
  if [ -f $D/boot_pending ]; then n=$((n + 1)); log "the last boot did not run a minute with the plugin (failed boots in a row: $n)"; else n=0; fi
  if [ $n -ge 3 ]; then
    if [ ! -f $D/safe_mode ]; then
      echo 1 > $D/safe_mode && log "SAFE MODE: $n failed boots in a row; the switches are not applied until Restart to apply"
    elif [ -f $PL/CarPlayMenu.manifest ]; then
      mv $PL/CarPlayMenu.manifest $PL/CarPlayMenu.manifest.disabled && log "PLUGIN DISABLED: $n failed boots in a row in safe mode"
    fi
    n=0
  fi
  echo $n > $D/boot_strikes
  rm -f $D/boot_pending
  [ -f $PL/CarPlayMenu.manifest ] && echo 1 > $D/boot_pending
}
if [ -f $PL/hud_only ]; then
  # the HUD-only menu (turn-by-turn-only install) patches nothing and may never be started (a car not coded for apps): no guard
  rm -f $D/boot_pending $D/boot_strikes
elif [ -z "$BOOT" ]; then
  log "HMI running: not a boot, bootloop guard left as it is"
else
  guard
fi
# v5.0: our PiP (src/pipon.h, libcpprobe.so with CPA_PIP_RUN=1): our picture in the G30 HUD through the picture-in-picture, while
# CarPlay runs and the menu's "PiP" (kombi_pip) is ticked. Only at a boot, not in safe mode, one keeper at a time. Its own guard:
# pip_try is made here and removed by the loop after 60 s; still there at the next boot = that boot may have died with it. v2.4 (car
# 2026-12-25 12:51: a restart from the menu 48 s after a start counted as a death, one was enough, and the row to tick again is gone since
# v2.1: no picture in the HUD until v2.3 was installed again): pip_try counts, three in a row make pip_off; a restart asked for in the
# menu (usb.sh reboot) takes pip_try and pip_off away, so it never counts and it is also the way back. If it stops, the KOMBI worker's
# CarPlay arrows come back by themselves (rgkombi.cpp pipAlive). Its log: /dev/shmem/cpa-pip.log. Tests: only with CPM_PIP=1.
PPID_F=${CPM_PPID:-/dev/shmem/carplaymenu-pip.pid}
if [ -n "$BOOT" ] && { [ -z "$CPM_DIR" ] || [ -n "$CPM_PIP" ]; } && [ ! -f $D/safe_mode ] && [ -z "$OFF" ]; then
  t=0
  if [ -f $D/pip_try ]; then
    t=$(cat $D/pip_try 2>/dev/null)
    case "$t" in [1-9]) ;; *) t=1 ;; esac
    log "PiP: the last start ended within 60 s of it ($t in a row)"
    # 상허니 (2027-01-02 13:13 "설계를 잘못하였거나"): three short starts in a row (the car moved about) are no fault of the picture's, and it stayed off
    # until somebody restarted the head unit. Now it begins a minute late then (4), which a short start never reaches; one that dies there too
    # leaves it out for two starts (pip_off counts them), and then it is tried again in the same way
    if [ $t -ge 4 ]; then
      rm -f $D/pip_try
      echo 0 > $D/pip_off
      log "PiP: it ended within 60 s a minute after the start too: off for this start and two more (pip_off)"
    fi
  fi
  if [ -f $D/pip_off ]; then
    o=$(cat $D/pip_off 2>/dev/null)
    case "$o" in [0-9]) ;; *) o=1 ;; esac
    if [ $o -ge 3 ]; then rm -f $D/pip_off; t=3; else echo $((o + 1)) > $D/pip_off; fi
  fi
  h=$(cat $PPID_F 2>/dev/null)
  case "$h" in ''|*[!0-9]*) h= ;; esac
  # v3.3: the PiP is always on (cpm.cpp since v2.1), but only the menu made its file, after this has looked: over another plugin (the
  # fork, NEXTHUD) or on a new car the HUD stayed empty until a second restart
  [ -f $D/kombi_pip ] || echo 1 > $D/kombi_pip 2>/dev/null
  if [ ! -f $D/kombi_pip ]; then
    :
  elif [ -f $D/pip_off ]; then
    log "PiP: pip_off: not started at this start"
  elif [ ! -f $PL/libcpprobe.so ]; then
    log "PiP: no libcpprobe.so"
  elif [ -n "$h" ] && kill -0 "$h" 2>/dev/null; then
    log "PiP already running (keeper pid $h)"
  else
    LATE=
    if [ $t -ge 3 ]; then
      LATE=${CPM_PIP_LATE:-60}
      echo 3 > $D/pip_try
      log "PiP: the last starts were short: it begins in $LATE s"
    else
      echo $((t + 1)) > $D/pip_try
    fi
    (
      trap '' HUP
      [ -n "$LATE" ] && { sleep $LATE; echo 4 > $D/pip_try; }
      n=0
      while [ $n -lt 5 ] && [ ! -f $D/pip_off ]; do
        CPA_PIP_RUN=1 LD_PRELOAD=$PL/libcpprobe.so /bin/cat < /dev/null > /dev/null 2>&1
        r=$?
        n=$((n + 1))
        echo "pip: the process ended ($r), run $n of 5" >> /dev/shmem/cpa-pip.log
        echo "pip: the process ended ($r), run $n of 5" >> $K/cpa-pip.log 2>/dev/null  # v3.2
        rm -f /dev/shmem/cpa-pip.alive
        sleep 10
      done
    ) < /dev/null > /dev/null 2>&1 &
    echo $! > $PPID_F
    log "PiP started (keeper pid $!)"
    [ -z "$LATE" ] && PIP_ON=1       # late: the watcher below takes the menu's rows meanwhile (whoever removes the request has it)
  fi
fi
# v4.3 (the owner, 2026-12-26: a restart from the menu without CarPlay): the PiP process also takes the menu's "Restart head unit" and
# USB rows where no CarPlay session does (pipon.h usbStep). Where it was not started (pip_off, safe mode), this looks every 3 s instead
if [ -n "$BOOT" ] && [ -z "$PIP_ON" ] && { [ -z "$CPM_DIR" ] || [ -n "$CPM_PIP" ]; }; then
  (
    trap '' HUP
    Q=/dev/shmem/carplaymenu-usbreq
    while sleep 3; do
      [ -f $Q ] || continue
      sleep 1                        # mm-ipod first: it takes one within 0.3 s
      read -r w ms act < $Q 2>/dev/null || continue
      case "$w $act" in "USB1 copy"|"USB1 update"|"USB1 reboot"|"USB1 remove"|"USB1 off"|"USB1 back") ;; *) continue ;; esac
      rm $Q 2>/dev/null || continue
      /bin/ksh $PL/usb.sh $act pip
    done
  ) < /dev/null > /dev/null 2>&1 &
  log "the menu's restart and USB rows without CarPlay: watched here (pid $!)"
fi
# 상허니 (2027-01-02 14:09 "100mb가 줄었어. 불필요한 파일, 로그 지워줘"): an update from USB is first copied to $UP and installed from there. That copy stayed
# (36 MB with the map) and nothing reads it again: it goes, 100 s into a boot, not while an update or an install runs. Folders with a package's name only.
# And how much room there is, into the log at every start
# 14:11 "업데이트할 때 이전버전 말고 불필요한거는 지워줘. 특히 예전에 분석을 위해 쌓았던 로그와 이제는 남기지 않지만 파일이 남아 있는 경우 정리해줘": what is in our
# logs folder and no version writes any more (v6.2's cpa-conn.log ..: an install carries the whole folder on) goes at any boot; at the first boot after an
# install (the settings folder is new: no room_done) the logs of earlier starts too, but for the newest of each: the drive and the update just before.
# The version before (carplay-advanced-backups) is never touched here, nor the unit's own files
UP=/fs/sda1/opt/cpa-own; OU=/fs/sda1/opt/carplay-advanced-upload; RL=/var/iap/rghook.log; US=100; UL=/dev/shmem/carplaymenu-usb.lock; IL=/var/opt/carplay-advanced.lock
[ -n "$CPM_DIR" ] && { UP=$CPM_UP; OU=$CPM_UP/upload; RL=$CPM_UP/rghook.log; US=${CPM_UP_S:-0}; UL=$CPM_UP/usb.lock; IL=$CPM_UP/inst.lock; }   # tests only
if [ -n "$BOOT" ] && [ -n "$UP" ]; then
  (
    trap '' HUP
    sleep $US
    if [ ! -f $UL ] && [ ! -d $IL ] && [ -s $PL/usb.sh ]; then
      for o in $UP/CPA_own* $UP/G30-* $UP/nbtevo*; do
        [ -d "$o" ] && rm -rf "$o" && log "room: the update's copy removed: ${o##*/}"
      done
      [ -d $OU ] && rm -rf $OU && log "room: an earlier upload from a computer removed"
      x=0
      for o in $K/carplaymenu*.log* $K/cpa-*.log*; do   # 상허니 (2027-01-02 15:03 "우리 프로그램에서 만든게 아닌것도 삭제되나?"): our names only, nothing else
        [ -f "$o" ] || continue
        case "${o##*/}" in
          carplaymenu.log|carplaymenu-usb.log|carplaymenu-update.log|cpa-pip.log|cpa-stall.log|cpa-stall.log.1) continue ;;
          carplaymenu.log.1|carplaymenu-usb.log.1|carplaymenu-update.log.1|cpa-pip.log.1) continue ;;
          carplaymenu.log.[2-4]|carplaymenu-usb.log.[2-4]|carplaymenu-update.log.[2-4]|cpa-pip.log.[2-4]) [ -f $D/room_done ] && continue ;;
          carplaymenu.log.old|carplaymenu-usb.log.old|carplaymenu-update.log.old|cpa-pip.log.old) [ -f $D/room_done ] && continue ;;
        esac
        rm -f "$o" && x=$((x + 1))
      done
      if [ ! -f $D/room_done ]; then
        for o in $RL.2 $RL.3 $RL.4; do [ -f $o ] && rm -f $o && x=$((x + 1)); done
        echo 1 > $D/room_done
      fi
      [ $x -gt 0 ] && log "room: $x old logs removed"
    fi
    set -- $(df -k -P $D 2>/dev/null)   # 7 words of heading, then: filesystem, blocks, used, available
    [ -n "${11}" ] && log "room: ${11} KB free"
  ) < /dev/null > /dev/null 2>&1 &
fi
if [ -f $D/safe_mode ]; then log "safe mode: no links"; exit 0; fi
if [ -n "$OFF" ]; then log "features_off: no picture, no links: the factory CarPlay; an install from USB brings it all back"; exit 0; fi

# relink <file in $D> <system path> <switch>: the system path resolves to our file while the switch is on, to the original otherwise
relink() {
  [ -L "$2" ] && rm -f "$2"          # only an earlier path-manager link, never the real file
  [ -f "$D/$3" ] && [ -f "$D/$1" ] && ln -sP "$D/$1" "$2" && log "linked $2 -> $D/$1"
}

# Enable fullscreen: the MINI iDrive 5 layout with the wide CarPlay slot (written by the plugin, src/pbwpatch.h)
# The HMI reads it as /opt/hmi/data/ro/... (-ro=, starter.cfg); /opt/hmi/data may not exist yet at boot, so both spellings are linked
# (ln -sP does not need the path to exist; the longer registered path wins)
relink Spec_State_Merged.pbw /opt/hmi/data/ro/mini/id5/widget/generated/Spec_State_Merged.pbw fullscreen
relink Spec_State_Merged.pbw /opt/hmi/ID5/data/ro/mini/id5/widget/generated/Spec_State_Merged.pbw fullscreen
# ... on a BMW the HMI's common layout instead (the plugin writes one of the two files, by the car's brand)
relink Spec_State_Merged-common.pbw /opt/hmi/data/ro/common/widget/generated/Spec_State_Merged.pbw fullscreen
relink Spec_State_Merged-common.pbw /opt/hmi/ID5/data/ro/common/widget/generated/Spec_State_Merged.pbw fullscreen
# carplay.ini as the plugin wrote it for what is on (1180 wide for fullscreen, NudgeSupport for the knob directions; Connectivity reads
# it when it starts). The plugin deletes its copy when nothing needs it, so the file itself is the switch.
relink carplay.ini /opt/conn/data/carplay/carplay.ini carplay.ini
# ... and Connectivity's working copy, which is what CarPlay reads (once, when Connectivity starts): NudgeSupport, the touchpad. Connectivity
# writes it from the template only when coded values change, so the template above alone never reached CarPlay in the car (2026-11-12).
# /var is not there yet at boot: the link is registered anyway, and the longer path wins once the launcher links /var.
relink carplay-conn.ini /var/opt/conn/carplay/carplay.ini carplay-conn.ini

# Add route guidance to HUD: mm-ipod with librghook.so, so the iPhone sends route guidance (script and binary copy by the plugin)
[ -f $D/bin/mm-ipod ] && relink mm-ipod /opt/conn/bin/carplay/mm-ipod hud_guidance

# Knob directions and two-finger touchpad: Connectivity with libcppinch.so (the plugin writes the wrapper $D/Connectivity while a
# controller or touchpad option is on, and deletes it otherwise). Whether Connectivity was already running is logged: then it only gets
# the library from the next boot.
if [ -f $D/Connectivity ] && [ -f $D/bin/Connectivity ]; then
  [ "$(pidin -p Connectivity 2>/dev/null | grep -c Connectivity)" != 0 ] && log "Connectivity was already running"
  relink Connectivity /opt/conn/bin/Connectivity Connectivity
fi
# v2.3 (the owner, 2026-12-24 22:32: "안심주행 안내음 패치 적용"): CarPlay's spoken directions also without a destination. The branch in
# Connectivity that keeps them silent was found by PirouetteFlip (github.com/PirouetteFlip/bmw-evo-id6-carplay-no-destination-voice,
# CC BY-NC-SA 4.0); src/voice.h looks it up in the car's own file and writes a changed COPY, $D/voice/Connectivity. Here the copy is
# linked over the factory path at a boot while the menu's switch (kombi_voice) is on; the factory file is never written. The link is
# gone at every reboot, so switch off + restart, or an uninstall, is the factory state.
#   $D/voice/size   the factory file's size the copy was made from; another size now (a software update): the copy is not used
#   $D/voice/try    boots in a row that did not get to "Connectivity still runs 40 s later"; at 3 the switch is taken off
# The copy is made once, by the installer's run of this script (HMI up), or in the background 45 s into a boot if it is missing.
SYSC=${CPM_CONN:-/opt/conn/bin/Connectivity}            # CPM_CONN, CPM_CONN_DISK, CPM_VOICE, CPM_VOICE_S, CPM_VOICE_CAT: tests only
SRCC=${CPM_CONN_DISK:-/fs/sda0/opt/conn/bin/Connectivity}
conn_up() { [ "$(pidin -p Connectivity 2>/dev/null | grep -c Connectivity)" != 0 ]; }
bytes() { set -- $(ls -ldL "$1" 2>/dev/null || ls -ld "$1" 2>/dev/null); echo "$5"; }
voice_src() {  # the factory file itself: on the disk, else the system path while nothing is linked over it
  if [ -f "$SRCC" ]; then echo "$SRCC"; elif [ -f "$SYSC" ] && [ ! -L "$SYSC" ]; then echo "$SYSC"; fi
}
voice_make() {
  f=$(voice_src)
  [ -n "$f" ] && [ -f $PL/libcpprobe.so ] || { log "voice: no Connectivity to read or no libcpprobe.so: no copy"; return 0; }
  set -- $(df -k -P $D 2>/dev/null)  # 7 words of heading, then: filesystem, blocks, used, available
  case "${11}" in ''|*[!0-9]*) ;; *) [ "${11}" -lt 61440 ] && { log "voice: under 60 MB free: no copy"; return 0; } ;; esac
  mkdir -p $D/voice 2>/dev/null
  rm -f $D/voice/Connectivity $D/voice/Connectivity.tmp $D/voice/size
  r=$(CPA_VOICE_IN=$f CPA_VOICE_OUT=$D/voice/Connectivity LD_PRELOAD=$PL/libcpprobe.so ${CPM_VOICE_CAT:-/bin/cat} < /dev/null 2>/dev/null)
  case "$r" in
    voice=ok*) bytes "$f" > $D/voice/size; log "voice: copy made from $f: $r" ;;
    *) log "voice: no copy, the car stays as it was: ${r:-no answer}" ;;
  esac
}
voice_ready() {
  f=$(voice_src)
  [ -n "$f" ] && [ -x $D/voice/Connectivity ] && [ -f $D/voice/size ] || return 1
  a=$(bytes "$f"); b=$(cat $D/voice/size 2>/dev/null)
  [ -n "$a" ] && [ "$a" = "$b" ] && [ "$(bytes $D/voice/Connectivity)" = "$a" ]
}
if [ -z "$CPM_DIR" ] || [ -n "$CPM_VOICE" ]; then
  if [ -z "$BOOT" ]; then
    voice_ready || voice_make
  elif [ ! -f $D/kombi_voice ]; then
    [ -f $D/voice/try ] && rm -f $D/voice/try
  elif [ -f $D/Connectivity ]; then
    log "voice: Connectivity is wrapped for the knob or touchpad: not used beside it"
  elif ! voice_ready; then
    log "voice: on, but no fitting copy yet: made in the background, used from the next start"
    ( trap '' HUP; sleep ${CPM_VOICE_S:-45}; voice_make ) < /dev/null > /dev/null 2>&1 &
  elif conn_up; then
    log "voice: Connectivity was already running: not used at this start"
  else
    n=$(cat $D/voice/try 2>/dev/null)
    case "$n" in [0-9]) ;; *) n=0 ;; esac
    if [ $n -ge 3 ]; then
      echo 2 > $D/voice/try     # 상허니 (2027-01-02): the driver's switch stays as he set it: one start without it, then one more try
      log "voice: $n starts in a row did not get through 40 s with it: left out at this start, the factory's Connectivity is used"
    else
      echo $((n + 1)) > $D/voice/try
      if ln -sP $D/voice/Connectivity $SYSC; then
        log "voice: linked $SYSC -> $D/voice/Connectivity (prompts without a destination)"
        (
          trap '' HUP
          sleep ${CPM_VOICE_S:-40}
          if conn_up; then
            rm -f $D/voice/try
            p=$(pidin -p Connectivity 2>/dev/null | grep Connectivity | while read -r a b; do echo $a; break; done)
            # v2.4: read from the running process itself, whether the instruction there is the changed one (one word, read only)
            v=$(CPA_VOICE_PID=$p CPA_VOICE_IN=$D/voice/Connectivity LD_PRELOAD=$PL/libcpprobe.so ${CPM_VOICE_CAT:-/bin/cat} < /dev/null 2>/dev/null)
            log "voice: Connectivity runs with it, 40 s after the start (pid $p, ${v:-in memory: no answer})"
          else
            rm -f $D/kombi_voice $D/voice/try
            log "voice: Connectivity is not running 40 s after the start: switched OFF, the next start uses the factory's"
          fi
        ) < /dev/null > /dev/null 2>&1 &
      else
        rm -f $D/voice/try
        log "voice: ln -sP failed: not used"
      fi
    fi
  fi
fi
exit 0
