/* menus.c -- Infinity Blade II's menus with the buttons, as Sony's games have them: the D-pad (or the left stick) moves
 * a highlight, confirm presses what it is on, back presses the menu's own back button. Read live from the game's own menu
 * objects, by the names its scripts give them (SwordGame.xxx, 1.3.5), and pressed with a finger, so the game does exactly
 * what it does for a tap.
 *
 *  - The highlight is on the harmless or usual choice when a menu opens, and where it was in a menu seen again. A finger
 *    puts it out; the next button or stick brings it back. Its words turn the game's light blue, or its white picture does; what has
 *    neither gets a light blue frame. Never larger, never moved.
 *  - The options and the character slots: up and down go from row to row, and the list slides to keep the one in use in
 *    view. Confirm presses its button or tick, left and right move its slider or go through its buttons.
 *    The character slots go one by one, the slot in use the one the game itself lights up in the middle.
 *  - The inventory and the store: up and down choose the item (the list slides there), L and R the kind of item, and
 *    confirm equips, uses or buys it (its name is lit). Right goes over to the item's own buttons, and from there every way
 *    leads to what is that way on the screen: the tabs over and under the list too, which also come past its two ends.
 *    Left, or back into the list from a tab, is the item again. The tabs can be gone to from any item: left is the top ones,
 *    right the bottom ones when the item has no button.
 *  - The gems: the D-pad goes over the places for gems and the buttons. Confirm picks a gem up, the D-pad carries it,
 *    confirm lets it go and back puts it where it was. L and R choose the kind of item.
 *  - The arena's shop: up and down choose the item worn, L and R its upgrade. The prize wheel: confirm spins it. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <psp2/ctrl.h>
#include <psp2/kernel/processmgr.h>

#include "iosloader.h"
#include "menus.h"
#include "start_layout.h"
#include "ue3.h"

/* UMobileMenuScene: MenuObjects at 0x48, Left at 0x64 (the scene's object test, 0x73e490, reads them); UMobileMenuObject:
 * flags at 0x3c, Left, Top, Width and Height at 0x40. The rest by name */
#define S_OBJECTS 0x48
#define S_RECT 0x64
#define O_FLAGS 0x3c
#define O_RECT 0x40
#define ACTIVE 0x1000
#define HIDDEN 0x2000

static uintptr_t obj_at(uintptr_t ob, const char *prop) {
  int at = ue_prop(ob, prop);
  uintptr_t p = at >= 0 ? ue_rd(ob + at) : 0;
  return ue_ok(p) ? p : 0;
}
static void place(uintptr_t ob, uintptr_t scene, float r[4]) {
  r[0] = ue_rdf(scene + S_RECT), r[1] = ue_rdf(scene + S_RECT + 4);
  r[2] = ue_rdf(ob + O_RECT + 8), r[3] = ue_rdf(ob + O_RECT + 12);
  for (int i = 0; i < 8 && ue_ok(ob); i++, ob = obj_at(ob, "RelativeTo"))
    r[0] += ue_rdf(ob + O_RECT), r[1] += ue_rdf(ob + O_RECT + 4);
}
static int middle(const float r[4], float *x, float *y) {
  *x = r[0] + r[2] / 2, *y = r[1] + r[3] / 2;
  return *x > 0 && *x < 960 && *y > 0 && *y < 544;
}
static int array(uintptr_t ob, int at, uintptr_t *data, int max) {
  int n = at >= 0 ? (int)ue_rd(ob + at + 4) : 0;
  *data = at >= 0 ? ue_rd(ob + at) : 0;
  return ue_ok(*data) && n > 0 && n <= max ? n : 0;
}
static int objects(uintptr_t scene, uintptr_t *data) { return array(scene, S_OBJECTS, data, 96); }
static void tag_of(uintptr_t ob, char out[32]) {
  int at = ue_prop(ob, "Tag");
  out[0] = 0;
  if (at >= 0)
    ue_str(ob + at, out, 32);
}
static int shows(uintptr_t ob) { return (ue_rd(ob + O_FLAGS) & (ACTIVE | HIDDEN)) == ACTIVE; }

/* -- fingers of the port's own: taps and the prize wheel's spin, one after another, and the one that carries a gem */
static struct {
  float x, y, dy; /* dy: how far it goes at each poll */
  int down;       /* for how many */
} queue[4];
static int queued, queue_at;
static void push(float x, float y, float dy, int down) {
  if (queued < 4 && x >= 0 && x < 960 && y >= 0 && y < 544)
    queue[queued].x = x, queue[queued].y = y, queue[queued].dy = dy, queue[queued].down = down, queued++;
}
static void tap(float x, float y) { push(x, y, 0, 3); }
void ib_menus_tap_at(float x, float y) { tap(x, y); }
static struct {
  uintptr_t scene; /* the gems' screen it is on, 0 for none */
  int from, end;   /* the place it came from; 1: it is let go where it is, 2: it goes back */
  int still;       /* polls since it last moved */
  float x, y;
} carry;
int ib_menus_tap(float *x, float *y) {
  if (carry.scene) {
    *x = carry.x, *y = carry.y;
    return 1;
  }
  if (!queued)
    return 0;
  int down = queue_at < queue[0].down;
  *x = queue[0].x, *y = queue[0].y + queue[0].dy * (float)queue_at;
  if (++queue_at >= queue[0].down + 3) {
    queue_at = 0;
    memmove(queue, queue + 1, sizeof(queue[0]) * 3);
    queued--;
  }
  return down;
}

/* -- the menu on top now */
#define MAX_BTNS 96
typedef struct {
  uintptr_t ob, scene;
  uintptr_t row; /* the list's row it is in */
  int k;         /* ... and which that is */
  int slot;      /* a gem's place, from 1 */
  int off;       /* EQUIP, BUY or UPGRADE with nothing to do now: it keeps the highlight, but isn't pressed */
  float r[4];
  char tag[32];
} btn;
static struct {
  uintptr_t scene, list, resume;
  float list_r[4];
  int rows;             /* the list's rows have buttons of their own (the options, the character slots) */
  int slots;            /* the character slots */
  uintptr_t kinds;      /* the items' kinds: a list of lists, side by side */
  uintptr_t gems, wheel;
  int grid;             /* the first places are the gems the player isn't wearing */
  int shop;             /* the arena's shop */
  float arrow[4][2];    /* the middles of its lists' arrows, 0 for none */
  int back;             /* its own back button, at: */
  float back_at[2];
  int n;
  btn b[MAX_BTNS];
  char cls[40];
} m;
static uintptr_t focus;     /* the highlighted button */
static float focus_r[4];    /* ... and where it was */
static int chosen;          /* it is where the player put it, not where the port started it */
static int in_items(void) { return m.list && !m.rows && !m.gems && !m.shop; } /* the inventory, the store, the credits */
static int by_touch;        /* a finger was the last thing used */
static int confirm_ok = 1;  /* 0: confirm was held when the menu changed: it waits to be let go */
static uintptr_t stack[16]; /* every open menu */
static int n_stack;
static struct {
  uintptr_t scene, focus;
} seen[8]; /* where the highlight was in the menus under this one */

