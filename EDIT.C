/* FSound: what can be done with a sound.
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#include "FSOUND.H"

static short buf[BLOCK], buf2[BLOCK];

/* n values of one channel, always as 16 bits */
void get_block(const SOUND *s, long from, int channel, short *b, int n)
{
    int step = s->channels;
    if (s->bits == 16)
    {
        const short *p = (short *)s->data + from * step + channel;
        while (n--)
        {
            *b++ = *p;
            p += step;
        }
    }
    else
    {
        const signed char *p = (signed char *)s->data + from * step + channel;
        while (n--)
        {
            *b++ = *p << 8;
            p += step;
        }
    }
}

void put_block(SOUND *s, long from, int channel, const short *b, int n)
{
    int step = s->channels;
    if (s->bits == 16)
    {
        short *p = (short *)s->data + from * step + channel;
        while (n--)
        {
            *p = *b++;
            p += step;
        }
    }
    else
    {
        signed char *p = (signed char *)s->data + from * step + channel;
        while (n--)
        {
            int v = *b++;
            *p = v >= 32640 ? 127 : (v + 128) >> 8;
            p += step;
        }
    }
}

long frame_size(const SOUND *s)
{
    return s->bits / 8 * s->channels;
}

SOUND *part_of(const SOUND *s, long from, long to)
{
    SOUND *n = sound_new(to - from, s->rate, s->bits, s->channels);
    if (n)
    {
        memcpy(n->data, (char *)s->data + from * frame_size(s), (to - from) * frame_size(s));
    }
    return n;
}

static int clip(long v)
{
    return v > 32767 ? 32767 : v < -32768 ? -32768 : (int)v;
}

SOUND *converted(const SOUND *s, long rate, int bits, int channels)
{
    double each = (double)s->rate / rate;
    long whole = (long)each, frames = rate == s->rate ? s->frames : (long)(s->frames / each + .5), i, at = 0, k;
    unsigned long part = 0, more = (unsigned long)((each - whole) * 65536. + .5);
    SOUND *n = sound_new(frames, rate, bits, channels);
    int c, m;
    if (!n)
    {
        return NULL;
    }
    for (i = 0; i < frames; i += m)
    {
        long at0 = at;
        unsigned long part0 = part;
        m = frames - i > BLOCK ? BLOCK : (int)(frames - i);
        for (c = 0; c < channels; c++)
        {
            int both = s->channels == 2 && channels == 1, from = s->channels == 2 ? c : 0;
            at = at0;
            part = part0;
            if (rate == s->rate)
            {
                get_block(s, i, from, buf, m);
                if (both)
                {
                    get_block(s, i, 1, buf2, m);
                    for (k = 0; k < m; k++)
                    {
                        buf[k] = (buf[k] + buf2[k]) >> 1;
                    }
                }
                put_block(n, i, c, buf, m);
                continue;
            }
            for (k = 0; k < m; k++)
            {
                long v = 0, j, count = whole > 1 ? whole > 8 ? 8 : whole : 1;
                int e;
                for (e = 0; e <= both; e++)
                {
                    int ch = both ? e : from;
                    if (whole > 1)              /* much slower: the middle of what is left out */
                    {
                        for (j = 0; j < count; j++)
                        {
                            long p = at + (whole > 8 ? j * whole / 8 : j);
                            v += sound_get(s, p < s->frames ? p : s->frames - 1, ch);
                        }
                    }
                    else                        /* between two values */
                    {
                        long p = at < s->frames ? at : s->frames - 1, q = p + 1 < s->frames ? p + 1 : p, l = sound_get(s, p, ch);
                        v += l + ((sound_get(s, q, ch) - l) * (long)(part >> 1) >> 15);
                    }
                }
                buf[k] = v / (count << both);
                at += whole;
                part += more;
                if (part > 65535)
                {
                    part -= 65536;
                    at++;
                }
            }
            put_block(n, i, c, buf, m);
        }
    }
    return n;
}

/* ---- Undo ---- */

static void step_free(STEP *t)
{
    sound_free(t->was);
    t->was = NULL;
}

