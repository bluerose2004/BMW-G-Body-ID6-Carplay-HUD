#!/bin/ksh
# CarPlay Advanced Settings (plugin CarPlayMenu), v1.4: the menu's "Copy logs to USB" and "Install update from USB", without SSH.
#   usb.sh copy   [who]   the logs to the USB stick's top folder, as cpa_<MMDD>_<HHMM>_<kind>.log by each log's start (v1.9;
#                         v1.8.04: its last write), one already there not again, a longer copy of it in its place; no folder made
#   usb.sh reboot [who]   v1.5.02: restarts the head unit (the menu's "Restart head unit"), after any other run (2 minutes at most)
#   usb.sh update [who]   the newest package at the stick's top, in a folder CPA_own... or nbtevo... (or the same name inside it, as a zip unpacks), with
#                         plugin/, VERSION.txt and carplay-advanced.sh in it: copied to /fs/sda1/opt/cpa-own and installed like the
#                         manual install (install --mode hud --yes; the installer keeps its backup and rolls back on an error). Only
#                         the HUD-only install: the full plugin's install checks the HMI by hash, which needs a computer.
#   usb.sh remove [who]   v5.1, 상허니 (2026-12-29 17:15 "설정에서 프로그램 삭제하는 기능도 넣어줘. HUD 내가 개발한 모듈만 아예 삭제하는걸로 ... 그리고 삭제하면 순정 카플레이가
#                         정상 동작해야해"): the installer's own uninstall (remover.sh, a copy of carplay-advanced.sh in the plugin folder), then everything of
#                         ours that is left on the unit, then a restart. See remove_all
# Started by the menu plugin (in the HMI) or, asked through /dev/shmem/carplaymenu-usbreq, by librghook inside mm-ipod (who: hmi or
# mm-ipod). One run at a time. The result for the menu: /dev/shmem/carplaymenu-usb.result ("run ...", then "ok ..." or "fail ...");
# every step in /dev/shmem/carplaymenu-usb.log, the installer's output in /dev/shmem/carplaymenu-update.log (also copied to the stick).
# Runs from a copy in /dev/shmem, so an update can replace the plugin folder under it.
# v1.5 (found in the car, 2026-11-30): QNX's /dev/shmem takes no folders (mkdir: "Function not implemented"), so the lock is a file;
# hu-omap has no touch; started by mm-ipod the script inherited its LD_PRELOAD (librghook), and once the update moved that library
# away every command failed ("Could not preload library") and the installer's rollback with them: LD_PRELOAD is dropped first.
# File names and the update log's time are the car's clock (TZ from /dev/shmem/carplaymenu-tz, written by hud.h; else Korean time).
unset LD_PRELOAD
PATH=/bin:/usr/bin:/sbin:/usr/sbin:/proc/boot:$PATH
export PATH
# v4.3: started without CarPlay (by our PiP process, or boot.sh's watcher: who = pip) there is no mm-ipod environment with the libraries'
# paths, which OnOffDSICommander needs: the same ones as mm-ipod's (rghook.log 2026-12-26), behind what is there
case ":$LD_LIBRARY_PATH:" in
  *:/opt/sys/lib:*) ;;
  *) LD_LIBRARY_PATH=${LD_LIBRARY_PATH:+$LD_LIBRARY_PATH:}/boot/lib:/lib:/opt/sys/lib:/opt/conn/lib:/opt/share/lib:/lib/graphics:/opt/hmi/lib:/opt/mm/lib
     export LD_LIBRARY_PATH ;;
esac
TZF=/dev/shmem/carplaymenu-tz
if [ -f $TZF ]; then
  read -r TZ < $TZF   # a file without a final newline makes read return 1 though TZ is set
  [ -n "$TZ" ] && export TZ
fi
# v1.9.09 (the owner, 2026-12-12: "Korean time, fixed, with a comment"): without carplaymenu-tz (hud.h writes it from the MOST
# cluster's clock, which a G series with the Ethernet KOMBI never sends) the names were UTC: a G32's log of 09:29 was cpa_1212_0029.
# Now Korean time then. An F series keeps its car's clock; a G series abroad gets Korean time in its file names (accepted).
[ -n "$TZ" ] || { TZ=KST-9; export TZ; }
SELF=/dev/shmem/carplaymenu-usb.sh
case "$0" in
  "$SELF") ;;
  *) K=/bin/ksh; [ -x $K ] || K=/bin/sh
     cp "$0" "$SELF" 2>/dev/null && exec $K "$SELF" "$@" ;;
esac
ACT=$1
WHO=${2:-?}
RES=/dev/shmem/carplaymenu-usb.result
LOG=/dev/shmem/carplaymenu-usb.log
ULOG=/dev/shmem/carplaymenu-update.log
LOCK=/dev/shmem/carplaymenu-usb.lock
DEST=/fs/sda1/opt/cpa-own
PLUGIN=/var/opt/hmi/data/rw/Plugins/CarPlayMenu
# v1.5.02: the logs kept on the disk (boot.sh keeps .1 .. .4 of each): usb.sh's lines and the installer's output go there too
KEEP=/var/opt/hmi/data/rw/carplaymenu/logs
[ -d /var/opt/hmi/data/rw/carplaymenu ] || KEEP=/fs/sda1/opt/hmi/data/ID5/carplaymenu/logs
[ -d $KEEP ] || mkdir -p $KEEP 2>/dev/null
log() { echo "usb.sh ($WHO): $*" >> $LOG; [ -z "$KEEP" ] || echo "usb.sh ($WHO): $*" >> $KEEP/carplaymenu-usb.log 2>/dev/null; }
# v2.3 (the owner, 2026-12-22: "용량이 부족해 지면 시스템 오류가 나니까 정리해야해"): this script's logs roll at 2 MB, as the
# plugin's (cpm.cpp keepLine): the file becomes .old (the one before goes), the newest lines stay
for f in $LOG $ULOG $KEEP/carplaymenu-usb.log $KEEP/carplaymenu-update.log; do
  [ -f "$f" ] || continue
  s=$(wc -c < "$f" 2>/dev/null)
  case "$s" in ''|*[!0-9\ ]*) continue ;; esac
  [ $s -gt 2097152 ] && mv -f "$f" "$f.old" 2>/dev/null
