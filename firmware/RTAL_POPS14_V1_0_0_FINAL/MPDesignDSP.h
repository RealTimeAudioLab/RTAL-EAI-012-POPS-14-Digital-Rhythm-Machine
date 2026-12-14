/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MP_DESIGN_DSP_H
#define MP_DESIGN_DSP_H
#ifdef __cplusplus
extern "C" {
#endif
#include "mp_engine.h"
/* Prepared on control core. All per-sample processing stays integer. */
typedef struct {
    mp_spec_t spec;
    int32_t left, right; /* Q16 linear balance, center unity both channels */
} mp_design_voice_t;
/* Only for EXTENDED, original transport must be stopped. */
void mp_render_extended(mp_t *m, int32_t *right_lp, const mp_design_voice_t *design,
                        uint16_t audible, int32_t *out, uint32_t n);
void mp_reset_voice(mp_t *m, uint8_t voice);
#ifdef __cplusplus
}
#endif
#endif
