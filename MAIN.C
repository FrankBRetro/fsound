/* FSound: the windows, the mouse, the menus.
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#include "FSOUND.H"

enum { B_PLAY, B_STOP, B_LOOP, B_GAP, B_IN, B_OUT, B_ALL, B_CHOSEN };
enum { RULER = 18 };
int over_and_over;
static FORM *player;                            /* the document that is heard */

FORM *wave_top(void)
{
    FORM *f = doc_top();
    return f ? f : doc_next(NULL);
}

/* ---- places ---- */

static long to_x(WAVE *d, long frame)
{
    return d->zoom > 0 ? frame / d->zoom : frame * -d->zoom;
}

static long to_frame(WAVE *d, long x)
{
    long f = d->zoom > 0 ? x * d->zoom : (x - d->zoom / 2) / -d->zoom;
    return f < 0 ? 0 : f > d->s->frames ? d->s->frames : f;
}

static char *seconds(WAVE *d, long frame, char *b)
{
    long r = d->s->rate, ms = frame / r * 1000 + frame % r * 1000 / r;
    sprintf(b, "%ld.%02ld", ms / 1000, ms % 1000 / 10);
    return b;
}

static void info(FORM *f)
{
    WAVE *d = W_OF(f);
    SOUND *s = d->s;
    CONTROL *c = form_control(f, "info");
    char b[80], x[16], y[16];
    if (player == f && sound_at() >= 0)
    {
        sprintf(b, "%s of %s s", seconds(d, d->shown < 0 ? 0 : d->shown, x), seconds(d, s->frames, y));
    }
    else if (d->b > d->a)
    {
        sprintf(b, "%s to %s s", seconds(d, d->a, x), seconds(d, d->b, y));
    }
    else
    {
        sprintf(b, "%s s, %ld Hz, %d %s", seconds(d, s->frames, x), s->rate, s->bits, s->channels == 2 ? "st." : "mono");
    }
    if (strcmp(ctl_text(c), b))
    {
        ctl_set_text(c, b);
    }
}

void size_wave(FORM *f)
{
    WAVE *d = W_OF(f);
    long x, y;
    int w, h;
    doc_area(f, &x, &y, &w, &h);
    doc_size(f, to_x(d, d->s->frames) + 4, h);
}

static long whole_zoom(FORM *f, long frames)
{
    long x, y;
    int w, h;
    doc_area(f, &x, &y, &w, &h);
    w = w < 40 ? 40 : w - 4;
    return frames > w ? (frames + w - 1) / w : frames > 0 && w / frames > 1 ? -(w / frames > 16 ? 16 : w / frames) : 1;
}

void zoom_to(FORM *f, long zoom)
{
    WAVE *d = W_OF(f);
    long most = whole_zoom(f, d->s->frames), x, y, at = d->a;
    int w, h;
    most = most < 1 ? 1 : most;
    zoom = zoom > most ? most : zoom < -16 ? -16 : zoom == 0 || zoom == -1 ? 1 : zoom;
    doc_area(f, &x, &y, &w, &h);
    if (d->a == d->b && (to_x(d, at) < x || to_x(d, at) > x + w))       /* what is in the middle now stays there */
    {
        at = to_frame(d, x + w / 2);
    }
    else
    {
        at = (d->a + d->b) / 2;
    }
    d->zoom = zoom;
    size_wave(f);
    x = to_x(d, at) - w / 2;
    doc_show(f, x < 0 ? 0 : x, 0, w, h);
    form_redraw(f);
}

/* the dots from one frame to another */
static void redraw_frames(FORM *f, long a, long b)
{
    WAVE *d = W_OF(f);
    long x = to_x(d, a) - 2, ax, ay;
    int w, h;
    doc_area(f, &ax, &ay, &w, &h);
    doc_redraw(f, x < 0 ? 0 : x, 0, to_x(d, b) - x + 3, h);
}

