// CPA_own v5.1 — the PiP drawing engine: anti-aliased strokes, fills and a vector font.
//
// Everything is a stroked path. Coverage comes from the distance to the path, so curves and diagonals land smooth at any size
// and the picture reads like a modern instrument rather than a bitmap. Round caps and joins come free with that.
#pragma once

#ifdef PIPDRAW_HOST
#include <string.h>
#include <math.h>
#else
extern "C" {
void *memset(void *, int, __SIZE_TYPE__);
float sqrtf(float);
float sinf(float);
float cosf(float);
}
#endif

namespace pipgfx {

typedef unsigned char u8;
typedef unsigned int u32;

struct Pt { float x, y; };
struct Col { u8 r, g, b; };

inline float fabsf_(float v) { return v < 0 ? -v : v; }
inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }

struct Raster {
  u8 *px;       // RGBA
  int w, h;

  void clear() { memset(px, 0, (u32)w * h * 4); }

  void blend(int x, int y, Col c, float a) {
    if (x < 0 || y < 0 || x >= w || y >= h || a <= 0.002f) return;
    if (a > 1) a = 1;
    u8 *q = px + ((u32)y * w + x) * 4;
    const int A = (int)(a * 255 + 0.5f);
    q[0] = (u8)((c.r * A + q[0] * (255 - A)) / 255);
    q[1] = (u8)((c.g * A + q[1] * (255 - A)) / 255);
    q[2] = (u8)((c.b * A + q[2] * (255 - A)) / 255);
    q[3] = (u8)(q[3] > A ? q[3] : A);
  }

  // distance from p to the segment ab
  static float segDist(float px_, float py_, Pt a, Pt b) {
    const float vx = b.x - a.x, vy = b.y - a.y;
    const float wx = px_ - a.x, wy = py_ - a.y;
    const float len2 = vx * vx + vy * vy;
    float t = len2 > 0.0001f ? (wx * vx + wy * vy) / len2 : 0;
    t = clampf(t, 0, 1);
    const float dx = wx - vx * t, dy = wy - vy * t;
    return sqrtf(dx * dx + dy * dy);
  }

  // one stroked polyline, width in pixels, round caps and joins
  void stroke(const Pt *p, int n, float width, Col c, float alpha = 1.0f) {
    if (n < 1 || width <= 0) return;
    const float hw = width * 0.5f;
    float x0 = p[0].x, y0 = p[0].y, x1 = p[0].x, y1 = p[0].y;
    for (int i = 1; i < n; i++) {
      if (p[i].x < x0) x0 = p[i].x;
      if (p[i].y < y0) y0 = p[i].y;
      if (p[i].x > x1) x1 = p[i].x;
      if (p[i].y > y1) y1 = p[i].y;
    }
    int ix0 = (int)(x0 - hw - 1), iy0 = (int)(y0 - hw - 1);
    int ix1 = (int)(x1 + hw + 2), iy1 = (int)(y1 + hw + 2);
    if (ix0 < 0) ix0 = 0;
    if (iy0 < 0) iy0 = 0;
    if (ix1 > w) ix1 = w;
    if (iy1 > h) iy1 = h;
    for (int y = iy0; y < iy1; y++)
      for (int x = ix0; x < ix1; x++) {
        const float cx = x + 0.5f, cy = y + 0.5f;
        float d = 1e9f;
        if (n == 1) {
          const float dx = cx - p[0].x, dy = cy - p[0].y;
          d = sqrtf(dx * dx + dy * dy);
        } else {
          for (int i = 0; i + 1 < n; i++) {
            const float dd = segDist(cx, cy, p[i], p[i + 1]);
            if (dd < d) d = dd;
          }
        }
        blend(x, y, c, clampf(hw + 0.5f - d, 0, 1) * alpha);
      }
  }

  // a filled convex polygon, sampled 3 x 3 inside each pixel
  void fill(const Pt *p, int n, Col c, float alpha = 1.0f) {
    if (n < 3) return;
    float x0 = p[0].x, y0 = p[0].y, x1 = x0, y1 = y0;
    for (int i = 1; i < n; i++) {
      if (p[i].x < x0) x0 = p[i].x;
      if (p[i].y < y0) y0 = p[i].y;
      if (p[i].x > x1) x1 = p[i].x;
      if (p[i].y > y1) y1 = p[i].y;
    }
    int ix0 = (int)x0 - 1, iy0 = (int)y0 - 1, ix1 = (int)x1 + 2, iy1 = (int)y1 + 2;
    if (ix0 < 0) ix0 = 0;
    if (iy0 < 0) iy0 = 0;
    if (ix1 > w) ix1 = w;
    if (iy1 > h) iy1 = h;
    for (int y = iy0; y < iy1; y++)
      for (int x = ix0; x < ix1; x++) {
        int hit = 0;
        for (int sy = 0; sy < 3; sy++)
          for (int sx = 0; sx < 3; sx++) {
            const float tx = x + (sx + 0.5f) / 3, ty = y + (sy + 0.5f) / 3;
            bool in = false;
            for (int i = 0, j = n - 1; i < n; j = i++)
              if (((p[i].y > ty) != (p[j].y > ty)) &&
                  (tx < (p[j].x - p[i].x) * (ty - p[i].y) / (p[j].y - p[i].y) + p[i].x))
                in = !in;
            if (in) hit++;
          }
        if (hit) blend(x, y, c, hit / 9.0f * alpha);
      }
  }

