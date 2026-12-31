// voice.h — v2.3 (상허니, 2026-12-25): CarPlay's spoken directions also while no destination is set.
//
// The finding is PirouetteFlip's, not ours: in the factory's /opt/conn/bin/Connectivity the function handleAltAudioUpdate asks for the
// speaker connection only while turn-by-turn is active; without that one branch it always asks.
//   https://github.com/PirouetteFlip/bmw-evo-id6-carplay-no-destination-voice  (CC BY-NC-SA 4.0; his text is referred to, not copied)
//
// Ours (this file): the place is looked up by the machine in the car's own file, and the result is a COPY in our settings folder that
// boot.sh links over the factory path before Connectivity starts. The factory file is only read. Nothing is guessed: unless exactly one
// place passes every check below, no copy is made and the car stays as it was.
//   CPA_VOICE_IN=<Connectivity> CPA_VOICE_OUT=<copy> LD_PRELOAD=libcpprobe.so /bin/cat     one line on stdout, "voice=ok ..." or "voice=no ..."
//
// The checks: the log text of handleAltAudioUpdate once in the file -> its address in the code once (a literal pool word, or a
// movw / movt pair) -> the function around it (from its push {..lr}) -> in it, once: mov r1,#K .. blx rN; cmp r0,#0; beq END, where the
// function asked for the same state K before (for its log line, "TurnByTurn %s"), a call (bl) and a plain branch to the same END follow,
// and END is the function's exit (add sp / pop {..pc}). No address, no register and no state number of one firmware is written down, so
// other models and software versions are found too (the owner, 2026-12-25: "차종과 소프트웨어 버전에 따라 위치가 다를 수 있으니").
#pragma once
namespace voice {
typedef unsigned int w32;
typedef unsigned char b8;
const w32 kNop = 0xe1a00000;  // mov r0, r0
const w32 kMax = 20u << 20;   // a Connectivity larger than this is not one we know

inline w32 rd(const b8 *p) {
  return (w32)p[0] | (w32)p[1] << 8 | (w32)p[2] << 16 | (w32)p[3] << 24;
}
inline w32 target(w32 at, w32 ins) {  // file offset an ARM b / bl / beq at offset `at` goes to
  w32 d = ins & 0xffffff;
  if (d & 0x800000)
    d |= 0xff000000;
  return at + 8 + (d << 2);
}

// The branch's file offset, or 0 and *why. *done: the place holds the nop already.
inline w32 find(const b8 *d, w32 n, const char **why, bool *done) {
  static const char kText[] = "handleAltAudioUpdate: bDuckAudio";
  *done = false;
  if (n < 0x1000 || rd(d) != 0x464c457f || d[4] != 1 || d[5] != 1 || d[18] != 40) {
    *why = "not a 32 bit ARM program";
    return 0;
  }
  // the program's code segment: where it is in the file and in memory
  w32 ph = rd(d + 28), pn = (w32)d[44] | (w32)d[45] << 8, off = 0, va = 0, len = 0;
  for (w32 i = 0; i < pn && i < 64 && ph <= n - 32 && ph + i * 32 <= n - 32; i++) {
    const b8 *p = d + ph + i * 32;
    if (rd(p) == 1 && (rd(p + 24) & 1) && !len) {
      off = rd(p + 4), va = rd(p + 8), len = rd(p + 16);
    }
  }
  if (!len || off > n || len > n - off || (off & 3) || (va & 3)) {
    *why = "no code segment";
    return 0;
  }
  // the text, once; the string starts after the 0 before it
  w32 s = 0, hits = 0;
  for (w32 i = off; i + sizeof kText <= off + len; i++) {
    if (d[i] != 'h')
      continue;
    w32 k = 1;
    while (k < sizeof kText - 1 && d[i + k] == (b8)kText[k])
      k++;
    if (k == sizeof kText - 1)
      s = i, hits++;
  }
  if (hits != 1) {
    *why = hits ? "the text is there more than once" : "the text is not there";
    return 0;
  }
  while (s > off && d[s - 1])
    s--;
  // the one place that holds its address: a literal word (after the function) or movw rN + movt rN (inside it)
  const w32 want = s - off + va;
  w32 lit = 0, use = 0;
  hits = 0;
  for (w32 i = off; i + 4 <= off + len; i += 4) {
    const w32 x = rd(d + i);
    if (x == want)
      lit = use = i, hits++;
    if ((x & 0xfff00000) == 0xe3000000 && ((x >> 4 & 0xf000) | (x & 0xfff)) == (want & 0xffff))
      for (w32 k = 4; k <= 64 && i + k + 4 <= off + len; k += 4) {
        const w32 y = rd(d + i + k);
        if ((y & 0xfff00000) == 0xe3400000 && (y & 0xf000) == (x & 0xf000) && ((y >> 4 & 0xf000) | (y & 0xfff)) == want >> 16) {
          use = i, lit = i + 0x200 <= off + len ? i + 0x200 : off + len, hits++;
          break;
        }
      }
  }
  if (hits != 1) {
    *why = "the text's address is not in the code exactly once";
    return 0;
  }
  // the function's start: the nearest push {..lr} (stmdb sp!) before it, at most 0x200 back
  w32 fn = 0;
  for (w32 i = use; i >= off + 4 && use - i < 0x200;) {
    i -= 4;
    if ((rd(d + i) & 0xffff4000) == 0xe92d4000) {
      fn = i;
      break;
    }
  }
  if (!fn) {
    *why = "the function's start was not found";
    return 0;
  }
  w32 at = 0;
  bool nop = false;
  hits = 0;
  for (w32 i = fn + 32; i + 8 < lit; i += 4) {
    if ((rd(d + i) & 0xffff4000) == 0xe92d4000)
      break;  // the next function
    const w32 b = rd(d + i);
    const bool beq = (b & 0xff000000) == 0x0a000000;
    if ((!beq && b != kNop) || rd(d + i - 4) != 0xe3500000 || (rd(d + i - 8) & 0xfffffff0) != 0xe12fff30)
      continue;
    // the state asked for here, and asked for once before in this function
    w32 st = 0;
    bool twice = false;
    for (w32 k = 3; k <= 8 && !st; k++)
      if ((rd(d + i - 4 * k) & 0xffffff00) == 0xe3a01000)
        st = rd(d + i - 4 * k);
    for (w32 k = fn; st && k + 32 < i; k += 4)
      twice = twice || rd(d + k) == st;
    if (!twice)
      continue;
    // a call, then a plain branch to the exit, within 16 instructions
    bool call = false, ok = false;
    for (w32 j = i + 4; j < lit && j <= i + 64; j += 4) {
      const w32 x = rd(d + j);
      if ((x & 0xff000000) == 0xeb000000)
        call = true;
      if ((x & 0xff000000) == 0xea000000) {
        const w32 t = target(j, x);
        ok = call && (!beq || t == target(i, b)) && t > j && t + 4 < lit && (rd(d + t) & 0xfffff000) == 0xe28dd000 &&
             (rd(d + t + 4) & 0xffff8000) == 0xe8bd8000;
        break;
      }
    }
    if (ok)
      at = i, nop = !beq, hits++;
  }
  if (hits != 1) {
    *why = hits ? "more than one place fits" : "no place fits";
    return 0;
  }
  *done = nop;
  *why = "";
  return at;
}
// a file offset's address in the running process (the code segment of the same ELF header), or 0
inline w32 vaddr(const b8 *d, w32 n, w32 at) {
  const w32 ph = rd(d + 28), pn = (w32)d[44] | (w32)d[45] << 8;
  for (w32 i = 0; i < pn && i < 64 && ph <= n - 32 && ph + i * 32 <= n - 32; i++) {
    const b8 *p = d + ph + i * 32;
    if (rd(p) == 1 && (rd(p + 24) & 1))
      return at - rd(p + 4) + rd(p + 8);
  }
  return 0;
}
}  // namespace voice
