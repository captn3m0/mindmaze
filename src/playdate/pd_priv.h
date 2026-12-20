#ifndef MM_PD_PRIV_H
#define MM_PD_PRIV_H

#include "pd_api.h"

extern PlaydateAPI *pd;

// Glyph classes a font can draw; everything else is folded to ASCII by pd_fold
enum { FC_LATIN1 = 1, FC_QUOTES = 2, FC_ELLIPSIS = 4, FC_BUTTONS = 8, FC_DASHES = 16 };

int pd_fold(unsigned caps, const char *in, int len, char *out, int outcap);

int pd_fold_ex(unsigned caps, unsigned fbcaps, const char *in, int len, char *out, int outcap, char *mark);

void pd_gfx_init(void);
void pd_gfx_shutdown(void);
void pd_audio_init(void);
void pd_audio_shutdown(void);
void pd_show_error(const char *msg);

void pd_autorun_load(void);
int pd_autorun_step(void);

#endif
