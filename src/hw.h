/* FM1EXXLSAMPLE - the MPC Sample's hardware, as the mods for firmware 1.3.0.12 reach it (no Akai library, plain kernel calls):
 *
 *  - screen:   /dev/fb0, 320 x 240, one BGRX frame written at offset 0
 *  - controls: the raw MIDI port of the ALSA card "Surface" (/proc/asound/cards), the MPC's control surface
 *              pads = notes on channel 10, buttons = notes on channel 1, K1-K3 = CC 16-18, FADER = CC 20,
 *              encoder = CC 100 (1 = right, 127 = left), pad colours = F0 47 7F 5C 65 00 04 <pad> r g b F7
 *  - sound:    the ALSA card "I2S" (AK4558), device 0, S32_LE stereo, plain PCM ioctls
 *
 * The device facts (card names, messages, the frame format) are those documented and used by SampleBoot
 * (pxcm/SampleBoot, MIT, docs/TECHNICAL.md and src/sampleboot-ui.c) and by the MPC Sample emulator
 * (Phenix2417/mpc-sample-emulator, addon.c). Every path can be moved with an environment variable for testing. */
#pragma once
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>
#include <linux/fb.h>
#include <sound/asound.h>

static const char *env_or(const char *name, const char *def) { const char *e = getenv(name); return e && *e ? e : def; }

static double now_s() { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }

static FILE *g_log = stderr;
#define LOG(...) do { fprintf(g_log, "%9.3f ", now_s()); fprintf(g_log, __VA_ARGS__); fputc('\n', g_log); fflush(g_log); } while (0)

/* card number of the ALSA card whose id is want ("Surface", "I2S"), or -1 */
static int find_card(const char *want) {
    FILE *f = fopen(env_or("FM1EXXLSAMPLE_CARDS", "/proc/asound/cards"), "r");
    char line[256]; int card = -1;
    while (f && fgets(line, sizeof line, f)) {
        int n; char id[64];
        if (sscanf(line, " %d [%63[^]]", &n, id) == 2) {
            char *e = id + strlen(id); while (e > id && e[-1] == ' ') *--e = 0;
            if (!strcmp(id, want)) { card = n; break; }
        }
    }
    if (f) fclose(f);
    return card;
}

/* ------------------------------------------------------------------------------------------------- screen */
static const int SW = 320, SH = 240;
struct Screen {
    int fd = -1;
    uint32_t px[SW * SH];   /* 0x00RRGGBB = B, G, R, X in memory */
    bool open_() {
        const char *p = env_or("FM1EXXLSAMPLE_FB", "/dev/fb0");
        fd = ::open(p, O_RDWR | O_CLOEXEC);
        if (fd < 0) { LOG("screen: cannot open %s: %s", p, strerror(errno)); return false; }
        struct fb_var_screeninfo v;
        if (ioctl(fd, FBIOGET_VSCREENINFO, &v) == 0)
            LOG("screen: %s %ux%u %u bpp", p, v.xres, v.yres, v.bits_per_pixel);
        else
            LOG("screen: %s (no frame buffer info, writing 320x240 BGRX)", p);
        memset(px, 0, sizeof px);
        return true;
    }
    void show() { if (fd >= 0 && pwrite(fd, px, sizeof px, 0) < 0) LOG("screen: write: %s", strerror(errno)); }
};

