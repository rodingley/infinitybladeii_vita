/* ue3.c -- see ue3.h. Read from the 1.3.5 executable: UObject: Name at 0x2c, Class at 0x34; UField: Next at 0x3c;
 * UStruct: SuperStruct at 0x40, Children at 0x44; a property's class has the cast flag 0x80 at 0xc1 (all in
 * FindField<UProperty>, 0x465900); UProperty: Offset at 0x54 (a local's read, 0xb2bf0). FName's table (its text's read,
 * 0xec42c): an array of entries, each with its flags (bit 0: 4-byte letters) at 0 and its text at 8. */
#include <stdlib.h>

#include <psp2/kernel/sysmem.h>

#include "iosloader.h"
#include "ue3.h"

#define NAMES 0xa63948

static uintptr_t names;
struct ue_area ue_heap = {0, UE_ROOM}, ue_data = {0, UE_ROOM}; /* nothing is in them until they are known */
static void area(struct ue_area *a, void *in) {
  SceKernelMemBlockInfo i;
  memset(&i, 0, sizeof(i));
  i.size = sizeof(i);
  int r = sceKernelGetMemBlockInfoByAddr(in, &i);
  if (r >= 0 && i.mappedSize > UE_ROOM && (uintptr_t)in - (uintptr_t)i.mappedBase < i.mappedSize)
    a->at = (uintptr_t)i.mappedBase, a->size = i.mappedSize;
  else {
    r = r < 0 ? r : -1;
    if (a == &ue_heap) /* the Vita doesn't say where it is: anywhere an app's memory can be, as before */
      a->at = 0x60000000u, a->size = 0x80000000u;
  }
  ios_log("[ue3] %s memory: %08x, %u KB (%08x)", a == &ue_heap ? "the game's objects'" : "its own data's",
          (unsigned)a->at, (unsigned)(a->size >> 10), (unsigned)r);
}
void ue_install(uintptr_t slide) {
  names = NAMES + slide;
  void *p = malloc(64);
  area(&ue_heap, p);
  free(p);
  area(&ue_data, (void *)names);
}

static uintptr_t entry(uint32_t idx) {
  uintptr_t t = names ? *(volatile uint32_t *)names : 0;
  if (!ue_ok(t) || idx >= *(volatile uint32_t *)(names + 4))
    return 0;
  uintptr_t e = ue_rd(t + 4 * idx);
  return ue_ok(e) ? e : 0;
}
static uint32_t letter(uintptr_t e, int i) {
  return ue_rd(e) & 1 ? ue_rd(e + 8 + 4 * i) : ue_rd8(e + 8 + i);
}
static uint32_t low(uint32_t c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int name_is(uint32_t idx, const char *s) { /* names don't mind capitals, as the engine's */
  uintptr_t e = entry(idx);
  if (!e)
    return 0;
  for (int i = 0;; i++) {
    uint32_t c = letter(e, i);
    if (low(c) != low((uint8_t)s[i]))
      return 0;
    if (!c)
      return 1;
  }
}
static uintptr_t class_of(uintptr_t obj) {
  uintptr_t c = ue_ok(obj) ? ue_rd(obj + 0x34) : 0;
  return ue_ok(c) ? c : 0;
}
static void name_of(uintptr_t obj, char *out, int n) {
  uintptr_t e = ue_ok(obj) ? entry(ue_rd(obj + 0x2c)) : 0;
  int i = 0;
  for (uint32_t ch; e && i < n - 1 && (ch = letter(e, i)) != 0; i++)
    out[i] = ch < 127 ? (char)ch : '?';
  out[i] = 0;
}
void ue_class(uintptr_t obj, char *out, int n) { name_of(class_of(obj), out, n); }
void ue_name(uintptr_t obj, char *out, int n) { name_of(class_of(obj) ? obj : 0, out, n); }

/* answers kept: a class stays where it is for as long as the game runs */
typedef struct {
  uintptr_t cls;
  const char *name;
  int answer;
} kept;
static kept is_kept[128], prop_kept[128];
static kept *find(kept *t, uintptr_t cls, const char *name, int *is_new) {
  unsigned h = (unsigned)((cls >> 4) ^ ((uintptr_t)name >> 1)) * 2654435761u >> 25;
  for (int i = 0; i < 128; i++, h = (h + 1) & 127) {
    if (t[h].cls == cls && t[h].name == name)
      return *is_new = 0, &t[h];
    if (!t[h].cls)
      return *is_new = 1, &t[h];
  }
  memset(t, 0, sizeof(is_kept)); /* full: start again */
  return *is_new = 1, &t[h];
}

int ue_is(uintptr_t obj, const char *cls) {
  uintptr_t c = class_of(obj);
  int fresh;
  if (!c)
    return 0;
  kept *k = find(is_kept, c, cls, &fresh);
  if (fresh) {
    int r = 0;
    uintptr_t s = c;
    for (int i = 0; i < 32 && ue_ok(s) && !r; i++, s = ue_rd(s + 0x40))
      r = name_is(ue_rd(s + 0x2c), cls);
    *k = (kept){c, cls, r};
  }
  return k->answer;
}
int ue_prop(uintptr_t obj, const char *name) {
  uintptr_t c = class_of(obj);
  int fresh;
  if (!c)
    return -1;
  kept *k = find(prop_kept, c, name, &fresh);
  if (fresh) {
    int r = -1;
    uintptr_t s = c;
    for (int i = 0; i < 32 && ue_ok(s) && r < 0; i++, s = ue_rd(s + 0x40)) {
      uintptr_t f = ue_rd(s + 0x44);
      for (int j = 0; j < 4096 && ue_ok(f) && r < 0; j++, f = ue_rd(f + 0x3c)) {
        uintptr_t fc = class_of(f);
        if (fc && (ue_rd8(fc + 0xc1) & 0x80) && name_is(ue_rd(f + 0x2c), name))
          r = (int)ue_rd(f + 0x54);
      }
    }
    if (r > 0x4000)
      r = -1;
    *k = (kept){c, name, r};
  }
  return k->answer;
}

void ue_str(uintptr_t fs, char *out, int n) {
  out[0] = 0;
  uintptr_t data = ue_rd(fs);
  int len = (int)ue_rd(fs + 4) - 1;
  if (!ue_ok(data) || len <= 0 || len > 63)
    return;
  int wide = (ue_rd(data) & 0xffffff00u) == 0; /* 4-byte letters: the first one's top three bytes are 0 */
  int i;
  for (i = 0; i < len && i < n - 1; i++) {
    uint32_t c = wide ? ue_rd(data + 4 * i) : (uint32_t)(ue_rd8(data + 2 * i) | ue_rd8(data + 2 * i + 1) << 8);
    out[i] = c >= 32 && c < 127 ? (char)c : '?';
  }
  out[i] = 0;
}
