#!/bin/ksh
# CPA_own v3.3: from NEXTHUD to CPA_own with a USB stick alone (the owner, 2026-12-27: "둘다 업데이트 적용되게 할 수 있어?", "nexthud 버전은
# 폴더명만 바꿔도 업데이트 되게", "각 기반의 업데이트 방식을 헤치지 않아야 해").
# NEXTHUD's menu "Install from USB and restart" looks for nbtevo-carplay-advanced/plugin at the stick's top or one folder down, with a
# file "version" (G30-...) in it: that is CPA_own_v<n>/nbtevo-carplay-advanced as the package comes, and the CPA_own_v<n> folder itself when
# it is renamed so. Its update.sh copies only the files it knows (no usb.sh: without it our USB update, log copy and restart would be
# dead), puts them in the plugin folder's place, runs boot.sh and at its end restart.sh. Those two hand over to this file while the file
# "version" lies beside them and usb.sh does not, which only NEXTHUD's update.sh leaves so (our installer never does), so nothing of this runs in any
# other update: ours, PirouetteFlip's and NEXTHUD's to NEXTHUD go as before.
#   update.sh boot     at a start of the head unit: the install was cut off (power): NEXTHUD comes back from its backup
#   update.sh usb      our own usb.sh installs the whole CPA_own from the same stick, then the head unit restarts. Anything going
#                      wrong: NEXTHUD's folder comes back from the backup its update.sh has just made, nothing is restarted
# Ours; only the rules NEXTHUD's update.sh goes by were looked up in it (github.com/G30-ID6/NEXTHUD), no code of it is in here.
if [ "$1" = boot ]; then
  [ -n "$2" ] && exit 0                                   # "usblog" / "helper": NEXTHUD's own jobs
  [ -f /dev/shmem/carplaymenu-updating ] && exit 0        # NEXTHUD's update.sh is at work (/dev/shmem is empty at a start)
  [ -f /dev/shmem/cpa-bridge.run ] && exit 0
  R=/var/opt/hmi/data/rw
  [ -d $R ] || R=/fs/sda1/opt/hmi/data/ID5
  P=$R/Plugins/CarPlayMenu
  BACKUPS=/var/opt/carplay-advanced-backups
  [ -d /var/opt ] || BACKUPS=/fs/sda1/opt/carplay-advanced-backups
  log() { echo "CarPlayMenu: bridge: $*" >> /dev/shmem/carplaymenu.log; }
  nh=
  for b in "$BACKUPS"/2*; do
    [ -f "$b/COMMITTED" ] && [ -f "$b/plugin/boot.sh" ] && [ -f "$b/plugin/CarPlayMenu.manifest" ] || continue
    case "$(cat "$b/plugin/version" 2>/dev/null)" in G30-CPA*) ;; G30-*) nh=$b ;; esac
  done
  [ -n "$nh" ] || { log "the install was cut off and no NEXTHUD backup is there"; exit 0; }
  away=$BACKUPS/cpa-bridge-off
  rm -rf "$away"
  if mv "$P" "$away"; then
    if mv "$nh/plugin" "$P"; then
      rm -f "$nh/COMMITTED"
      rm -rf "$away"
      log "the install was cut off: NEXTHUD is back"
      exec ksh $P/boot.sh
    fi
    mv "$away" "$P"
  fi
  log "the install was cut off and NEXTHUD could not be put back"
  exit 0
fi
[ "$1" = usb ] || exit 0   # "back", "remove": NEXTHUD's own, never asked of this

unset LD_PRELOAD
PATH=/bin:/usr/bin:/sbin:/usr/sbin:/proc/boot:$PATH
export PATH
SELF=/dev/shmem/cpa-bridge.sh   # the plugin folder is replaced while this runs
case "$0" in
  "$SELF") ;;
  *) K=/bin/ksh; [ -x $K ] || K=/bin/sh
     cp "$0" "$SELF" 2>/dev/null && exec $K "$SELF" "$@" ;;
esac
P=/var/opt/hmi/data/rw/Plugins/CarPlayMenu
BACKUPS=/var/opt/carplay-advanced-backups
LOG=/dev/shmem/carplaymenu.log
BLOG=/dev/shmem/cpa-bridge.log
RES=/dev/shmem/carplaymenu-usb.result
NOTE=/dev/shmem/nexthud.note     # NEXTHUD shows "title|message" while this is there
RUN=/dev/shmem/cpa-bridge.run
echo $$ > $RUN
: > $BLOG
stick=
log() { echo "CarPlayMenu: bridge: $*" >> $LOG; echo "$(date '+%m-%d %H:%M:%S' 2>/dev/null) $*" >> $BLOG; }
to_stick() { [ -n "$stick" ] && cp $BLOG "$stick/cpa_bridge.log" 2>/dev/null; sync 2>/dev/null; }

