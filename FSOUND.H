/* FSound, a sample editor for the Atari.
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#ifndef FSOUND_H
#define FSOUND_H
#include "FORMS.H"
#include <formlow.h>
#include <doc.h>
#include <drag.h>
#include <draw.h>
#include <easy.h>
#include <folder.h>
#include <share.h>
#include <sound.h>
#include <toolbar.h>
#include <gem.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* One step back: a part of the sound was "now" frames long, and was this before. If the kind of sound was changed, it is all of it */
typedef struct STEP
{
    long from, now;
    SOUND *was;
} STEP;
enum { STEPS = 10 };
typedef struct WAVE
{
    SOUND *s;
    long a, b;                                  /* what is chosen, from a to before b; if they are the same the place where things go in */
    long zoom;                                  /* frames for one dot; or, below 0, dots for one frame */
    long shown;                                 /* the place that is heard, as it is drawn; -1: none */
    STEP undo[STEPS], redo[STEPS];
    int nundo, nredo;
} WAVE;
#define W_OF(f) ((WAVE *)(f)->data)
enum { BLOCK = 512 };                           /* what is worked on in one go */

/* EDIT.C */
void   get_block(const SOUND *s, long from, int channel, short *b, int n);
void   put_block(SOUND *s, long from, int channel, const short *b, int n);
long   frame_size(const SOUND *s);
SOUND *part_of(const SOUND *s, long from, long to);                           /* NULL: no memory */
SOUND *converted(const SOUND *s, long rate, int bits, int channels);
int    change(WAVE *d, long from, long to, SOUND *piece);                     /* the piece is there instead. It belongs to the document then. 0: no memory, nothing done */
int    keep(WAVE *d, long from, long to);                                     /* for Undo, before this part is changed where it is */
int    back(WAVE *d, int redo);
void   forget(WAVE *d);
enum { E_GAIN, E_FADE_IN, E_FADE_OUT, E_REVERSE, E_ECHO, E_SMOOTH, E_CENTRE, E_SILENCE, E_LOUDEST };
int    effect(WAVE *d, int kind, long v, long w);                             /* on what is chosen, or all. GAIN: percent; ECHO: thousandths of a second, percent; LOUDEST: percent */
int    peak(const SOUND *s, long from, long to);                              /* 0 to 32768 */
int    mix(WAVE *d, const SOUND *with);                                       /* at a */
enum { T_SILENCE, T_SINE, T_SQUARE, T_SAW, T_NOISE };
SOUND *tone(const SOUND *like, int kind, long hz, long ms);

/* MAIN.C */
FORM *wave_top(void);
void  after(FORM *f);                           /* the sound was changed */
void  size_wave(FORM *f);
void  zoom_to(FORM *f, long zoom);
void  choose(FORM *f, long a, long b, int show);
int   play(FORM *f, int again);
void  stop(void);
long  playing_at(FORM *f);                      /* -1: it is silent */
int   copy_part(WAVE *d);
int   paste_part(FORM *f, int mixing);          /* 1 done, 0 no memory, -1 nothing there */
void  bring_in(const char *path);
extern int over_and_over;

/* PORT.C */
void port_open(void);
#endif