static int in(const char *const *t, const char *s) {
  for (int i = 0; t[i]; i++)
    if (!strcmp(t[i], s))
      return i + 1;
  return 0;
}
/* they have a button of their own, lead nowhere, or belong to a list */
static const char *const skip[] = {"GlobalBackBttn", "Pause_ResumeClick", "TouchProtect", "StartGameBttn", "ForceTouchGem",
                                   "HealBttn", NULL};
/* where the highlight starts: the first of these that shows */
static const char *const first[] = {"No", "Later", "Ok", "OK", "OkBttn", "NextBttn", "ContinueBttn", "Option2",
                                    "Pause_CharacterBttn", "GameMode_SP", "ActionBttn", "StoreBttn", "AcceptStatsUpgrade",
                                    "HealthLevelBttn", "EquipButton", "NextBloodline", "MpReadyBttn", NULL};
/* the first two are closed before the screen they are on */
static const char *const cancels[] = {"CloseCompareBttn", "CancelStatsUpgrade", "No", "Later", "GameMode_Back",
                                      "GameCenter_Back", NULL};

static const char *const arrows[] = {"EquipUp", "EquipDown", "UpgradeUp", "UpgradeDown", NULL};
static const char *const keep[] = {"ActionBttn", "StoreBttn", "EquipButton", NULL};
/* one of a class's own flags: they are numbered in the order its script lists them */
static int flag(uintptr_t ob, const char *prop, int bit) {
  int at = ue_prop(ob, prop);
  return at >= 0 && (ue_rd(ob + at) >> bit & 1);
}
static btn *add(uintptr_t ob, uintptr_t scene, const char *tag, const float r[4]) {
  if (m.n >= MAX_BTNS)
    return NULL;
  btn *b = &m.b[m.n++];
  b->ob = ob, b->scene = scene;
  memcpy(b->r, r, sizeof(b->r));
  strcpy(b->tag, tag);
  return b;
}

/* -- lists: MobileMenuList's Items, SelectedItem (Index, Offset, bEndOfList) and Movement (bIsMoving, OrigSelectedItem,
 * FullMovement, TotalTime, CurrentTime), as GameFramework.xxx lists them */
typedef struct {
  uintptr_t items;
  int n, at;      /* the row at the list's own place for the one in use */
  float off;      /* how far it is from there */
  int across;     /* a list from side to side */
  uintptr_t se, mv;
} list_now;
static int read_list(uintptr_t l, list_now *q) {
  int se = ue_prop(l, "SelectedItem"), mo = ue_prop(l, "Movement");
  if (se < 0 || mo < 0)
    return 0;
  q->n = array(l, ue_prop(l, "Items"), &q->items, 512);
  q->se = l + se, q->mv = l + mo;
  q->at = (int)ue_rd(q->se), q->off = ue_rdf(q->se + 4);
  q->across = !flag(l, "bIsVerticalList", 0);
  return q->n && q->at >= 0 && q->at < q->n;
}
static uintptr_t row_at(const list_now *q, int k) {
  uintptr_t r = k >= 0 && k < q->n ? ue_rd(q->items + 4 * k) : 0;
  return ue_ok(r) ? r : 0;
}
/* the rows of another kind stay in the list, unseen (MobileMenuElement's bIsVisible) */
static int row_shows(const list_now *q, int k) {
  uintptr_t r = row_at(q, k);
  return r && flag(r, "bIsVisible", 0);
}
static float row_size(const list_now *q, int k) {
  uintptr_t r = row_shows(q, k) ? row_at(q, k) : 0;
  int at = r ? ue_prop(r, q->across ? "Width" : "Height") : -1;
  float s = at >= 0 ? ue_rdf(r + at) : 0;
  return s > 0 && s < 1000 ? s : 0;
}
static float row_top(const list_now *q, int k) { /* from the first one's */
  float y = 0;
  for (int i = 0; i < k; i++)
    y += row_size(q, i);
  return y;
}
/* its rows' own buttons, each laid out from its row's corner; the row in use is SelectedOffset (pixels, once the list is
 * made) down the list, and Offset more */
