/* TEST ONLY: one engine through what FM1EXXLSAMPLE does with it, without the screen/surface/sound devices.
 * Boots it, runs 1 s, plays keys (pads in KEYS mode) for 1.5 s, presses PLAY (pad 15 in BUTTONS mode) and runs 2 s,
 * turns K1 (KNOB 1) and SELECT, then saves its memory. One line of results:
 *   slug boot=ok|FAIL screen=drawn|blank keys_rms=dB play_rms=dB cpu_us_per_block=N labels=yes|no save=ok|no dead=0|1 */
#include <math.h>
#include <time.h>
#include <stdlib.h>
#include "fw.h"
static double now() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
static double blocks(Fw &f, int n, double *cpu) {
    double s = 0; double t0 = now();
    for (int i = 0; i < n && !f.dead(); i++) {
        f.block();
        const int16_t *a = f.audio();
        for (int k = 0; k < 256; k++) s += (double)a[k] * a[k];
    }
    if (cpu) *cpu += now() - t0;
    return s / (n * 256.0);
}
static const char *db(double ms) { static char b[4][16]; static int i; i = (i + 1) & 3; snprintf(b[i], 16, "%.1f", ms > 0 ? 10 * log10(ms / (32768.0 * 32768.0)) : -999.0); return b[i]; }
int main(int c, char **v) {
    const char *slug = c > 2 ? v[2] : v[1];
    Fw f;
    if (!f.open(v[1]) || !f.boot(nullptr, 0)) { printf("%s boot=FAIL err=\"%s\"\n", slug, f.err); return 1; }
    const int SEC = 345;   /* 128-frame blocks per second at 44.1 kHz */
    double cpu = 0;
    blocks(f, SEC, nullptr);   /* start-up, not timed */
    double cpu0 = cpu;
    blocks(f, SEC / 2, &cpu);
    static uint16_t lcd[FW_LCD_PX];
    f.lcd(lcd);
    bool drawn = false;
    for (int i = 1; i < FW_LCD_PX && !drawn; i++) if (lcd[i] != lcd[0]) drawn = true;
    /* keys: a few notes like a player on the pads */
    double keys = 0;
    const int notes[] = {7, 11, 14, 19};
    for (int n : notes) { f.key(n, true); keys += blocks(f, SEC / 4, &cpu); f.key(n, false); keys += blocks(f, SEC / 8, &cpu); }
    keys /= 8;
    /* the same notes as MIDI (channel 1, as FM1EXXL's pads send them) */
    double mid = 0;
    const int mnotes[] = {48, 55, 60, 67};
    for (int n : mnotes) {
        f.midi_packet(0x9u | 0x90u << 8 | (uint32_t)n << 16 | 100u << 24); mid += blocks(f, SEC / 4, &cpu);
        f.midi_packet(0x8u | 0x80u << 8 | (uint32_t)n << 16); mid += blocks(f, SEC / 8, &cpu);
    }
    mid /= 8;
    /* PLAY (sequencers, drum machines) */
    f.button(12, true); blocks(f, 10, &cpu); f.button(12, false);
    double play = blocks(f, SEC * 2, &cpu);
    f.button(12, true); blocks(f, 10, &cpu); f.button(12, false);
    f.turn(3, 5); f.turn(0, 1); blocks(f, 20, &cpu);
    if (getenv("DUMP")) {   /* the screen after PLAY, for picking pictures */
        f.lcd(lcd); char fn[256]; snprintf(fn, sizeof fn, "%s/%s.raw", getenv("DUMP"), slug);
        FILE *o = fopen(fn, "wb"); if (o) { fwrite(lcd, 2, FW_LCD_PX, o); fclose(o); }
    }
    char l[24]; bool lab = false;
    for (int r = 0; r < 7; r++) { f.label(r, l, sizeof l); if (l[0]) lab = true; }
    uint8_t *b; uint32_t n; bool saved = f.flash_copy(&b, &n); if (saved) free(b);
    const int timed = SEC / 2 + 8 * (SEC / 4 + SEC / 8) + 20 + SEC * 2 + 20 + 20;
    printf("%s boot=ok screen=%s keys_db=%s midi_db=%s play_db=%s qemu_us_per_block=%.0f labels=%s save=%s dead=%d\n", slug,
           drawn ? "drawn" : "blank", db(keys), db(mid), db(play), (cpu - cpu0) * 1e6 / timed, lab ? "yes" : "no", saved ? "ok" : "no", f.dead() ? 1 : 0);
    return 0;
}