void choose(FORM *f, long a, long b, int show)
{
    WAVE *d = W_OF(f);
    long a0 = d->a, b0 = d->b, n = d->s->frames;
    a = a < 0 ? 0 : a > n ? n : a;
    b = b < a ? a : b > n ? n : b;
    if (a == a0 && b == b0)
    {
        return;
    }
    d->a = a;
    d->b = b;
    if (a == a0 && a != b && a0 != b0)          /* only one end has moved */
    {
        redraw_frames(f, b < b0 ? b : b0, b < b0 ? b0 : b);
    }
    else if (b == b0 && a != b && a0 != b0)
    {
        redraw_frames(f, a < a0 ? a : a0, a < a0 ? a0 : a);
    }
    else
    {
        redraw_frames(f, a0, b0);
        redraw_frames(f, a, b);
    }
    if (show)
    {
        long x, y;
        int w, h;
        doc_area(f, &x, &y, &w, &h);
        if (to_x(d, b) < x || to_x(d, a) > x + w)
        {
            doc_show(f, to_x(d, a), 0, 8, h);
        }
    }
    info(f);
}

void after(FORM *f)
{
    doc_changed(f);
    zoom_to(f, W_OF(f)->zoom);
    info(f);
}

/* ---- the document ---- */

void wave_open(FORM *f, CONTROL *c)
{
    static int first = 1;
    WAVE *d = calloc(1, sizeof *d);
    (void)c;
    if (d)
    {
        d->s = sound_new(0, setting_number("rate", 25033), (int)setting_number("bits", 8), (int)setting_number("channels", 1));
    }
    if (!d || !d->s)
    {
        free(d);
        doc_error(f, "There is not enough memory.");
        return;
    }
    d->zoom = 0;                                /* all of it, when there is a window */
    d->shown = -1;
    f->data = d;
    doc_step(f, 16, 16);
    if (first)
    {
        first = 0;
        port_open();
    }
}

void wave_close(FORM *f, CONTROL *c)
{
    WAVE *d = W_OF(f);
    (void)c;
    if (player == f)
    {
        stop();
        player = NULL;
    }
    if (d)
    {
        forget(d);
        sound_free(d->s);
        free(d);
        f->data = NULL;
    }
}

void wave_load(FORM *f, CONTROL *c)
{
    WAVE *d = W_OF(f);
    const char *p = doc_path(f), *e = strrchr(p, '.');
    SOUND *s = sound_load(p);
    (void)c;
    if (!s && e && (!stricmp(e, ".RAW") || !stricmp(e, ".SAM") || !stricmp(e, ".SPL") || !stricmp(e, ".SND")))
    {
        long size;                              /* only the values, and nobody knows how fast */
        char *b = file_read(p, &size);
        s = b ? sound_new(size, 12517, 8, 1) : NULL;
        if (s)
        {
            memcpy(s->data, b, size);
        }
        free(b);
    }
    if (!s)
    {
        doc_error(f, "It is not a sound that FSound knows, or the memory is not enough.");
        return;
    }
    sound_free(d->s);
    d->s = s;
}

void wave_save(FORM *f, CONTROL *c)
{
    (void)c;
    if (!sound_save(W_OF(f)->s, doc_path(f)))
    {
        doc_error(f, "Is the disk full or write-protected?");
    }
}

void wave_resize(FORM *f, CONTROL *c)
{
    WAVE *d = W_OF(f);
    long whole;
    (void)c;
    if (!d)
    {
        return;
    }
    whole = whole_zoom(f, d->s->frames);
    if (!d->zoom || d->zoom > whole)
    {
        d->zoom = whole;
    }
    size_wave(f);
    form_redraw(f);
    info(f);
}

/* ---- drawing ---- */

/* the highest and lowest value that a column of dots stands for; long ones are looked at in some places only */
static void column(const SOUND *s, int c, long a, long b, int *low, int *high)
{
    long n = b - a, step = n > 40 ? n / 40 : 1;
    int l = 32767, h = -32768, v;
    if (s->bits == 16)
    {
        const short *p = (short *)s->data + a * s->channels + c, *e = (short *)s->data + b * s->channels;
        step *= s->channels;
        for (; p < e; p += step)
        {
            v = *p;
            l = v < l ? v : l;
            h = v > h ? v : h;
        }
    }
    else
    {
        const signed char *p = (signed char *)s->data + a * s->channels + c, *e = (signed char *)s->data + b * s->channels;
        step *= s->channels;
        for (; p < e; p += step)
        {
            v = *p;
            l = v < l ? v : l;
            h = v > h ? v : h;
        }
        l *= 256;
        h *= 256;
    }
    *low = l;
    *high = h;
}