static void read_rows(uintptr_t scene) {
  list_now q;
  int so = ue_prop(m.list, "SelectedOffset");
  if (so < 0 || !read_list(m.list, &q))
    return;
  float y = m.list_r[1] + ue_rdf(m.list + so) + q.off - row_top(&q, q.at);
  for (int k = 0; k < q.n; y += row_size(&q, k++)) {
    uintptr_t r = row_shows(&q, k) ? row_at(&q, k) : 0, od;
    int n = r ? array(r, ue_prop(r, "MenuObjects"), &od, 16) : 0;
    for (int i = 0; i < n; i++) {
      uintptr_t ob = ue_rd(od + 4 * i);
      char tag[32];
      if (!ue_ok(ob) || !ue_is(ob, "SwordButton") || !shows(ob))
        continue;
      tag_of(ob, tag);
      if (!strcmp(tag, "Thumb") || !strcmp(tag, "RightBttn"))
        continue; /* a slider is its track, and two arrows are the left one: left and right work them (press) */
      float p[4] = {m.list_r[0] + ue_rdf(ob + O_RECT), y + ue_rdf(ob + O_RECT + 4), ue_rdf(ob + O_RECT + 8),
                    ue_rdf(ob + O_RECT + 12)};
      btn *b = add(ob, scene, tag, p);
      if (b)
        b->row = r, b->k = k;
    }
  }
}
/* the places for gems (SwordGemManagementScene.InitGemSockets): the ones not worn, then the item's own, then the forge's */
static void read_gems(uintptr_t inv, uintptr_t scene) {
  uintptr_t d;
  int fe = ue_prop(scene, "FirstEquipSlotIdx"), n = array(inv, ue_prop(inv, "Slots"), &d, 64);
  float at[4];
  if (fe < 0 || !n)
    return;
  m.gems = inv, m.grid = (int)ue_rd(scene + fe);
  place(inv, scene, at);
  for (int i = 0; i < n; i++) {
    uintptr_t s = ue_rd(d + 4 * i);
    int po = ue_ok(s) ? ue_prop(s, "VpPos") : -1;
    if (po < 0 || !flag(s, "bIsVisible", 1)) /* the next flag, bIsActive: it is there now */
      continue;
    float r[4] = {at[0] + ue_rdf(s + po), at[1] + ue_rdf(s + po + 4), ue_rdf(s + po + 8), ue_rdf(s + po + 12)}, x, y;
    btn *b = middle(r, &x, &y) ? add(s, scene, "Gem", r) : NULL;
    if (b)
      b->slot = i + 1; /* the game frames the chosen one of the first */
  }
}
/* what is lit now */
static struct {
  uintptr_t ob, scene, words[2]; /* words: where the colour of its words, or of a picture alone, is; 0 for none */
  int loose;                      /* not one of the menu's own objects: a row's button, a gem's place */
  uint32_t was[2], to[2];
  int name; /* the item's name: always white of itself, whatever is read while the game draws its parts */
  float frame[4], alpha; /* with neither: what is framed, and how much its menu shows */
} lit;
static void read_scene(uintptr_t scene) {
  uintptr_t od;
  int on = objects(scene, &od), cancel = 0;
  float other[2] = {0, 0};
  for (int i = 0; i < on; i++) {
    uintptr_t ob = ue_rd(od + 4 * i);
    if (!ue_ok(ob))
      continue;
    char tag[32];
    float r[4], x, y;
    tag_of(ob, tag);
    if (!m.shop && !m.list && ue_is(ob, "MobileMenuList") && !(ue_rd(ob + O_FLAGS) & HIDDEN)) {
      if (ue_is(ob, "SwordGrabBagItemWheel")) {
        m.wheel = ob;
        continue;
      }
      m.list = ob, m.rows = ue_is(ob, "SwordOptionBaseList"), m.slots = ue_is(ob, "SwordSaveGameList");
      place(ob, scene, m.list_r);
      if (m.rows)
        read_rows(scene);
      uintptr_t inner = ue_is(ob, "SwordItemListMenu") ? obj_at(ob, "ActiveItemList") : 0;
      if (inner && ue_is(inner, "MobileMenuList"))
        m.list = inner, m.kinds = ob;
      continue;
    }
    if (!m.gems && ue_is(ob, "MobileMenuInventory") && ue_is(scene, "SwordGemManagementScene")) {
      read_gems(ob, scene);
      continue;
    }
    int off = !(ue_rd(ob + O_FLAGS) & (ACTIVE | HIDDEN)) && in(keep, tag);
    if (!shows(ob) && !off)
      continue;
    place(ob, scene, r);
    if (!strcmp(tag, "GlobalBackBttn")) {
      if (!m.back && middle(r, &x, &y))
        m.back = 1, m.back_at[0] = x, m.back_at[1] = y;
    } else if (!strcmp(tag, "Pause_ResumeClick"))
      m.resume = ob;
    int k = in(cancels, tag);
    if (k && (!cancel || k < cancel) && middle(r, &x, &y))
      cancel = k, other[0] = x, other[1] = y;
    if (in(skip, tag))
      continue;
    if (ue_is(ob, "SwordBattleResultsBttnXpBar")) { /* it opens the item, once its bar is full */
      int at = ue_prop(ob, "Stage");
      if (at < 0 || ue_rd8(ob + at) != 6)
        continue;
    } else if (!ue_is(ob, "SwordButton") && !ue_is(ob, "SwordItemStatBttnBase") && strcmp(tag, "CookerTimerProxy"))
      continue;
    if (ue_is(ob, "SwordTab") && flag(ob, "bIsSelected", 0) && !(!strcmp(m.cls, "SwordGemManagementScene") && !strcmp(tag, "InventorySceneTab")))
      continue; /* the one that is open: nothing to press (over the gems it leads back to the items) */
    if (!(r[2] >= 16 && r[2] < 900 && r[3] >= 16) || !middle(r, &x, &y))
      continue; /* off the screen, or not a button's size */
    int a = m.shop ? in(arrows, tag) : 0;
    if (a) { /* they come and go: never highlighted, the buttons press them (shop_step) */
      m.arrow[a - 1][0] = x, m.arrow[a - 1][1] = y;
      continue;
    }
    if (ue_is(ob, "SwordInventoryBttnItemAttrib"))
      continue; /* what an item gives: only read (its places for gems are the gems' screen's) */
    btn *b = add(ob, scene, tag, r);
    if (b)
      b->off = off;
  }
  if (cancel && (!m.back || cancel <= 2))
    m.back = 1, m.back_at[0] = other[0], m.back_at[1] = other[1];
}
static void read_menu(uintptr_t top) {
  memset(&m, 0, sizeof(m));
  if (!ue_ok(top))
    return;
  m.scene = top;
  ue_class(top, m.cls, sizeof(m.cls));
  m.shop = ue_is(top, "SwordMpEquipScene");
  read_scene(top);
  /* an item's screen and the gems' are the right half of the list's: a finger goes through to it (OnSceneTouch) */
  uintptr_t under = ue_is(top, "SwordItemListChildScene") ? obj_at(top, "ParentMenu") : 0;
  if (under)
    read_scene(under);
}
/* laid over the way or the enemy, which confirm is for there: nothing is lit until the D-pad is used */
static int laid_over(void) {
  return !strcmp(m.cls, "SwordPlayerInfoPopupScene") || !strcmp(m.cls, "SwordBossInfoPopupScene");
}
static btn *button(uintptr_t ob) {
  for (int i = 0; ob && i < m.n; i++)
    if (m.b[i].ob == ob)
      return &m.b[i];
  return NULL;
}

/* to another row, by the game's own scrolling: its Movement, what a drag leaves behind, is given just the way there, and
 * UpdateScroll slides and stops on it, with the list's own sound. From where it is, when it still slides */
#define SLIDE 0.2f /* seconds */
static struct {
  uintptr_t list;
  int to;
} going[2]; /* the kinds of item, and the list in use */
static int resting(uintptr_t l, const list_now *q) { /* the row it is on, or on its way to */
  int g = l == m.kinds ? 0 : 1;
  return (ue_rd(q->mv) & 1) && going[g].list == l && row_shows(q, going[g].to) ? going[g].to : q->at;
}
static int held_by_finger(uintptr_t l) {
  int dr = ue_prop(l, "Drag");
  return dr < 0 || (ue_rd(l + dr) & 1);
}
static void slide_to(uintptr_t l, const list_now *q, int to) {
  float way = row_top(q, to) - row_top(q, q->at) + q->off;
  going[l == m.kinds ? 0 : 1].list = l, going[l == m.kinds ? 0 : 1].to = to;
  ue_wr(q->mv, ue_rd(q->mv) & ~1u);
  __sync_synchronize();
  ue_wr(q->mv + 4, (uint32_t)q->at);
  ue_wrf(q->mv + 8, q->off);
  ue_wr(q->mv + 12, 0);
  ue_wrf(q->mv + 16, way);
  ue_wrf(q->mv + 20, SLIDE);
  ue_wrf(q->mv + 24, 0);
  __sync_synchronize();
  ue_wr(q->mv, ue_rd(q->mv) | 1);
  static int said;
  if (said++ < 80)
    ios_log("[menus] the %s slides: from %d to %d of %d, %.0f pixels", l == m.kinds ? "kinds' list" : "list", q->at + 1,
            to + 1, q->n, (double)way);
}
/* the row before (-1) or after (1); past the last kind of item comes the first */
static void scroll_row(uintptr_t l, int d) {
  list_now q;
  if (held_by_finger(l) || !read_list(l, &q))
    return;
  int to = resting(l, &q) + d;
  while (to >= 0 && to < q.n && !row_shows(&q, to))
    to += d;
  if (to >= 0 && to < q.n)
    slide_to(l, &q, to);
  else if (l == m.kinds) { /* at once, as a tap on its picture under the list does (SetSelectedItem) */
    for (to = d > 0 ? 0 : q.n - 1; to >= 0 && to < q.n && !row_shows(&q, to); to += d)
      ;
    if (to < 0 || to >= q.n)
      return;
    ue_wr(q.mv, ue_rd(q.mv) & ~1u);
    __sync_synchronize();
    ue_wrf(q.se + 4, 0);
    ue_wr(q.se, (uint32_t)to);
  }
}
/* the highlighted row stays in view: the list slides as far as it needs to */
static void keep_in_view(const btn *b) {
  list_now q;
  int so = ue_prop(m.list, "SelectedOffset");
  if (!b || !b->row || so < 0 || held_by_finger(m.list) || !read_list(m.list, &q))
    return;
  float top = m.list_r[1], end = fminf(top + m.list_r[3], 544), h = row_size(&q, b->k);
  int was = resting(m.list, &q), to = was;
  float y = top + ue_rdf(m.list + so) + row_top(&q, b->k) - row_top(&q, to);
  while (y + h > end && y - top > 1 && to + 1 < q.n)
    y -= row_size(&q, to++);
  while (y < top - 1 && to > 0)
    y += row_size(&q, --to);
  while (to + 1 < q.n && !row_shows(&q, to))
    to++;
  if (to != was || (!(ue_rd(q.mv) & 1) && fabsf(q.off) > 0.5f))
    slide_to(m.list, &q, to);
}

