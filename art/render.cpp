// Draws the page art: the hall and one large exile per class.
// Shapes are distance fields, lit, then reduced to a small palette with an
// ordered dither so they read as pixel art. No image files go in.
//   g++ -O3 -ffast-math -march=native -fopenmp render.cpp -o render && ./render outdir
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <algorithm>
using std::max; using std::min; using std::string;
struct V { float x, y, z; };
static V operator+(V a, V b) { return {a.x+b.x, a.y+b.y, a.z+b.z}; }
static V operator-(V a, V b) { return {a.x-b.x, a.y-b.y, a.z-b.z}; }
static V operator*(V a, float s) { return {a.x*s, a.y*s, a.z*s}; }
static V operator*(V a, V b) { return {a.x*b.x, a.y*b.y, a.z*b.z}; }
static float dot(V a, V b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
static float len(V a) { return sqrtf(dot(a, a)); }
static V norm(V a) { return a * (1 / max(len(a), 1e-9f)); }
static float cl(float x, float a = 0, float b = 1) { return x < a ? a : x > b ? b : x; }
static float mixf(float a, float b, float t) { return a + (b - a) * t; }
static V mixv(V a, V b, float t) { return a + (b - a) * t; }
static float sstep(float a, float b, float x) { x = cl((x - a) / (b - a)); return x * x * (3 - 2 * x); }
static float smin(float a, float b, float k) { float h = max(k - fabsf(a - b), 0.f) / k; return min(a, b) - h * h * k * .25f; }
static float smax(float a, float b, float k) { return -smin(-a, -b, k); }
static V ry(V p, float a) { float c = cosf(a), s = sinf(a); return {c*p.x + s*p.z, p.y, -s*p.x + c*p.z}; }
static V rz(V p, float a) { float c = cosf(a), s = sinf(a); return {c*p.x - s*p.y, s*p.x + c*p.y, p.z}; }
static V rx(V p, float a) { float c = cosf(a), s = sinf(a); return {p.x, c*p.y - s*p.z, s*p.y + c*p.z}; }
static float hash(int x, int y, int z) { unsigned h = x*374761393u + y*668265263u + z*2147483647u; h = (h ^ (h >> 13)) * 1274126177u; return ((h ^ (h >> 16)) & 0xffff) / 65535.f; }
static float noise(V p) {
  int i = floorf(p.x), j = floorf(p.y), k = floorf(p.z); float u = p.x-i, v = p.y-j, w = p.z-k;
  u = u*u*(3-2*u); v = v*v*(3-2*v); w = w*w*(3-2*w); float r = 0;
  for (int a = 0; a < 8; a++) r += hash(i+(a&1), j+((a>>1)&1), k+(a>>2)) * ((a&1)?u:1-u) * ((a&2)?v:1-v) * ((a&4)?w:1-w);
  return r;
}
static float fbm(V p) { return noise(p)*.55f + noise(p*2.1f)*.28f + noise(p*4.3f)*.17f; }

static float ell(V p, V c, V r) { p = p - c; V a = {p.x/r.x, p.y/r.y, p.z/r.z}, b = {a.x/r.x, a.y/r.y, a.z/r.z}; float k0 = len(a), k1 = len(b); return k0 * (k0 - 1) / max(k1, 1e-6f); }
static float cap(V p, V a, V b, float r0, float r1) { V pa = p-a, ba = b-a; float h = cl(dot(pa, ba) / dot(ba, ba)); return len(pa - ba*h) - mixf(r0, r1, h); }
static float box(V p, V c, V b, float r) { p = p-c; V q = {fabsf(p.x)-b.x+r, fabsf(p.y)-b.y+r, fabsf(p.z)-b.z+r}; return len({max(q.x,0.f), max(q.y,0.f), max(q.z,0.f)}) + min(max(q.x, max(q.y, q.z)), 0.f) - r; }
static float torus(V p, V c, float R, float r) { p = p-c; float q = sqrtf(p.x*p.x + p.z*p.z) - R; return sqrtf(q*q + p.y*p.y) - r; }
static float cyl(V p, V c, float r, float h) { p = p-c; float a = sqrtf(p.x*p.x+p.z*p.z) - r, b = fabsf(p.y) - h; return min(max(a, b), 0.f) + len({max(a,0.f), max(b,0.f), 0}); }

enum M { IRON, SKIN, CLOTH, DARK, LEATHER, STEEL, GOLD, HAIR, FUR, WOOD, BONE, GLOW, STONE, RED };
struct Hit { float d; int m; void add(float e, int k) { if (e < d) { d = e; m = k; } } };

// ---- exiles ------------------------------------------------------------
enum K { WARRIOR, HUNTRESS, RANGER, SORCERESS, WITCH, MONK, MERCENARY, DRUID, DUELIST, SHADOW, COUNT };
static const char* NAMES[] = {"warrior","huntress","ranger","sorceress","witch","monk","mercenary","druid","duelist","shadow"};
static const float YAW[] = {-.45,.4,-.5,.3,-.35,.45,-.4,.3,-.42,.4};

static float folds(V p, float n, float ph) { float a = atan2f(p.x, p.z); return sinf(a*n + ph + sinf(p.y*5 + ph)*.7f) * .6f + sinf(a*n*1.9f + ph*2 - p.y*3) * .4f; }

static Hit exile(V w, int k) {
  Hit h{1e9f, CLOTH};
  bool female = k == HUNTRESS || k == RANGER || k == SORCERESS || k == WITCH;
  float S = k == WARRIOR ? 1.12f : k == DRUID ? 1.06f : female ? .93f : 1.f;
  V p = ry(w, YAW[k]) ;
  V q = p; q.x /= S; // broad or slight build
  float broad = female ? .9f : 1.f;
  // torso
  float t = ell(q, {0,1.0f,0}, {.165f,.17f,.125f});
  t = smin(t, ell(q, {0,1.16f,0}, {.135f*broad,.16f,.105f}), .08f);
  t = smin(t, ell(q, {0,1.36f,-.005f}, {.2f*broad,.19f,.135f}), .09f);
  if (female) t = smin(t, min(ell(q, {-.075f,1.33f,.1f}, {.06f,.07f,.035f}), ell(q, {.075f,1.33f,.1f}, {.06f,.07f,.035f})), .1f);
  t = smin(t, cap(q, {-.15f*broad,1.47f,-.01f}, {.15f*broad,1.47f,-.01f}, .065f, .065f), .06f);
  // head, turned a little back to the light
  V o = p - V{0,1.6f,.0f}; o = ry(o, -YAW[k]*.35f); if (k != MONK) o = rx(o, .1f);
  float neck = cap(p, {0,1.47f,-.01f}, {0,1.62f,.01f}, k == WARRIOR ? .075f : .055f, .05f);
  float hd = ell(o, {0,.12f,-.005f}, {.077f,.1f,.097f});
  hd = smin(hd, ell(o, {0,.045f,.032f}, {.05f,.062f,.06f}), .045f);
  hd = smin(hd, cap(o, {-.035f,.112f,.076f}, {.035f,.112f,.076f}, .016f, .016f), .025f);       // brow
  hd = smax(hd, -min(ell(o, {-.032f,.088f,.1f}, {.02f,.014f,.02f}), ell(o, {.032f,.088f,.1f}, {.02f,.014f,.02f})), .018f);
  hd = smin(hd, cap(o, {0,.1f,.085f}, {0,.058f,.107f}, .009f, .014f), .014f);                   // nose
  hd = smin(hd, cap(o, {-.018f,.026f,.083f}, {.018f,.026f,.083f}, .008f, .008f), .012f);        // mouth
  hd = smin(hd, min(ell(o, {-.045f,.065f,.06f}, {.02f,.018f,.025f}), ell(o, {.045f,.065f,.06f}, {.02f,.018f,.025f})), .03f);
  float ear = min(ell(o, {-.078f,.08f,0}, {.01f,.028f,.018f}), ell(o, {.078f,.08f,0}, {.01f,.028f,.018f}));

  // arms: shoulder, elbow, hand
  V sl = {-.215f*S*broad,1.455f,-.01f}, sr = {.215f*S*broad,1.455f,-.01f}, el, er, hl, hr;
  switch (k) {
    case WARRIOR: el = {-.34f*S,1.18f,.06f}; er = {.33f*S,1.2f,.1f}; hl = {-.03f,1.06f,.29f}; hr = {.08f,1.27f,.24f}; break;
    case DUELIST: el = {-.31f*S,1.21f,.08f}; er = {.31f*S,1.21f,.08f}; hl = {-.035f,1.25f,.31f}; hr = {.03f,1.3f,.31f}; break;
    case MERCENARY: el = {-.32f,1.2f,.0f}; er = {.3f,1.19f,.02f}; hl = {-.16f,1.1f,.27f}; hr = {.13f,1.16f,.27f}; break;
    case SHADOW: el = {-.33f,1.22f,.05f}; er = {.31f,1.2f,.04f}; hl = {-.17f,1.2f,.32f}; hr = {.1f,1.28f,.31f}; break;
    case WITCH: el = {-.31f,1.22f,.04f}; er = {.27f,1.18f,-.02f}; hl = {-.34f,1.42f,.22f}; hr = {.25f,.95f,.1f}; break;
    case MONK: el = {-.31f,1.2f,.02f}; er = {.3f,1.2f,.02f}; hl = {-.02f,1.26f,.24f}; hr = {.02f,1.26f,.24f}; break;
    default: el = {-.3f,1.2f,.03f}; er = {.29f,1.17f,-.02f}; hl = {-.36f,1.3f,.2f}; hr = {.25f,.94f,.1f};
  }
  float big = k == WARRIOR ? 1.45f : k == DRUID ? 1.2f : female ? .82f : 1.05f;
  float up = min(cap(p, sl, el, .06f*big, .045f*big), cap(p, sr, er, .06f*big, .045f*big));
  float lo = min(cap(p, el, hl, .046f*big, .031f*big), cap(p, er, hr, .046f*big, .031f*big));
  float hands = min(ell(p, hl, {.036f*big,.045f*big,.036f*big}), ell(p, hr, {.036f*big,.045f*big,.036f*big}));
  float legs = min(cap(p, {-.1f*S,.95f,0}, {-.13f*S,.45f,.04f}, .095f*big, .07f), cap(p, {.1f*S,.95f,0}, {.15f*S,.45f,0}, .095f*big, .07f));

  float dy = 1.08f - p.y, rad = sqrtf(p.x*p.x/(S*S) + p.z*p.z*1.25f);
  // overlapping bands, so a chest reads as armour
  auto bands = [&](float out, float n) { float v = p.y*n + sinf(p.x*5)*.25f; v -= floorf(v); return (t - out + .011f*v - .004f*(v > .9f)) * .8f; };
  auto skirt = [&](float flare, float n, float amp) { return max(max((rad - (.155f + max(dy, 0.f)*flare) + folds(p, n, 1)*amp*cl(dy*3)) * .75f, p.y - 1.1f), .3f - p.y); };
  auto cloak = [&](float top, float wide, float open, float n) {
    float y = top - p.y, r = sqrtf(p.x*p.x/(S*S) + (p.z+.03f)*(p.z+.03f)*1.3f);
    float R = .12f + .15f*sqrtf(cl(y/.13f)) + max(y - .13f, 0.f)*wide, a = fabsf(atan2f(p.x, p.z + .03f));
    float d = fabsf(r - R + folds(p, n, 2.3f)*.022f*cl(y*2)) - .012f;
    float gap = (open + .12f*sinf(p.y*7) - a) * max(r, .1f);
    return max(max(d * .7f, max(-y, gap)), .3f - p.y);
  };
  auto hood = [&](float peak) {
    float d = ell(o, {0,.1f,-.02f}, {.125f,.165f,.145f});
    d = smin(d, ell(o, {0,.2f,-.09f}, {.05f,.07f,.1f}), .1f*peak + .01f);
    d = d + folds(o - V{0,.1f,0}, 5, .4f)*.006f;
    d = smax(d, -ell(o, {0,.075f,.13f}, {.078f,.118f,.14f}), .02f);
    return smin(d * .85f, ell(p, {0,1.5f,-.01f}, {.2f*S,.1f,.15f}) + folds(p, 7, 1)*.008f, .05f);
  };
  auto pauld = [&](V c, float r) { // layered plates
    float d = 1e9f; float sgn = c.x < 0 ? -1 : 1;
    for (int i = 0; i < 3; i++) { V l = p - c - V{sgn*.035f*i, -.052f*i, 0}; l = rz(l, sgn*.5f); d = min(d, max(fabsf(len({l.x, l.y*1.15f, l.z*.95f}) - r + i*.008f) - .009f, -l.y - .0f)); }
    return d * .8f;
  };
  auto staff = [&](V at, float lean, float len0, float r) { V l = rz(p - at, lean); return cap(l, {0,-.9f,0}, {0,len0,0}, r, r); };
  auto hair = [&](float L, float wide) {
    float d = ell(o, {0,.135f,-.025f}, {.094f*wide,.105f,.104f});
    d = smin(d, cap(o, {0,.1f,-.07f}, {0,.1f-L,-.1f}, .085f*wide, .055f), .05f);
    d = smin(d, min(cap(o, {-.072f,.13f,.02f}, {-.088f,.1f-L*.8f,.03f}, .028f, .016f), cap(o, {.072f,.13f,.02f}, {.088f,.1f-L*.8f,.03f}, .028f, .016f)), .03f);
    d += sinf(atan2f(o.x, o.z)*26 + sinf(o.y*30)*.8f) * .003f;
    return smax(d, -ell(o, {0,.06f,.11f}, {.062f,.095f,.07f}), .012f) * .85f;
  };

  switch (k) {
    case WARRIOR: {
      h.add(min(min(up, lo), hands), SKIN); h.add(bands(.03f, 17), IRON); h.add(neck, SKIN); h.add(hd, SKIN);
      // barbute helm with a narrow face slit
      float he = ell(o, {0,.11f,0}, {.1f,.14f,.122f}); he = smin(he, box(o, {0,.02f,.01f}, {.085f,.07f,.1f}, .05f), .05f);
      he = smax(he, -min(box(o, {0,.1f,.13f}, {.06f,.013f,.09f}, .006f), box(o, {0,.02f,.13f}, {.013f,.09f,.09f}, .006f)), .006f);
      he = max(he, -(o.y + .06f)); h.add(he, STEEL);
      h.add(max(fabsf(o.x) - .007f, ell(o, {0,.12f,-.01f}, {.1f,.165f,.145f})), GOLD);
      for (int i = 0; i < 9; i++) { float a = -.5f + i*.33f; V b0 = {0,.12f + cosf(a)*.16f,-.01f - sinf(a)*.14f}; h.add(cap(o, b0, b0 + V{0,cosf(a)*.07f,-sinf(a)*.07f - .02f}, .02f, .012f), RED); }
      h.add(ell(p, {0,1.5f,-.04f}, {.27f,.1f,.19f}) - fbm(p*26)*.045f + .012f, FUR);
      h.add(pauld({-.3f,1.45f,0}, .145f), STEEL); h.add(pauld({.3f,1.45f,0}, .145f), STEEL);
      h.add(min(cap(p, mixv(el,hl,.25f), mixv(el,hl,.85f), .072f, .055f), cap(p, mixv(er,hr,.25f), mixv(er,hr,.85f), .072f, .055f)), STEEL);
      h.add(torus(p, {0,1.05f,0}, .2f, .03f), LEATHER); h.add(skirt(.16f, 8, .012f), RED);
      h.add(cloak(1.5f, .2f, 1.7f, 9), CLOTH);
      V a = {-.14f,.86f,.33f}, b = {.43f,1.93f,.06f}; h.add(cap(p, a, b, .02f, .02f), WOOD); V l = rz(p - b, -.0f); l = rz(p - b, .49f); h.add(box(l, {0,0,0}, {.2f,.095f,.095f}, .02f), STEEL); h.add(min(box(l, {-.17f,0,0}, {.035f,.112f,.112f}, .015f), box(l, {.17f,0,0}, {.035f,.112f,.112f}, .015f)), GOLD); h.add(cyl(l, {0,-.13f,0}, .032f, .05f), GOLD);
      break; }
    case HUNTRESS: {
      h.add(min(min(up, lo), hands), SKIN); h.add(bands(.016f, 21), LEATHER); h.add(max(fabsf(dot(p, norm({-.8f,1,0})) - 1.05f) - .015f, t - .03f), BONE); h.add(neck, SKIN); h.add(min(hd, ear), SKIN);
      h.add(hair(.02f, 1), HAIR);
      for (int i = 0; i < 4; i++) { float a = -.9f + i*.6f; V b0 = {sinf(a)*.07f,.16f,-.07f*cosf(a)-.02f}, b1 = {sinf(a)*.15f,-.1f,-.1f}, b2 = {sinf(a)*.17f,-.32f,-.06f+.04f*cosf(i*2.f)}; h.add(min(cap(o,b0,b1,.024f,.02f), cap(o,b1,b2,.02f,.011f)) + sinf(o.y*130)*.002f, HAIR); }
      h.add(max(torus(rx(o - V{0,.145f,-.01f}, -.12f), {0,0,0}, .096f, .009f), -1.f), GOLD);
      h.add(ell(p, {.16f,1.49f,-.02f}, {.13f,.06f,.12f}) - fbm(p*28)*.04f + .01f, FUR);
      for (int i = 0; i < 5; i++) { float a = .25f + i*.28f; h.add(cap(p, {.2f,1.5f,-.03f}, {.2f + sinf(a)*.21f, 1.5f + cosf(a)*.2f - .03f, -.07f}, .014f, .004f), i & 1 ? RED : BONE); }
      h.add(skirt(.2f, 6, .02f), CLOTH); h.add(torus(p, {0,1.05f,0}, .165f, .018f), GOLD);
      V l = rz(p - hl, -.07f); h.add(cap(l, {0,-1,0}, {0,.62f,0}, .012f, .011f), WOOD);
      V s = l - V{0,.72f,0}; h.add(max(fabsf(s.x)*.9f + fabsf(s.y)*.28f - .034f, fabsf(s.z) + fabsf(s.x)*.25f - .012f)*.8f, STEEL); h.add(cyl(l, {0,.6f,0}, .02f, .025f), GOLD);
      h.add(cap(l, {.0f,.57f,0}, {.06f,.4f,.02f}, .012f, .004f), RED); h.add(cap(l, {.0f,.57f,0}, {-.05f,.43f,.0f}, .01f, .004f), BONE);
      V b = ry(p - V{.36f,1.1f,.08f}, -.9f); float bd = max(fabsf(b.z) - .014f, len({b.x,b.y,0}) - .17f); h.add(bd, LEATHER); h.add(max(fabsf(b.z)-.02f, fabsf(len({b.x,b.y,0}) - .16f) - .013f), STEEL); h.add(ell(b, {0,0,.02f}, {.045f,.045f,.035f}), STEEL);
      break; }
    case RANGER: {
      h.add(min(up, lo) - .004f, CLOTH); h.add(hands, LEATHER); h.add(bands(.016f, 15), LEATHER); h.add(min(hd, neck), SKIN); h.add(hair(.12f, .92f), HAIR);
      h.add(hood(1.2f), CLOTH); h.add(cloak(1.5f, .2f, 1.25f, 8), CLOTH); h.add(skirt(.18f, 7, .015f), LEATHER); h.add(torus(p, {0,1.06f,0}, .165f, .018f), LEATHER);
      h.add(max(fabsf(dot(p, norm({.75f,1,0})) - 1.02f) - .016f, t - .022f), LEATHER);
      { V c0 = {.06f,1.2f,-.26f}, c1 = {.24f,1.62f,-.22f}; h.add(cap(p, c0, c1, .05f, .055f), LEATHER);
        for (int i = 0; i < 5; i++) { V a = c1 + V{-.035f + .02f*i, 0, .03f*((i%3)-1.f)}, b = a + V{.045f+.012f*i,.15f+.02f*(i%2),0}; h.add(cap(p, a, b, .005f, .005f), WOOD); h.add(cap(p, mixv(a,b,.55f), b, .013f, .015f), i%2 ? RED : BONE); } }
      { V l = rz(p - hl, .1f); float y = l.y; // recurve bow
        float cx = -.16f*(y*y)/.36f + .1f*sstep(.5f,.75f,fabsf(y))*1.2f; float th = mixf(.02f, .009f, cl(fabsf(y)/.75f));
        h.add(max(len({l.x - cx*-1.f, 0, l.z}) - th, fabsf(y) - .76f)*.7f, WOOD); h.add(cap(l, {0,-.06f,0}, {0,.06f,0}, .024f, .024f), LEATHER);
        float ex = .16f*(.76f*.76f)/.36f - .12f; h.add(cap(l, {ex,-.75f,0}, {ex,.75f,0}, .0032f, .0032f), BONE); }
      break; }
    case SORCERESS: {
      h.add(t - .006f, CLOTH); h.add(min(hd, neck), SKIN); h.add(hands, SKIN); h.add(up - .004f, CLOTH); h.add(hair(.26f, 1.02f), HAIR);
      { // wide sleeves
        auto sl2 = [&](V e, V hh) { V d = norm(hh - e), c = mixv(e, hh, .8f); float q0 = cap(p, mixv(e,hh,.1f), hh, .05f, .085f); q0 = max(q0, dot(p - c, d)); return max(q0, -(cap(p, mixv(e,hh,.3f), hh + d*.1f, .03f, .085f))); }; float a = sl2(el, hl), b = sl2(er, hr); h.add(min(a, b) + folds(p, 9, 0)*.004f, CLOTH); }
      h.add(skirt(.24f, 9, .02f), CLOTH); h.add(max(skirt(.25f, 9, .02f) - .004f, fabsf(p.x) - .05f), GOLD); h.add(torus(p, {0,1.08f,0}, .15f, .02f), GOLD);
      { float c = cyl(p, {0,1.5f,0}, .16f, .02f); c = max(fabsf(sqrtf(p.x*p.x*.7f+p.z*p.z*1.2f) - .125f - (p.y-1.48f)*.55f) - .008f, max(fabsf(p.y - 1.5f) - .06f, p.z - .07f)); h.add(c*.7f, GOLD); }
      h.add(ell(p, {0,1.475f,.0f}, {.185f,.03f,.14f}), GOLD); h.add(max(t - .016f, fabsf(p.x + .02f*sinf(p.y*30)*0) - .032f), GOLD); h.add(max(t - .012f, fabsf(fabsf(p.x) - .085f) - .008f), GOLD); h.add(cloak(1.49f, .24f, 1.5f, 9), DARK); h.add(ell(p, {0,1.4f,.14f}, {.03f,.04f,.03f}), GLOW);
      { // crown of thin rays
        h.add(torus(rx(o - V{0,.155f,-.005f}, -.15f), {0,0,0}, .094f, .011f), GOLD);
        for (int i = -4; i <= 4; i++) { float a = i*.3f; V b0 = {sinf(a)*.085f,.17f,-.02f - .05f*(1-cosf(a))}, b1 = {sinf(a)*.2f,.17f + cosf(a)*(i%2 ? .13f : .19f),-.06f}; h.add(cap(o, b0, b1, .009f, .003f), GOLD); } }
      { V l = rz(p - hl, -.05f); h.add(cap(l, {0,-1,0}, {0,.5f,0}, .013f, .013f), WOOD); V c = l - V{0,.6f,0};
        float ring = sqrtf(powf(sqrtf(c.x*c.x + c.y*c.y) - .105f, 2) + c.z*c.z) - .011f; h.add(max(ring, c.y > 0 ? .035f - fabsf(c.x) : -1.f), GOLD);
        h.add((fabsf(c.x)*1.5f + fabsf(c.y)*.62f + fabsf(c.z)*1.5f - .045f)*.55f, GLOW); }
      break; }
    case WITCH: {
      h.add(min(up, lo) - .0f, DARK); h.add(hands, SKIN); for (int i = 0; i < 4; i++) { float a = -.5f + i*.33f; V f = hl + V{sinf(a)*.03f,.03f,.01f}; h.add(cap(p, f, f + V{sinf(a)*.06f,.075f - fabsf(a)*.02f,.012f}, .0095f, .006f), SKIN); }
      h.add(t - .004f, CLOTH); h.add(min(hd, neck), SKIN); h.add(hair(.42f, 1.12f), HAIR);
      h.add(skirt(.26f, 8, .026f), CLOTH); h.add(cloak(1.49f, .24f, 1.6f, 8), DARK);
      h.add(torus(p, {0,1.07f,0}, .145f, .014f), BONE);
      { for (int i = -1; i < 2; i += 2) { float a = cap(o, {i*.05f,.2f,.02f}, {i*.1f,.3f,-.02f}, .018f, .013f); a = smin(a, cap(o, {i*.1f,.3f,-.02f}, {i*.075f,.4f,-.03f}, .012f, .003f), .02f); h.add(a, BONE); } h.add(torus(rx(o - V{0,.165f,0}, -.15f), {0,0,0}, .092f, .01f), BONE); }
      h.add(ell(p, {-.18f,1.47f,-.02f}, {.1f,.05f,.1f}) - fbm(p*30)*.03f, FUR); h.add(ell(p, {.18f,1.47f,-.02f}, {.1f,.05f,.1f}) - fbm(p*30)*.03f, FUR);
      { // a skull over the open hand
        V c = p - hl - V{.0f,.22f,.02f}; c = ry(c, -.35f); float s = ell(c, {0,.02f,0}, {.06f,.062f,.07f}); s = smin(s, box(c, {0,-.04f,.025f}, {.03f,.028f,.032f}, .012f), .03f);
        s = smax(s, -min(ell(c, {-.025f,.003f,.062f}, {.018f,.018f,.026f}), ell(c, {.025f,.003f,.062f}, {.018f,.018f,.026f})), .006f); s = smax(s, -ell(c, {0,-.022f,.066f}, {.008f,.013f,.02f}), .004f); h.add(s, BONE);
        h.add(min(ell(c, {-.025f,.003f,.042f}, {.01f,.01f,.01f}), ell(c, {.025f,.003f,.042f}, {.01f,.01f,.01f})), GLOW); }
      break; }
    case MONK: {
      h.add(min(min(up, lo), hands), SKIN); h.add(t, SKIN); h.add(min(min(hd, ear), neck), SKIN);
      // robe over one shoulder
      { float r = t - .018f; r = max(r, dot(p - V{-.06f,1.5f,0}, norm({-1.f,.62f,0}))); h.add(r + folds(p, 6, 0)*.005f, CLOTH); }
      h.add(cap(p, {.2f,1.49f,-.01f}, {.28f,1.3f,.0f}, .085f, .08f) + folds(p, 11, 0)*.006f, CLOTH);
      h.add(skirt(.2f, 8, .022f), CLOTH); h.add(torus(p, {0,1.08f,0}, .165f, .026f), RED);
      for (int i = 0; i < 15; i++) { float a = -2.1f + i*.3f; V b = {sinf(a)*.125f, 1.43f - .1f*(cosf(a)+.5f)*.8f, .085f + .085f*cosf(a)}; h.add(len(p - b) - .023f, RED); }
      h.add(min(cap(p, mixv(el,hl,.3f), mixv(el,hl,.92f), .05f, .038f), cap(p, mixv(er,hr,.3f), mixv(er,hr,.92f), .05f, .038f)) + sinf((p.x+p.y)*170)*.002f, BONE);
      { V a = {-.52f,.98f,-.2f}, b = {.5f,1.98f,-.2f}, d = norm(b - a); h.add(cap(p, a, b, .017f, .017f), WOOD); h.add(cap(p, b - d*.2f, b, .024f, .024f), GOLD); h.add(cap(p, a, a + d*.2f, .024f, .024f), GOLD); }
      break; }
    case MERCENARY: {
      h.add(min(up, lo) - .012f, LEATHER); h.add(hands, DARK); h.add(t - .02f, LEATHER); h.add(min(hd, neck), SKIN);
      h.add(max(hd - .007f, o.y - .055f), DARK); // scarf over the jaw
      { V a = rx(o - V{0,.155f,-.005f}, -.1f); a = rz(a, .05f); float r = sqrtf(a.x*a.x + a.z*a.z); float b = fabsf(a.y - .018f*cosf(atan2f(a.x,a.z)*2)*-1.f*cl(r*5)*r*5 - .01f) - .007f; h.add(max(b, r - .215f)*.7f, LEATHER);
        float c = cyl(a, {0,.055f,0}, .083f, .055f) - .012f; h.add(c, LEATHER); h.add(cyl(a, {0,.022f,0}, .098f, .011f), DARK); }
      { float R = .115f + (p.y - 1.45f)*.35f; float r = sqrtf(p.x*p.x + (p.z+.01f)*(p.z+.01f)); float a = fabsf(atan2f(p.x,p.z)); h.add(max(max(fabsf(r - R) - .01f, fabsf(p.y-1.54f) - .085f), (.55f - a)*r)*.75f, LEATHER); }
      h.add(cloak(1.48f, .17f, .5f, 6), LEATHER); h.add(legs, DARK); h.add(torus(p, {0,1.05f,0}, .185f, .022f), DARK); h.add(box(p, {0,1.05f,.175f}, {.035f,.03f,.02f}, .006f), STEEL);
      h.add(pauld({.26f,1.45f,0}, .11f), STEEL);
      h.add(max(fabsf(dot(p, norm({-.7f,1,0})) - 1.1f) - .02f, t - .034f), DARK);
      { // heavy crossbow held across the chest
        V l = rz(p - V{-.02f,1.14f,.34f}, -.42f); h.add(box(l, {0,0,0}, {.34f,.03f,.022f}, .01f), WOOD); h.add(box(l, {.2f,-.035f,0}, {.1f,.045f,.018f}, .015f), WOOD); h.add(box(l, {-.12f,.034f,0}, {.2f,.008f,.012f}, .003f), STEEL);
        float y = l.y; float cx = -.28f + .5f*y*y; h.add(max(sqrtf((l.x-cx)*(l.x-cx) + l.z*l.z) - mixf(.022f,.011f,cl(fabsf(y)/.36f)), fabsf(y) - .36f)*.7f, STEEL);
        h.add(min(cap(l, {-.215f,.35f,0}, {.02f,.03f,0}, .0035f, .0035f), cap(l, {-.215f,-.35f,0}, {.02f,.03f,0}, .0035f, .0035f)), BONE); }
      break; }
    case DRUID: {
      h.add(min(min(up, lo), hands), SKIN); h.add(bands(.024f, 12), LEATHER); h.add(min(hd, neck), SKIN);
      { float b = ell(o, {0,-.04f,.06f}, {.065f,.12f,.05f}); b = smin(b, cap(o, {0,-.08f,.07f}, {0,-.25f,.075f}, .05f, .015f), .06f); b += sinf(o.x*170 + sinf(o.y*40))*.004f; b = max(b, o.y - .042f); h.add(b*.85f, HAIR); }
      h.add(hair(.2f, 1.1f), HAIR);
      { // stag skull worn as a hood
        float s = ell(o, {0,.2f,.02f}, {.07f,.055f,.1f}); s = smin(s, cap(o, {0,.185f,.08f}, {0,.135f,.2f}, .042f, .022f), .05f); s = smax(s, -min(ell(o, {-.05f,.195f,.085f}, {.022f,.018f,.025f}), ell(o, {.05f,.195f,.085f}, {.022f,.018f,.025f})), .008f); h.add(s, BONE);
        for (int i = -1; i < 2; i += 2) { V a = {i*.045f,.235f,-.02f}, b = {i*.17f,.33f,-.07f}, c = {i*.25f,.47f,-.05f}, d = {i*.19f,.62f,0};
          float r = min(min(cap(o,a,b,.017f,.015f), cap(o,b,c,.015f,.012f)), cap(o,c,d,.012f,.004f));
          r = min(r, min(cap(o, mixv(a,b,.6f), V{i*.11f,.42f,.05f}, .012f, .004f), min(cap(o, b, V{i*.28f,.34f,-.02f}, .011f, .004f), min(cap(o, mixv(b,c,.6f), V{i*.15f,.52f,.0f}, .011f, .004f), cap(o, c, V{i*.34f,.56f,-.04f}, .01f, .004f))))); h.add(r, BONE); } }
      h.add(ell(p, {0,1.49f,-.04f}, {.3f,.12f,.2f}) - fbm(p*24)*.06f + .02f, FUR); h.add(cloak(1.5f, .22f, 1.4f, 8) - fbm(p*22)*.02f, FUR);
      h.add(skirt(.16f, 7, .016f), LEATHER); h.add(torus(p, {0,1.05f,0}, .19f, .024f), LEATHER);
      { V l = rz(p - hl, -.04f); float w0 = .012f*sinf(l.y*9), w1 = .012f*cosf(l.y*7); V m = l - V{w0,0,w1}; h.add(cap(m, {0,-1,0}, {0,.4f,0}, .017f, .022f)*.8f, WOOD);
        for (int i = 0; i < 3; i++) { float a = i*2.1f; V a0 = {0,.4f,0}, a1 = {sinf(a)*.09f,.52f,cosf(a)*.09f}, a2 = {sinf(a+.5f)*.07f,.68f,cosf(a+.5f)*.07f}; h.add(min(cap(m,a0,a1,.016f,.013f), cap(m,a1,a2,.013f,.004f)), WOOD); } h.add(ell(m, {0,.53f,0}, {.04f,.055f,.04f}), GLOW); }
      break; }
    case DUELIST: {
      h.add(min(up, lo) - .006f, CLOTH); h.add(hands, LEATHER); h.add(bands(.02f, 13), IRON); h.add(min(min(hd, ear), neck), SKIN); h.add(hair(.17f, 1.f), HAIR);
      { float b = max(hd - .004f, max(o.y - .035f, .03f - o.z)); h.add(b, HAIR); }
      { float R = .1f + (p.y - 1.46f)*.45f; float r = sqrtf(p.x*p.x + (p.z+.01f)*(p.z+.01f)); float a = fabsf(atan2f(p.x,p.z)); h.add(max(max(fabsf(r - R) - .008f, fabsf(p.y-1.53f) - .065f), (.75f - a)*r)*.75f, RED); }
      h.add(pauld({-.25f,1.455f,0}, .12f), STEEL);
      h.add(cap(p, mixv(el,hl,.2f), mixv(el,hl,.8f), .06f, .046f), STEEL);
      { float c = cloak(1.5f, .24f, 1.35f, 8); h.add(max(c, -p.x - .08f), RED); }
      h.add(max(fabsf(dot(p, norm({.8f,1,0})) - 1.07f) - .017f, t - .03f), DARK);
      h.add(torus(p, {0,1.05f,0}, .175f, .022f), DARK); h.add(box(p, {0,1.05f,.165f}, {.03f,.03f,.02f}, .006f), GOLD); h.add(skirt(.15f, 7, .012f), CLOTH);
      { V l = p - V{0,.18f,.335f}; h.add(cap(l, {0,1.0f,0}, {0,1.19f,0}, .015f, .015f), LEATHER); h.add(len(l - V{0,1.215f,0}) - .028f, GOLD); h.add(cap(l, {-.14f,.995f,0}, {.14f,.995f,0}, .013f, .013f), GOLD); h.add(min(len(l - V{-.145f,.995f,0}), len(l - V{.145f,.995f,0})) - .02f, GOLD);
        h.add(max(max(fabsf(l.x) - .036f, fabsf(l.z) + fabsf(l.x)*.22f - .011f), fabsf(l.y - .5f) - .49f)*.9f, STEEL); }
      break; }
    case SHADOW: {
      h.add(min(up, lo) - .004f, DARK); h.add(hands, LEATHER); h.add(t - .012f, LEATHER); h.add(min(hd, neck), SKIN); h.add(max(hd - .008f, o.y - .062f), DARK);
      h.add(hood(.5f), DARK); h.add(cap(p, {-.13f,1.53f,.07f}, {.13f,1.53f,.07f}, .055f, .055f) + folds(p, 9, 2)*.008f, RED); h.add(min(cap(p, {.12f,1.5f,-.12f}, {.36f,1.36f,-.32f}, .04f, .035f), cap(p, {.36f,1.36f,-.32f}, {.62f,1.44f,-.4f}, .035f, .008f)) + sinf(p.x*40+p.y*30)*.004f, RED);
      h.add(min(cap(p, mixv(el,hl,.25f), mixv(el,hl,.85f), .055f, .042f), cap(p, mixv(er,hr,.25f), mixv(er,hr,.85f), .055f, .042f)), LEATHER);
      h.add(max(fabsf(dot(p, norm({.8f,1,0})) - 1.07f) - .016f, t - .028f), DARK); h.add(max(fabsf(dot(p, norm({-.8f,1,0})) - 1.07f) - .016f, t - .028f), DARK);
      for (int i = 0; i < 3; i++) h.add(cap(p, {-.07f + i*.055f,1.3f - i*.045f,.15f}, {-.07f + i*.055f,1.38f - i*.045f,.15f}, .009f, .009f), STEEL);
      h.add(pauld({-.235f,1.455f,0}, .095f), LEATHER); h.add(legs, DARK); h.add(torus(p, {0,1.05f,0}, .165f, .02f), LEATHER); h.add(skirt(.1f, 6, .01f), DARK);
      { auto dag = [&](V at, float a, float b) { V l = rx(rz(p - at, a), b); h.add(cap(l, {0,-.055f,0}, {0,.05f,0}, .012f, .012f), DARK); h.add(cap(l, {-.045f,.06f,0}, {.045f,.06f,0}, .009f, .009f), GOLD); V s = l - V{.02f*powf(cl(l.y/.4f),2),.23f,0}; h.add(max(max(fabsf(s.x) - .022f*(1 - cl(l.y/.42f)*.8f), fabsf(s.z) + fabsf(s.x)*.3f - .008f), fabsf(s.y) - .17f)*.8f, STEEL); };
        dag(hl, -.95f, 0); dag(hr, .75f, 0); }
      break; }
  }
  return h;
}

// ---- hall --------------------------------------------------------------
static const float BAY = 6.4f;
static const V FIRE[] = {{-3.2f,3.5f,7.4f},{3.2f,3.5f,7.4f},{-9.6f,3.5f,1.f},{9.6f,3.5f,1.f}};
static Hit hall(V p) {
  Hit h{1e9f, STONE};
  h.add(p.y, STONE);
  auto wrap = [](float v, float s) { return v - s * roundf(v / s); };
  float cx = wrap(p.x - BAY/2, BAY), cz = wrap(p.z, BAY);          // piers
  V q = {cx, p.y, cz};
  float r = sqrtf(cx*cx + cz*cz) - .42f;
  V s = {fabsf(cx), 0, fabsf(cz)};
  r = min(r, sqrtf((s.x-.42f)*(s.x-.42f) + s.z*s.z) - .16f); r = min(r, sqrtf(s.x*s.x + (s.z-.42f)*(s.z-.42f)) - .16f);
  r = min(r, sqrtf((s.x-.33f)*(s.x-.33f) + (s.z-.33f)*(s.z-.33f)) - .1f);
  h.add(r, STONE);
  h.add(min(box(q, {0,.35f,0}, {.85f,.35f,.85f}, .06f), box(q, {0,5.2f,0}, {.72f,.14f,.72f}, .06f)), STONE);
  h.add(box(q, {0,4.95f,0}, {.62f,.08f,.62f}, .04f), STONE);
  // pointed arches both ways
  auto arch = [&](float along, float across) {
    float hw = BAY/2 - .5f, sp = 5.2f, a = fabsf(along), y = p.y - sp;
    float open = y < 0 ? a - hw : sqrtf((a+hw)*(a+hw)*1.f + y*y) - 2*hw;
    float w = max(fabsf(across) - .34f, -open); float m = max(fabsf(across) - .5f, fabsf(open + .0f) - .13f);
    return max(min(w, m), sp - p.y);
  };
  h.add(arch(wrap(p.x, BAY), cz), STONE); h.add(arch(wrap(p.z - BAY/2, BAY), cx), STONE);
  h.d = max(h.d, -(p.z + 12.2f)); // nothing but sky past the end wall
  { // end wall: a rose window in the nave, tall lights in the aisles
    float z = fabsf(p.z + 12) - .45f, x = p.x, y = p.y - 7.1f, R = sqrtf(x*x + y*y), a = atan2f(x, y);
    float seg = 6.28318f/12, b = a - seg*roundf(a/seg), lx = R*sinf(b), ly = R*cosf(b);
    float open = R - 2.75f;                                                       // the whole opening
    float bars = min(min(fabsf(R - .72f) - .07f, max(fabsf(lx) - .055f, .72f - R)), fabsf(sqrtf(lx*lx + (ly-2.12f)*(ly-2.12f)) - .46f) - .05f);
    float rose = max(open, -bars);
    auto lancet = [&](float px, float w, float lo, float hi) { float q = fabsf(p.x - px), t = p.y - hi; float o = t < 0 ? q - w : sqrtf((q+w)*(q+w) + t*t) - 2*w; o = max(o, lo - p.y); return max(o, -min(q - .05f, fabsf(fmodf(p.y + 10, 1.1f) - .55f) - .035f)); };
    float gl = rose; for (int i = -1; i < 2; i++) gl = min(gl, lancet(i*1.5f, .5f, .9f, 2.9f));
    for (int i = 1; i < 4; i++) for (int s0 = -1; s0 < 2; s0 += 2) gl = min(gl, min(lancet(s0*(i*BAY - 1.1f), .75f, 1.4f, 6.2f), lancet(s0*(i*BAY + 1.1f), .75f, 1.4f, 6.2f)));
    h.add(max(z, -gl)*.8f, STONE);
  }
  for (auto& b : FIRE) { h.add(ell(p, b - V{0,.2f,0}, {.2f,.12f,.2f}), STEEL); h.add(cap(p, b - V{0,.25f,0}, b - V{0,.8f,.45f}, .035f, .03f), STEEL); }
  return h;
}

// ---- rendering ---------------------------------------------------------
template<class F> static V normal(F f, V p, float e) { V k0{1,-1,-1}, k1{-1,-1,1}, k2{-1,1,-1}, k3{1,1,1}; return norm(k0*f(p+k0*e).d + k1*f(p+k1*e).d + k2*f(p+k2*e).d + k3*f(p+k3*e).d); }
template<class F> static float shadow(F f, V p, V l, float mx, float k, int n) { float r = 1, t = .02f; for (int i = 0; i < n && t < mx; i++) { float d = f(p + l*t).d; if (d < .001f) return 0; r = min(r, k*d/t); t += max(d, .015f); } return r; }
static V rgb(unsigned c) { auto g = [](int v) { return powf(v/255.f, 2.2f); }; return {g(c>>16), g((c>>8)&255), g(c&255)}; }

struct Img { int w, h; std::vector<V> c; std::vector<float> a; Img(int w, int h) : w(w), h(h), c(w*h), a(w*h) {} };
static const int BAYER[8][8] = {{0,32,8,40,2,34,10,42},{48,16,56,24,50,18,58,26},{12,44,4,36,14,46,6,38},{60,28,52,20,62,30,54,22},{3,35,11,43,1,33,9,41},{51,19,59,27,49,17,57,25},{15,47,7,39,13,45,5,37},{63,31,55,23,61,29,53,21}};
typedef std::vector<std::vector<unsigned>> Ramps;
// Pick the nearest point on any ramp, then dither between its two neighbours.
static void save(const Img& im, const string& path, const Ramps& ramps, float crisp, bool soft = false) {
  struct Seg { V a, d; float l; unsigned ca, cb; }; std::vector<Seg> S;
  auto un = [](unsigned c) { return V{((c>>16)&255)/255.f, ((c>>8)&255)/255.f, (c&255)/255.f}; };
  for (auto& r : ramps) for (size_t i = 0; i + 1 < r.size(); i++) { V a = un(r[i]), d = un(r[i+1]) - a; S.push_back({a, d, dot(d, d), r[i], r[i+1]}); }
  FILE* f = fopen(path.c_str(), "wb"); fprintf(f, "P7\nWIDTH %d\nHEIGHT %d\nDEPTH 4\nMAXVAL 255\nTUPLTYPE RGB_ALPHA\nENDHDR\n", im.w, im.h);
  for (int y = 0; y < im.h; y++) for (int x = 0; x < im.w; x++) {
    V c = im.c[y*im.w+x]; auto g = [](float v) { return powf(cl(v), 1/2.2f); }; c = {g(c.x), g(c.y), g(c.z)};
    float th = (BAYER[(y&3)*2][(x&3)*2] + BAYER[y&3][x&3]*0 + .5f)/64.f; th = (floorf(BAYER[y&3][x&3]/4.f) + .5f)/16.f; float th8 = (BAYER[y&7][x&7] + .5f)/64.f;
    float best = 1e9f, bt = 0; const Seg* bs = &S[0];
    for (auto& s : S) { float t = cl(dot(c - s.a, s.d)/s.l); V e = s.a + s.d*t - c; float q = dot(e, e); if (q < best) { best = q; bt = t; bs = &s; } }
    bt = cl((bt - .5f)*crisp + .5f);
    unsigned o = bt > th ? bs->cb : bs->ca; bool on = im.a[y*im.w+x] > (soft ? th8 : .5f);
    unsigned char px[4] = {(unsigned char)(o>>16), (unsigned char)(o>>8), (unsigned char)o, 255}; if (!on) memset(px, 0, 4); fwrite(px, 1, 4, f);
  }
  fclose(f);
}
static const Ramps FIGURE = {{0x07070a,0x10131a,0x1d2430,0x334154,0x55697c,0x8ba0ab,0xc3d0cd,0xf2f0e2}, {0x07070a,0x1c100c,0x3d1e10,0x6f3818,0xa96429,0xd9a24f,0xf6dc9c}, {0x07070a,0x2c090c,0x5f1214,0x9a211e,0xd2523a}, {0x07070a,0x1b1714,0x3a322a,0x675a4b,0x9c8a71,0xd0bf9d,0xf2f0e2}};
static const Ramps HALL = {{0x08080b,0x0d1016,0x151b25,0x212c3a,0x354556,0x58707f,0x93aab0,0xd8e0d6}, {0x08080b,0x17100e,0x2c1a12,0x52301a,0x8c5526,0xd39a4a,0xf6dc9c}};

static void exiles(const string& out) {
  const int W = 300, H = 264, SS = 3; const float px = 1/205.f;
  for (int k = 0; k < COUNT; k++) {
    Img im(W, H); auto f = [k](V p) { return exile(p, k); };
    #pragma omp parallel for schedule(dynamic, 4)
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
      V sum{0,0,0}; float cov = 0;
      for (int s = 0; s < SS*SS; s++) {
        float u = (x + (s%SS+.5f)/SS - W/2.f)*px, v = 2.3f - (y + (s/SS+.5f)/SS)*px;
        // long lens, slightly below eye level
        V ro = {0, 1.25f, 7}, rd = norm(V{u, v, 0} - ro); float t = 5.6f; Hit h{}; bool hit = false;
        for (int i = 0; i < 110 && t < 8.6f; i++) { h = f(ro + rd*t); if (h.d < .0007f) { hit = true; break; } t += h.d*.85f; }
        if (!hit) continue; cov++;
        V p = ro + rd*t, n = normal(f, p, .0016f);
        if (h.m == CLOTH || h.m == LEATHER || h.m == RED || h.m == DARK || h.m == STEEL) { float a = h.m == STEEL ? .14f : .34f, e = .012f; V q = {p.x*13, p.y*7, p.z*13}; float b = fbm(q); n = norm(n + V{b - fbm(q + V{e*13,0,0}), b - fbm(q + V{0,e*13,0}), b - fbm(q + V{0,0,e*13})}*(a*5)); }
        V alb; float spec = .05f, gl = 12; float wear = fbm(p*14);
        switch (h.m) { case SKIN: alb = {.42f,.27f,.19f}; break; case CLOTH: alb = k==SORCERESS ? V{.2f,.27f,.4f} : k==RANGER ? V{.15f,.2f,.14f} : k==WITCH ? V{.2f,.12f,.22f} : k==MONK ? V{.36f,.17f,.06f} : V{.15f,.16f,.19f}; break; case DARK: alb = {.06f,.06f,.075f}; break; case LEATHER: alb = {.14f,.085f,.055f}; spec = .22f; break;
          case STEEL: alb = {.3f,.33f,.37f}; spec = .95f; gl = 26; break; case IRON: alb = {.13f,.15f,.18f}; spec = .7f; gl = 18; break; case GOLD: alb = {.5f,.32f,.12f}; spec = .9f; gl = 22; break; case HAIR: alb = k==DRUID ? V{.42f,.4f,.37f} : k==RANGER ? V{.3f,.11f,.05f} : V{.08f,.06f,.055f}; spec = .25f; break; case FUR: alb = {.24f,.2f,.16f}; break; case WOOD: alb = {.24f,.14f,.07f}; spec = .12f; break; case BONE: alb = {.62f,.56f,.45f}; spec = .1f; break; case RED: alb = {.42f,.045f,.045f}; break; default: alb = {.4f,.4f,.4f}; }
        alb = alb*(h.m == SKIN ? 1.f : .6f + .7f*wear);
        if (h.m == GLOW) { sum = sum + (k==SORCERESS ? V{.55f,.95f,1.1f} : V{1.1f,.5f,.14f}); continue; }
        float ao = 1; { float s2 = 0, w = 1; for (int i = 1; i < 5; i++) { float e = .022f*i; s2 += (e - f(p+n*e).d)*w; w *= .75f; } ao = cl(1 - s2*7, .12f); }
        V vdir = rd*-1.f, c{0,0,0};
        auto lit = [&](V l, V col, float sh, float sp) { float nl = max(dot(n,l),0.f); V hv = norm(l+vdir); c = c + (alb*nl + V{1,1,1}*(spec*sp*powf(max(dot(n,hv),0.f), gl)*(nl>0)))*col*sh; };
        V L1 = norm({-.8f,.55f,-.42f}), L2 = norm({.92f,.12f,-.05f}), L3 = norm({-.35f,.55f,.75f}), L4 = norm({.6f,.7f,-.75f});
        lit(L1, V{1.5f,1.95f,2.4f}*1.5f, shadow(f, p+n*.006f, L1, .9f, 14, 26), 1);
        lit(L4, V{1.2f,1.6f,2.f}*.9f, shadow(f, p+n*.006f, L4, .9f, 14, 22), 1);
        lit(L2, V{1.9f,.74f,.24f}*.62f, shadow(f, p+n*.006f, L2, .7f, 12, 22), .8f);
        lit(L3, V{.8f,.95f,1.15f}*.13f, .3f+.7f*shadow(f, p+n*.006f, L3, .5f, 9, 18), .5f);
        float rim = powf(1 - max(dot(n,vdir),0.f), 3); c = c + V{.5f,.68f,.85f}*(rim*.3f*cl(n.y*.6f+.5f)); c = c*ao + alb*V{.05f,.06f,.08f}*ao;
        sum = sum + c;
      }
      int i = y*W+x; im.a[i] = cov/(SS*SS); if (cov > 0) { V c = sum*(1/cov); float low = sstep(H, H*.62f, y)*.75f + .25f; c = c*low; im.c[i] = {1-expf(-c.x*1.5f), 1-expf(-c.y*1.5f), 1-expf(-c.z*1.5f)}; }
    }
    save(im, out + "/" + NAMES[k] + ".pam", FIGURE, 2.2f); fprintf(stderr, "%s\n", NAMES[k]);
  }
}

