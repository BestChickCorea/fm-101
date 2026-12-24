/* SPDX-License-Identifier: MPL-2.0 */
/* FM 101: the coach. While a control turns, it says what is happening to the sound now, at this value, in this wiring:
 * not what the knob is for. Shown under the page and spoken by the screen reader. One sentence or two, FM_COACH_MAX
 * characters at most, so it always fits the screen's three lines. */
#pragma once
#include "fm_patch.h"
#define FM_COACH_MAX 112u
void fm_coach(const patch_t *p, uint32_t id, char out[FM_COACH_MAX + 1u]);
/* where the operator goes: the one it modulates (0 .. 2), or -1 when it is heard itself */
int32_t fm_drives(uint32_t algo, uint32_t op);