/* -- the highlight */
#define LIT 0x6cdeffu /* the game's own colour for what can be pressed: "BUY" with enough gold (ShowBuyBttn), as its lit buttons glow. R G B; an
                       FColor in memory has blue first */
#define LIT_PICTURE 0xadf0ffu /* the same for a picture: its colour goes through the engine's 2.2 curve, which showed LIT much darker */
static int still_there(void) {
  uintptr_t od;
  int open = 0;
  for (int i = 0; i < n_stack; i++)
    open |= stack[i] == lit.scene;
  if (lit.loose)
    return open && (lit.scene != m.scene || button(lit.ob));
  int n = open ? objects(lit.scene, &od) : 0;
  for (int i = 0; i < n; i++)
    if (ue_rd(od + 4 * i) == lit.ob)
      return 1;
  return 0;
}
static void unlight(void) {
  if (lit.ob && still_there()) {
    for (int i = 0; i < 2 && lit.words[i]; i++)
      ue_wr(lit.words[i], lit.was[i]);
  }
  memset(&lit, 0, sizeof(lit));
}
/* a text of several parts ("OROK x1") is drawn in its styles' colours, the first one's for its main part: that one's too.
 * Its place in the style is where the text's own colour is found */
static uintptr_t style_color(uintptr_t color, uint32_t is) { /* is: the colour it has now */
  uintptr_t t = in_items() ? obj_at(m.scene, "TextItemName") : 0, d;
  if (!t || color != t + (uintptr_t)ue_prop(t, "TextColor") || !array(t, ue_prop(t, "Styles"), &d, 16))
    return 0;
  for (int i = 0; i < 4; i++)
    if (ue_rd(d + 4 * i) == is)
      return d + 4 * i;
  return 0;
}
/* a skill to raise: its name and its number, beside it (HealthLevelBttn's are HealthStatInfo's) */
static uintptr_t skill_words(const btn *b, const char *prop) {
  char tag[32], other[32];
  char *end = strstr(strcpy(tag, b->tag), "LevelBttn");
  uintptr_t od;
  if (!end || !ue_is(b->ob, "SwordInventoryBttnLevel"))
    return 0;
  strcpy(end, "StatInfo"); /* one letter shorter */
  int n = objects(b->scene, &od);
  for (int i = 0; i < n; i++) {
    uintptr_t ob = ue_rd(od + 4 * i);
    if (!ue_ok(ob))
      continue;
    tag_of(ob, other);
    uintptr_t w = !strcmp(tag, other) ? obj_at(ob, prop) : 0;
    int at = w ? ue_prop(w, "TextColor") : -1;
    if (at >= 0)
      return w + at;
  }
  return 0;
}
/* buttons that are a white picture and no words: it takes the colour */
static const char *const pictures[] = {"GemSceneTab", "Pause_OptionsBttn", "InvBuyMasteryBttn", NULL};
static uintptr_t forge_word(uintptr_t scene, int i) { /* the colour of one of the forge's words */
  uintptr_t d, t = array(scene, ue_prop(scene, "DrawText"), &d, 16) > i ? ue_rd(d + 4 * i) : 0;
  int k = ue_ok(t) ? ue_prop(t, "TextColor") : -1;
  return k >= 0 ? t + k : 0;
}
static int buys(const btn *b) { /* the item's lower button, when it is BUY and not SELL: ShowBuyBttn's picture */
  int icon = !strcmp(b->tag, "StoreBttn") ? ue_prop(b->ob, "CurrentIcon") : -1;
  return icon >= 0 && ue_rd(b->ob + icon) == 1;
}
static uintptr_t words_of(const btn *b) {
  if (in_items() && !chosen) { /* on the item in the list: its name */
    uintptr_t w = obj_at(b->scene, "TextItemName");
    int at = w ? ue_prop(w, "TextColor") : -1;
    if (at >= 0)
      return w + at;
  }
  if (buys(b)) /* its words are this light blue already: it is framed */
    return 0;
  int c = ue_is(b->ob, "SwordButton") ? ue_prop(b->ob, "Caption") : -1, k = c >= 0 ? ue_prop(b->ob, "CaptionColor") : -1;
  if (k >= 0 && (int)ue_rd(b->ob + c + 4) > 1)
    return b->ob + k;
  int pic = in(pictures, b->tag) && ue_is(b->ob, "SwordButton") ? ue_prop(b->ob, "ImageColor") : -1;
  if (pic >= 0)
    return b->ob + pic;
  uintptr_t t = b->row ? obj_at(b->row, "Caption") : 0, d; /* the setting's name */
  if (!strcmp(b->tag, "CookerTimerProxy"))
    return forge_word(b->scene, 4); /* the forge's bar: the time on it, which fades in and out */
  if (!strcmp(b->tag, "OpenCooker") && array(b->scene, ue_prop(b->scene, "DrawText"), &d, 16) > 1)
    t = ue_rd(d + 4 * 1); /* ... its title: "GEM FORGE" */
  if (!strcmp(b->tag, "SellBttn") && array(b->scene, ue_prop(b->scene, "DrawText"), &d, 16) > 0)
    t = ue_rd(d); /* "SELL: ..." beside a gem's */
  if (!strcmp(b->tag, "StoreBttn"))
    t = obj_at(b->scene, "TextItemValue"); /* ... and an item's */
  if (ue_is(b->ob, "SwordBattleResultsBttnXpBar"))
    t = obj_at(b->ob, "DrawItemName");
  k = ue_ok(t) ? ue_prop(t, "TextColor") : -1;
  return k >= 0 ? t + k : skill_words(b, "DrawText");
}
static void light(const btn *b) {
  uintptr_t ob = b ? b->ob : 0, words = b ? words_of(b) : 0;
  if (lit.ob != ob || (ob && (lit.scene != b->scene || lit.words[0] != words))) {
    unlight();
    if (!ob)
      return;
    lit.ob = ob, lit.scene = b->scene, lit.words[0] = words, lit.loose = b->row || b->slot;
    lit.words[1] = !words ? 0 : ue_is(ob, "SwordInventoryBttnLevel") ? skill_words(b, "SkillStatText")
                   : !strcmp(b->tag, "CookerTimerProxy")              ? forge_word(b->scene, 5) /* START */
                                                                      : style_color(words, 0xffffffffu);
    for (int i = 0; i < 2; i++)
      lit.was[i] = lit.words[i] ? ue_rd(lit.words[i]) : 0;
    lit.to[0] = lit.to[1] = LIT;
    lit.name = words && in_items() && !chosen;
    if (lit.name)
      lit.was[0] = lit.was[1] = 0xffffffffu;
    if (words && ue_is(ob, "SwordButton") && words == ob + (uintptr_t)ue_prop(ob, "ImageColor"))
      lit.to[0] = LIT_PICTURE;
  }
  if (!ob)
    return;
  for (int i = 0; i < 2 && lit.words[i]; i++) {
    uint32_t c = ue_rd(lit.words[i]);
    if (c != ((lit.was[i] & 0xff000000u) | lit.to[i])) {
      if (!lit.name)
        lit.was[i] = c; /* the game gave it a new colour */
      ue_wr(lit.words[i], (c & 0xff000000u) | lit.to[i]);
    }
  }
  lit.alpha = 0;
  if (words || (b->slot && b->slot <= m.grid)) /* the game frames the chosen gem itself */
    return;
  int oo = b->slot ? -1 : ue_prop(ob, "Opacity"), so = ue_prop(b->scene, "Opacity");
  memcpy(lit.frame, b->r, sizeof(lit.frame));
  lit.alpha = (oo >= 0 ? ue_rdf(ob + oo) : 1) * (so >= 0 ? ue_rdf(b->scene + so) : 1);
}