done
result() { echo "$*" > $RES; log "$*"; }

# one at a time: the lock is a file holding the running script's pid, made only if it is not there (noclobber); v1.4's lock was a
# folder, which /dev/shmem cannot hold. If the shell or /dev/shmem cannot do that, the run goes on without the lock (the menu and
# librghook already start one at a time), and says so.
# v1.5.02: "reboot" waits for another run up to 2 minutes (never a reboot in the middle of an install), then gives up without one.
# v1.6 (car, 2026-12-03: an update stuck at "installing" held the lock, and neither "Copy logs to USB" nor "Restart head unit" did
# anything): "copy" only reads, so it goes on beside another run, without the lock; "reboot" still waits 2 minutes, and if the other
# run wrote nothing to its logs in that time it is taken as stuck: the unfinished update log is kept and the unit restarted. A run
# that is still writing is never interrupted.
logsize() { cat $ULOG $LOG 2>/dev/null | wc -c 2>/dev/null | tr -d ' '; }
take_lock() { ( set -C; echo $$ > $LOCK ) 2>/dev/null; }
other_run() {  # the pid of another live run holding the lock, else nothing (a dead run's lock removed)
  op=$(cat $LOCK 2>/dev/null)
  if [ -n "$op" ] && [ "$op" != "$$" ] && kill -0 "$op" 2>/dev/null; then
    echo "$op"
  else
    rm -rf $LOCK
  fi
}
locked= stuck= beside=
take_lock && locked=1
if [ -z "$locked" ]; then
  op=$(other_run)
  if [ -n "$op" ] && [ "$ACT" = reboot ]; then
    log "reboot: another run ($op) is going on: waiting for it (2 minutes at most)"
    echo "run reboot (waiting for $op)" > $RES  # the menu sees it was taken (else it starts usb.sh itself after 3 s)
    size0=$(logsize)
    w=0
    while [ -n "$op" ] && [ $w -lt ${USB_WAIT_S:-120} ]; do  # USB_WAIT_S: tests only
      sleep 2
      w=$((w + 2))
      if take_lock; then locked=1; op=; break; fi
      op=$(other_run)
    done
    if [ -n "$op" ]; then
      size1=$(logsize)
      if [ -n "$size0" ] && [ "$size0" = "$size1" ]; then
        log "reboot: another run ($op) wrote nothing in that time: taken as stuck, restarting the head unit anyway"
        stuck=1
      else
        echo "fail another run ($op) still going on after 2 minutes: no reboot" > $RES
        log "reboot: another run ($op) still going on after 2 minutes: no reboot"
        exit 0
      fi
    fi
  elif [ -n "$op" ] && [ "$ACT" = copy ]; then
    log "copy: another run ($op) is going on: the logs are copied beside it"
    beside=1
  elif [ -n "$op" ]; then
    log "$ACT: another run ($op) is going on"
    echo "fail another run ($op) is going on" > $RES
    exit 0
  fi
  [ -n "$locked" ] || [ -n "$stuck$beside" ] || take_lock || log "$ACT: no lock ($LOCK cannot be made): going on without it"
fi
[ -n "$stuck$beside" ] || trap 'rm -f $LOCK' 0
result "run $ACT"

usb_dirs() {  # the mounted sticks: /mnt/umass... (one folder per partition)
  for d in /mnt/umass*; do
    [ -d "$d" ] && echo "$d"
  done
}
stamp() {
  s=$(date +%m%d_%H%M 2>/dev/null)
  [ -n "$s" ] && echo "$s" || echo "x$$"
}

