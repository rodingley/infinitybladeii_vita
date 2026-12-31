/* menus.h -- the D-pad, confirm and back buttons in Infinity Blade II's menus */
#ifndef IB_MENUS_H
#define IB_MENUS_H

#include <stdint.h>

/* each touch poll: the menu scene on top (0 for none) and the array of all the open ones */
void ib_menus_poll(uintptr_t top, uintptr_t stack, int n);
/* where confirm presses: 1 with the highlighted button's middle; 0 when the menu has none; -1 for nothing at all */
int ib_menus_confirm(float *x, float *y);
int ib_menus_picked(void);               /* the player has moved the highlight to one of its buttons */
int ib_menus_back(float *x, float *y);   /* 1 with the menu's own back (or cancel) button */
int ib_menus_resume(float *x, float *y); /* 1 with a clear spot of the pause menu's game, where a tap carries on */
int ib_menus_title(void);                /* the game's title is up */
int ib_menus_begin(float *x, float *y);  /* 1 with its start button */
int ib_menus_start(float *x, float *y, float *alpha); /* ios_port.sign_at */
int ib_menus_frame(float r[4], float *alpha); /* ios_port.frame_at: what is lit with no words of its own */
int ib_menus_heal(float *x, float *y);   /* 1 with a potion's button when the menu on top shows it */
int ib_menus_is(const char *cls);        /* the menu on top is this class of the game's */
extern uint32_t ib_confirm_btn, ib_back_btn; /* controls.c: cross and circle, or the other way round where the Vita has them so */
uintptr_t ib_menus_under(uintptr_t scene);
int ib_menus_words(uintptr_t scene);     /* this menu only shows a tutorial's words */
void ib_menus_tap_at(float x, float y);          /* a tap of the port's own there, next */
int ib_menus_tap(float *x, float *y);            /* ios_port.tap */
int ib_menus_finger(float x, float y, int down); /* ios_port.finger */

#endif