static void set_focus(btn *b) {
  focus = b ? b->ob : 0;
  if (b)
    memcpy(focus_r, b->r, sizeof(focus_r));
}
static int slots_up; /* the last way through the character slots: up comes to a slot's lower line first */
/* the character slots: the game lights up the slot the list rests on, so the highlight is on that one's buttons, on none
 * for the character being played, and never on DELETE or RESET by itself */
static void slot_focus(void) {
  static const char *const starts[] = {"StartBttn", "StartPlusBttn", "CreateNewBttn", "CreateNewPlusBttn", NULL};
  list_now q;
  btn *b = button(focus), *best = NULL;
  int k = read_list(m.list, &q) ? resting(m.list, &q) : -1;
  if (b && chosen && b->k == k)
    return;
  chosen = 0;
  for (int i = 0; i < m.n; i++) {
    btn *c = &m.b[i];
    if (c->row && c->k == k && in(starts, c->tag) && (!best || (slots_up ? c->r[1] > best->r[1] : c->r[1] < best->r[1])))
      best = c;
  }
  set_focus(best);
}
static uintptr_t gem_in(int slot);
static int since_gem; /* polls since a gem was let go: the game puts it in its place a moment later */
/* nothing to press there now: a place with no gem, unless one is being carried, or a button that is off */
/* the item's own button confirm presses while the list is used: EQUIP or USE, or BUY when it isn't owned; not SELL, which
 * is gone over to */