static void push(STEP *list, int *n, STEP *t)
{
    if (*n == STEPS)
    {
        step_free(&list[0]);
        memmove(list, list + 1, (STEPS - 1) * sizeof *list);
        --*n;
    }
    list[(*n)++] = *t;
}

static void empty(STEP *list, int *n)
{
    while (*n)
    {
        step_free(&list[--*n]);
    }
}

void forget(WAVE *d)
{
    empty(d->undo, &d->nundo);
    empty(d->redo, &d->nredo);
}

/* the oldest steps go if all of them need too much memory */
static void limit(WAVE *d)
{
    long all = 0, most = setting_number("undo.kb", 2048) * 1024;
    int i;
    for (i = d->nundo - 1; i >= 0; i--)
    {
        all += d->undo[i].was->frames * frame_size(d->undo[i].was);
        if (all > most && i < d->nundo - 1)
        {
            int k;
            for (k = 0; k <= i; k++)
            {
                step_free(&d->undo[k]);
            }
            memmove(d->undo, d->undo + i + 1, (d->nundo - i - 1) * sizeof(STEP));
            d->nundo -= i + 1;
            return;
        }
    }
}

/* puts the piece in, and gives what was there. NULL: no memory */
static SOUND *swap(WAVE *d, long from, long to, SOUND *piece)
{
    SOUND *s = d->s, *was;
    long size = frame_size(s), more = piece->frames - (to - from), tail = s->frames - to;
    if (piece->bits != s->bits || piece->channels != s->channels || (!from && to == s->frames))
    {
        d->s = piece;                           /* all of it */
        return s;
    }
    was = part_of(s, from, to);
    if (!was)
    {
        return NULL;
    }
    if (more > 0)
    {
        void *n = realloc(s->data, (s->frames + more) * size + 4);
        if (!n)
        {
            sound_free(was);
            return NULL;
        }
        s->data = n;
    }
    memmove((char *)s->data + (from + piece->frames) * size, (char *)s->data + to * size, tail * size);
    memcpy((char *)s->data + from * size, piece->data, piece->frames * size);
    s->frames += more;
    if (more < 0)
    {
        void *n = realloc(s->data, s->frames * size + 4);
        s->data = n ? n : s->data;
    }
    s->rate = piece->rate;
    sound_free(piece);
    return was;
}

static void bounds(WAVE *d)
{
    d->a = d->a < 0 ? 0 : d->a > d->s->frames ? d->s->frames : d->a;
    d->b = d->b < d->a ? d->a : d->b > d->s->frames ? d->s->frames : d->b;
}

int change(WAVE *d, long from, long to, SOUND *piece)
{
    STEP t;
    if (!piece)
    {
        return 0;
    }
    t.from = from;
    t.now = piece->frames;
    t.was = swap(d, from, to, piece);
    if (!t.was)
    {
        forget(d);                              /* perhaps it goes without the steps that are kept */
        t.was = swap(d, from, to, piece);
        if (!t.was)
        {
            sound_free(piece);
            return 0;
        }
    }
    empty(d->redo, &d->nredo);
    push(d->undo, &d->nundo, &t);
    limit(d);
    bounds(d);
    return 1;
}

int keep(WAVE *d, long from, long to)
{
    STEP t;
    t.from = from;
    t.now = to - from;
    t.was = part_of(d->s, from, to);
    if (!t.was)
    {
        forget(d);
        t.was = part_of(d->s, from, to);
        if (!t.was)
        {
            return 0;
        }
    }
    empty(d->redo, &d->nredo);
    push(d->undo, &d->nundo, &t);
    limit(d);
    return 1;
}

int back(WAVE *d, int redo)
{
    STEP t, u;
    if (redo ? !d->nredo : !d->nundo)
    {
        return 0;
    }
    t = redo ? d->redo[--d->nredo] : d->undo[--d->nundo];
    u.from = t.from;
    u.now = t.was->frames;
    u.was = swap(d, t.from, t.from + t.now, t.was);
    if (!u.was)
    {
        push(redo ? d->redo : d->undo, redo ? &d->nredo : &d->nundo, &t);
        return 0;
    }
    push(redo ? d->undo : d->redo, redo ? &d->nundo : &d->nredo, &u);
    d->a = t.from;
    d->b = t.from + u.now;
    bounds(d);
    return 1;
}