# v1.6.03: each copy's name says what it is and ends in .log (one file sent alone is still clear): rghook_now (this CarPlay session),
# rghook_prev1..4 (the sessions before), menu_now / usb_now / update_now (this boot, in RAM), menu_boot0..4 / usb_boot0..4 /
# update_boot0..4 (kept on the disk: 0 this boot, 1..4 the boots before). The same content may be in a _now and a _boot0 file.
log_name() {
  n=${1##*/}
  case "$1" in
    "$KEEP"/*) w=boot ;;
    /var/iap/*) w=prev ;;
    *) w=now ;;
  esac
  case "$n" in
    rghook*) k=rghook ;;
    carplaymenu-usb*) k=usb ;;
    carplaymenu-update*) k=update ;;
    cpa-pip*) k=pip ;;
    *) k=menu ;;
  esac
  case "$n" in
    *.log.[1-4]) i=${n##*.} ;;
    *) i= ;;
  esac
  if [ "$k" = rghook ]; then
    if [ -n "$i" ]; then echo "rghook_prev$i.log"; else echo "rghook_now.log"; fi
  elif [ "$w" = boot ]; then
    echo "${k}_boot${i:-0}.log"
  else
    echo "${k}_now.log"
  fi
}
# v1.8.04 (the owner, 2026-12-09: every copy made the same old logs again under a new name): a log is named by the time it was last
# written (ls -l, the car's clock), cpa_<MMDD>_<HHMM>_<kind>.log (rghook, menu, usb, update), and one already on the stick with that
# name and size is not copied again; another log with the same name and another size gets _2, _3 ... Without ls's time (an old
# file shows its year, or no ls) the name is as before: the copy's time and log_name. v1.9: the time is the log's start where it has
# one (start_clock): the same log copied again keeps its name, the longer copy taking the place of the shorter.
log_kind() {
  case "${1##*/}" in
    rghook*) echo rghook ;;
    carplaymenu-usb*) echo usb ;;
    carplaymenu-update*) echo update ;;
    cpa-pip*) echo pip ;;
    *) echo menu ;;
  esac
}
file_stamp() {  # MMDD_HHMM of the file's last write, else nothing
  set -- $(ls -ld "$1" 2>/dev/null)
  [ $# -ge 8 ] || return 0
  d=$7
  t=$8
  case $t in [0-9]:[0-5][0-9]) t=0$t ;; [0-2][0-9]:[0-5][0-9]) ;; *) return 0 ;; esac
  case $6 in
    Jan) m=01 ;; Feb) m=02 ;; Mar) m=03 ;; Apr) m=04 ;; May) m=05 ;; Jun) m=06 ;;
    Jul) m=07 ;; Aug) m=08 ;; Sep) m=09 ;; Oct) m=10 ;; Nov) m=11 ;; Dec) m=12 ;;
    *) return 0 ;;
  esac
  case $d in [1-9]) d=0$d ;; [0-3][0-9]) ;; *) return 0 ;; esac
  echo "${m}${d}_${t%%:*}${t#*:}"
}
# v1.9: the size from ls (seen working on hu-omap: file_stamp), wc only where ls gives none (wc not seen working there: 2026-12-10
# 09:41 the growing logs of a running boot were not copied again, as if both sizes were empty)
fsize() {
  set -f
  set -- $(ls -ld "$1" 2>/dev/null)
  set +f
  case $5 in [0-9]*) echo "$5"; return 0 ;; esac
  wc -c < "$1" 2>/dev/null | tr -d ' '
}
# v1.9 (the owner, 2026-12-10: a log still being written got a new name at every copy): a log is named by its start, the car's
# clock its first "the car's clock HH:MM:SS" line holds (hud.h, at the menu's start about 14 s after the boot, at a CarPlay
# session's start), so every copy of it has the same name; HH:MM:SS, else nothing
start_clock() {
  set -f  # the words as they are (no file names made of them)
  set -- $(grep "the car's clock" "$1" 2>/dev/null)
  set +f
  while [ $# -gt 1 ]; do
    if [ "$1" = clock ]; then
      case $2 in [0-2][0-9]:[0-5][0-9]:[0-5][0-9]) echo "$2"; return 0 ;; esac
    fi
    shift
  done
}
# v4.5 (the owner, 2026-12-20: "순정내비는 건들여" -- the factory navigation may be changed, at run time only): what the navigation
# program is, so it can be read here. Read only: a process list, and the navigation's own program and libraries COPIED to the
# stick (cpa_navdump/), never changed on the unit. Once per stick for the files (they do not change); the lists every time.
# Bounded: 200 MB in all; a failure here never fails the log copy.
nav_dump() {
  u=$1
  d="$u/cpa_navdump"
  mkdir -p "$d" 2>/dev/null || { log "navdump: $d cannot be made"; return 0; }
  pidin -f anA > "$d/pidin_$ts.txt" 2>&1
  pidin -f an > /dev/shmem/cpa-pidin.txt 2>/dev/null
  # the navigation's processes by name (the list above has them all, should these miss one)
  pids=$(grep -i -E 'nav|route|guid|map|posit' /dev/shmem/cpa-pidin.txt | awk '{print $1}')
  log "navdump: processes $(echo $pids)"
  : > "$d/files_$ts.txt"
  for p in $pids; do
    exe=$(cat /proc/$p/exefile 2>/dev/null)
    echo "== $p $exe" >> "$d/files_$ts.txt"
    pidin -p $p mem >> "$d/files_$ts.txt" 2>&1
    [ -n "$exe" ] && echo "$exe" >> /dev/shmem/cpa-navfiles.txt
    pidin -p $p mem 2>/dev/null | sed -n 's|.*[ \t]\(/[^ \t]*\.so[^ \t]*\).*|\1|p' >> /dev/shmem/cpa-navfiles.txt
  done
  # v5.8: no head on the unit ("head: cannot execute", 2026-12-21): the first 20000 lines by ksh itself
  ls -lR /mnt/data/nav 2>/dev/null | { i=0; while [ $i -lt 20000 ] && IFS= read -r l; do echo "$l"; i=$((i + 1)); done; } > "$d/navdata_ls_$ts.txt"
  if [ -f "$d/.done" ]; then
    log "navdump: the program files are on this stick already (cpa_navdump/.done)"
  else
    total=0
    for f in $(sort -u /dev/shmem/cpa-navfiles.txt 2>/dev/null); do
      [ -f "$f" ] || continue
      sz=$(fsize "$f")
      [ $((total + ${sz:-0})) -gt 209715200 ] && { log "navdump: 200 MB reached, $f left out"; continue; }
      t="$d/bin$(echo "$f" | tr '/' '_')"
      cp "$f" "$t" 2>/dev/null && total=$((total + ${sz:-0})) || log "navdump: $f could not be copied"
    done
    [ "$total" -gt 0 ] && : > "$d/.done"  # nothing copied: try again at the next copy
    log "navdump: $total bytes of program files to $d"
  fi
  rm -f /dev/shmem/cpa-pidin.txt /dev/shmem/cpa-navfiles.txt
  return 0
}

# 상허니 (2027-01-02 14:09 "100mb가 줄었어. 불필요한 파일, 로그 지워줘"): the logs of earlier starts go from the head unit once they are on a stick. Only
# names of ours that end in .1 .. .4 or .old, only those the copy found whole there (ON_STICK); this start's logs stay, they are being written
drop_old() {
  sync 2>/dev/null
  k=0
  for f in $ON_STICK; do
    case "$f" in
      $KEEP/carplaymenu*.log.[1-4]|$KEEP/carplaymenu*.log.old|$KEEP/cpa-*.log.[1-4]|$KEEP/cpa-*.log.old|/var/iap/rghook.log.[1-4]) ;;
      *) continue ;;
    esac
    rm -f "$f" 2>/dev/null && k=$((k + 1))
  done
  [ "$k" -gt 0 ] && log "copy: $k logs of earlier starts removed from the head unit (they are on the stick)"
  return 0
}