static btn *item_button(void) {
  btn *buy = NULL;
  for (int i = 0; i < m.n; i++) {
    btn *b = &m.b[i];
    if (!b->off && !strcmp(b->tag, "ActionBttn"))
      return b;
    if (!b->off && buys(b))
      buy = b;
  }
  return buy;
}
static int idle(const btn *b) {
  return b->off || (b->slot && !carry.scene && since_gem > 30 && !gem_in(b->slot)) ||
         (in_items() && (!strcmp(b->tag, "ActionBttn") || (buys(b) && b == item_button()))); /* confirm on the item's; a
                                                          potion has both, USE and BUY, so its BUY is stopped on */
}
static void find_focus(void) {
  since_gem = carry.scene ? 0 : since_gem + (since_gem < 1000);
  if (m.slots) {
    slot_focus();
    return;
  }
  btn *b = button(focus);
  if (b && idle(b))
    b = NULL;
  if (in_items() && !(b && chosen)) {
    chosen = 0;
    set_focus(item_button());
    return;
  }
  if (b && chosen) {
    memcpy(focus_r, b->r, sizeof(focus_r));
    return;
  }
  chosen = 0;
  if (laid_over()) {
    set_focus(NULL);
    return;
  }
  btn *start = NULL;
  int best = 0, sel = m.gems ? ue_prop(m.scene, "SelectedUnequippedSlotIdx") : -1;
  for (int i = 0; i < m.n; i++) {
    int k = idle(&m.b[i]) ? 0 : in(first, m.b[i].tag);
    if (m.b[i].slot && !idle(&m.b[i]) && sel >= 0 && (int)ue_rd(m.scene + sel) + 1 == m.b[i].slot)
      k = 1; /* the gem the game has chosen */
    if (k && (!best || k < best))
      best = k, start = &m.b[i];
  }
  for (int i = 0; m.rows && !start && i < m.n; i++)
    if (m.b[i].r[1] > m.list_r[1]) /* the first row in view */
      start = &m.b[i];
  for (int i = 0; !b && !start && i < m.n; i++)
    if (m.b[i].slot && !idle(&m.b[i]))
      start = &m.b[i];
  for (int i = 0; !b && !start && i < m.n; i++)
    if (!idle(&m.b[i]) && strcmp(m.b[i].tag, "PlayerNameBttn")) /* never renamed by a press too many */
      start = &m.b[i];
  set_focus(start ? start : b);
}
/* from the highlighted button to the next that way: along the row, or to the nearest row's most in line */
static int move(int dx, int dy) {
  float *a = focus_r, cost = 1e9f;
  btn *best = NULL, *f = button(focus);
  int near = 40; /* what is really beside it first; then, but for tabs and round a list, what is a little higher or lower */
again:
  for (int i = 0; i < m.n; i++) {
    btn *b = &m.b[i];
    if (b->ob == focus || (carry.scene && !b->slot) || (m.slots && (!f || b->k != f->k)) || idle(b) ||
        (near > 40 && ue_is(b->ob, "SwordTab")))
      continue;
    float ax = a[0] + a[2] / 2, ay = a[1] + a[3] / 2, bx = b->r[0] + b->r[2] / 2, by = b->r[1] + b->r[3] / 2;
    float ox = fminf(a[0] + a[2], b->r[0] + b->r[2]) - fmaxf(a[0], b->r[0]),
          oy = fminf(a[1] + a[3], b->r[1] + b->r[3]) - fmaxf(a[1], b->r[1]); /* how much they share, or below 0 how far apart */
    float d = dx ? (bx - ax) * dx : (by - ay) * dy, c;
    if (d < 6 || (dx ? oy < -near || ox > 0.3f * fminf(a[2], b->r[2]) : (ox < -300 && !ue_is(b->ob, "SwordTab")) || oy > 0.3f * fminf(a[3], b->r[3])))
      continue;
    c = dx ? d + 4 * fmaxf(0, -oy) + 0.1f * fabsf(by - ay)
           : m.rows ? 100 * d + fabsf(bx - ax) : d + 2 * fmaxf(0, -ox) + 0.1f * fabsf(bx - ax); /* no row passed over */
    if (c < cost)
      cost = c, best = b;
  }
  if (!best && dx && near == 40 && !m.list && !(f && ue_is(f->ob, "SwordTab"))) {
    near = 200;
    goto again;
  }
  if (best)
    set_focus(best), chosen = 1;
  return best != NULL;
}
/* the item screens: the item in the list, or one of the buttons and tabs round it */
static void items_step(int dx, int dy) {
  btn *f = button(focus);
  if (!chosen) {
    list_now q;
    int k = dy && read_list(m.list, &q) ? resting(m.list, &q) : -1;
    if (k >= 0) {
      scroll_row(m.list, dy);
      if (!held_by_finger(m.list) && read_list(m.list, &q) && resting(m.list, &q) == k) { /* past the end: the tab there */
        const float mid[4] = {200, 252, 80, 40};
        memcpy(focus_r, mid, sizeof(mid)), focus = 0;
        move(0, dy);
      }
    } else if (dx > 0) { /* over to its own buttons: the one that does something nearest the top */
      f = NULL;
      for (int i = 0; !f && i < m.n; i++)
        if (!idle(&m.b[i]) && m.b[i].r[0] >= 460)
          f = &m.b[i];
      for (int i = 0; !f && i < m.n; i++) /* none: the tabs, from any item */
        if (!strcmp(m.b[i].tag, "ShowStoreTab"))
          f = &m.b[i];
      for (int i = 0; !f && i < m.n; i++)
        if (!strcmp(m.b[i].tag, "ShowInventoryTab"))
          f = &m.b[i];
      if (f)
        set_focus(f), chosen = 1;
    } else if (dx) {
      for (int i = 0; i < m.n; i++)
        if (!strcmp(m.b[i].tag, "StatsSceneTab"))
          set_focus(&m.b[i]), chosen = 1;
    }
    return;
  }
  float x = focus_r[0] + focus_r[2] / 2, y = focus_r[1];
  if ((x < 480 && (dy > 0 ? y < 100 : dy < 0 && y > 400)) || (!move(dx, dy) && dx < 0 && x >= 480))
    chosen = 0;
}
/* the arena's shop's buttons in turn, from left to right */
static void turn(int d) {
  btn *f = button(focus), *best = NULL;
  float bk = 0;
#define KEY(b) ((b)->r[0] * 4 + (b)->r[1])
  for (int i = 0; f && i < m.n; i++) {
    float key = KEY(&m.b[i]);
    if (&m.b[i] != f && (key - KEY(f)) * d > 0 && (!best || (key - bk) * d < 0))
      best = &m.b[i], bk = key;
  }
  if (best)
    set_focus(best), chosen = 1;
}
/* the arena's shop: the next or previous of one of its two lists, by that list's own arrow */
static void shop_step(int upgrades, int d) {
  float *a = m.arrow[2 * upgrades + (d > 0)];
  if (a[0] > 0)
    tap(a[0], a[1]);
}
static void press(uint32_t b) {
  int dx = b == SCE_CTRL_LEFT ? -1 : b == SCE_CTRL_RIGHT, dy = b == SCE_CTRL_UP ? -1 : b == SCE_CTRL_DOWN,
      lr = b == SCE_CTRL_LTRIGGER ? -1 : b == SCE_CTRL_RTRIGGER;
  btn *f = button(focus);
  if (lr) {
    if (m.shop)
      shop_step(1, lr);
    else if (m.kinds && !carry.scene)
      scroll_row(m.kinds, lr), chosen = m.gems ? chosen : 0;
    return;
  }
  if (m.slots) { /* along the slot's buttons and its two lines (New Game Plus has its own); past them, the next slot */
    if (f)
      memcpy(focus_r, f->r, sizeof(focus_r)), move(dx, dy);
    list_now q;
    int k = dy && button(focus) == f && read_list(m.list, &q) ? resting(m.list, &q) : -1;
    if (k >= 0)
      scroll_row(m.list, dy);
    if (k >= 0 && read_list(m.list, &q) && resting(m.list, &q) != k)
      slots_up = dy < 0, chosen = 0;
    return;
  }
  if (in_items()) {
    items_step(dx, dy);
    return;
  }
  if (!f) {
    find_focus();
    if (!focus && m.n)
      set_focus(&m.b[0]), chosen = 1;
    if (!m.list && !m.shop)
      return; /* the highlight shows first */
    f = button(focus);
  }
  if (m.shop && dy)
    shop_step(0, dy), chosen = 0; /* another item: the highlight is on its UPGRADE again */
  else if (m.shop)
    turn(dx);
  else if (m.rows && f && f->row && dx &&
           (ue_is(f->row, "SwordOptionListSlider") || ue_is(f->row, "SwordOptionListBox"))) {
    keep_in_view(f);
    float y = f->r[1] + f->r[3] / 2; /* a slider: a step to that end of its track; else that way's arrow */
    if (ue_is(f->row, "SwordOptionListSlider"))
      tap(dx < 0 ? f->r[0] + 3 : f->r[0] + f->r[2] - 3, y);
    else {
      uintptr_t to = obj_at(f->row, "RightBttn");
      tap(dx < 0 || !to ? f->r[0] + f->r[2] / 2 : m.list_r[0] + ue_rdf(to + O_RECT) + ue_rdf(to + O_RECT + 8) / 2, y);
    }
  } else {
    move(dx, dy);
    if (m.rows)
      keep_in_view(button(focus));
  }
}

/* -- the gems, carried by a finger of the port's own: down on one, over to its place, and lifted (MobileMenuInventory) */
static uintptr_t gem_in(int slot) {
  uintptr_t d;
  int n = array(m.gems, ue_prop(m.gems, "Items"), &d, 64);
  uintptr_t g = slot > 0 && slot <= n ? ue_rd(d + 4 * (slot - 1)) : 0;
  return ue_ok(g) ? g : 0;
}
static int choosing; /* the place being chosen, from 1 */
static void gems_step(uint32_t fresh) {
  static int polls;
  int dr = m.gems ? ue_prop(m.gems, "Drag") : -1, se = m.gems ? ue_prop(m.scene, "SelectedUnequippedSlotIdx") : -1;
  if (carry.scene && carry.scene != m.scene)
    carry.scene = 0;
  if (dr < 0 || se < 0) {
    choosing = 0;
    return;
  }
  btn *b = button(focus);
  uintptr_t drag = m.gems + (uintptr_t)dr; /* bIsDragging, IndexFrom, bIsOver, IndexOver, bCanDropInOver, OrigTouch, CurTouch */
  if (carry.scene) {
    if (fresh & ib_confirm_btn && !carry.end)
      carry.end = 1;
    if (fresh & ib_back_btn)
      carry.end = 2;
    btn *t = b && b->slot ? b : NULL;
    for (int i = 0; i < m.n && (carry.end == 2 || !t); i++)
      if (m.b[i].slot == carry.from)
        t = &m.b[i], carry.end = 2;
    float x, y;
    if (!t || !middle(t->r, &x, &y)) {
      carry.scene = 0;
      return;
    }
    if (carry.end == 2)
      set_focus(t);
    x -= carry.x, y -= carry.y;
    if (x * x + y * y > 1)
      carry.x += x * 0.5f, carry.y += y * 0.5f, carry.still = 0;
    else if (++carry.still >= 3 && carry.end) {
      ios_log("[menus] the gem from place %d %s %d", carry.from, carry.end == 2 ? "is put back, at" : "is let go at", t->slot);
      carry.scene = 0;
    }
    return;
  }
  /* the chosen gem: the game chooses the one a finger holds, when it next draws (SwordGemManagementScene.RenderScene), so
   * it is told for a moment that one holds it, off the screen */
  if (choosing) {
    if ((int)ue_rd(m.scene + se) + 1 == choosing || ++polls > 30)
      ue_wr(drag, ue_rd(drag) & ~1u), choosing = 0;
    return;
  }
  if (by_touch || !b || !b->slot || (ue_rd(drag) & 1) || queued)
    return;
  if (fresh & ib_confirm_btn && confirm_ok && gem_in(b->slot) && middle(b->r, &carry.x, &carry.y)) {
    carry.scene = m.scene, carry.from = b->slot, carry.end = carry.still = 0, chosen = 1;
    ios_log("[menus] a gem is picked up from place %d", b->slot);
  } else if (b->slot <= m.grid && (int)ue_rd(m.scene + se) + 1 != b->slot) {
    ue_wr(drag + 4, (uint32_t)b->slot - 1);
    ue_wrf(drag + 28, -4000), ue_wrf(drag + 32, -4000);
    __sync_synchronize();
    ue_wr(drag, ue_rd(drag) | 1);
    choosing = b->slot, polls = 0;
  }
}
/* the prize wheel: a quick swipe up it, far enough that it spins (more than 5 screens, SwordGrabBagItemWheel.OnTouch) */
static void wheel_step(uint32_t fresh) {
  int st = m.wheel ? ue_prop(m.wheel, "WheelState") : -1;
  if (st < 0 || !(fresh & ib_confirm_btn) || !confirm_ok || queued || ue_rd8(m.wheel + st))
    return;
  push(480, 500, -110, 5);
  ios_log("[menus] the wheel is spun");
}