/* ---- effects ---- */

int peak(const SOUND *s, long from, long to)
{
    int c, m, k, most = 0;
    for (; from < to; from += m)
    {
        m = to - from > BLOCK ? BLOCK : (int)(to - from);
        for (c = 0; c < s->channels; c++)
        {
            get_block(s, from, c, buf, m);
            for (k = 0; k < m; k++)
            {
                int v = buf[k] < 0 ? -buf[k] : buf[k];
                most = v > most ? v : most;
            }
        }
    }
    return most;
}

static void reverse(SOUND *s, long a, long b)
{
    int c, k, m;
    while (b - a > 1)
    {
        m = (b - a) / 2 > BLOCK ? BLOCK : (int)((b - a) / 2);
        for (c = 0; c < s->channels; c++)
        {
            get_block(s, a, c, buf, m);
            get_block(s, b - m, c, buf2, m);
            for (k = 0; k < m; k++)
            {
                short t = buf[k];
                buf[k] = buf2[m - 1 - k];
                buf2[m - 1 - k] = t;
            }
            put_block(s, a, c, buf, m);
            put_block(s, b - m, c, buf2, m);
        }
        a += m;
        b -= m;
    }
}

/* the middle of all values: a sound that is not around 0 clicks when it begins and ends */
static long middle(const SOUND *s, int c, long a, long b)
{
    double all = 0;
    long i;
    int m, k;
    for (i = a; i < b; i += m)
    {
        long sum = 0;
        m = b - i > BLOCK ? BLOCK : (int)(b - i);
        get_block(s, i, c, buf, m);
        for (k = 0; k < m; k++)
        {
            sum += buf[k];
        }
        all += sum;
    }
    all /= b - a;
    return (long)(all < 0 ? all - .5 : all + .5);
}

int effect(WAVE *d, int kind, long v, long w)
{
    SOUND *s = d->s;
    long a = d->a, b = d->b, i, n, gap = 0, mid[2] = { 0, 0 }, last[2] = { 0, 0 };
    int c, m, k;
    if (a == b)
    {
        a = 0;
        b = s->frames;
    }
    n = b - a;
    if (!n)
    {
        return 1;
    }
    if (kind == E_LOUDEST)
    {
        k = peak(s, a, b);
        if (!k)
        {
            return 1;
        }
        v = v * 32700L / k;                     /* percent */
        kind = E_GAIN;
    }
    if (kind == E_ECHO)                         /* the end of the sound gets longer if all of it has the echo */
    {
        gap = v * (s->rate / 10) / 100;
        gap = gap < 1 ? 1 : gap;
        if (b == s->frames)
        {
            SOUND *more = sound_new(n + 3 * gap, s->rate, s->bits, s->channels);
            if (!more)
            {
                return 0;
            }
            memcpy(more->data, (char *)s->data + a * frame_size(s), n * frame_size(s));
            if (!change(d, a, b, more))
            {
                return 0;
            }
            s = d->s;
            b += 3 * gap;
        }
        else if (!keep(d, a, b))
        {
            return 0;
        }
        for (i = a + gap; i < b; i += m)
        {
            m = b - i > BLOCK ? BLOCK : (int)(b - i);
            m = m > gap ? (int)gap : m;
            for (c = 0; c < s->channels; c++)
            {
                get_block(s, i, c, buf, m);
                get_block(s, i - gap, c, buf2, m);
                for (k = 0; k < m; k++)
                {
                    buf[k] = clip(buf[k] + buf2[k] * w / 100);
                }
                put_block(s, i, c, buf, m);
            }
        }
        return 1;
    }
    if (!keep(d, a, b))
    {
        return 0;
    }
    if (kind == E_REVERSE)
    {
        reverse(s, a, b);
        return 1;
    }
    if (kind == E_SILENCE)
    {
        memset((char *)s->data + a * frame_size(s), 0, n * frame_size(s));
        return 1;
    }
    if (kind == E_CENTRE)
    {
        for (c = 0; c < s->channels; c++)
        {
            mid[c] = middle(s, c, a, b);
        }
    }
    for (i = a; i < b; i += m)
    {
        long g0 = v * 256 / 100, g1 = g0;       /* 256 is as it was */
        m = b - i > BLOCK ? BLOCK : (int)(b - i);
        if (kind == E_FADE_IN || kind == E_FADE_OUT)
        {
            m = m > 128 ? 128 : m;
            g0 = (long)((double)(i - a) * 32768 / n);
            g1 = (long)((double)(i + m - a) * 32768 / n);
            if (kind == E_FADE_OUT)
            {
                g0 = 32768 - g0;
                g1 = 32768 - g1;
            }
        }
        for (c = 0; c < s->channels; c++)
        {
            get_block(s, i, c, buf, m);
            switch (kind)
            {
                case E_GAIN:
                    for (k = 0; k < m; k++)
                    {
                        buf[k] = clip(buf[k] * g0 >> 8);
                    }
                    break;
                case E_FADE_IN:
                case E_FADE_OUT:
                    for (k = 0; k < m; k++)
                    {
                        buf[k] = buf[k] * (g0 + ((g1 - g0) * k / m)) >> 15;
                    }
                    break;
                case E_CENTRE:
                    for (k = 0; k < m; k++)
                    {
                        buf[k] = clip(buf[k] - mid[c]);
                    }
                    break;
                case E_SMOOTH:                  /* the high tones get quieter */
                    for (k = 0; k < m; k++)
                    {
                        last[c] = (last[c] + buf[k]) >> 1;
                        buf[k] = last[c];
                    }
                    break;
            }
            put_block(s, i, c, buf, m);
        }
    }
    return 1;
}