  void disc(float cx, float cy, float rad, Col c, float alpha = 1.0f) {
    int ix0 = (int)(cx - rad - 1), iy0 = (int)(cy - rad - 1);
    int ix1 = (int)(cx + rad + 2), iy1 = (int)(cy + rad + 2);
    if (ix0 < 0) ix0 = 0;
    if (iy0 < 0) iy0 = 0;
    if (ix1 > w) ix1 = w;
    if (iy1 > h) iy1 = h;
    for (int y = iy0; y < iy1; y++)
      for (int x = ix0; x < ix1; x++) {
        const float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
        blend(x, y, c, clampf(rad + 0.5f - sqrtf(dx * dx + dy * dy), 0, 1) * alpha);
      }
  }

  void ring(float cx, float cy, float rad, float width, Col c, float alpha = 1.0f) {
    const float hw = width * 0.5f;
    int ix0 = (int)(cx - rad - hw - 1), iy0 = (int)(cy - rad - hw - 1);
    int ix1 = (int)(cx + rad + hw + 2), iy1 = (int)(cy + rad + hw + 2);
    if (ix0 < 0) ix0 = 0;
    if (iy0 < 0) iy0 = 0;
    if (ix1 > w) ix1 = w;
    if (iy1 > h) iy1 = h;
    for (int y = iy0; y < iy1; y++)
      for (int x = ix0; x < ix1; x++) {
        const float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
        const float d = fabsf_(sqrtf(dx * dx + dy * dy) - rad);
        blend(x, y, c, clampf(hw + 0.5f - d, 0, 1) * alpha);
      }
  }

  // a rounded bar, the shape the lane strip and the gauges are made of
  void bar(float x, float y, float w_, float h_, Col c, float alpha = 1.0f) {
    Pt p[2] = { { x + h_ * 0.5f, y + h_ * 0.5f }, { x + w_ - h_ * 0.5f, y + h_ * 0.5f } };
    stroke(p, 2, h_, c, alpha);
  }
};

// ---- the font: stroked skeletons in a 100 x 140 box, baseline at 140 ----------------------------------------------------------
// Capitals and digits only, with small capitals for units: a geometric grotesque, the look of an instrument face.
enum { GMAX = 30 };
struct Glyph { const Pt *sub[5]; unsigned char len[5]; unsigned char subs; short adv; };  // R needs four

inline void arcPts(Pt *out, int n, float cx, float cy, float rx, float ry, float a0, float a1) {
  for (int i = 0; i < n; i++) {
    const float t = a0 + (a1 - a0) * i / (n - 1);
    out[i].x = cx + rx * cosf(t);
    out[i].y = cy + ry * sinf(t);
  }
}

// the paths are built once, the first time a glyph is asked for
struct Font {
  Pt buf[1700];
  int used;
  Glyph g[GMAX];
  bool ready;

  Pt *take(int n) { Pt *p = buf + used; used += n; return p; }
  void one(int i, short adv) { g[i].subs = 0; g[i].adv = adv; }
  void add(int i, const float *xy, int n) {
    if (g[i].subs >= 5 || used + n > 1700) return;
    Pt *p = take(n);
    for (int k = 0; k < n; k++) { p[k].x = xy[k * 2]; p[k].y = xy[k * 2 + 1]; }
    g[i].sub[g[i].subs] = p; g[i].len[g[i].subs] = (unsigned char)n; g[i].subs++;
  }
  void addArc(int i, float cx, float cy, float rx, float ry, float a0, float a1, int n) {
    if (g[i].subs >= 5 || used + n > 1700) return;
    Pt *p = take(n);
    arcPts(p, n, cx, cy, rx, ry, a0, a1);
    g[i].sub[g[i].subs] = p; g[i].len[g[i].subs] = (unsigned char)n; g[i].subs++;
  }
  void build();
  const Glyph *of(char c);
};