static void curve(WAVE *d, int c, int top, int high, int x0, int x1)
{
    static int p[256];
    SOUND *s = d->s;
    int n = 0, x, y, l, h, mid = top + high / 2, was = mid;
    if (d->zoom < 0)                            /* so close that each value can be seen */
    {
        long i = x0 / -d->zoom, e = x1 / -d->zoom + 2;
        e = e > s->frames ? s->frames : e;
        for (; i < e; i++)
        {
            x = (int)(i * -d->zoom);
            y = mid - (int)((long)sound_get(s, i, c) * (high - 2) >> 16);
            p[n++] = x;
            p[n++] = y;
            if (d->zoom <= -8)
            {
                draw_box(x - 1, y - 1, 3, 3);
            }
            if (n == 256)
            {
                draw_lines(128, p);
                p[0] = x;
                p[1] = y;
                n = 2;
            }
        }
        if (n > 2)
        {
            draw_lines(n / 2, p);
        }
        return;
    }
    for (x = x0 > 0 ? x0 - 1 : 0; x <= x1; x++)
    {
        long a = x * d->zoom, b = a + d->zoom;
        if (a >= s->frames)
        {
            break;
        }
        column(s, c, a, b > s->frames ? s->frames : b, &l, &h);
        l = mid - (int)((long)l * (high - 2) >> 16);
        h = mid - (int)((long)h * (high - 2) >> 16);
        if (abs(was - l) < abs(was - h))        /* up one column and down the next one */
        {
            y = l;
            l = h;
            h = y;
        }
        p[n++] = x;
        p[n++] = h;
        p[n++] = x;
        p[n++] = was = l;
        if (n > 252)
        {
            draw_lines(n / 2, p);
            p[0] = x;
            p[1] = l;
            n = 2;
        }
    }
    if (n > 2)
    {
        draw_lines(n / 2, p);
    }
}

static void ruler(WAVE *d, int x0, int x1)
{
    static const short steps[] = { 1, 2, 5, 10, 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 30000 };
    double dots = (d->zoom > 0 ? (double)d->s->rate / d->zoom : (double)d->s->rate * -d->zoom) / 1000;      /* for a thousandth of a second */
    int i, x, wide = draw_text_width("00.000") + 12;
    long k;
    char b[16];
    for (i = 0; i < 13 && steps[i] * dots < wide; i++)
    {
    }
    draw_color(BLACK);
    draw_line(x0, RULER - 1, x1, RULER - 1);
    for (k = (long)((x0 - wide) / (steps[i] * dots)), k = k < 0 ? 0 : k; ; k++)
    {
        double at = k * (double)steps[i];
        long ms = (long)at;
        x = (int)(at * dots + .5);
        if (x > x1 || at > 2e9)
        {
            break;
        }
        draw_line(x, RULER - 6, x, RULER - 1);
        if (steps[i] >= 1000)
        {
            sprintf(b, "%ld", ms / 1000);
        }
        else
        {
            sprintf(b, steps[i] >= 100 ? "%ld.%ld" : steps[i] >= 10 ? "%ld.%02ld" : "%ld.%03ld", ms / 1000, ms % 1000 / (steps[i] >= 100 ? 100 : steps[i] >= 10 ? 10 : 1));
        }
        draw_text(x + 3, 0, b);
    }
}

void wave_draw(FORM *f, CONTROL *c)
{
    WAVE *d = W_OF(f);
    SOUND *s = d->s;
    int x, y, w, h, i, high, many = draw_colours() >= 16, sa, sb, all;
    long ax, ay;
    int aw, ah;
    (void)c;
    if (!d->zoom)
    {
        d->zoom = whole_zoom(f, s->frames);
    }
    draw_area(&x, &y, &w, &h);
    doc_area(f, &ax, &ay, &aw, &ah);
    all = ah;
    ruler(d, x, x + w);
    high = (all - RULER) / s->channels;
    sa = (int)to_x(d, d->a);
    sb = (int)to_x(d, d->b);
    sa = sa < x ? x - 1 : sa;
    sb = sb > x + w ? x + w + 1 : sb;
    if (many && sb > sa && d->b > d->a)
    {
        draw_color(YELLOW);
        draw_box(sa, RULER, sb - sa, all - RULER);
    }
    for (i = 0; i < s->channels; i++)
    {
        int top = RULER + i * high;
        draw_color(many ? LIGHT_GREY : BLACK);
        draw_dash(many ? 0 : 2);
        draw_line(x, top + high / 2, x + w, top + high / 2);
        draw_dash(0);
        draw_color(BLACK);
        if (i)
        {
            draw_line(x, top, x + w, top);
        }
        draw_color(many ? BLUE : BLACK);
        curve(d, i, top, high, x, x + w);
    }
    if (d->a == d->b)
    {
        draw_color(many ? RED : BLACK);
        draw_line((int)to_x(d, d->a), RULER, (int)to_x(d, d->a), all);
    }
    else if (!many && sb > sa)
    {
        draw_invert(sa, RULER, sb - sa, all - RULER);
    }
    if (d->shown >= 0)
    {
        draw_color(many ? GREEN : BLACK);
        draw_line((int)to_x(d, d->shown), 0, (int)to_x(d, d->shown), all);
    }
}

