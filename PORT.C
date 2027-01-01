/* The port for scripts, "FSOUND": what other programs can ask for, through STREX. Places are frames, from 0.
 *   NEW    OPEN path    SAVE [path] (.WAV, .AVR, .AU, .RAW)      INFO: frames, rate, bits, channels
 *   SELECT from to | ALL | NONE       SELECTION: from and to       VALUE frame [channel]: -32768 to 32767      PEAK
 *   PLAY [LOOP]    STOP    POSITION: the frame that is heard, or -1
 *   CUT   COPY   PASTE   MIX   DELETE   CROP   UNDO   REDO
 *   GAIN percent   NORMALISE [percent]   FADE IN|OUT   SILENCE   REVERSE   ECHO ms percent   SMOOTH   CENTRE      for what is chosen, or all
 *   INSERT SILENCE|SINE|SQUARE|SAW|NOISE hertz ms
 *   CONVERT rate bits channels        RATE n: only the speed          ZOOM frames for one dot, or below 0 dots for one frame; ALL
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#include "FSOUND.H"
#include <strex.h>

static int is(const char *a, const char *b)
{
    return !stricmp(a, b);
}

static int numbers(char *p, long *v, int most)
{
    int n = 0;
    char *q;
    while (n < most)
    {
        v[n] = strtol(p, &q, 10);
        if (q == p)
        {
            break;
        }
        n++;
        p = q;
    }
    return n;
}

static long number(long n)
{
    char b[14];
    sprintf(b, "%ld", n);
    strex_result(b);
    return STREX_OK;
}

static void new_later(char *a)
{
    (void)a;
    doc_new(NULL);
}

static long memory(FORM *f, int ok)
{
    after(f);
    return ok ? STREX_OK : strex_fail("There is not enough memory.");
}

static long command(char *cmd, char *arg)
{
    static const char *const effects[] = { "GAIN", "FADE", "", "REVERSE", "ECHO", "SMOOTH", "CENTRE", "SILENCE", "NORMALISE" }, *const kinds[] = { "SILENCE", "SINE", "SQUARE", "SAW", "NOISE" };
    static long v[4];
    FORM *f = wave_top();
    WAVE *d;
    SOUND *s;
    int i, n;
    char b[80];
    if (is(cmd, "NEW"))
    {
        strex_later(new_later, "");
        return STREX_OK;
    }
    if (is(cmd, "OPEN"))
    {
        return !file_exists(arg) ? strex_fail("There is no such file.") : doc_open(NULL, arg) ? STREX_OK : strex_fail("It can't be opened.");
    }
    if (!f || !W_OF(f))
    {
        return STREX_UNKNOWN;
    }
    d = W_OF(f);
    s = d->s;
    n = numbers(arg, v, 4);
    if (is(cmd, "SAVE"))
    {
        if (!*arg)
        {
            arg = (char *)doc_path(f);
        }
        n = *arg && sound_save(s, arg);
        if (n)
        {
            share_changed(arg);
            doc_saved(f, arg);
        }
        return n ? STREX_OK : strex_fail("The file can't be written.");
    }
    if (is(cmd, "INFO"))
    {
        sprintf(b, "%ld %ld %d %d", s->frames, s->rate, s->bits, s->channels);
        strex_result(b);
        return STREX_OK;
    }
    if (is(cmd, "SELECT"))
    {
        if (is(arg, "ALL"))
        {
            choose(f, 0, s->frames, 0);
        }
        else if (is(arg, "NONE") || !*arg)
        {
            choose(f, d->a, d->a, 0);
        }
        else if (n < 1 || v[0] < 0 || (n > 1 && v[1] < v[0]) || v[n > 1] > s->frames)
        {
            return strex_fail("Two places in the sound are expected.");
        }
        else
        {
            choose(f, v[0], n > 1 ? v[1] : v[0], 1);
        }
        return STREX_OK;
    }
    if (is(cmd, "SELECTION"))
    {
        sprintf(b, "%ld %ld", d->a, d->b);
        strex_result(b);
        return STREX_OK;
    }
    if (is(cmd, "VALUE"))
    {
        return n < 1 || v[0] < 0 || v[0] >= s->frames ? strex_fail("There is no such place.") : number(sound_get(s, v[0], n > 1 && v[1] && s->channels == 2));
    }
    if (is(cmd, "PEAK"))
    {
        return number(d->a == d->b ? peak(s, 0, s->frames) : peak(s, d->a, d->b));
    }
    if (is(cmd, "PLAY"))
    {
        return play(f, is(arg, "LOOP") || over_and_over) ? STREX_OK : strex_fail(sound_can() ? "It can't be played now." : "This Atari can't play samples.");
    }
    if (is(cmd, "POSITION"))
    {
        return number(playing_at(f));
    }
    if (is(cmd, "ZOOM"))
    {
        zoom_to(f, is(arg, "ALL") ? 0x7fffffff : n ? v[0] : 1);
        return STREX_OK;
    }
    if (is(cmd, "COPY"))
    {
        return d->a == d->b ? strex_fail("Nothing is chosen.") : copy_part(d) ? STREX_OK : strex_fail("There is no clipboard, or it is full.");
    }
    if (is(cmd, "STOP"))
    {
        stop();
        return STREX_OK;
    }
    for (i = 0; i < 9 && !is(cmd, effects[i]); i++)
    {
    }
    if (i < 9)
    {
        if ((i == E_GAIN && (n != 1 || v[0] < 0 || v[0] > 5000)) || (i == E_ECHO && (n != 2 || v[0] < 1 || v[0] > 10000 || v[1] < 0 || v[1] > 100)) || (i == E_FADE_IN && !is(arg, "IN") && !is(arg, "OUT")) || (i == E_LOUDEST && n && (v[0] < 1 || v[0] > 100)))
        {
            return strex_fail("The words behind the command are not right.");
        }
        if (i == E_FADE_IN && is(arg, "OUT"))
        {
            i = E_FADE_OUT;
        }
        stop();
        return memory(f, effect(d, i, i == E_LOUDEST && !n ? 100 : v[0], v[1]));
    }
    if (is(cmd, "UNDO") || is(cmd, "REDO"))
    {
        stop();
        if (back(d, is(cmd, "REDO")))
        {
            after(f);
        }
        return STREX_OK;
    }
    if (is(cmd, "CUT") || is(cmd, "DELETE") || is(cmd, "CROP"))
    {
        long a = d->a;
        if (d->a == d->b)
        {
            return strex_fail("Nothing is chosen.");
        }
        stop();
        if (is(cmd, "CUT") && !copy_part(d))
        {
            return strex_fail("There is no clipboard, or it is full.");
        }
        if (is(cmd, "CROP"))
        {
            n = change(d, 0, s->frames, part_of(s, d->a, d->b));
            a = 0;
        }
        else
        {
            n = change(d, d->a, d->b, sound_new(0, s->rate, s->bits, s->channels));
        }
        d->a = d->b = a;
        return memory(f, n);
    }
    if (is(cmd, "PASTE") || is(cmd, "MIX"))
    {
        stop();
        n = paste_part(f, is(cmd, "MIX"));
        return n < 0 ? strex_fail("There is no sound in the clipboard.") : memory(f, n);
    }
    if (is(cmd, "INSERT"))
    {
        char *e = arg + strcspn(arg, " ");
        if (*e)
        {
            *e++ = 0;
        }
        for (i = 0; i < 5 && !is(arg, kinds[i]); i++)
        {
        }
        if (i == 5 || numbers(e, v, 2) != 2 || v[0] < 0 || v[0] > 50000 || v[1] < 1)
        {
            return strex_fail("SILENCE, SINE, SQUARE, SAW or NOISE, hertz and milliseconds are expected.");
        }
        stop();
        s = tone(s, i, v[0], v[1]);
        v[2] = s ? s->frames : 0;
        n = change(d, d->a, d->b, s);
        if (n)
        {
            d->b = d->a + v[2];
        }
        return memory(f, n);
    }
    if (is(cmd, "RATE"))
    {
        if (n != 1 || v[0] < 1000 || v[0] > 100000)
        {
            return strex_fail("1000 to 100000 is expected.");
        }
        stop();
        return memory(f, change(d, 0, 0, sound_new(0, v[0], s->bits, s->channels)));
    }
    if (is(cmd, "CONVERT"))
    {
        if (n < 1 || v[0] < 1000 || v[0] > 100000 || (n > 1 && v[1] != 8 && v[1] != 16) || (n > 2 && v[2] != 1 && v[2] != 2))
        {
            return strex_fail("A rate, 8 or 16 bits and 1 or 2 channels are expected.");
        }
        stop();
        d->a = d->b = 0;
        return memory(f, change(d, 0, s->frames, converted(s, v[0], n > 1 ? v[1] : s->bits, n > 2 ? v[2] : s->channels)));
    }
    return STREX_UNKNOWN;
}

void port_open(void)
{
    strex_open("FSOUND", command);
    share_listen(bring_in);
}
