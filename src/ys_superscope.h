#ifndef YS_SUPERSCOPE_H
#define YS_SUPERSCOPE_H

/* Super Scope, driven by the mouse or by controller 1. Call once per frame,
 * before the frame runs; the first call installs the hooks. */
void YsSuperScopeFrame(void);

/* The gun's Turbo switch (Select on the controller flips it too). */
int YsSuperScopeTurbo(void);
void YsSuperScopeSetTurbo(int on);

#endif