/* the way the D-pad, or the left stick pushed most of the way, points now (one SCE_CTRL_ direction, or 0) */
static uint32_t pad_way(const SceCtrlData *pad) {
  static const uint32_t ways[] = {SCE_CTRL_UP, SCE_CTRL_DOWN, SCE_CTRL_LEFT, SCE_CTRL_RIGHT};
  static uint32_t stick;
  for (int i = 0; i < 4; i++)
    if (pad->buttons & ways[i])
      return ways[i];
  int x = (int)pad->lx - 128, y = (int)pad->ly - 128, far = x * x + y * y;
  if (far < 50 * 50)
    stick = 0;
  else if (far > 80 * 80)
    stick = abs(x) > abs(y) ? (x < 0 ? SCE_CTRL_LEFT : SCE_CTRL_RIGHT) : (y < 0 ? SCE_CTRL_UP : SCE_CTRL_DOWN);
  return stick;
}

/* -- what controls.c asks */
int ib_menus_confirm(float *x, float *y) {
  if (!m.scene)
    return 0;
  if (!confirm_ok)
    return -1;
  btn *b = button(focus);
  if (carry.scene || m.wheel)
    return -1; /* gems_step, wheel_step */
  if (!b)
    return m.rows || in_items() ? -1 : 0;
  if (b->slot || b->off || (b->row && (ue_is(b->row, "SwordOptionListSlider") || ue_is(b->row, "SwordOptionListBox"))))
    return -1;
  list_now q;
  if (b->row && (!read_list(m.list, &q) || (ue_rd(q.mv) & 1)))
    return -1; /* its row still slides */
  if (!in_items())
    chosen = 1; /* pressed: it stays there, for a second skill point */
  return middle(b->r, x, y) ? 1 : -1;
}
int ib_menus_picked(void) { return m.scene && focus && chosen; }
static int at_object(uintptr_t ob, float *x, float *y) {
  float r[4];
  if (!ob)
    return 0;
  place(ob, m.scene, r);
  return middle(r, x, y);
}
int ib_menus_back(float *x, float *y) {
  *x = m.back_at[0], *y = m.back_at[1];
  return m.scene && m.back && !carry.scene;
}
int ib_menus_resume(float *x, float *y) {
  float r[4];
  if (!m.scene || !m.resume)
    return 0;
  place(m.resume, m.scene, r); /* the game under the bar: left of its middle, clear of Restart Battle */
  *x = r[0] + r[2] * 0.15f, *y = fmaxf(r[1], 0) + 60;
  return *x > 0 && *x < 960 && *y > 0 && *y < 544;
}
int ib_menus_is(const char *cls) { return m.scene && !strcmp(m.cls, cls); }
int ib_menus_title(void) { return ib_menus_is("SwordTitleMenuScene"); }
static uintptr_t tagged(const char *want) {
  uintptr_t od;
  int n = m.scene ? objects(m.scene, &od) : 0;
  for (int i = 0; i < n; i++) {
    uintptr_t ob = ue_rd(od + 4 * i);
    char tag[32];
    if (!ue_ok(ob) || !shows(ob))
      continue;
    tag_of(ob, tag);
    if (!strcmp(tag, want))
      return ob;
  }
  return 0;
}
int ib_menus_begin(float *x, float *y) { return at_object(tagged("StartGameBttn"), x, y); }
/* the START button on the title (main.c's .sign), beside "Rebirth": the caption moves right to make room, the two together
 * in the middle where the caption was, and the button fades in and out with it. The words leave "Start" out (main.c) */
int ib_menus_start(float *x, float *y, float *alpha) {
  static float wrote, left; /* the caption's button, moved; and where its words last began */
  uintptr_t ob = ib_menus_title() ? tagged("StartGameBttn") : 0;
  int ca = ob ? ue_prop(ob, "DrawCaption") : -1, oo = ob ? ue_prop(ob, "Opacity") : -1,
      so = ob ? ue_prop(m.scene, "Opacity") : -1;
  uintptr_t t = ca >= 0 ? ue_rd(ob + ca) : 0;
  int po = ue_ok(t) ? ue_prop(t, "DrawPos") : -1, si = ue_ok(t) ? ue_prop(t, "DrawSize") : -1;
  if (po < 0 || si < 0 || oo < 0 || so < 0)
    return 0;
  if (ue_rdf(ob + O_RECT) != wrote)
    ue_wrf(ob + O_RECT, wrote = ue_rdf(ob + O_RECT) + (START_WIDTH + START_GAP) / 2.0f), left = 0;
  float r[4], at = ue_rdf(t + po), w = ue_rdf(t + si), h = ue_rdf(t + si + 4);
  place(ob, m.scene, r);
  /* a caption in two sizes is drawn a part at a time, each put here for a moment: only the whole one counts */
  if (w > 10 && w < 900 && fabsf(at + w / 2 - (r[0] + r[2] / 2)) < 1) {
    if (!(left > 0))
      ios_log("[menus] the title's words: %.1f,%.1f %.1fx%.1f in %.1f,%.1f %.1fx%.1f", (double)at, (double)ue_rdf(t + po + 4),
              (double)w, (double)h, (double)r[0], (double)r[1], (double)r[2], (double)r[3]);
    left = at;
  }
  if (!(left > 0))
    return 0;
  *x = left - START_GAP - START_WIDTH / 2.0f, *y = r[1] + r[3] / 2 + (START_CAPS - 0.5f) * h;
  *alpha = ue_rdf(ob + oo) * ue_rdf(m.scene + so);
  return *x > 0 && *x < 960 && *y > 0 && *y < 544;
}
int ib_menus_heal(float *x, float *y) { return at_object(tagged("HealBttn"), x, y); }
/* a tutorial's words with no button of their own: every finger goes on to what is under them */
int ib_menus_words(uintptr_t scene) {
  uintptr_t od;
  if (!ue_ok(scene) || !ue_is(scene, "SwordTutorialPopup"))
    return 0;
  int n = objects(scene, &od);
  for (int i = 0; i < n; i++) {
    uintptr_t ob = ue_rd(od + 4 * i);
    if (ue_ok(ob) && shows(ob) && ue_is(ob, "SwordButton"))
      return 0;
  }
  return 1;
}
/* the player's elements lie over the character's own screen as one more menu, on top of it (SwordStatsScene's
 * OpenPlayerElementalOverlay): the screen under is the menu */