/* ---- playing ---- */

static void show_place(FORM *f, long at)
{
    WAVE *d = W_OF(f);
    long was = d->shown, x, y;
    int w, h;
    if (at == was)
    {
        return;
    }
    d->shown = at;
    if (was >= 0)
    {
        redraw_frames(f, was, was);
    }
    if (at >= 0)
    {
        doc_area(f, &x, &y, &w, &h);
        if (to_x(d, at) < x || to_x(d, at) >= x + w)            /* the window follows */
        {
            doc_show(f, to_x(d, at), 0, w, h);
        }
        redraw_frames(f, at, at);
    }
    info(f);
}

static void tick(FORM *f, CONTROL *c)
{
    long at = sound_at();
    (void)f;
    (void)c;
    if (!player)
    {
        app_every(0, NULL);
    }
    else if (at < 0)
    {
        stop();
    }
    else
    {
        show_place(player, at);
    }
}

long playing_at(FORM *f)
{
    return f == player ? sound_at() : -1;
}

void stop(void)
{
    FORM *f = player;
    sound_stop();
    app_every(0, NULL);
    player = NULL;
    if (f)
    {
        show_place(f, -1);
        info(f);
    }
}

/* what is chosen, or from the cursor to the end */
int play(FORM *f, int again)
{
    WAVE *d = W_OF(f);
    long a = d->a, b = d->b;
    stop();
    if (a == b)
    {
        a = a >= d->s->frames ? 0 : a;
        b = d->s->frames;
    }
    if (!sound_play(d->s, a, b, again))
    {
        return 0;
    }
    player = f;
    app_every(100, tick);
    return 1;
}

static void play_or_say(FORM *f)
{
    if (W_OF(f)->s->frames && !play(f, over_and_over))
    {
        app_say(sound_can() ? "The sound can't be played now. Perhaps another program uses the sound chip." : "This Atari has no DMA sound: an STE, a TT or a Falcon can play samples.");
    }
}

static void loop(int on)
{
    FORM *f;
    over_and_over = on;
    menu_check(&menu_m_loop, on);
    for (f = doc_next(NULL); f; f = doc_next(f))
    {
        toolbar_press(form_control(f, "what"), B_LOOP, on);
    }
    if (player)
    {
        play(player, on);
    }
}

/* ---- the mouse and the keys ---- */

void wave_click(FORM *f, CONTROL *c)
{
    WAVE *d = W_OF(f);
    long at = to_frame(d, f->x), from = at, x, y, now;
    int w, h, near_a = labs(to_x(d, d->a) - f->x) < 4, near_b = labs(to_x(d, d->b) - f->x) < 4;
    (void)c;
    if (f->clicks > 1)
    {
        choose(f, 0, d->s->frames, 0);
        return;
    }
    if (_form_shift & 3)                        /* the nearer end goes there */
    {
        from = labs(at - d->a) < labs(at - d->b) ? d->b : d->a;
    }
    else if (d->a != d->b && (near_a || near_b))        /* one end is pulled */
    {
        from = near_a ? d->b : d->a;
    }
    choose(f, at < from ? at : from, at < from ? from : at, 0);
    wind_update(BEG_MCTRL);
    while (form_drag(f))
    {
        doc_area(f, &x, &y, &w, &h);
        if (f->x < x || f->x > x + w)
        {
            doc_show(f, f->x < 0 ? 0 : f->x, 0, 1, h);
        }
        now = to_frame(d, f->x);
        choose(f, now < from ? now : from, now < from ? from : now, 0);
    }
    wind_update(END_MCTRL);
}

