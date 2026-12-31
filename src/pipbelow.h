// CPA_own v3.6, 상허니 (2026-12-28 20:58 "순정 네비처럼 현재 표시되는 영역 하단에 차선정보를 따로 그릴 수 있어? HUD 표시 화면이 더 커지면 좋겠어"):
// the lanes under our picture, drawn by the instrument itself as for the factory navigation (his photo of the instrument, 20:30: the row
// stands under the picture, outside its 277 x 160). The lane model's bytes and the update block are kombi.h's (NBT-AAD's decoding of the
// factory's frames, st1ng / NEXTHUD ports; see NOTICE); what is ours is sending them while our picture owns the guidance.
//   * The factory navigation, idle, sends the car's place -1 to the same instance as it drives, and a row is drawn only while that place
//     lies in the row's section (NEXTHUD G30-3.0). Our maneuvers must stay where they are (they hold our picture), so the section covers
//     both: our 4132 and the factory's -1 (5000 down to -100).
//   * One new row a 3 s at most, and only one that has stood 1 s; a row that goes stays 2.5 s (the phone's lanes drop out for a moment).
//   * A refusal: no more this session, the lanes go back into our picture.
#pragma once
#include "kombi.h"
#include "laneways.h"

namespace pipbelow {
using kombi::u8; using kombi::u32; using u16 = unsigned short;
const u32 kSteadyMs = 1000, kEveryMs = 3000, kGoneMs = 2500;
const u32 kSecFrom = 5000, kSecLen = 5100;

// our lanes (dirs: the way to drive first, laneways.h) as the KOMBI's; false: a row it cannot draw
inline bool row(kombi::Lanes &o, int n, const int *take, const int (*dir)[3], const int *na) {
  memset(&o, 0, sizeof o);
  if (n < 1 || n > kombi::kLaneMax) return false;
  o.n = (u32)n;
  for (int i = 0; i < n; i++) {
    o.kind[i] = take[i] ? kombi::kLaneTake : kombi::kLaneOther;
    o.arrow[i] = (u8)kombi::laneArrow(na[i] > 0 ? dir[i][0] : 0);
    for (int k = 1; k < na[i] && k < 3; k++) {
      const u8 a = (u8)kombi::laneArrow(dir[i][k]);
      bool has = a == o.arrow[i];
      for (u32 q = 0; q < o.extraCount[i]; q++) has = has || o.extra[i][q] == a;
      if (!has) o.extra[i][o.extraCount[i]++] = a;
    }
    kombi::onlyTheWay(o, (u32)i);   // 상허니 (2026-12-30 18:06): a mixture the instrument has no picture of: the way to drive alone
  }
  return true;
}

// when to send: what is wanted now -> true once it is due (want.n = 0: no row)
struct Pace {
  kombi::Lanes sent, cand;
  u32 tCand, tSent;
  bool any;
  void reset() { memset(this, 0, sizeof *this); }
  bool due(u32 now, const kombi::Lanes &want) {
    if (kombi::sameLanes(want, sent)) { cand = want; tCand = now; return false; }
    if (!kombi::sameLanes(want, cand)) { cand = want; tCand = now; return false; }
    if (now - tCand < (want.n ? kSteadyMs : kGoneMs)) return false;
    return !any || now - tSent >= kEveryMs;
  }
  void took(u32 now, const kombi::Lanes &l) { sent = l; tSent = now; any = true; }
};

// The frames of one update: the factory's own in-place block of maneuver 0 (text resource .. guidance state) as graphFrame makes it for
// our picture, the lane model before the maneuver's description, which then names it; the car's place last (the KOMBI checks the row
// against it). send(method, body, n) -> false stops.
template <typename Frame, typename Send>
inline bool update(const kombi::Lanes &l, u32 handle, Frame frame, Send send) {
  namespace T = nbt::kombinav::tmpl;
  alignas(8) static u8 b[kombi::kBody], lm[kombi::kBody];
  u32 from = T::phase_b_count, place = T::phase_b_count;
  for (u32 i = 0; i < T::phase_b_count; i++) {
    const T::Frame &f = T::phase_b[i];
    const u8 *p = (const u8 *)f.body;
    if (f.method == 3 && kombi::modelType(p, (u32)f.len) == 3 && kombi::modelIndex(p, (u32)f.len) == 0) from = i;
    if (f.method == 9 && f.len >= 30 && p[8] == 17 && kombi::f64ToU(p + 22)) place = i;
  }
  if (from == T::phase_b_count || place == T::phase_b_count) return false;
  bool named = false;
  for (u32 i = from; i < T::phase_b_count; i++) {
    u32 n = 0;
    u16 m = 0;
    if (!frame(i, b, n, m)) return false;
    if (m == 10 && kombi::modelType(b, n) == 15 && kombi::modelIndex(b, n) == 0) {
      const u32 ours = kombi::kLaneModel0;
      if (l.n) {
        const bool g = kombi::gSeries();
        kombi::gSeries() = true;   // every way of a lane, the G30's order
        const u32 k = kombi::encodeLaneModel(lm, handle, l, kSecFrom, kSecLen);
        kombi::gSeries() = g;
        if (!send((u16)0x10, lm, k)) return false;
      }
      if (!kombi::withLaneRefs(b, n, &ours, l.n ? 1 : 0)) return false;
      named = true;
    }
    if (!send(m, b, n)) return false;
    if (m == 9 && kombi::modelType(b, n) == 33) break;
  }
  if (!named) return false;
  u32 n = 0;
  u16 m = 0;
  return frame(place, b, n, m) && send(m, b, n);
}
}  // namespace pipbelow
