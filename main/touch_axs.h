// The touch panel mouse (touch_axs.cpp), on boards with BRD_TOUCH.
#pragma once

// Where software reads the DOS mouse driver, the cursor is put this many PC-98 pixels up and left of the finger, so
// the finger does not cover it. 0 to TOUCH_OFFSET_MAX in TOUCH_OFFSET_STEP steps; the menu sets it, NVS keeps it.
#define TOUCH_OFFSET_STEP 8
#define TOUCH_OFFSET_MAX  96

#ifdef __cplusplus
extern "C" {
#endif
int  touch_offset(void);
void touch_set_offset(int px);   // clamped to 0..TOUCH_OFFSET_MAX, rounded down to a step
#ifdef __cplusplus
}
#endif