copy_logs() {
  ts=$(stamp)
  n=0
  same=0
  grown=0
  for u in $(usb_dirs); do
    if ! (: > "$u/.cpa_test") 2>/dev/null; then  # v1.5: no touch on hu-omap
      log "copy: $u cannot be written"
      continue
    fi
    rm -f "$u/.cpa_test"
    ON_STICK=
    # v1.5.02: and the kept ones (this boot's and the four before); rghook.log: five CarPlay sessions (names: log_name)
    for f in /var/iap/rghook.log /var/iap/rghook.log.1 /var/iap/rghook.log.2 /var/iap/rghook.log.3 /var/iap/rghook.log.4 \
             /dev/shmem/carplaymenu.log /dev/shmem/cpa-pip.log $ULOG $LOG \
             /dev/shmem/carplaymenu.log.old $LOG.old $ULOG.old $KEEP/carplaymenu.log.old \
             $KEEP/carplaymenu-usb.log.old $KEEP/carplaymenu-update.log.old \
             $KEEP/carplaymenu.log $KEEP/carplaymenu.log.1 $KEEP/carplaymenu.log.2 $KEEP/carplaymenu.log.3 $KEEP/carplaymenu.log.4 \
             $KEEP/carplaymenu-usb.log $KEEP/carplaymenu-usb.log.1 $KEEP/carplaymenu-usb.log.2 \
             $KEEP/carplaymenu-usb.log.3 $KEEP/carplaymenu-usb.log.4 \
             $KEEP/carplaymenu-update.log $KEEP/carplaymenu-update.log.1 $KEEP/carplaymenu-update.log.2 \
             $KEEP/carplaymenu-update.log.3 $KEEP/carplaymenu-update.log.4 \
             $KEEP/cpa-pip.log $KEEP/cpa-pip.log.old $KEEP/cpa-pip.log.1 $KEEP/cpa-pip.log.2 $KEEP/cpa-pip.log.3 $KEEP/cpa-pip.log.4; do  # v3.2
      [ -f "$f" ] || continue
      ft=$(file_stamp "$f")
      if [ -n "$ft" ]; then
        # v1.9: the date of the last write, the time of the start (start_clock) where the log has one
        sc=$(start_clock "$f")
        [ -n "$sc" ] && { h=${sc%%:*}; r=${sc#*:}; ft="${ft%_*}_$h${r%%:*}"; }
        base="cpa_${ft}_$(log_kind "$f")"
        sz=$(fsize "$f")
        b="$base.log"
        i=1
        dup=
        while [ -f "$u/$b" ]; do
          if [ -n "$sc" ]; then  # v1.9: the same log (the same start to the second): the longer copy stays
            if [ "$(start_clock "$u/$b")" = "$sc" ]; then
              o=$(fsize "$u/$b")
              if [ "${sz:-0}" -gt "${o:-0}" ]; then dup=grown; else dup=1; fi
              break
            fi
          elif [ "$(fsize "$u/$b")" = "$sz" ]; then
            dup=1
            break
          fi
          i=$((i + 1))
          b="${base}_$i.log"
        done
        if [ "$dup" = 1 ]; then
          same=$((same + 1))
          [ "$(fsize "$u/$b")" -ge "${sz:-1}" ] 2>/dev/null && ON_STICK="$ON_STICK $f"
          continue
        fi
        [ "$dup" = grown ] && grown=$((grown + 1))
      else
        b="cpa_${ts}_$(log_name "$f")"
      fi
      if cp "$f" "$u/$b" 2>/dev/null; then
        n=$((n + 1))
        sz=$(fsize "$f")
        [ "${sz:-0}" -gt 0 ] && [ "$(fsize "$u/$b")" = "$sz" ] && ON_STICK="$ON_STICK $f"
      else
        log "copy: $f -> $u failed"
      fi
    done
    # v6.2 (car 2026-12-21 20:36: the head unit restarted by itself, nothing in our logs): what the system's dumper kept (a dead
    # process leaves its core in /var/dump), as a list only; a failure here never fails the copy
    mkdir -p "$u/cpa_dumps" 2>/dev/null && { ls -lt /var/dump > "$u/cpa_dumps/$ts.txt" 2>&1; } 2>/dev/null || true
    # v3.3 (car 2026-12-23 08:35: TunerApp's watchdog): the watchdog's own notes too (which process waited for which): the newest 14
    # wd_* files, texts of up to 1 MB each, once; read only, and a failure here never fails the copy either
    if [ -d "$u/cpa_dumps" ]; then
      w=0
      for f in $(ls -t /var/dump/wd_*.log 2>/dev/null); do
        [ "$w" -ge 14 ] && break
        w=$((w + 1))
        sz=$(fsize "$f")
        [ "${sz:-0}" -gt 0 ] && [ "${sz:-0}" -le 1048576 ] || continue
        [ -f "$u/cpa_dumps/${f##*/}" ] && [ "$(fsize "$u/cpa_dumps/${f##*/}")" = "$sz" ] && continue
        cp "$f" "$u/cpa_dumps/${f##*/}" 2>/dev/null || true
      done
    fi
    # v5.6: what the HMI's threads did while the car's values stood still (pipon.h stallShot); a failure here never fails the copy
    for f in cpa-stall.log cpa-stall.log.1; do
      [ -f "$KEEP/$f" ] || continue
      t=cpa_stall.log
      [ "$f" = cpa-stall.log.1 ] && t=cpa_stall_old.log
      cp "$KEEP/$f" "$u/$t" 2>/dev/null && [ "$(fsize "$u/$t")" = "$(fsize "$KEEP/$f")" ] && ON_STICK="$ON_STICK $KEEP/$f"
    done
    [ -f "${KEEP%/logs}/kombi_navdump" ] && nav_dump "$u"  # v4.5: the menu's "Test: copy the navigation program to USB"
    g=
    [ "$grown" -gt 0 ] && g=" ($grown longer than the copy there, replaced)"
    [ $((n + same)) -gt 0 ] && drop_old
    [ "$n" -gt 0 ] && { result "ok $n files to $u$g, $same already there"; return 0; }
    [ "$same" -gt 0 ] && { result "ok 0 files to $u, all $same already there"; return 0; }
  done
  [ -n "$(usb_dirs)" ] && result "fail no log copied (the stick cannot be written?)" || result "fail no USB stick (/mnt/umass*)"
  return 1
}

vkey() {  # CPA_own_v1.4.2 -> 1004002 (the version's three numbers, for comparing)
  v=${1##*CPA_own_v}
  v=${v%%[!0-9.]*}
  a=${v%%.*}; r=${v#"$a"}; r=${r#.}
  b=${r%%.*}; r=${r#"$b"}; r=${r#.}
  c=${r%%.*}
  # v1.5.01: test builds are v1.5.01, v1.5.02, ...; ksh reads 08 / 09 as bad octal: the leading zeros go first
  while [ "${a#0}" != "$a" ]; do a=${a#0}; done
  while [ "${b#0}" != "$b" ]; do b=${b#0}; done
  while [ "${c#0}" != "$c" ]; do c=${c#0}; done
  echo $(( ${a:-0} * 1000000 + ${b:-0} * 1000 + ${c:-0} ))
}

# v3.4 (the owner, 2026-12-27 20:16: "내꺼로 설치한 후에 CPA_own 또는 nbtevo 폴더로 파일을 넣으면 업데이트가 되게"): a package is known by what is in
# it, not by its folder's name: plugin/, the installer, and VERSION.txt (ours, PirouetteFlip's) or plugin/version (NEXTHUD's)
is_pkg() { [ -d "$1/plugin" ] && [ -f "$1/carplay-advanced.sh" ] && { [ -f "$1/VERSION.txt" ] || [ -f "$1/plugin/version" ]; }; }
pkg_name() {  # CPA_own_v3.4 by its VERSION, else the folder's name where that has the version, G30-NEXTHUD-... by its own version file
  v=$(cat "$1/VERSION" 2>/dev/null)
  v=${v%%[!0-9.]*}
  if [ -n "$v" ]; then echo "CPA_own_v$v"; return 0; fi
  case "${1##*/}" in CPA_own_v[0-9]*) echo "${1##*/}"; return 0 ;; esac
  v=$(cat "$1/plugin/version" 2>/dev/null)
  case "$v" in *[!A-Za-z0-9._-]*) ;; G30-*) echo "$v"; return 0 ;; esac
  echo "${1##*/}"
}

update() {
  [ -f $PLUGIN/hud_only ] || { result "fail not a HUD-only install: the full plugin is installed from a computer"; return 1; }
  best= bestk=-1 bestb=-1
  # v3.3: update.sh (coming from NEXTHUD) names the folder itself
  if [ -n "$USB_FROM" ]; then
    is_pkg "$USB_FROM" && best=$USB_FROM
  else for u in $(usb_dirs); do
    for d in "$u"/CPA_own* "$u"/CPA_own*/CPA_own* "$u"/nbtevo* "$u"/*/nbtevo-carplay-advanced; do
      is_pkg "$d" || continue
      nm=$(pkg_name "$d")
      case "$nm" in CPA_own_v*) k=$(vkey "$nm") ;; *) k=0 ;; esac   # NEXTHUD: only where no CPA_own is on the stick
      # v3.0 of 2026-12-26 (the owner: "버전을 3.0으로 하자", after 4.6): the numbers went back, so the newest is the one built last: the file
      # BUILD beside VERSION, YYMMDDHH; a folder without one is older than any with one, and among those the number decides as before
      b=$(cat "$d/BUILD" 2>/dev/null)
      case "$b" in ''|*[!0-9]*) b=0 ;; esac
      log "update: found $d ($nm, $k, built $b)"
      if [ "$b" -gt "$bestb" ] || { [ "$b" -eq "$bestb" ] && [ "$k" -gt "$bestk" ]; }; then best=$d; bestk=$k; bestb=$b; fi
    done
  done; fi
  [ -n "$best" ] || { result "fail no CPA_own... or nbtevo... folder with plugin/, VERSION.txt and carplay-advanced.sh on the stick"; return 1; }
  name=$(pkg_name "$best")
  # v1.5: an installer lock left by a run that died (its pid gone) is removed, as by hand over SSH; a live run is left alone
  IL=/var/opt/carplay-advanced.lock
  if [ -d $IL ]; then
    ip=$(cat $IL/pid 2>/dev/null)
    if [ -n "$ip" ] && kill -0 "$ip" 2>/dev/null; then
      result "fail another install ($ip) is going on"
      return 1
    fi
    rm -rf $IL && log "update: the installer's stale lock removed (pid ${ip:-none}, not running)"
  fi
  mkdir -p $DEST || { result "fail cannot make $DEST"; return 1; }
  rm -rf "$DEST/$name"
  cp -r "$best" "$DEST/$name" || { rm -rf "$DEST/$name"; result "fail cannot copy $best to $DEST"; return 1; }   # v4.3: half a copy does not stay (the map made it larger)
  rm -rf "$DEST/$name/nbtevo-carplay-advanced"  # v3.3: the second copy for NEXTHUD: only needed on the stick
  log "update: installing $name"
  rm -f $ULOG.kept
  echo "=== $(date 2>/dev/null) $name from $best ($WHO)" > $ULOG
  ( unset LD_PRELOAD; cd "$DEST/$name" && sh carplay-advanced.sh install --payload "$DEST/$name/plugin" --kind id6 --mode hud --yes ) >> $ULOG 2>&1
  rc=$?
  [ -d $KEEP ] || mkdir -p $KEEP 2>/dev/null  # the install may have made the settings folder anew
  [ -s $ULOG ] && cat $ULOG >> $KEEP/carplaymenu-update.log 2>/dev/null  # never an empty file (the phone app's backup copy)
  echo 1 > $ULOG.kept 2>/dev/null  # v1.6: this run's log is in the kept one (reboot_unit keeps an unfinished run's)
  ts=$(stamp)
  u=
  for m in $(usb_dirs); do case "$best" in "$m"/*) u=$m ;; esac; done
  cp $ULOG "$u/cpa_${ts}_update.log" 2>/dev/null
  if [ $rc -eq 0 ] && grep -q 'SUCCESS' $ULOG; then
    # v3.3: which version is in now, for the usb.sh of PirouetteFlip's fork (v2.1 and later): it does not install a name written here
    # again, so without this line going back to the fork and then to the same CPA_own again ended in "installed already"
    echo "$name" > $DEST/installed 2>/dev/null
    # v1.6.09: the copies of earlier versions go (each about 2.4 MB, nothing removed them); only after a good install, only folders
    # with a package's name in $DEST, never the one just installed
    gone=0
    # 상허니 (2027-01-02 14:09): and the one just installed: nothing reads it again, and with the map it is 36 MB
    for o in $DEST/CPA_own* $DEST/G30-* $DEST/nbtevo*; do
      if [ -d "$o" ]; then
        if rm -rf "$o"; then
          gone=$((gone + 1))
          log "update: copy removed: ${o##*/}"
        else
          log "update: copy not removed: ${o##*/}"
        fi
      fi
    done
    log "update: $gone copies removed from $DEST"
    # v1.9.09 (the owner, 2026-12-13): the head unit restarts by itself, at once, after a good install: the installer has ended and
    # the logs are copied (reboot_unit syncs first). After a failed one it does not, so the log on the stick can be read and the
    # unit keeps the version it had. USB_NO_REBOOT: tests only.
    result "ok $name installed: restarting the head unit"
    if [ -z "$USB_NO_REBOOT" ]; then
      log "update: restarting the head unit now"
      reboot_unit
    fi
    return 0
  fi
  result "fail $name not installed (exit $rc): see cpa_${ts}_update.log on the stick"
  return 1
}

# v1.5.02: the menu's "Restart head unit", as the installer's restart_unit: OnOffDSICommander appreset (hu-omap's own, else hu-jacinto's
# through "on -f"), and if the unit still runs 20 s later, libcpreboot.so (sync + sysmgr_reboot). Asked through mm-ipod (root; the
# HMI's own sysmgr_reboot returned in 1.4.1); started by the HMI only without a CarPlay session, where it may fail (then logged).
ONOFF_BINS=${USB_ONOFF_BINS:-'/opt/core/bin/OnOffDSICommander /opt/car/bin/OnOffDSICommander'}  # USB_*: tests only
ONOFF_JACINTO=/net/hu-jacinto/opt/car/bin/OnOffDSICommander
REBOOT_WAIT=${USB_REBOOT_WAIT:-20}
reboot_unit() {
  # v2.4: a restart that was asked for is not a failed start: boot.sh's counts (the PiP, the voice) begin anew, and a PiP it had
  # switched off is tried again. A start that dies by itself never comes through here.
  for c in /var/opt/hmi/data/rw/carplaymenu /fs/sda1/opt/hmi/data/ID5/carplaymenu; do
    [ -d $c ] && rm -f $c/pip_try $c/pip_off $c/cds_* $c/kick_* $c/voice/try $c/mirror_try 2>/dev/null
  done
  lib=$REMOVE_LIB  # v5.1: the copy remove_all made, its folder is gone
  for f in $PLUGIN/libcpreboot.so /fs/sda1/opt/hmi/data/ID5/Plugins/CarPlayMenu/libcpreboot.so; do
    if [ -z "$lib" ] && [ -f "$f" ]; then lib=$f; fi
  done
  onoff= onoff_on=
  for f in $ONOFF_BINS; do
    if [ -z "$onoff" ] && [ -f "$f" ]; then onoff=$f; fi
  done
  if [ -z "$onoff" ] && [ -f $ONOFF_JACINTO ]; then onoff=/opt/car/bin/OnOffDSICommander; onoff_on=hu-jacinto; fi
  if [ -z "$onoff" ] && [ -z "$lib" ]; then
    result "fail neither OnOffDSICommander nor libcpreboot.so found: no reboot"
    return 1
  fi
  if [ -s $ULOG ] && [ ! -f $ULOG.kept ]; then  # v1.6: an update that never finished: what it wrote so far is kept
    { cat $ULOG; echo "=== unfinished: kept at the restart ($(date 2>/dev/null))"; } >> $KEEP/carplaymenu-update.log 2>/dev/null
    echo 1 > $ULOG.kept 2>/dev/null
    log "reboot: the unfinished update's log is kept"
  fi
  [ -z "$KEEP" ] || log "reboot: the logs are kept in $KEEP (boot.sh keeps them as .1 .. .4)"
  result "ok rebooting (${onoff_on:+on -f $onoff_on }${onoff:-$lib})"
  sync 2>/dev/null
  if [ -n "$onoff" ]; then
    rc=0
    if [ -n "$onoff_on" ]; then on -f $onoff_on $onoff appreset || rc=$?
    else $onoff appreset || rc=$?; fi
    log "reboot: $onoff appreset returned $rc"
    [ $rc -eq 0 ] && sleep $REBOOT_WAIT
    if [ -z "$lib" ]; then
      result "fail $onoff appreset did not restart the head unit, no libcpreboot.so"
      return 1
    fi
    log "reboot: still running: libcpreboot.so"
  fi
  sync 2>/dev/null
  LD_PRELOAD=$lib /bin/cat < /dev/null
  result "fail the reboot did not happen (libcpreboot.so returned)"
  return 1
}

# v5.1, 상허니: the menu's "Remove the program". What the factory CarPlay needs was never changed: the unit's files are as they came but for one
# line in /bin/start_screen.sh, and mm-ipod / Connectivity are only covered by path-manager links made anew at each boot. The installer's
# uninstall takes the line and the links away as one transaction (anything failing: all of it back, and nothing is removed). Then it is
# looked at here once more, by hand as it were, and only when all three are as from the factory do our folders go, and the unit restarts.
# Nothing of others is touched: NBT-AAD, the car's coding, the iPhone's pairing.
REMOVE_LIB=
SS=${USB_SS:-/bin/start_screen.sh}                     # USB_*: tests only
MMI=${USB_MMI:-/opt/conn/bin/carplay/mm-ipod}
CONN=${USB_CONN:-/opt/conn/bin/Connectivity}
BK=${USB_BK:-/var/opt/carplay-advanced-backups}
remove_all() {
  SET=${PLUGIN%/Plugins/CarPlayMenu}/carplaymenu
  [ -f $PLUGIN/hud_only ] || { result "fail not a HUD-only install: the full plugin is removed from a computer"; return 1; }
  [ -s $PLUGIN/remover.sh ] || { result "fail no remover.sh in the plugin folder: nothing removed"; return 1; }
  IL=${BK%/*}/carplay-advanced.lock
  if [ -d $IL ]; then
    ip=$(cat $IL/pid 2>/dev/null)
    if [ -n "$ip" ] && kill -0 "$ip" 2>/dev/null; then result "fail another install ($ip) is going on"; return 1; fi
    rm -rf $IL
  fi
  # what is needed after the folder is gone: outside it, compared
  RM=/dev/shmem/carplaymenu-remover.sh
  RL=/dev/shmem/carplaymenu-reboot.so
  for p in "$PLUGIN/remover.sh $RM" "$PLUGIN/libcpreboot.so $RL"; do
    set -- $p
    cp $1 $2 2>/dev/null && diff $1 $2 > /dev/null 2>&1 || { rm -f $RM $RL; result "fail cannot copy ${1##*/}: nothing removed"; return 1; }
  done
  chmod 755 $RL 2>/dev/null
  log "remove: the installer's uninstall"
  rm -f $ULOG.kept
  echo "=== $(date 2>/dev/null) uninstall from the menu ($WHO)" > $ULOG
  ( unset LD_PRELOAD; cd / && sh $RM uninstall --kind id6 --mode hud --yes ) >> $ULOG 2>&1
  rc=$?
  ts=$(stamp)
  for u in $(usb_dirs); do cp $ULOG "$u/cpa_${ts}_remove.log" 2>/dev/null; break; done
  if [ $rc -ne 0 ] || ! grep -q 'SUCCESS: uninstall completed' $ULOG; then
    rm -f $RM $RL
    [ -d $KEEP ] && cat $ULOG >> $KEEP/carplaymenu-update.log 2>/dev/null
    result "fail not removed (exit $rc): everything is as before"
    return 1
  fi
  bad=
  [ ! -d "$PLUGIN" ] || bad="$bad plugin"
  [ -s $SS ] && ! grep -q 'CarPlayMenu boot hook' $SS && ksh -n $SS > /dev/null 2>&1 || bad="$bad start_screen.sh"
  for f in $MMI $CONN; do [ -f $f ] && [ ! -L $f ] || bad="$bad ${f##*/}"; done
  # the system's own files against the originals the first install kept: the same = the copies are not needed any more
  same=1
  for q in $BK/originals/*.path; do
    [ -f "$q" ] || continue
    f=$(cat "$q" 2>/dev/null)
    [ -f "$f" ] && [ ! -L "$f" ] && diff "$f" "${q%.path}" > /dev/null 2>&1 || { same=; log "remove: not as the original kept at the first install: $f"; }
  done
  if [ -n "$bad" ]; then  # should never be: the uninstall said it is done. The backup stays, the restart follows (the links go with it)
    log "remove: NOT as from the factory:$bad: the backups stay in $BK"
  else
    for b in $BK/*; do
      [ -d "$b" ] || continue
      [ "${b##*/}" = originals ] && [ -z "$same" ] && continue
      rm -rf "$b"
    done
    [ -n "$same" ] && rm -rf $BK
    rm -rf $DEST /var/opt/carplay-advanced-upload
    rm -f /var/iap/rghook.log /var/iap/rghook.log.[1-4] /dev/shmem/carplaymenu-pip.alive
    log "remove: done: the plugin, the settings, the logs, the packages${same:+, the backups}"
  fi
  KEEP=
  REMOVE_LIB=$RL
  echo 1 > $ULOG.kept 2>/dev/null
  result "ok removed: restarting the head unit"
  [ -z "$bad" ] && rm -rf $SET   # what the running menu or the picture's process wrote meanwhile
  [ -n "$USB_NO_REBOOT" ] || reboot_unit
  return 0
}

# 상허니 (2026-12-30 12:35 "카플레이에서 우리 프로그램 기능만 없애서 다른 프로그램을 설치하여 사용 할 수 있게 하고 설정 메뉴는 그대로 남겨 USB에 파일 넣고 업데이트 하면 복원"): one
# file, features_off, looked at by boot.sh and the menu from the next start on; nothing is deleted. Only where the boot.sh here knows it
features_off() {
  SET=${PLUGIN%/Plugins/CarPlayMenu}/carplaymenu
  [ -f $PLUGIN/hud_only ] || { result "fail not a HUD-only install: nothing switched off"; return 1; }
  grep -q features_off $PLUGIN/boot.sh 2>/dev/null || { result "fail this boot.sh does not know it: nothing switched off"; return 1; }
  echo 1 > $SET/features_off 2>/dev/null
  if [ "$(cat $SET/features_off 2>/dev/null)" != 1 ]; then
    rm -f $SET/features_off 2>/dev/null
    result "fail cannot write in $SET: nothing switched off"
    return 1
  fi
  log "off: features_off made: the factory CarPlay from the next start on; the menu and the USB rows stay"
  result "ok features off: restarting the head unit"
  [ -n "$USB_NO_REBOOT" ] || reboot_unit
  return 0
}

# v4.4, 상허니 (2026-12-31 23:36 "이전버전으로 돌리기 기능은 만들자"): the menu's "Go back to the version before", without a stick. Every install leaves the plugin
# folder it took the place of in its backup ($BK/<time>-install/plugin): the newest one that is another program than the one in use is made a
# package again and installed by the installer in use, as an update is: the settings stay, the unit's files are kept, and anything going wrong
# leaves the version in use. The version left behind is in the new backup, so the same row leads forward again (where that menu has it)
same_prog() {  # the two plugin folders hold the same program (the map may differ: an install from a computer had left it behind)
  for f in libCarPlayMenu.so libcpprobe.so librghook.so boot.sh usb.sh; do diff "$1/$f" "$2/$f" > /dev/null 2>&1 || return 1; done
  return 0
}
# 상허니 (2027-01-01 00:06): NEXTHUD's folder: it has its own update.sh and version, and no usb.sh
nexthud() { [ -s "$1/update.sh" ] && [ ! -e "$1/usb.sh" ] || return 1; case "$(cat "$1/version" 2>/dev/null)" in G30-CPA*) return 1 ;; G30-*) return 0 ;; esac; return 1; }
# back to NEXTHUD: its plugin folder and its settings, as they were when this program took their place, by renames only, as its own "go back"
# does; ours go into a new backup, which its menu's "go back" finds. The boot hook in start_screen.sh is the same line for both. A step that
# fails: everything back. The iPhone's program needs its settings folder (the wrapper of mm-ipod is in it), so without one ours stays in use
back_nexthud() {
  p=$1/plugin s=$1/settings
  SET=${PLUGIN%/Plugins/CarPlayMenu}/carplaymenu
  label=$(cat "$p/version" 2>/dev/null)
  for f in CarPlayMenu.manifest CarPlayMenu.xml CarPlayMenu_ALL_Texts.zip libCarPlayMenu.so librghook.so libcpprobe.so libcpreboot.so boot.sh restart.sh; do
    [ -s "$p/$f" ] || { result "fail $f of $label is missing: nothing changed"; return 1; }
  done
  for f in boot.sh restart.sh update.sh; do ksh -n "$p/$f" > /dev/null 2>&1 || { result "fail $f of $label is damaged: nothing changed"; return 1; }; done
  own=1
  [ -s "$s/bin/mm-ipod" ] && [ -s "$s/mm-ipod" ] || own=
  n=$BK/$(date +%Y%m%d-%H%M%S 2>/dev/null)-$$-back
  mkdir "$n" 2>/dev/null || { result "fail cannot make $n: nothing changed"; return 1; }
  log "back: $label from $p${own:+, with its settings}"
  ok=
  if mv $PLUGIN "$n/plugin"; then
    if mv "$p" $PLUGIN; then
      if [ -z "$own" ]; then ok=1
      elif mv $SET "$n/settings"; then
        if mv "$s" $SET; then ok=1; else mv "$n/settings" $SET; fi
      fi
      [ -n "$ok" ] || mv $PLUGIN "$p"
    fi
    [ -n "$ok" ] || mv "$n/plugin" $PLUGIN
  fi
  if [ -z "$ok" ]; then
    rmdir "$n" 2>/dev/null
    result "fail not gone back: the version in use stays"
    return 1
  fi
  echo 'File transaction completed.' > "$n/COMMITTED"
  KEEP=
  rm -f $SET/boot_pending $SET/boot_strikes $SET/safe_mode 2>/dev/null   # a restart asked for, not a failed start
  [ -L $CONN ] && [ ! -f $CONN ] && rm -f $CONN   # our voice's link: what it led to is in the backup now (the unit's own file is under it)
  rm -rf "$1"
  mkdir -p $DEST && echo "back" > $DEST/installed 2>/dev/null
  result "ok $label is back: restarting the head unit"
  [ -n "$USB_NO_REBOOT" ] || reboot_unit
  return 0
}
go_back() {
  [ -f $PLUGIN/hud_only ] || { result "fail not a HUD-only install: nothing changed"; return 1; }
  [ -s $PLUGIN/remover.sh ] || { result "fail no remover.sh in the plugin folder: nothing changed"; return 1; }
  prev=
  for b in $BK/[0-9]*; do  # their names begin with the time
    p=$b/plugin
    if [ -f "$b/COMMITTED" ] && nexthud "$p"; then prev=$p; continue; fi
    [ -f "$b/COMMITTED" ] && [ -f "$p/hud_only" ] && [ -s "$p/boot.sh" ] && [ -s "$p/usb.sh" ] && [ -s "$p/CarPlayMenu.manifest" ] || continue
    same_prog "$p" $PLUGIN || prev=$p
  done
  [ -n "$prev" ] || { result "fail no version before this one is kept: nothing changed"; return 1; }
  label=$(cat "$prev/cpa_build" 2>/dev/null)
  label=${label:-an earlier version}
  IL=${BK%/*}/carplay-advanced.lock
  if [ -d $IL ]; then
    ip=$(cat $IL/pid 2>/dev/null)
    if [ -n "$ip" ] && kill -0 "$ip" 2>/dev/null; then result "fail another install ($ip) is going on"; return 1; fi
    rm -rf $IL
  fi
  if nexthud "$prev"; then back_nexthud "${prev%/plugin}"; return $?; fi
  W=$DEST/back
  rm -rf $W
  mkdir -p $W/plugin || { result "fail cannot make $W: nothing changed"; return 1; }
  # room for the package made again: the folder's size and 20 MB more (the installer looks at its own part itself)
  need=0
  for f in "$prev"/*; do s=$(fsize "$f"); need=$((need + ${s:-0} / 1024 + 1)); done
  free=$(df -k -P $W 2>/dev/null | { read -r a; read -r a b c d e; echo "$d"; })
  case "$free" in
    ''|*[!0-9]*) log "back: the free space cannot be read" ;;
    *) if [ "$free" -lt $((need + 20480)) ]; then rm -rf $W; result "fail not enough room ($free KB free, $((need + 20480)) KB needed): nothing changed"; return 1; fi ;;
  esac
  log "back: $label from $prev ($need KB)"
  for f in "$prev"/*; do
    n=${f##*/}
    [ -f "$f" ] && [ ! -L "$f" ] || continue
    case "$n" in
      hud_only|cpa_build) continue ;;
      libCarPlayMenu.so) n=libCarPlayMenu-hud.so ;;   # as in a package: the installer gives them the plugin's names
      CarPlayMenu.xml) n=CarPlayMenu-hud.xml ;;
    esac
    cp "$f" "$W/plugin/$n" 2>/dev/null && diff "$f" "$W/plugin/$n" > /dev/null 2>&1 || { rm -rf $W; result "fail cannot copy ${f##*/}: nothing changed"; return 1; }
  done
  [ -s $W/plugin/remover.sh ] || cp $PLUGIN/remover.sh $W/plugin/remover.sh   # PirouetteFlip's has none
  cp $PLUGIN/remover.sh $W/carplay-advanced.sh && diff $PLUGIN/remover.sh $W/carplay-advanced.sh > /dev/null 2>&1 || { rm -rf $W; result "fail cannot copy the installer: nothing changed"; return 1; }
  [ -s "$prev/cpa_build" ] && cp "$prev/cpa_build" $W/plugin/cpa_build
  rm -f $ULOG.kept
  echo "=== $(date 2>/dev/null) back to $label from $prev ($WHO)" > $ULOG
  ( unset LD_PRELOAD; cd $W && sh carplay-advanced.sh install --payload $W/plugin --kind id6 --mode hud --yes ) >> $ULOG 2>&1
  rc=$?
  rm -rf $W
  [ -d $KEEP ] || mkdir -p $KEEP 2>/dev/null
  cat $ULOG >> $KEEP/carplaymenu-update.log 2>/dev/null
  echo 1 > $ULOG.kept 2>/dev/null
  ts=$(stamp)
  for u in $(usb_dirs); do cp $ULOG "$u/cpa_${ts}_back.log" 2>/dev/null; break; done
  if [ $rc -eq 0 ] && grep -q 'SUCCESS' $ULOG; then
    echo "back" > $DEST/installed 2>/dev/null   # no package's name: every one on a stick may be installed again
    result "ok $label is back: restarting the head unit"
    [ -n "$USB_NO_REBOOT" ] || reboot_unit
    return 0
  fi
  result "fail not gone back (exit $rc): the version in use stays"
  return 1
}

case "$ACT" in
  back) go_back ;;
  off) features_off ;;
  remove) remove_all ;;
  copy) copy_logs ;;
  update) update ;;
  reboot) reboot_unit ;;
  *) result "fail unknown action '$ACT'" ;;
esac
