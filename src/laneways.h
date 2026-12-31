// v3.6, 상허니 (2026-12-28 20:56 "차선정보가 달라 티맵은 직좌인데 HUD는 직진이야"): every way of a lane for our picture. TMAP sends the way to drive
// (the highlight, hl) apart from the lane's other ways (ang), not among them: "2/-90/0" is left and straight, drive left; "2/90/" is
// right only. Until v3.5 only ang was handed on, so the way to drive was lost. hl 1000 = none. At most 3, the way to drive first.
#pragma once
inline int laneWays(int hl, const int *ang, unsigned na, int out[3]) {
  int n = 0;
  if (hl >= -180 && hl <= 180) out[n++] = hl;
  for (unsigned i = 0; i < na && n < 3; i++) {
    bool dup = false;
    for (int k = 0; k < n; k++)
      if (out[k] == ang[i]) dup = true;
    if (!dup) out[n++] = ang[i];
  }
  if (!n) out[n++] = 0;
  return n;
}