int mix(WAVE *d, const SOUND *with)
{
    long from = d->a, to = from + with->frames, end = to > d->s->frames ? d->s->frames : to, i;
    SOUND *n = sound_new(with->frames, d->s->rate, d->s->bits, d->s->channels);
    int c, m, k;
    if (!n)
    {
        return 0;
    }
    memcpy(n->data, (char *)d->s->data + from * frame_size(d->s), (end - from) * frame_size(d->s));
    for (i = 0; i < n->frames; i += m)
    {
        m = n->frames - i > BLOCK ? BLOCK : (int)(n->frames - i);
        for (c = 0; c < n->channels; c++)
        {
            get_block(n, i, c, buf, m);
            get_block(with, i, c, buf2, m);
            for (k = 0; k < m; k++)
            {
                buf[k] = clip((long)buf[k] + buf2[k]);
            }
            put_block(n, i, c, buf, m);
        }
    }
    if (!change(d, from, end, n))
    {
        return 0;
    }
    d->a = from;
    d->b = to;
    return 1;
}

SOUND *tone(const SOUND *like, int kind, long hz, long ms)
{
    static short wave[256];
    static unsigned long dice = 1;
    long frames = (long)((double)ms * like->rate / 1000), i;
    unsigned long at = 0, step = (unsigned long)((double)hz * 65536. * 256. / like->rate);         /* 256 places in a wave, and 16 bits behind that */
    SOUND *n = sound_new(frames, like->rate, like->bits, like->channels);
    int c, m, k;
    if (!n || kind == T_SILENCE)
    {
        return n;
    }
    for (k = 0; k < 256; k++)
    {
        wave[k] = kind == T_SINE ? (short)(sin(k * 6.2831853 / 256) * 24000.) : kind == T_SQUARE ? (k < 128 ? 16000 : -16000) : (k - 128) * 160;
    }
    for (i = 0; i < frames; i += m)
    {
        m = frames - i > BLOCK ? BLOCK : (int)(frames - i);
        for (k = 0; k < m; k++)
        {
            if (kind == T_NOISE)
            {
                dice = dice * 1103515245UL + 12345;
                buf[k] = (short)(dice >> 16) / 2;
            }
            else
            {
                buf[k] = wave[at >> 16 & 255];
                at += step;
            }
        }
        for (c = 0; c < n->channels; c++)
        {
            put_block(n, i, c, buf, m);
        }
    }
    return n;
}