# the folder NEXTHUD's update.sh moved away just now: the newest backup that holds a NEXTHUD
nh=
for b in "$BACKUPS"/2*; do
  [ -f "$b/COMMITTED" ] && [ -f "$b/plugin/update.sh" ] && [ -f "$b/plugin/CarPlayMenu.manifest" ] || continue
  case "$(cat "$b/plugin/version" 2>/dev/null)" in G30-CPA*) ;; G30-*) nh=$b/plugin ;; esac
done

give_up() {
  log "NOT DONE: $*"
  # v4.4: the installer may have put NEXTHUD's folder into its own backup already
  [ -n "$nh" ] && [ ! -d "$nh" ] && for b in "$BACKUPS"/2*; do case "$(cat "$b/plugin/version" 2>/dev/null)" in G30-CPA*) ;; G30-*) nh=$b/plugin ;; esac; done
  if [ -n "$nh" ] && [ -d "$nh" ]; then
    away=$BACKUPS/cpa-bridge-off
    rm -rf "$away"
    if mv "$P" "$away" && mv "$nh" "$P"; then
      rm -rf "$away"
      rm -f "${nh%/plugin}/COMMITTED"   # an empty backup now: not one to go back to
      log "NEXTHUD is back ($(cat $P/version 2>/dev/null)); nothing restarted"
      echo "CPA_own 설치|실패: NEXTHUD를 그대로 씁니다" > $NOTE
    else
      [ -d "$P" ] || mv "$away" "$P"
      log "NEXTHUD could not be put back here: the next start tries again (boot.sh)"
      echo "CPA_own 설치|실패: 헤드유닛을 다시 켜 주세요" > $NOTE
    fi
  else
    log "no NEXTHUD backup in $BACKUPS"
    echo "CPA_own 설치|실패: 기록을 확인하세요" > $NOTE
  fi
  to_stick
  sleep ${CPA_BRIDGE_NOTE_S:-12}
  rm -f $NOTE $RUN
  exit 1
}

log "started; NEXTHUD is kept in ${nh:-nowhere}"
[ -n "$nh" ] || give_up "NEXTHUD's folder not found: not going on without a way back"
echo "CPA_own 설치|설치 중: 시동을 끄지 마세요" > $NOTE
u=
for f in /mnt/umass*/nbtevo-carplay-advanced/plugin/usb.sh /mnt/umass*/*/nbtevo-carplay-advanced/plugin/usb.sh \
         /mnt/umass*/*/plugin/usb.sh; do   # the folder renamed (at the top, one down), or as it comes
  d=${f%/plugin/usb.sh}
  # the one NEXTHUD took: the same version (another CPA_own beside it is not this one)
  [ -f "$f" ] && [ -f "$d/carplay-advanced.sh" ] && [ -f "$d/VERSION" ] || continue
  [ "$(cat "$d/plugin/version" 2>/dev/null)" = "$(cat $P/version 2>/dev/null)" ] && { u=$d; break; }
done
[ -n "$u" ] || give_up "the whole CPA_own folder is not on the stick"
for m in /mnt/umass*; do case "$u" in "$m"/*) stick=$m ;; esac; done
log "installing with $u"
echo 1 > $P/hud_only || give_up "cannot write to $P"   # usb.sh's update is for the HUD-only install, which this becomes
rm -f $RES
K=/bin/ksh; [ -x $K ] || K=/bin/sh
USB_FROM=$u USB_NO_REBOOT=1 $K "$u/plugin/usb.sh" update nexthud < /dev/null > /dev/null 2>&1
r=$(cat $RES 2>/dev/null)
log "usb.sh: ${r:-no answer}"
case "$r" in *"ok CPA_own_v"*installed*) ;; *) give_up "the install did not end well" ;; esac
[ -f $P/usb.sh ] && [ -f $P/hud_only ] && [ -f $P/boot.sh ] && [ ! -f $P/version ] || give_up "the plugin folder is not whole"

# NEXTHUD takes its picture off the HUD before the restart (its nexthud.quit / nexthud.closed), 5 s at most
rm -f $NOTE /dev/shmem/nexthud.closed
echo 1 > /dev/shmem/nexthud.quit
w=0
while [ $w -lt ${CPA_BRIDGE_QUIT_S:-5} ] && [ ! -f /dev/shmem/nexthud.closed ]; do sleep 1; w=$((w + 1)); done
rm -f /dev/shmem/nexthud.quit /dev/shmem/nexthud.closed
log "done: restarting the head unit"
to_stick
rm -f $RUN
$K $P/usb.sh reboot nexthud < /dev/null > /dev/null 2>&1
exit 0