void wave_key(FORM *f, CONTROL *c)
{
    WAVE *d = W_OF(f);
    int k = f->keycode & 255, scan = f->keycode >> 8 & 255;
    long step = d->zoom > 0 ? d->zoom * 4 : 1;
    (void)c;
    if (k == ' ')
    {
        if (player == f)
        {
            stop();
        }
        else
        {
            play_or_say(f);
        }
    }
    else if (k == 27)
    {
        if (player)
        {
            stop();
        }
        else
        {
            choose(f, d->a, d->a, 0);
        }
    }
    else if (k == 127 || k == 8)
    {
        m_delete(f, NULL);
    }
    else if (scan == 0x61)
    {
        m_undo(f, NULL);
    }
    else if (k == '+' || k == '-')
    {
        zoom_to(f, k == '+' ? (d->zoom > 1 ? d->zoom / 2 : d->zoom == 1 ? -2 : d->zoom * 2) : (d->zoom > 0 ? d->zoom * 2 : d->zoom / 2));
    }
    else if ((scan == 0x4b || scan == 0x4d) && _form_shift & 3)         /* the choice gets longer or shorter */
    {
        choose(f, d->a, scan == 0x4b ? d->b - step : d->b + step, 0);
    }
    else if (scan == 0x4b || scan == 0x4d)
    {
        long at = scan == 0x4b ? d->a - step : d->b + step;
        at = at < 0 ? 0 : at;
        choose(f, at, at, 1);
    }
    else if (scan == 0x47)
    {
        long at = _form_shift & 3 ? d->s->frames : 0;
        choose(f, at, at, 1);
    }
    else
    {
        return;
    }
    f->keycode = 0;
}

void on_bar(FORM *f, CONTROL *c)
{
    switch (ctl_value(c))
    {
        case B_PLAY: play_or_say(f); break;
        case B_STOP: stop(); break;
        case B_LOOP: loop(toolbar_down(c, B_LOOP)); break;
        case B_IN: m_in(f, c); break;
        case B_OUT: m_out(f, c); break;
        case B_ALL: m_whole(f, c); break;
        case B_CHOSEN: m_chosen(f, c); break;
    }
}

/* ---- the menus ---- */

#define PAGE FORM *p = wave_top(); WAVE *d = p ? W_OF(p) : NULL; (void)f; (void)c; if (!d) return
#define WORK PAGE; stop()

static void busy(int on)
{
    graf_mouse(on ? BUSYBEE : ARROW, NULL);
}

/* after something that needs memory */
static void done(FORM *p, int ok)
{
    busy(0);
    after(p);
    if (!ok)
    {
        app_say("There is not enough memory for that.");
    }
}

static void do_effect(int kind, long v, long w)
{
    FORM *p = wave_top();
    int ok;
    if (p && W_OF(p)->s->frames)
    {
        stop();
        busy(1);
        ok = effect(W_OF(p), kind, v, w);
        done(p, ok);
    }
}

void m_undo(FORM *f, CONTROL *c)
{
    WORK;
    if (back(d, 0))
    {
        after(p);
    }
}

void m_redo(FORM *f, CONTROL *c)
{
    WORK;
    if (back(d, 1))
    {
        after(p);
    }
}

int copy_part(WAVE *d)
{
    char b[150];
    SOUND *s;
    int ok;
    if (d->a == d->b || !clip_clear())
    {
        return 0;
    }
    s = part_of(d->s, d->a, d->b);
    ok = s && clip_path("WAV", b) && sound_save(s, b);
    sound_free(s);
    return ok;
}