// index: 0-9 digits, then the capitals and marks
enum { G_C = 10, G_D, G_E, G_H, G_I, G_K, G_M, G_N, G_P, G_R, G_T, G_A, G_L, G_S, G_V,
       G_SLASH, G_COLON, G_DOT, G_DASH, G_SP };

inline void Font::build() {
  if (ready) return;
  used = 0;
  const float PI = 3.14159265f;
  // 0
  one(0, 100); addArc(0, 50, 70, 38, 62, 0, 2 * PI, 26);
  // 1
  one(1, 56);  { const float a[] = { 14, 34, 46, 10, 46, 140 }; add(1, a, 3); }
  // 2
  one(2, 100); addArc(2, 50, 50, 38, 38, PI, 2.18f * PI, 15);
               { const float a[] = { 79, 72, 12, 140, 92, 140 }; add(2, a, 3); }
  // 3
  one(3, 100); addArc(3, 50, 44, 34, 32, 1.22f * PI, 2.38f * PI, 14);
               addArc(3, 50, 102, 38, 38, 1.70f * PI, 2.80f * PI, 16);
  // 4
  one(4, 100); { const float a[] = { 74, 10, 8, 100, 94, 100 }; add(4, a, 3); }
               { const float b[] = { 74, 10, 74, 140 }; add(4, b, 2); }
  // 5
  one(5, 100); { const float a[] = { 86, 12, 26, 12, 20, 66 }; add(5, a, 3); }
               addArc(5, 48, 100, 40, 40, -0.52f * PI, PI * 0.70f, 15);
  // 6
  one(6, 100); addArc(6, 50, 98, 38, 38, 0, 2 * PI, 24);
               { const float a[] = { 82, 22, 60, 12, 36, 26, 19, 54, 12, 88 }; add(6, a, 5); }
  // 7
  one(7, 96);  { const float a[] = { 10, 12, 90, 12, 40, 140 }; add(7, a, 3); }
  // 8
  one(8, 100); addArc(8, 50, 42, 32, 30, 0, 2 * PI, 20);
               addArc(8, 50, 104, 38, 34, 0, 2 * PI, 22);
  // 9
  one(9, 100); addArc(9, 50, 44, 38, 38, 0, 2 * PI, 24);
               { const float a[] = { 18, 120, 40, 130, 64, 116, 81, 88, 88, 54 }; add(9, a, 5); }
  // C
  one(G_C, 100); addArc(G_C, 50, 74, 38, 62, -0.28f * PI, -1.72f * PI, 22);
  // D
  one(G_D, 100); { const float a[] = { 14, 12, 14, 140 }; add(G_D, a, 2); }
                 addArc(G_D, 14, 76, 72, 64, -PI * 0.5f, PI * 0.5f, 16);
  // E
  one(G_E, 92);  { const float a[] = { 88, 12, 14, 12, 14, 140, 88, 140 }; add(G_E, a, 4); }
                 { const float b[] = { 14, 76, 70, 76 }; add(G_E, b, 2); }
  // H
  one(G_H, 100); { const float a[] = { 14, 12, 14, 140 }; add(G_H, a, 2); }
                 { const float b[] = { 86, 12, 86, 140 }; add(G_H, b, 2); }
                 { const float c[] = { 14, 76, 86, 76 }; add(G_H, c, 2); }
  // I
  one(G_I, 40);  { const float a[] = { 20, 12, 20, 140 }; add(G_I, a, 2); }
  // K
  one(G_K, 96);  { const float a[] = { 14, 12, 14, 140 }; add(G_K, a, 2); }
                 { const float b[] = { 88, 12, 14, 86 }; add(G_K, b, 2); }
                 { const float c[] = { 40, 62, 92, 140 }; add(G_K, c, 2); }
  // M
  one(G_M, 118); { const float a[] = { 10, 140, 10, 12, 59, 92, 108, 12, 108, 140 }; add(G_M, a, 5); }
  // N
  one(G_N, 102); { const float a[] = { 14, 140, 14, 12, 88, 140, 88, 12 }; add(G_N, a, 4); }
  // P
  one(G_P, 96);  { const float a[] = { 14, 140, 14, 12 }; add(G_P, a, 2); }
                 addArc(G_P, 14, 48, 72, 38, -PI * 0.5f, PI * 0.5f, 12);
                 { const float b[] = { 14, 86, 20, 86 }; add(G_P, b, 2); }
  // R
  one(G_R, 100); { const float a[] = { 14, 140, 14, 12 }; add(G_R, a, 2); }
                 addArc(G_R, 14, 48, 70, 38, -PI * 0.5f, PI * 0.5f, 12);
                 { const float b[] = { 14, 86, 22, 86 }; add(G_R, b, 2); }
                 { const float c[] = { 44, 86, 92, 140 }; add(G_R, c, 2); }
  // T
  one(G_T, 92);  { const float a[] = { 6, 12, 86, 12 }; add(G_T, a, 2); }
                 { const float b[] = { 46, 12, 46, 140 }; add(G_T, b, 2); }
  // A
  one(G_A, 104); { const float a[] = { 8, 140, 52, 12, 96, 140 }; add(G_A, a, 3); }
                 { const float b[] = { 25, 98, 79, 98 }; add(G_A, b, 2); }
  // L
  one(G_L, 84);  { const float a[] = { 14, 12, 14, 140, 82, 140 }; add(G_L, a, 3); }
  // S
  one(G_S, 96);  addArc(G_S, 50, 44, 34, 32, 1.82f * PI, 0.72f * PI, 14);
                 addArc(G_S, 50, 102, 36, 36, 1.72f * PI, 2.78f * PI, 14);
  // V
  one(G_V, 104); { const float a[] = { 8, 12, 52, 140, 96, 12 }; add(G_V, a, 3); }
  // /
  one(G_SLASH, 72); { const float a[] = { 10, 140, 62, 12 }; add(G_SLASH, a, 2); }
  // :
  one(G_COLON, 40); { const float a[] = { 18, 52 }; add(G_COLON, a, 1); }
                    { const float b[] = { 18, 118 }; add(G_COLON, b, 1); }
  // .
  one(G_DOT, 38);   { const float a[] = { 16, 136 }; add(G_DOT, a, 1); }
  // -
  one(G_DASH, 72);  { const float a[] = { 10, 82, 62, 82 }; add(G_DASH, a, 2); }
  // space
  one(G_SP, 48);
  ready = true;
}

