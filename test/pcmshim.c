/* TEST ONLY (not shipped): stands in for the MPC Sample's I2S sound card inside the QEMU test, so FM1EXXLSAMPLE's own
 * PCM ioctl code runs unchanged. The "device" is a plain file: HW_PARAMS / SW_PARAMS / PREPARE are accepted (the
 * rate asked is logged), WRITEI_FRAMES appends the S32 stereo frames to the file and waits like a real card would
 * (real-time pacing), counting the periods that came late (the program could not keep up). */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/ioctl.h>
#include <sound/asound.h>

static int is_pcm(int fd) {
    char p[64], t[256]; snprintf(p, sizeof p, "/proc/self/fd/%d", fd);
    ssize_t n = readlink(p, t, sizeof t - 1); if (n <= 0) return 0; t[n] = 0;
    return strstr(t, "pcmC") && strstr(t, "D0p");
}
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
static unsigned rate = 44100;
static double t0 = -1; static unsigned long long frames; static unsigned long late, periods;
static FILE *lg;

int ioctl(int fd, unsigned long req, ...) {
    va_list ap; va_start(ap, req); void *arg = va_arg(ap, void *); va_end(ap);
    static int (*real)(int, unsigned long, ...);
    if (!real) real = (int (*)(int, unsigned long, ...))dlsym(RTLD_NEXT, "ioctl");
    if (!is_pcm(fd)) return real(fd, req, arg);
    if (!lg) lg = fopen(getenv("PCMSHIM_LOG") ? getenv("PCMSHIM_LOG") : "/tmp/pcmshim.log", "a");
    if (req == SNDRV_PCM_IOCTL_HW_PARAMS) {
        struct snd_pcm_hw_params *p = arg;
        rate = p->intervals[SNDRV_PCM_HW_PARAM_RATE - SNDRV_PCM_HW_PARAM_FIRST_INTERVAL].min;
        unsigned ch = p->intervals[SNDRV_PCM_HW_PARAM_CHANNELS - SNDRV_PCM_HW_PARAM_FIRST_INTERVAL].min;
        fprintf(lg, "HW_PARAMS rate %u channels %u\n", rate, ch); fflush(lg);
        return 0;
    }
    if (req == SNDRV_PCM_IOCTL_SW_PARAMS || req == SNDRV_PCM_IOCTL_PREPARE) return 0;
    if (req == SNDRV_PCM_IOCTL_WRITEI_FRAMES) {
        struct snd_xferi *x = arg;
        if (write(fd, x->buf, x->frames * 8) < 0) return -1;
        if (t0 < 0) t0 = now();
        frames += x->frames; periods++;
        double due = t0 + (double)frames / rate, t = now();
        if (t < due) { struct timespec s = {(time_t)(due - t), (long)((due - t - (time_t)(due - t)) * 1e9)}; nanosleep(&s, 0); }
        else if (t - due > 0.05) late++;
        if (periods % 430 == 0) { fprintf(lg, "%.1f s audio, %lu late periods of %lu\n", (double)frames / rate, late, periods); fflush(lg); }
        x->result = x->frames;
        return 0;
    }
    return 0;
}