static void scene(const string& out) {
  const int W = 1480, H = 262, SS = 2; Img im(W, H); const float F = 560;
  V sun = {0, 15.5f, -46};
  #pragma omp parallel for schedule(dynamic, 2)
  for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
    V sum{0,0,0};
    for (int s = 0; s < SS*SS; s++) {
      float u = x + (s%SS+.5f)/SS - W/2.f, v = 218 - (y + (s/SS+.5f)/SS);
      V ro = {0, 2.1f, 14.5f}, rd = norm({u, v, -F}); float t = .5f, far = 95; Hit h{}; bool hit = false;
      for (int i = 0; i < 160 && t < far; i++) { h = hall(ro + rd*t); if (h.d < .0012f*t) { hit = true; break; } t += h.d*.8f; }
      t = min(t, far); V c{0,0,0}; V p = ro + rd*t;
      if (hit) {
        V n = normal(hall, p, .012f); float st = .55f + .8f*fbm(p*2.6f);
        float course = fabsf(fmodf(fabsf(p.y), .62f) - .31f); st *= course > .297f ? .6f : 1;
        V alb = V{.3f,.31f,.33f}*st; V l = sun - p; float D = len(l); l = l*(1/D);
        float sh = shadow(hall, p+n*.04f, l, D, 10, 50); c = alb*V{.75f,1.f,1.2f}*(max(dot(n,l),0.f)*sh*2.6f);
        c = c + alb*V{.02f,.026f,.036f};
        for (auto& b : FIRE) { V m = b + V{0,.15f,0} - p; float d = len(m); c = c + alb*V{1.f,.36f,.09f}*((max(dot(n, m*(1/d)),0.f)*.9f+.1f)*1.5f/(d*d+.25f)); }
      }
      // fog, lit through the arches
      V fog{0,0,0}; float jit = hash(x*2+s%2, y*2+s/2, 7), step = 1.1f, tr = 1;
      for (float q = jit*step; q < t; q += step) { V a = ro + rd*q; V l = sun - a; float D = len(l); float sh = shadow(hall, a, l*(1/D), D, 7, 26); float den = .010f*(.5f + noise(a*.35f)*1.1f)*(1 + 1.1f*expf(-a.y*.45f)); float ph = .22f + 1.6f*powf(max(dot(rd, l*(1/D)),0.f), 9); tr *= expf(-den*step*.8f); fog = fog + V{.62f,.86f,1.06f}*(sh*ph*den*step*tr*2.7f); }
      c = c*tr + fog; if (!hit) c = c + V{.8f,1.f,1.05f}*1.7f*tr;
      for (auto& b : FIRE) { V m = b - ro; float z = dot(m, rd); if (z > t + .3f) continue; V e = m - rd*z; float d2 = dot(e, e); c = c + V{1.f,.34f,.08f}*(.009f/(d2+.06f)); }
      sum = sum + c;
    }
    V c = sum*(1.f/(SS*SS)); int i = y*W+x; float edge = fabsf(x - W/2.f)/(W/2.f); c = c*(1 - .6f*sstep(.5f, 1, edge));
    im.c[i] = {1-expf(-c.x*1.25f), 1-expf(-c.y*1.25f), 1-expf(-c.z*1.25f)}; im.a[i] = 1 - sstep(H*.72f, H, y);
  }
  save(im, out + "/hall.pam", HALL, 2.f, true);