uintptr_t ib_menus_under(uintptr_t scene) {
  uintptr_t under = ue_ok(scene) && ue_is(scene, "SwordBossInfoPopupScene") ? obj_at(scene, "ParentMenu") : 0;
  return under && ue_is(under, "SwordStatsScene") ? under : scene;
}
int ib_menus_finger(float x, float y, int down) {
  by_touch |= down;
  if (down && carry.scene)
    carry.end = 2;
  for (int i = 0; m.scene && down && !laid_over() && i < m.n; i++) {
    float *r = m.b[i].r;
    if (x >= r[0] && x < r[0] + r[2] && y >= r[1] && y < r[1] + r[3])
      set_focus(&m.b[i]), chosen = !in_items();
  }
  return 0; /* the tap stays the game's */
}

/* the first 4 times each menu opens: everything in it, for the log */
static void say(void) {
  static struct {
    char cls[40];
    int n;
  } said[48];
  int k = 0;
  while (k < 48 && said[k].n && strcmp(said[k].cls, m.cls))
    k++;
  if (k == 48 || said[k].n >= 4)
    return;
  memcpy(said[k].cls, m.cls, sizeof(m.cls));
  said[k].n++;
  uintptr_t od;
  int n = objects(m.scene, &od);
  ios_log("[menus] %s: %d of its %d things can be pressed%s%s", m.cls, m.n, n, m.back ? ", back" : "", m.list ? ", a list" : "");
  for (int i = 0; i < n; i++) {
    uintptr_t ob = ue_rd(od + 4 * i);
    if (!ue_ok(ob) || (ue_rd(ob + O_FLAGS) & HIDDEN))
      continue;
    char tag[32], cls[40];
    float r[4];
    tag_of(ob, tag), ue_class(ob, cls, sizeof(cls)), place(ob, m.scene, r);
    ios_log("[menus]   %s (%s) %.0f,%.0f %.0fx%.0f%s%s", tag, cls, (double)r[0], (double)r[1], (double)r[2], (double)r[3],
            shows(ob) ? "" : ", off", ob == focus ? ", highlighted" : "");
  }
  list_now q;
  char cls[40];
  if (m.kinds && read_list(m.kinds, &q))
    ios_log("[menus]   kinds of item: %d of %d", q.at + 1, q.n);
  if (m.list && read_list(m.list, &q)) {
    ue_class(row_at(&q, q.at), cls, sizeof(cls));
    ios_log("[menus]   its list at %.0f,%.0f %.0fx%.0f: row %d of %d, a %s", (double)m.list_r[0], (double)m.list_r[1],
            (double)m.list_r[2], (double)m.list_r[3], q.at + 1, q.n, cls);
  }
  for (int i = 0; i < m.n; i++) {
    btn *b = &m.b[i];
    if (!b->row && !b->slot && b->scene == m.scene)
      continue;
    if (b->row)
      ue_class(b->row, cls, sizeof(cls));
    else
      strcpy(cls, b->slot ? (gem_in(b->slot) ? "a gem" : "empty") : "the screen under");
    ios_log("[menus]     %s (%s %d) %.0f,%.0f %.0fx%.0f%s", b->tag, cls, b->row ? b->k + 1 : b->slot, (double)b->r[0],
            (double)b->r[1], (double)b->r[2], (double)b->r[3], b->ob == focus ? ", highlighted" : "");
  }
}

void ib_menus_poll(uintptr_t top, uintptr_t st, int n) {
  n_stack = 0;
  for (int i = 0; i < n && i < 16; i++)
    stack[n_stack++] = ue_rd(st + 4 * i);
  uintptr_t was = m.scene;
  static uint64_t opened;
  static int told;
  read_menu(top);
  SceCtrlData pad;
  if (sceCtrlPeekBufferPositive(0, &pad, 1) < 1)
    memset(&pad, 0, sizeof(pad)), pad.lx = pad.ly = 128;
  static uint32_t was_down;
  uint32_t confirm = SCE_CTRL_CROSS | SCE_CTRL_CIRCLE, way = pad_way(&pad), fresh = pad.buttons & ~was_down;
  was_down = pad.buttons;
  if (!way && (m.kinds || m.shop))
    way = pad.buttons & SCE_CTRL_LTRIGGER ? SCE_CTRL_LTRIGGER : pad.buttons & SCE_CTRL_RTRIGGER;
  uint64_t t = sceKernelGetProcessTimeWide();
  if (pad.buttons || way)
    by_touch = 0;
  if (m.scene != was) {
    if (was) {
      memmove(seen + 1, seen, sizeof(seen) - sizeof(seen[0]));
      seen[0].scene = was, seen[0].focus = focus;
    }
    focus = 0, chosen = 0, opened = t, told = 0;
    for (int i = 0; i < 8 && m.scene && !laid_over(); i++)
      if (seen[i].scene == m.scene && button(seen[i].focus)) {
        set_focus(button(seen[i].focus)), chosen = 1;
        break;
      }
    if (pad.buttons & confirm)
      confirm_ok = 0; /* it did its work on the last one */
  }
  if (!(pad.buttons & confirm))
    confirm_ok = 1;
  if (!m.scene) {
    carry.scene = 0, queued = queue_at = choosing = 0;
    unlight();
    return;
  }
  find_focus();
  if (!told && t - opened > 700000) /* it has slid in */
    told = 1, say();
  static uint32_t held;
  static uint64_t again;
  if (way != held)
    held = way, again = way ? t + 400000 : 0;
  else if (!way || t < again)
    way = 0;
  else
    again = t + (m.list && !m.gems ? 250000 : 150000);
  if (way && !ib_menus_title())
    press(way);
  if (m.rows && !m.slots && fresh & ib_confirm_btn)
    keep_in_view(button(focus)); /* a finger may have moved it away */
  gems_step(fresh);
  wheel_step(fresh);
  btn *on = button(focus);
  for (int i = 0; in_items() && !chosen && i < m.n; i++) /* on the item: any of its own screen's, for its name */
    if (m.b[i].scene == m.scene)
      on = &m.b[i];
  light(by_touch || carry.scene || ib_menus_title() ? NULL : on);
  uintptr_t name = in_items() && !lit.name ? obj_at(m.scene, "TextItemName") : 0;
  if (name) { /* the game, drawing it when it was put back, may have put the light blue in again */
    uintptr_t c = name + (uintptr_t)ue_prop(name, "TextColor"), first = style_color(c, 0xff000000u | LIT);
    if (ue_rd(c) == (0xff000000u | LIT))
      ue_wr(c, 0xffffffffu);
    if (first)
      ue_wr(first, 0xffffffffu);
  }
}
int ib_menus_frame(float r[4], float *alpha) {
  memcpy(r, lit.frame, sizeof(lit.frame));
  *alpha = lit.alpha;
  return lit.ob && lit.alpha > 0;
}