/* ------------------------------------------------------------------------------------------------- surface */
struct Surface {
    int fd = -1;
    uint8_t run = 0, msg[3]; int need = 0, have = 0;
    bool in_sysex = false;
    bool open_() {
        int card = find_card("Surface");
        if (card < 0) { LOG("surface: card \"Surface\" not found"); return false; }
        char path[256];
        for (int dev = 0; dev < 8 && fd < 0; dev++) {
            snprintf(path, sizeof path, "%s/midiC%dD%d", env_or("FM1EXXLSAMPLE_SND", "/dev/snd"), card, dev);
            fd = ::open(path, O_RDWR | O_NONBLOCK | O_CLOEXEC);
        }
        if (fd < 0) { LOG("surface: cannot open the MIDI port of card %d: %s", card, strerror(errno)); return false; }
        struct termios t;   /* a test pseudo-terminal: raw bytes (the real port is not a terminal) */
        if (tcgetattr(fd, &t) == 0) { cfmakeraw(&t); tcsetattr(fd, TCSANOW, &t); }
        LOG("surface: %s", path);
        lights_off();
        static const uint8_t req[] = {0xF0, 0x47, 0x7F, 0x5C, 0x42, 0x00, 0x00, 0xF7};   /* position request: K1-K3, fader */
        send(req, sizeof req);
        return true;
    }
    void send(const uint8_t *b, size_t n) {
        size_t done = 0; double until = now_s() + 0.5;
        while (fd >= 0 && done < n) {
            ssize_t w = write(fd, b + done, n - done);
            if (w > 0) { done += (size_t)w; continue; }
            if (w < 0 && errno != EAGAIN && errno != EINTR) return;
            if (now_s() > until) return;
            struct pollfd p = {fd, POLLOUT, 0}; poll(&p, 1, 10);
        }
    }
    void pad_rgb(int pad, int r, int g, int b) {   /* pad 0-15, 16 = the fader light; 7-bit colour */
        const uint8_t m[] = {0xF0, 0x47, 0x7F, 0x5C, 0x65, 0x00, 0x04, (uint8_t)pad, (uint8_t)(r & 127), (uint8_t)(g & 127), (uint8_t)(b & 127), 0xF7};
        send(m, sizeof m);
    }
    void button_light(int note, int level) { const uint8_t m[] = {0xB0, (uint8_t)note, (uint8_t)level}; send(m, 3); }
    void lights_off() {
        for (int i = 0; i <= 16; i++) pad_rgb(i, 0, 0, 0);
        static const uint8_t buttons[] = {6, 7, 1, 0, 35, 9, 11, 75, 43, 74, 40, 36, 53, 73, 80, 81, 82};
        for (int cc = 57; cc <= 64; cc++) button_light(cc, 0);
        for (int cc = 83; cc <= 84; cc++) button_light(cc, 0);
        for (uint8_t b : buttons) button_light(b, 0);
    }
    /* reads what has arrived; calls on(status, d1, d2) for each note/CC message (SysEx skipped) */
    template <class F> void poll_in(F on) {
        if (fd < 0) return;
        uint8_t buf[256];
        for (;;) {
            ssize_t n = read(fd, buf, sizeof buf);
            if (n <= 0) return;
            for (ssize_t i = 0; i < n; i++) {
                uint8_t b = buf[i];
                if (b == 0xF0) { in_sysex = true; continue; }
                if (b == 0xF7) { in_sysex = false; continue; }
                if (b >= 0xF8) continue;           /* real time */
                if (b & 0x80) {
                    in_sysex = false;
                    run = b; have = 0;
                    const uint8_t hi = b & 0xF0;
                    need = (hi == 0xC0 || hi == 0xD0) ? 1 : (hi == 0xF0 ? 0 : 2);
                    continue;
                }
                if (in_sysex || !run || !need) continue;
                msg[have++] = b;
                if (have == need) { on(run, msg[0], need > 1 ? msg[1] : 0); have = 0; }
            }
        }
    }
};