inline const Glyph *Font::of(char c) {
  build();
  if (c >= '0' && c <= '9') return &g[c - '0'];
  switch (c) {
    case 'C': case 'c': return &g[G_C];
    case 'D': case 'd': return &g[G_D];
    case 'E': case 'e': return &g[G_E];
    case 'H': case 'h': return &g[G_H];
    case 'I': case 'i': return &g[G_I];
    case 'K': case 'k': return &g[G_K];
    case 'M': case 'm': return &g[G_M];
    case 'N': case 'n': return &g[G_N];
    case 'P': case 'p': return &g[G_P];
    case 'R': case 'r': return &g[G_R];
    case 'T': case 't': return &g[G_T];
    case 'A': case 'a': return &g[G_A];
    case 'L': case 'l': return &g[G_L];
    case 'S': case 's': return &g[G_S];
    case 'V': case 'v': return &g[G_V];
    case '/': return &g[G_SLASH];
    case ':': return &g[G_COLON];
    case '.': return &g[G_DOT];
    case '-': return &g[G_DASH];
  }
  return &g[G_SP];
}

static Font g_font;

// size = cap height in pixels; the stroke follows it so the weight stays even
inline float textWidth(const char *s, float size, float track = 0.06f) {
  const float k = size / 140.0f;
  float x = 0;
  for (; *s; s++) x += g_font.of(*s)->adv * k + size * track;
  return x > 0 ? x - size * track : 0;
}

inline void text(Raster &r, float x, float y, const char *s, float size, Col c,
                 float weight = 0.115f, float alpha = 1.0f, float track = 0.06f) {
  const float k = size / 140.0f;
  const float wgt = size * weight;
  Pt tmp[40];
  for (; *s; s++) {
    const Glyph *gl = g_font.of(*s);
    for (int sidx = 0; sidx < gl->subs; sidx++) {
      const int n = gl->len[sidx];
      for (int i = 0; i < n && i < 40; i++) {
        tmp[i].x = x + gl->sub[sidx][i].x * k;
        tmp[i].y = y + gl->sub[sidx][i].y * k;
      }
      r.stroke(tmp, n < 40 ? n : 40, wgt, c, alpha);
    }
    x += gl->adv * k + size * track;
  }
}
inline void textRight(Raster &r, float xr, float y, const char *s, float size, Col c,
                      float weight = 0.115f, float alpha = 1.0f) {
  text(r, xr - textWidth(s, size), y, s, size, c, weight, alpha);
}
inline void textMid(Raster &r, float xc, float y, const char *s, float size, Col c,
                    float weight = 0.115f, float alpha = 1.0f) {
  text(r, xc - textWidth(s, size) * 0.5f, y, s, size, c, weight, alpha);
}

}  // namespace pipgfx
