#include "fw.h"
int main(int c, char **v) {
    Fw f; if (!f.open(v[1]) || !f.boot(nullptr, 0)) { printf("fail %s\n", f.err); return 1; }
    printf("has LABEL %d EPOCH %d\n", f.api->has(FN_LABEL), f.api->has(FN_LABELS_EPOCH));
    for (int t = 0; t < 6; t++) {
        for (int i = 0; i < 400; i++) f.block();
        printf("t%d epoch %d:", t, f.labels_epoch());
        for (int r = 0; r < 7; r++) { char l[24]; f.label(r, l, sizeof l); int p = f.call(FN_LABEL, r); printf(" [%d:%s p=%d]", r, l, p); }
        printf("\n");
        if (t == 1) { f.button(4, true); for (int i = 0; i < 30; i++) f.block(); f.button(4, false); } if (t == 3) { f.button(2, true); for (int i = 0; i < 30; i++) f.block(); f.button(2, false); }
    }
}
