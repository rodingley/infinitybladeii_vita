/* ue3.h -- reading Unreal Engine 3's own objects in Infinity Blade II 1.3.5 (armv7): classes and properties by their
 * names, as the engine finds them itself, so the port needs no layout guessed by hand. Only reads. */
#ifndef IB_UE3_H
#define IB_UE3_H

#include <stdint.h>
#include <string.h>

void ue_install(uintptr_t slide);
/* the class's name into out; "" when p isn't an object */
void ue_class(uintptr_t obj, char *out, int n);
/* the object's own name */
void ue_name(uintptr_t obj, char *out, int n);
/* 1 when obj is a `cls` or extends it */
int ue_is(uintptr_t obj, const char *cls);
/* where a property of obj's class (or one it extends) is, from the object's start; -1 when it has none. `name` must
 * be a constant string (answers are kept by its address) */
int ue_prop(uintptr_t obj, const char *name);

/* the port reads on the main thread while the game's thread runs, and the game can free what is being read. So nothing outside the
 * memory the game keeps its objects in (the C heap) and its own data is ever read or written: a read there gives 0,
 * and a pointer to there isn't followed */
#define UE_ROOM 0x8000u /* an object never starts this near the end */
extern struct ue_area {
  uintptr_t at;
  uint32_t size;
} ue_heap, ue_data;
static inline int ue_in(uintptr_t p) { return p - ue_heap.at < ue_heap.size || p - ue_data.at < ue_data.size; }
static inline int ue_ok(uintptr_t p) {
  return !(p & 3) && (p - ue_heap.at < ue_heap.size - UE_ROOM || p - ue_data.at < ue_data.size - UE_ROOM);
}
static inline uint32_t ue_rd(uintptr_t p) { return ue_in(p) && !(p & 3) ? *(volatile uint32_t *)p : 0; }
static inline void ue_wr(uintptr_t p, uint32_t v) {
  if (ue_in(p) && !(p & 3))
    *(volatile uint32_t *)p = v;
}
static inline uint8_t ue_rd8(uintptr_t p) { return ue_in(p) ? *(volatile uint8_t *)p : 0; }
static inline float ue_rdf(uintptr_t p) {
  float f;
  uint32_t v = ue_rd(p);
  memcpy(&f, &v, 4);
  return f;
}
static inline void ue_wrf(uintptr_t p, float f) {
  uint32_t v;
  memcpy(&v, &f, 4);
  ue_wr(p, v);
}
/* an FString (4-byte letters on iOS, or 2) as plain letters */
void ue_str(uintptr_t fs, char *out, int n);

#endif
