/* touch.c -- what Infinity Blade II shows in its world for a finger to tap, for the buttons.
 *
 *  - The blue circles (SwordMobileTouchActor): where to go, whom to fight, and the weak spot that shows on an enemy
 *    for a moment (after a parry, SwordBoss.SetStabActor): tapped in time, it is a stab. The game keeps those that
 *    show in its HUD's PostRenderedActors, each with the place it was last drawn (DrawPos, DrawSize), and tests a
 *    finger against exactly that (SwordHudMain.TouchMobileTouchActor). On the way the player looks at one with the
 *    right stick and presses, a tap on the middle; the weak spot in a fight has no looking, so it is found here.
 *  - Gold, potions and treasure (SwordTouchRewardActor): meshes with no circle. The game takes a tap on one only
 *    while it is drawn (LastRenderTime within 0.15 s, OnMobileTouch), so the same test finds those that show; their
 *    place on the screen is worked out from the game's camera.
 *
 * Layouts read from the 1.3.5 executable: UObject's Outer at 0x28 (its fields in Object's own order: Name 0x2c,
 * Class 0x34); ULevel's Actors, data and count, at 0x3c (its constructor, 0x3a686c). The rest by name (ue3.h). */
#include <math.h>
#include <string.h>

#include "iosloader.h"
#include "touch.h"
#include "ue3.h"

#define OUTER 0x28
#define LEVEL_ACTORS 0x3c

static uintptr_t obj_at(uintptr_t ob, const char *prop) {
  int at = ue_ok(ob) ? ue_prop(ob, prop) : -1;
  uintptr_t p = at >= 0 ? ue_rd(ob + at) : 0;
  return ue_ok(p) ? p : 0;
}
static uintptr_t player; /* the player's controller (SwordPC), which the touch input belongs to */

/* -- the circles */
#define MAX_CIRCLES 16
static struct {
  float x, y, w, h;
  int chest;
} c[MAX_CIRCLES];
static int n;

static void read_circles(uintptr_t hud) {
  n = 0;
  int at = hud ? ue_prop(hud, "PostRenderedActors") : -1;
  if (at < 0)
    return;
  uintptr_t d = ue_rd(hud + at);
  int k = (int)ue_rd(hud + at + 4);
  if (!ue_ok(d) || k <= 0 || k > 64)
    return;
  for (int i = 0; i < k && n < MAX_CIRCLES; i++) {
    uintptr_t ob = ue_rd(d + 4 * i);
    if (!ue_ok(ob) || !ue_is(ob, "SwordMobileTouchActor"))
      continue;
    int pos = ue_prop(ob, "DrawPos"), size = ue_prop(ob, "DrawSize");
    if (pos < 0 || size < 0)
      continue;
    float w = ue_rdf(ob + size), h = ue_rdf(ob + size + 4), x = ue_rdf(ob + pos) + w / 2, y = ue_rdf(ob + pos + 4) + h / 2;
    if (!(w > 4 && w < 500 && h > 4 && h < 500 && x > 2 && x < 958 && y > 2 && y < 542))
      continue; /* not drawn yet, or off the screen */
    c[n].x = x, c[n].y = y, c[n].w = w, c[n].h = h, c[n].chest = ue_is(ob, "SwordTreasureChestTouchActor"), n++;
  }
}

void ib_touch_poll(uintptr_t pi) {
  uintptr_t pc = ue_ok(pi) ? ue_rd(pi + OUTER) : 0;
  player = ue_ok(pc) && ue_is(pc, "PlayerController") ? pc : 0;
  read_circles(player ? obj_at(player, "myHUD") : 0);
  static int said, was_n;
  if (n != was_n && said < 60) {
    said++;
    ios_log("[touch] %d circles to tap", n);
    for (int i = 0; i < n; i++)
      ios_log("[touch]   %.0f,%.0f %.0fx%.0f%s", (double)c[i].x, (double)c[i].y, (double)c[i].w, (double)c[i].h,
              c[i].chest ? ", a chest" : "");
  }
  was_n = n;
}

/* how far from the middle of the screen, squared */
static float off_middle(float x, float y) { return (x - 480) * (x - 480) + (y - 272) * (y - 272); }

int ib_touch_circle(float *x, float *y) {
  *x = 480, *y = 272;
  return ib_touch_circle_near(x, y);
}
int ib_touch_circle_near(float *x, float *y) {
  float best = 1e9f;
  int k = -1;
  for (int i = 0; i < n; i++) {
    float d2 = (c[i].x - *x) * (c[i].x - *x) + (c[i].y - *y) * (c[i].y - *y);
    if (d2 < best)
      best = d2, k = i;
  }
  if (k < 0)
    return 0;
  *x = c[k].x, *y = c[k].y;
  return 1;
}

/* the enemy's info is the last one: its button shows the player's own after it while this is set (SwordPC.ToggleBossPopup, which
 * sets it again with the enemy's). SwordPlayer's flags are numbered in the order its script lists them */
void ib_touch_info_last(void) {
  uintptr_t p = player ? obj_at(player, "PlayerPawn") : 0;
  int at = p ? ue_prop(p, "bShowPlayerInfo") : -1;
  if (at >= 0)
    ue_wr(p + at, ue_rd(p + at) & ~(1u << 26));
}

