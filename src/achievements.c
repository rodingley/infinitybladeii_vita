/* achievements.c -- Infinity Blade II's Game Center achievements as PS Vita trophies.
 *
 * As in Infinity Blade's port: the game's script gives every achievement in one place,
 * SwordGame.SwordBasePC.UnlockAchievement(byte AchievementId, optional bool bSilent, optional float PercentComplete), the
 * maps' own ("UnlockAchievement IB2_MeetTEL") too. Once its achievements count as read (the loader's
 * GKAchievementDescription answers that at start-up), it asks the online layer for the list,
 * UOnlineSubsystemGameCenter::execGetAchievements (0x7d58e4), to see whether this one is new. The port notes the id there,
 * from the script function's own values, and lets the game's function run as before. Its list is empty without Game Center,
 * so the game's own banner doesn't show: the Vita's trophy notice does. The ones that count up ("Master 100 Items") are
 * given with how far they are, 100 when done. The script gives past progress again each time a save is loaded
 * (SwordPlayer.CheckForMissingAchievements), so nothing earned before is missed.
 *
 * Achievements 19 and 20 need the online ClashMobs, which are gone: trophy n is achievement n up to 18, and n + 2 after. */
#include <stdint.h>

#include "controls.h"
#include "iosloader.h"

#define FN_GET 0x7d58e5 /* execGetAchievements */
static const uint32_t slots[] = {0xa05e34, 0xa05f38}; /* the two native function tables that hold it */
/* FFrame, the script's running function: its code at 0x18 (0x7d5920), its values after it */
#define F_LOCALS 0x1c

__attribute__((used)) uintptr_t ib_orig_get;

/* the script function's first three values: AchievementId (a byte) at 0, bSilent (a word, 0 or 1) at 4, PercentComplete (a
 * float) at 8 */
__attribute__((used)) void ib_achievement(uintptr_t frame) {
  static int lines;
  uintptr_t v = frame ? *(uintptr_t *)(frame + F_LOCALS) : 0; /* on the game's own thread and its stack: both are there */
  if (!v)
    return;
  uint32_t id = *(uint8_t *)v, silent = *(uint32_t *)(v + 4);
  float done = *(float *)(v + 8);
  if (lines < 100) {
    lines++;
    ios_log("[trophy] the game gives achievement %u, %d%%%s", (unsigned)id, (int)done, silent & 1 ? " (from the save)" : "");
  }
  if (id < 1 || id > 51 || id == 19 || id == 20 || silent > 1 || !(done >= 100))
    return;
  ios_trophy((int)(id < 19 ? id : id - 2));
}

/* as the touch hooks (controls.c), but it runs C: on an 8-byte aligned stack (the game's is 4), with everything the
 * game's function is called with put back */
__attribute__((naked)) static void hook_get(void) {
  __asm__ volatile("push {r0-r4, lr}\n"
                   "mov r4, sp\n"
                   "bic r3, r4, #7\n"
                   "mov sp, r3\n"
                   "mov r0, r1\n"
                   "bl ib_achievement\n"
                   "mov sp, r4\n"
                   "pop {r0-r4, lr}\n"
                   "movw ip, #:lower16:ib_orig_get\n"
                   "movt ip, #:upper16:ib_orig_get\n"
                   "ldr ip, [ip]\n"
                   "bx ip\n");
}

void ib_achievements_install(uintptr_t slide) {
  int n = 0;
  for (int i = 0; i < 2; i++) {
    volatile uint32_t *p = (volatile uint32_t *)(slots[i] + slide);
    if (*p != FN_GET + slide) {
      ios_log("[trophy] %08x holds %08x, not the game's %08x: left alone", (unsigned)(slots[i] + slide), (unsigned)*p,
              (unsigned)(FN_GET + slide));
      continue;
    }
    ib_orig_get = FN_GET + slide;
    *p = (uint32_t)(uintptr_t)hook_get;
    n++;
  }
  ios_log("[trophy] %d of 2 hooks on the game's achievements", n);
}
