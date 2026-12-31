/* touch.h -- the game world's own things to tap, for the buttons (touch.c) */
#ifndef IB_TOUCH_H
#define IB_TOUCH_H

#include <stdint.h>

/* each touch poll: the circles the game shows now. `pi`: its touch input */
void ib_touch_poll(uintptr_t pi);
/* 1 with the circle nearest the middle of the screen */
int ib_touch_circle(float *x, float *y);
int ib_touch_circle_near(float *x, float *y); /* ... nearest to x, y as they come in */
/* 1 with the gold, potion or treasure nearest the middle of the screen that can be picked up now */
int ib_touch_treasure(float *x, float *y);
void ib_touch_info_last(void); /* the info's own button closes it next, and doesn't show the player's after the enemy's */
/* where the look stick's finger can go down without tapping anything in a fight */
int ib_touch_look(float *x, float *y);

#endif