/* -- gold, potions and treasure */
typedef struct {
  float at[3], f[3], r[3], u[3], t; /* its place, its three ways, and the tangent of half its width */
} camera;
static int read_camera(camera *v) {
  uintptr_t cam = obj_at(player, "PlayerCamera");
  int k = cam ? ue_prop(cam, "CameraCache") : -1;
  if (k < 0)
    return 0;
  uintptr_t p = cam + k + 4; /* after its time stamp: Location, Rotation (whole numbers, 65536 a turn), FOV */
  for (int i = 0; i < 3; i++)
    v->at[i] = ue_rdf(p + 4 * i);
  float a[3], fov = ue_rdf(p + 24);
  for (int i = 0; i < 3; i++)
    a[i] = (float)(int)(ue_rd(p + 12 + 4 * i) & 0xffff) * (float)M_PI / 32768;
  if (!(fov > 5 && fov < 170))
    return 0;
  float sp = sinf(a[0]), cp = cosf(a[0]), sy = sinf(a[1]), cy = cosf(a[1]), sr = sinf(a[2]), cr = cosf(a[2]);
  v->f[0] = cp * cy, v->f[1] = cp * sy, v->f[2] = sp;
  v->r[0] = sr * sp * cy - cr * sy, v->r[1] = sr * sp * sy + cr * cy, v->r[2] = -sr * cp;
  v->u[0] = -(cr * sp * cy + sr * sy), v->u[1] = cy * sr - cr * sp * sy, v->u[2] = cr * cp;
  v->t = tanf(fov * (float)M_PI / 360);
  return 1;
}
static float near_d; /* the nearest to the middle so far */
static int found, drawn;
static void look_in(uintptr_t level, const camera *v, float now, float *x, float *y) {
  uintptr_t d = ue_ok(level) ? ue_rd(level + LEVEL_ACTORS) : 0;
  int k = ue_ok(d) ? (int)ue_rd(level + LEVEL_ACTORS + 4) : 0;
  if (k <= 0 || k > 20000)
    return;
  for (int i = 0; i < k; i++) {
    uintptr_t a = ue_rd(d + 4 * i);
    if (!ue_ok(a) || !ue_is(a, "SwordTouchRewardActor"))
      continue;
    int loc = ue_prop(a, "Location"), last = ue_prop(a, "LastRenderTime");
    if (loc < 0 || last < 0 || !(now - ue_rdf(a + last) < 0.15f))
      continue;
    drawn++;
    float to[3], z = 0, px = 0, py = 0;
    for (int j = 0; j < 3; j++)
      to[j] = ue_rdf(a + loc + 4 * j) - v->at[j], z += to[j] * v->f[j], px += to[j] * v->r[j], py += to[j] * v->u[j];
    if (z < 1)
      continue;
    px = 480 + 480 * px / (z * v->t), py = 272 - 480 * py / (z * v->t);
    float d2 = off_middle(px, py);
    if (px > 8 && px < 952 && py > 8 && py < 536 && (!found || d2 < near_d))
      *x = px, *y = py, near_d = d2, found = 1;
  }
}
int ib_touch_treasure(float *x, float *y) {
  camera v;
  uintptr_t w = player ? obj_at(player, "WorldInfo") : 0;
  int t = w ? ue_prop(w, "TimeSeconds") : -1, s = w ? ue_prop(w, "StreamingLevels") : -1;
  if (t < 0 || !read_camera(&v))
    return 0;
  float now = ue_rdf(w + t);
  found = drawn = 0;
  look_in(ue_rd(w + OUTER), &v, now, x, y);
  uintptr_t d = s >= 0 ? ue_rd(w + s) : 0;
  int k = ue_ok(d) ? (int)ue_rd(w + s + 4) : 0;
  for (int i = 0; i < k && k <= 64; i++)
    look_in(obj_at(ue_rd(d + 4 * i), "LoadedLevel"), &v, now, x, y);
  static int said;
  if (said++ < 40)
    ios_log("[touch] things to pick up: %d drawn now%s", drawn, found ? "" : ", none on the screen");
  if (found && said < 40)
    ios_log("[touch]   the nearest at %.0f,%.0f", (double)*x, (double)*y);
  return found;
}

/* In a fight the game takes a circle as tapped the moment a finger goes down on it (its swipe zones have
 * SwordHudMain.OnProcessInput_ProcessWorldTouch), and the look stick's finger goes down in the middle of the screen: it goes
 * down beside anything that can be tapped */
int ib_touch_look(float *x, float *y) {
  static const short at[][2] = {{480, 272}, {330, 272}, {630, 272}, {480, 162}, {480, 382}, {330, 162}, {630, 162}, {330, 382}, {630, 382}};
  float tx = 0, ty = 0;
  int treasure = ib_touch_treasure(&tx, &ty);
  for (unsigned k = 0; k < sizeof(at) / sizeof(at[0]); k++) {
    float px = at[k][0], py = at[k][1];
    int free = !treasure || fabsf(px - tx) > 70 || fabsf(py - ty) > 70;
    for (int i = 0; free && i < n; i++) /* 30 pixels to spare: the view can still be turning */
      free = fabsf(px - c[i].x) > c[i].w / 2 + 30 || fabsf(py - c[i].y) > c[i].h / 2 + 30;
    if (!free)
      continue;
    static int said;
    if (k && said < 12) {
      said++;
      ios_log("[touch] looking around from %.0f,%.0f: something to tap is in the middle", (double)px, (double)py);
    }
    *x = px, *y = py;
    return 1;
  }
  return 0;
}