fprintf(stderr, "hall\n");
}
// Torch flames: eight frames in a strip, drawn over the hall by the page.
static void flames(const string& out) {
  const int W = 26, H = 46, N = 8; Img im(W*N, H);
  for (int k = 0; k < N; k++) for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
    float ph = k*6.28318f/N, v = (H - 2 - y)/(H - 6.f), u = (x + .5f - W/2.f)/(W/2.f);
    u += (sinf(v*5 - ph)*.2f + sinf(v*9 - ph*2 + 1)*.09f)*v; float w = .62f*powf(cl(1 - v*(.94f + .06f*sinf(ph*2))), .75f)*sstep(-.08f, .2f, v);
    float q = fabsf(u)/max(w, .001f); if (q >= 1 || v < -.02f) continue;
    float e = (1 - q)*1.5f + (1 - v)*.5f - .25f; V c = e > .95f ? rgb(0xf6dc9c) : e > .5f ? rgb(0xd39a4a) : rgb(0x8c5526); im.c[y*W*N + k*W + x] = c; im.a[y*W*N + k*W + x] = 1;
  }
  save(im, out + "/flame.pam", HALL, 1);
}
int main(int n, char** a) { string o = a[1]; if (n < 3 || !strcmp(a[2], "exiles")) exiles(o); if (n < 3 || !strcmp(a[2], "hall")) scene(o); flames(o); }
