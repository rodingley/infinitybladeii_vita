/* render_thread.c -- Infinity Blade II draws on a thread of its own, beside its game thread, on another of the Vita's CPUs.
 *
 * The engine starts its drawing thread by itself when it is told of 2 or more CPUs (NSProcessInfo's processorCount, read at
 * 0x793ed0; PreInit compares it at 0x7d971c): main.c's .cpus. Two things have to be right for it on the Vita, both as in
 * Infinity Blade's port. Everything here was read from the 1.3.5 executable (armv7); a different one is left alone. */
#include <stdint.h>

#include "controls.h"
#include "iosloader.h"

/* the queue of commands between the two threads: the game's puts one in (two ends of it), the drawing thread takes one */
static const uint32_t barriers[] = {0x84136, 0x84196, 0x841ea};

void ib_render_thread_install(uintptr_t slide) {
  /* the queue's barriers order writes only (dsb st), but the drawing thread reads how far the queue goes, then what is in
   * it: full ones (dsb sy), or it could read a command before it is there. The words around them can hold addresses the
   * loader has moved, so they are read first */
  int done = 0;
  for (int i = 0; i < 3; i++) {
    uintptr_t at = barriers[i] + slide, w = (at + 2) & ~3u;
    int up = ((at + 2) & 2) ? 16 : 0;
    uint32_t was = *(volatile uint32_t *)w;
    if (*(volatile uint16_t *)at != 0xf3bf || (was >> up & 0xffff) != 0x8f4e)
      continue;
    uint32_t now = (was & ~(0xffffu << up)) | 0x8f4fu << up;
    done += ios_patch(w, &was, &now, 1);
  }
  ios_log("[render] %d of 3 barriers of the drawing thread's queue made full ones", done);
  /* the two threads wait for each other in loops of sched_yield(): it sleeps for a moment there, or a thread with nothing
   * to do keeps a CPU busy. The drawing thread builds the shaders, on the stack the game's thread had for it */
  ios_threads_setup(100, 2 * 1024 * 1024);
}