int paste_part(FORM *p, int mixing)
{
    WAVE *d = W_OF(p);
    char b[150];
    SOUND *s, *n;
    long a = d->a;
    int ok;
    if (!clip_has("WAV"))
    {
        return -1;
    }
    s = sound_load(clip_path("WAV", b));
    if (!s)
    {
        return 0;
    }
    if (!d->s->frames)                          /* the first sound tells the kind */
    {
        ok = change(d, 0, 0, s);
        d->zoom = 0;
        zoom_to(p, 0x7fffffff);
    }
    else
    {
        if (s->rate != d->s->rate || s->bits != d->s->bits || s->channels != d->s->channels)
        {
            n = converted(s, d->s->rate, d->s->bits, d->s->channels);
            sound_free(s);
            s = n;
        }
        if (mixing)
        {
            ok = s && mix(d, s);
            sound_free(s);
            return ok;
        }
        a = d->a;
        n = s;
        ok = s ? 1 : 0;
        if (ok)
        {
            long frames = s->frames;
            ok = change(d, d->a, d->b, s);
            if (ok)
            {
                d->a = a;
                d->b = a + frames;
            }
        }
    }
    return ok;
}

static int copy_or_say(WAVE *d)
{
    int ok;
    if (d->a == d->b)
    {
        return 0;
    }
    busy(1);
    ok = copy_part(d);
    busy(0);
    if (!ok)
    {
        app_say("It can't be copied: there is no clipboard, or it is full.");
    }
    return ok;
}

void m_copy(FORM *f, CONTROL *c)
{
    PAGE;
    copy_or_say(d);
}

/* takes a part away */
static void drop_part(FORM *p, long a, long b)
{
    WAVE *d = W_OF(p);
    int ok = change(d, a, b, sound_new(0, d->s->rate, d->s->bits, d->s->channels));
    d->a = d->b = a;
    done(p, ok);
}

void m_cut(FORM *f, CONTROL *c)
{
    WORK;
    if (copy_or_say(d))
    {
        drop_part(p, d->a, d->b);
    }
}

static void paste(int mixing)
{
    FORM *p = wave_top();
    int ok;
    if (!p)
    {
        return;
    }
    stop();
    busy(1);
    ok = paste_part(p, mixing);
    busy(0);
    if (ok >= 0)
    {
        done(p, ok);
    }
}

void m_paste(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    paste(0);
}

void m_mix(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    paste(1);
}

void m_delete(FORM *f, CONTROL *c)
{
    WORK;
    if (d->a != d->b)
    {
        drop_part(p, d->a, d->b);
    }
}

void m_crop(FORM *f, CONTROL *c)
{
    SOUND *s;
    int ok;
    WORK;
    if (d->a != d->b)
    {
        s = part_of(d->s, d->a, d->b);
        ok = change(d, 0, d->s->frames, s);
        d->a = d->b = 0;
        done(p, ok);
        m_whole(NULL, NULL);
    }
}

void m_insert(FORM *f, CONTROL *c)
{
    static int what = T_SINE, hz = 440, ms = 1000;
    SOUND *s;
    long n;
    int ok;
    PAGE;
    ctl_set(&insert_what, what);
    ctl_set(&insert_hz, hz);
    ctl_set(&insert_ms, ms);
    if (!form_modal(&frm_insert))
    {
        return;
    }
    what = (int)ctl_value(&insert_what);
    hz = (int)ctl_value(&insert_hz);
    ms = (int)ctl_value(&insert_ms);
    stop();
    busy(1);
    s = tone(d->s, what, hz, ms);
    n = s ? s->frames : 0;
    ok = change(d, d->a, d->b, s);
    if (ok)
    {
        d->b = d->a + n;
    }
    done(p, ok);
    m_whole(NULL, NULL);
}

void m_all(FORM *f, CONTROL *c)
{
    PAGE;
    choose(p, 0, d->s->frames, 0);
}

void m_gain(FORM *f, CONTROL *c)
{
    static char b[8] = "150";
    PAGE;
    if (d->s->frames && app_ask("How loud, in percent? 100 is as it is now.", b, 6) && atoi(b) > 0)
    {
        do_effect(E_GAIN, atoi(b) > 5000 ? 5000 : atoi(b), 0);
    }
}

void m_loudest(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    do_effect(E_LOUDEST, 100, 0);
}

void m_fade_in(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    do_effect(E_FADE_IN, 0, 0);
}

void m_fade_out(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    do_effect(E_FADE_OUT, 0, 0);
}

void m_silence(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    do_effect(E_SILENCE, 0, 0);
}

void m_reverse(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    do_effect(E_REVERSE, 0, 0);
}

void m_smooth(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    do_effect(E_SMOOTH, 0, 0);
}

void m_centre(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    do_effect(E_CENTRE, 0, 0);
}

