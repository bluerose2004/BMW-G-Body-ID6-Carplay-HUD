#pragma once
// v3.8, 상허니 (2026-12-28 21:26 "교차로 20미터 옵션을 켜면 카메라도 20미터 옵션 동일하게 적용해줘"): the camera's distance ahead too, by the same menu
// row as the turn's. v3.9 (21:34 "속도가 30킬로 미만이어도 카메라만 줄여줘"): 20 m at any speed (the turn's goes by the speed). It comes as words in tens ("70m") and stays in tens. While the
// car's own number does not rise ours does not either (braking takes the lead back). Anything but whole metres ("1.2km") stays as it is
struct CamLead {
  int raw, shown;
  void reset() { raw = shown = 0; }
  // s: the words, changed in place (never longer than they came)
  void step(char *s, int lead) {
    int v = 0, k = 0;
    while (s[k] >= '0' && s[k] <= '9' && k < 4) v = v * 10 + (s[k++] - '0');
    int e = k;
    while (s[e] == ' ') e++;
    if (!k || s[e] != 'm' || s[e + 1]) { reset(); return; }
    int o = v > lead ? v - lead : 0;
    if (lead > 0 && v % 10 == 0) o = o / 10 * 10;
    if (raw && v <= raw && o > shown) o = shown;
    raw = v; shown = o;
    char d[6];
    int n = 0;
    do { d[n++] = (char)('0' + o % 10); o /= 10; } while (o && n < 5);
    int w = 0;
    while (n) s[w++] = d[--n];
    for (int i = k; (s[w] = s[i]) != 0; i++) w++;
  }
};