/* ------------------------------------------------------------------------------------------------- sound */
struct Audio {
    int fd = -1;
    unsigned rate = 44100, period = 512;
    static void hw_mask(snd_pcm_hw_params *p, int n, unsigned bit) {
        snd_mask *m = &p->masks[n - SNDRV_PCM_HW_PARAM_FIRST_MASK];
        memset(m->bits, 0, sizeof m->bits); m->bits[bit >> 5] |= 1u << (bit & 31);
    }
    static void hw_int(snd_pcm_hw_params *p, int n, unsigned v) {
        snd_interval *i = &p->intervals[n - SNDRV_PCM_HW_PARAM_FIRST_INTERVAL];
        i->min = i->max = v; i->integer = 1;
    }
    bool try_rate(const char *path, unsigned r) {
        fd = ::open(path, O_WRONLY | O_CLOEXEC);
        if (fd < 0) { LOG("audio: cannot open %s: %s", path, strerror(errno)); return false; }
        snd_pcm_hw_params hp;
        memset(&hp, 0, sizeof hp);
        for (int n = 0; n <= SNDRV_PCM_HW_PARAM_LAST_MASK - SNDRV_PCM_HW_PARAM_FIRST_MASK; n++) memset(hp.masks[n].bits, 0xFF, sizeof hp.masks[n].bits);
        for (int n = 0; n <= SNDRV_PCM_HW_PARAM_LAST_INTERVAL - SNDRV_PCM_HW_PARAM_FIRST_INTERVAL; n++) { hp.intervals[n].min = 0; hp.intervals[n].max = ~0u; }
        hp.rmask = ~0u;
        hw_mask(&hp, SNDRV_PCM_HW_PARAM_ACCESS, SNDRV_PCM_ACCESS_RW_INTERLEAVED);
        hw_mask(&hp, SNDRV_PCM_HW_PARAM_FORMAT, SNDRV_PCM_FORMAT_S32_LE);
        hw_mask(&hp, SNDRV_PCM_HW_PARAM_SUBFORMAT, SNDRV_PCM_SUBFORMAT_STD);
        hw_int(&hp, SNDRV_PCM_HW_PARAM_SAMPLE_BITS, 32);
        hw_int(&hp, SNDRV_PCM_HW_PARAM_FRAME_BITS, 64);
        hw_int(&hp, SNDRV_PCM_HW_PARAM_CHANNELS, 2);
        hw_int(&hp, SNDRV_PCM_HW_PARAM_RATE, r);
        hw_int(&hp, SNDRV_PCM_HW_PARAM_PERIOD_SIZE, period);
        hw_int(&hp, SNDRV_PCM_HW_PARAM_PERIODS, 4);
        if (ioctl(fd, SNDRV_PCM_IOCTL_HW_PARAMS, &hp) < 0) { LOG("audio: %u Hz refused: %s", r, strerror(errno)); ::close(fd); fd = -1; return false; }
        snd_pcm_sw_params sp;
        memset(&sp, 0, sizeof sp);
        sp.tstamp_mode = SNDRV_PCM_TSTAMP_NONE;
        sp.period_step = 1;
        sp.avail_min = period;
        sp.start_threshold = period * 2;
        sp.stop_threshold = period * 4;
        sp.boundary = period * 4;
        while (sp.boundary * 2 <= 0x7FFFFFFFul - period * 4) sp.boundary *= 2;
        if (ioctl(fd, SNDRV_PCM_IOCTL_SW_PARAMS, &sp) < 0 || ioctl(fd, SNDRV_PCM_IOCTL_PREPARE) < 0) {
            LOG("audio: setup refused: %s", strerror(errno)); ::close(fd); fd = -1; return false;
        }
        rate = r;
        LOG("audio: %s, %u Hz, S32_LE stereo, period %u", path, rate, period);
        return true;
    }
    bool open_() {
        int card = find_card("I2S");
        if (card < 0) { LOG("audio: card \"I2S\" not found"); return false; }
        char path[256];
        snprintf(path, sizeof path, "%s/pcmC%dD0p", env_or("FM1EXXLSAMPLE_SND", "/dev/snd"), card);
        return try_rate(path, 44100) || try_rate(path, 48000);
    }
    /* frames x 2 x int32; blocks until the card took them */
    void write_frames(const int32_t *buf, unsigned frames) {
        if (fd < 0) return;
        unsigned done = 0;
        while (done < frames) {
            snd_xferi x; x.result = 0; x.buf = (void *)(buf + 2 * done); x.frames = frames - done;
            if (ioctl(fd, SNDRV_PCM_IOCTL_WRITEI_FRAMES, &x) < 0) {
                if (errno == EPIPE || errno == ESTRPIPE) { ioctl(fd, SNDRV_PCM_IOCTL_PREPARE); continue; }
                if (errno == EINTR || errno == EAGAIN) continue;
                LOG("audio: write: %s", strerror(errno)); return;
            }
            done += (unsigned)x.result;
        }
    }
};