void m_echo(FORM *f, CONTROL *c)
{
    static int ms = 200, loud = 50;
    PAGE;
    ctl_set(&echo_ms, ms);
    ctl_set(&echo_loud, loud);
    if (d->s->frames && form_modal(&frm_echo))
    {
        ms = (int)ctl_value(&echo_ms);
        loud = (int)ctl_value(&echo_loud);
        do_effect(E_ECHO, ms, loud);
    }
}

void m_kind(FORM *f, CONTROL *c)
{
    char b[12];
    long rate;
    int bits, channels, ok;
    PAGE;
    sprintf(b, "%ld", d->s->rate);
    ctl_set_edit(&kind_rate, b);
    ctl_set(&kind_r8, d->s->bits == 8);
    ctl_set(&kind_r16, d->s->bits == 16);
    ctl_set(&kind_mono, d->s->channels == 1);
    ctl_set(&kind_stereo, d->s->channels == 2);
    ctl_set(&kind_only, 0);
    if (!form_modal(&frm_kind))
    {
        return;
    }
    rate = atol(ctl_text(&kind_rate));
    bits = ctl_value(&kind_r16) ? 16 : 8;
    channels = ctl_value(&kind_stereo) ? 2 : 1;
    if (rate < 1000 || rate > 100000)
    {
        app_say("1000 to 100000 frames a second are possible.");
        return;
    }
    stop();
    busy(1);
    if (ctl_value(&kind_only) && bits == d->s->bits && channels == d->s->channels)
    {
        ok = change(d, 0, 0, sound_new(0, rate, bits, channels));       /* nothing is put in, but the rate is new */
    }
    else
    {
        SOUND *s;
        long was = d->s->rate, a = d->a, b2 = d->b;
        s = converted(d->s, ctl_value(&kind_only) ? was : rate, bits, channels);
        if (s)
        {
            s->rate = rate;
        }
        ok = change(d, 0, d->s->frames, s);
        if (ok && !ctl_value(&kind_only))
        {
            d->a = (long)((double)a * rate / was);
            d->b = (long)((double)b2 * rate / was);
        }
    }
    set_setting_number("rate", rate);
    set_setting_number("bits", bits);
    set_setting_number("channels", channels);
    done(p, ok);
    m_whole(NULL, NULL);
}

void m_save_part(FORM *f, CONTROL *c)
{
    char q[140] = "PART.WAV";
    SOUND *s;
    int ok;
    PAGE;
    if (d->a == d->b)
    {
        app_say("Choose a part first: drag over it.");
        return;
    }
    if (file_pick(q, "Save the choice as", "*.WAV") && *file_name(q))
    {
        s = part_of(d->s, d->a, d->b);
        ok = s && sound_save(s, q);
        sound_free(s);
        share_changed(q);
        if (!ok)
        {
            app_say("It can't be saved. Is the disk full or write-protected?");
        }
    }
}

void m_play(FORM *f, CONTROL *c)
{
    PAGE;
    play_or_say(p);
}

void m_stop(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    stop();
}

void m_loop(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    loop(!over_and_over);
}

void m_in(FORM *f, CONTROL *c)
{
    PAGE;
    zoom_to(p, d->zoom > 1 ? d->zoom / 2 : d->zoom == 1 ? -2 : d->zoom * 2);
}

void m_out(FORM *f, CONTROL *c)
{
    PAGE;
    zoom_to(p, d->zoom > 0 ? d->zoom * 2 : d->zoom / 2);
}

void m_whole(FORM *f, CONTROL *c)
{
    PAGE;
    zoom_to(p, whole_zoom(p, d->s->frames));
}

void m_chosen(FORM *f, CONTROL *c)
{
    PAGE;
    if (d->a != d->b)
    {
        zoom_to(p, whole_zoom(p, d->b - d->a));
    }
}

/* ---- from other programs ---- */

void bring_in(const char *path)
{
    doc_open(NULL, path);
}

void wave_drop(FORM *f, CONTROL *c)
{
    const char *s = drop_text();
    char p[140];
    (void)f;
    (void)c;
    if (*drop_kind() == '.')
    {
        return;
    }
    while (*s)
    {
        int n = strcspn(s, "\n");
        if (n < 139)
        {
            sprintf(p, "%.*s", n, s);
            bring_in(p);
        }
        s += n;
        s += *s == '\n';
    }
}
