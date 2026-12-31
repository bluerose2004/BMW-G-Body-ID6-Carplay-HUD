// CPA_own v4.7, 상허니 (2026-12-28 23:51 "정차 일반모드, 목적지 없어도 단속 안내음 해제, AR모드 도로명 해제, 길 기울기 10도, 차선을 그림 아래에 해제, 순정 내비
// 우선 해제를 기존설정으로 해줘. 별도로 설정이 되어 있으면 차에 저장된 설정값을 우선해"): the settings a car starts with. Ours.
//   * They are written once, at the first start of a new install (kombi_set_v36 is not there yet and no CPA_own ran here before).
//   * A car that has settings keeps every one of them, however old they are; until v4.6 the first start after an update from before v3.6 switched
//     all on. Only what that version did not know yet gets its start value (the lean).
//   * What of ours already lies in the folder at a new install stays as it is.
#pragma once
namespace firstset {
struct Row { const char *file; bool there; };   // there: whether the file stands in the folder at the start value
const Row kRows[] = {
  // the usual directions, all on; date and song at the bottom
  { "kombi_pip_lanes_off", false }, { "kombi_pip_next_off", false }, { "kombi_pip_eta_off", false }, { "kombi_pip_bar_off", false },
  { "kombi_pip_low", true }, { "kombi_pip_song_off", false }, { "kombi_pip_date_off", false }, { "kombi_pip_road_off", false },
  { "kombi_pip_gear_off", false }, { "kombi_pip_rpm_off", false }, { "kombi_pip_low_idle", true },
  // AR: all on but the street name
  { "kombi_ar_lanes_off", false }, { "kombi_ar_side_off", false }, { "kombi_ar_gulls_off", false }, { "kombi_ar_next_off", false },
  { "kombi_ar_eta_off", false }, { "kombi_ar_road_off", true }, { "kombi_ar_still", false }, { "kombi_ar_bend_off", false }, { "kombi_ar_line", false }, { "kombi_pip_turn_small", false },
  // the mini map (v4.3), all off: the two rows of either mode and the mini map mode
  { "kombi_map_end", false }, { "kombi_map_turn", false }, { "kombi_ar_map_end", false }, { "kombi_ar_map_turn", false }, { "kombi_pip_map", false }, { "kombi_idle_map", false },
  // both
  { "kombi_lead_off", false }, { "kombi_pip_limit_test", true }, { "kombi_solo_off", false }, { "kombi_pip_park_off", false },
  { "kombi_pip_sport_off", false }, { "kombi_pip_g_off", false }, { "kombi_pip_sport_first", true }, { "debug_log", true }, { "hud_debug", true },
  { "kombi_pip_bmw_first", false }, { "kombi_voice", false }, { "kombi_lanes_below", true },   // v6.9, 상허니 (2026-12-30 08:10 "차선정보 시험은 정식 반영해줘"): on
};
// before: a CPA_own has run in this car already. Returns 0 nothing to do, 1 an older car: its settings kept, 2 a new install: the start values
template <class Get, class Set> int first(bool before, Get get, Set set) {
  if (get("kombi_set_v36")) return 0;
  const bool lean = get("kombi_ar_tilt_0") || get("kombi_ar_tilt_10") || get("kombi_ar_tilt_20");
  if (!lean) set("kombi_ar_tilt_10");
  if (!before) {
    for (const Row &r : kRows) if (r.there && !get(r.file)) set(r.file);   // a file that is there and says otherwise was chosen: it stays
    if (!get("kombi_ar_turn_off") && !get("kombi_ar_turn_on")) set("kombi_ar_turn_on");
    // directions and cruising in AR mode, parked in the usual one
    if (!get("kombi_pip_ar")) set("kombi_pip_ar");
    if (!get("kombi_idle_ar") && !get("kombi_idle_usual")) set("kombi_idle_ar");
    if (!get("kombi_park_ar") && !get("kombi_park_usual")) set("kombi_park_usual");
  }
  set("kombi_set_v36");
  return before ? 1 : 2;
}
}  // namespace firstset
