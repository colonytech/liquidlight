#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* the core held to the law of the settled lattice. settled.inc is what glean prints for laws/settled.glean (make laws): each law
   out and its way back. the same samples go through the core's own ll_settle_run and through the law, frame after frame. every
   observer of the core is the observer of the law, the count of every row is the count the core keeps, and the core's own seal
   holds. the lattice of the core is also written out frame by frame, so the film the machine leaves can be held to it. */
#include "settled.inc"
#include "../native/liquidlight_core.c"

enum { W = 160, H = 90, FRAMES = 24 };

static uint64_t fnv64(uint64_t h, uint64_t v) {
    for (int i = 0; i < 8; i++) {
        h ^= (v >> (i * 8)) & 0xFFu;
        h *= 1099511628211ULL;
    }
    return h;
}

int main(int argc, char **argv) {
    LlConfig c;
    memset(&c, 0, sizeof c);
    c.width = W; c.height = H; c.flags = LL_CFG_SETTLED | LL_CFG_CODED; c.reserved = 0u | (1u << 8) | (4u << 16);     /* one lane, which holds the whole surface */
    const uint64_t bytes = ll_arena_bytes(&c);
    void *arena = aligned_alloc(16, (size_t)((bytes + 15u) & ~UINT64_C(15)));
    if (!arena || ll_init(arena, bytes, &c) != 0) return 1;

    static ll_settled w, nothing;
    static uint32_t row[W];
    FILE *out = argc > 1 ? fopen(argv[1], "wb") : NULL;
    if (argc > 1 && !out) return 1;
    uint64_t digest = 1469598103934665603ULL, woken = 0, slept = 0;

    for (int t = 0; t < FRAMES; t++) {
        ll_frame_begin(0);
        for (uint32_t y = 0; y < H; y++) {
            for (uint32_t x = 0; x < W; x++) row[x] = (uint32_t)sample(t, y, x);
            const uint32_t changed = ll_settle_run(0, y, W, row);
            woken += changed; slept += W - changed;
        }
        ll_frame_end();
        settle(&w, t);
        const uint32_t *obs = ll_observer_words();
        for (uint32_t y = 0; y < H; y++) {
            const int32_t at = ll_settled_row(y);
            if (at < 0) return 2;
            const uint32_t *p = obs + (size_t)at * W;
            uint32_t n = 0;
            for (uint32_t x = 0; x < W; x++) {
                if ((uint32_t)w.lattice[y][x] != p[x]) { fprintf(stderr, "frame %d: the observer at row %u column %u is not the law's\n", t, y, x); return 3; }
                n += p[x] * (x * LL_COLUMN + 1u);
            }
            if ((uint32_t)w.count[y] != n || G.row_count[at] != n) { fprintf(stderr, "frame %d: the count of row %u is not the law's\n", t, y); return 4; }
            if (out && fwrite(p, sizeof *p, W, out) != W) return 1;
            digest = fnv64(digest, n);
        }
        if (ll_settled_seal() != 1) return 5;
    }
    if (out && fclose(out)) return 1;

    for (int t = FRAMES - 1; t >= 0; t--) settle_back(&w, t);
    if (memcmp(&w, &nothing, sizeof w) != 0) return 6;

    printf("%zu bytes, liquidlight settled lattice on the light port: %d frames, %" PRIu64 " observers woken and %" PRIu64 " asleep, the law and the core hold the same, %016" PRIx64 ", returned\n",
           sizeof(ll_settled), FRAMES, woken, slept, digest);
    free(arena);
    return 0;
}
