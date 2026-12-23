/* test_settled.c: the settled lattice, its lanes, its seal and the unlogged entity exchange.
 *
 *   settled   samples of an external law, frames of random sparse change: every observer equals its sample, every count,
 *             record, seal and envelope holds at every frame, the span of every row is what changed in it, and an
 *             unchanged surface costs 0 writes
 *   way back  the same frames in reverse: each gives the seal it gave on the way out
 *   coded     the same samples shown as they are: the present buffer is their upper eight bits
 *   lanes     the same frames dealt to 1 to 6 lanes: the pixels are those of the whole and the sums of the lanes add to
 *             the sum of the whole
 *   entity    1,000,000 random entities in and out leave every accumulator byte as it was
 *   faults    single flipped bits anywhere in the observers are refused by the count of their row and by the seal, and a
 *             dropped plate term by the bytes
 */
#include "../native/liquidlight_core.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint64_t sm(uint64_t *s) { uint64_t z = (*s += UINT64_C(0x9E3779B97F4A7C15)); z = (z ^ (z >> 30)) * UINT64_C(0xBF58476D1CE4E5B9); z = (z ^ (z >> 27)) * UINT64_C(0x94D049BB133111EB); return z ^ (z >> 31); }
static uint64_t fnv(const void *p, uint64_t n) { const uint8_t *b = (const uint8_t *)p; uint64_t h = UINT64_C(1469598103934665603); for (uint64_t i = 0; i < n; i++) { h ^= b[i]; h *= UINT64_C(1099511628211); } return h; }
static int fails;
static void check(const char *name, int ok) { printf("%s %s\n", ok ? "pass" : "FAIL", name); if (!ok) fails++; }

enum { W = 509, H = 387, FRAMES = 24, LANES = 6 };
static uint32_t world[FRAMES + 1][W * H];

static void *mount(uint32_t lane, uint32_t lanes, uint32_t flags, uint64_t *bytes) {
    LlConfig c; memset(&c, 0, sizeof c);
    c.width = W; c.height = H; c.flags = LL_CFG_SETTLED | LL_CFG_FRAMEBUFFER | flags; c.reserved = lane | (lanes << 8) | (4u << 16);
    *bytes = ll_arena_bytes(&c);
    void *a = aligned_alloc(16, (*bytes + 15u) & ~UINT64_C(15));
    if (!a || ll_init(a, *bytes, &c) != 0) { check("init", 0); exit(1); }
    return a;
}
/* the rows of a frame, whole or in two uneven runs */
static uint32_t settle(const uint32_t *samples, uint32_t cut) {
    uint32_t n = 0;
    ll_frame_begin(0);
    for (uint32_t y = 0; y < H; y++) {
        if (ll_settled_row(y) < 0) continue;
        const uint32_t *row = samples + (size_t)y * W, at = cut ? (cut * 37u + y * 11u) % W : W;
        n += ll_settle_run(0, y, at, row);
        if (at < W) n += ll_settle_run(at, y, W - at, row + at);
    }
    ll_frame_end();
    return n;
}
static int holds(void) { return ll_parity_scan() == 0 && ll_settled_seal() == 1 && ll_seal_audit() == 1 && ll_seal_verify_envelope() == 1; }

int main(void) {
    uint64_t s = 20261223u, whole[FRAMES + 1][2], pixels[FRAMES + 1], bytes;
    for (int i = 0; i < W * H; i++) world[0][i] = (uint32_t)sm(&s) & 0x3FFFFFFFu;
    for (int f = 1; f <= FRAMES; f++) {
        memcpy(world[f], world[f - 1], sizeof world[f]);
        for (int k = (int)(sm(&s) % (W * H / 3)); k > 0; k--) world[f][sm(&s) % (W * H)] = (uint32_t)sm(&s) & 0x3FFFFFFFu;
    }
    static uint8_t glass[FRAMES + 1][W * H * 4];
    for (uint32_t k = 1; k <= LANES; k++) {
        uint64_t sum[FRAMES + 1][2], arena = 0; memset(sum, 0, sizeof sum);
        int bad = 0;
        for (uint32_t lane = 0; lane < k; lane++) {
            void *a = mount(lane, k, 0, &bytes); arena += bytes;
            bad += ll_seal_audit() != 1;
            uint64_t out[FRAMES + 1][2];
            for (int f = 0; f <= FRAMES; f++) {
                uint32_t expect = 0;
                for (uint32_t y = 0; y < H; y++) if (ll_settled_row(y) >= 0) for (int x = 0; x < W; x++) expect += f == 0 || world[f][y * W + (uint32_t)x] != world[f - 1][y * W + (uint32_t)x];
                bad += settle(world[f], f & 1 ? (uint32_t)f : 0u) != expect;
                for (uint32_t y = 0; y < H; y++) {
                    const int32_t r = ll_settled_row(y);
                    if (r < 0) continue;
                    bad += (int)ll_settled_audit_row(y, world[f] + (size_t)y * W);
                    uint32_t lo = W, hi = 0, span[2] = { W, 0 };
                    for (uint32_t x = 0; x < W; x++) if (!f || world[f][y * W + x] != world[f - 1][y * W + x]) { if (lo == W) lo = x; hi = x + 1; }
                    bad += ll_settled_span(y, span) != (hi > 0) || span[0] != lo || span[1] != hi;
                    memcpy(glass[f] + (size_t)y * W * 4u, ll_framebuffer() + (size_t)r * W * 4u, (size_t)W * 4u);
                }
                bad += !holds();
                ll_settled_sum_add(sum[f], ll_frame_header()->sum_obs); memcpy(out[f], ll_frame_header()->sum_obs, 16);
            }
            if (k == 1) {
                check("an unchanged surface costs 0 writes", settle(world[FRAMES], 0) == 0 && ll_seal_audit() == 1);
                uint32_t wrong = 0;
                for (uint32_t y = 0; y < H; y++) for (uint32_t x = 0; x < W; x++) { uint32_t w[4]; wrong += ll_settled_words(x, y, w) != 1 || ((w[0] & LL_MANT_MASK) | (w[1] & 0x7Fu) << 23) != world[FRAMES][y * W + x]; }
                check("every record is written whole: its sample and its parity", wrong == 0);
                uint32_t *w = ll_observer_words(), caught = 0, counted = 0;
                for (int t = 0; t < 300; t++) {
                    const uint64_t r = sm(&s); const uint32_t at = (uint32_t)(r % (W * H)), bit = 1u << ((r >> 40) & 31u);
                    w[at] ^= bit; counted += ll_parity_scan() == 1; caught += ll_settled_seal() == 0 && ll_seal_audit() == 0; w[at] ^= bit;
                }
                check("fault: 300 single flipped bits, each in the count of its row", counted == 300);
                check("fault: and each refused by the seal", caught == 300 && ll_seal_audit() == 1);
            }
            int same = 1;
            for (int f = FRAMES; f >= 0; f--) { settle(world[f], (uint32_t)f); same &= holds() && memcmp(ll_frame_header()->sum_obs, out[f], 16) == 0; }
            if (k == 1) check("on the way back every frame gives the seal it gave on the way out", same);
            bad += !same;
            free(a);
        }
        for (int f = 0; f <= FRAMES; f++) {
            const uint64_t px = fnv(glass[f], sizeof glass[f]);
            if (k == 1) { memcpy(whole[f], sum[f], 16); pixels[f] = px; }
            else bad += px != pixels[f] || memcmp(whole[f], sum[f], 16) != 0;
        }
        char name[128];
        snprintf(name, sizeof name, "%u lane(s): observers equal samples, pixels and sums of the whole", k);
        check(name, bad == 0);
        printf("     arena %llu B, %.2f B per device pixel\n", (unsigned long long)arena, (double)arena / (W * H));
    }
    printf("     sum %016llx%016llx\n", (unsigned long long)whole[FRAMES][0], (unsigned long long)whole[FRAMES][1]);
    {
        void *a = mount(0, 1, LL_CFG_CODED, &bytes);
        settle(world[3], 5);
        const uint8_t *p = ll_framebuffer(); int bad = 0;
        for (int i = 0; i < W * H; i++) bad += p[4 * i] != ((world[3][i] >> 2) & 255u) || p[4 * i + 1] != ((world[3][i] >> 12) & 255u) || p[4 * i + 2] != ((world[3][i] >> 22) & 255u) || p[4 * i + 3] != 255u;
        check("coded samples are shown as they are", bad == 0 && ll_framebuffer_rebuild() == 0);
        bad = !holds();
        uint32_t n = settle(world[4], 0), expect = 0; for (int i = 0; i < W * H; i++) expect += world[4][i] != world[3][i];
        for (uint32_t y = 0; y < H; y++) bad += (int)ll_settled_audit_row(y, world[4] + (size_t)y * W);
        check("four at a time and one at a time are the same run", n == expect && bad == 0 && holds() && memcmp(ll_frame_header()->sum_obs, whole[4], 16) == 0);
        free(a);
    }
    {
        static uint32_t ten[FRAMES + 1][W * H], eight[FRAMES + 1][W * H]; uint64_t sums[FRAMES + 1][2]; int bad = 0;
        for (int f = 0; f <= FRAMES; f++) for (int i = 0; i < W * H; i++) {
            uint32_t a = 0, b = 0; for (int k = 0; k < 3; k++) { const uint32_t v = (world[f][i] >> (10 * k + 2)) & 255u; b |= v << (8 * k); a |= ((v << 2) | (v >> 6)) << (10 * k); }
            ten[f][i] = a; eight[f][i] = b | (uint32_t)i << 24;
        }
        void *a = mount(0, 1, LL_CFG_CODED, &bytes);
        for (int f = 0; f <= FRAMES; f++) { settle(ten[f], (uint32_t)f); bad += !holds(); memcpy(sums[f], ll_frame_header()->sum_obs, 16); memcpy(glass[f], ll_framebuffer(), sizeof glass[f]); }
        free(a); a = mount(0, 1, LL_CFG_BYTES, &bytes);
        for (int f = 0; f <= FRAMES; f++) { settle(eight[f], (uint32_t)(3 * f)); bad += !holds() || memcmp(sums[f], ll_frame_header()->sum_obs, 16) != 0 || memcmp(glass[f], ll_framebuffer(), sizeof glass[f]) != 0; }
        check("bytes: the pixels are the observers, with the seal of the samples they stand for", bad == 0);
        printf("     arena %llu B, %.2f B per device pixel\n", (unsigned long long)bytes, (double)bytes / (W * H));
        /* rows go from one holder to another: given up here they leave the seal, and written again they come back into it */
        uint64_t was[2]; memcpy(was, ll_frame_header()->sum_obs, 16);
        ll_settled_forget(64, 200); bad = ll_parity_scan() != 0 || ll_settled_seal() != 1;
        ll_frame_begin(0); for (uint32_t y = 64; y < 200; y++) bad += ll_settle_run(0, y, W, eight[FRAMES] + (size_t)y * W) != W; ll_frame_end();
        check("rows that are given up and written again bring the seal back", bad == 0 && holds() && memcmp(was, ll_frame_header()->sum_obs, 16) == 0);
        free(a);
    }
    {
        LlConfig c; memset(&c, 0, sizeof c);
        c.width = 480; c.height = 480; c.cell_shift = 3; c.plate_bits = 8; c.max_entities = 16; c.ring_bytes = 1u << 20;
        bytes = ll_arena_bytes(&c);
        void *a = aligned_alloc(16, bytes);
        ll_init(a, bytes, &c);
        uint64_t q = 7u;
        for (int i = 0; i < 500; i++) { const int32_t x = (int32_t)(sm(&q) % (480 << 8)), y = (int32_t)(sm(&q) % (300 << 8)), z = (int32_t)(sm(&q) % (300 << 8)); ll_exchange_entity(1, 1, x, y, z, 40u, 0, 0, +1); }
        const uint64_t n0 = ll_debug_bytes(0), n1 = ll_debug_bytes(1);
        uint8_t *k0 = malloc(n0), *k1 = malloc(n1);
        memcpy(k0, ll_debug_ptr(0), n0); memcpy(k1, ll_debug_ptr(1), n1);
        for (int sign = 1; sign >= -1; sign -= 2) {
            uint64_t t = 99u;
            for (int i = 0; i < 1000000; i++) {
                const uint64_t r = sm(&t), v = sm(&t);
                ll_exchange_entity((uint32_t)(r % 3u), (uint32_t)((r >> 8) % 4u), (int32_t)((r >> 16) % (480u << 8)), (int32_t)((r >> 40) % (320u << 8)),
                                   (int32_t)(v % (320u << 8)), 1u + (uint32_t)((v >> 24) % 120u), (uint32_t)((v >> 32) % LL_PHASE_M), (uint32_t)((r ^ v) % LL_PHASE_M), sign);
            }
        }
        check("1,000,000 entities in and out leave both accumulators bit for bit", memcmp(k0, ll_debug_ptr(0), n0) == 0 && memcmp(k1, ll_debug_ptr(1), n1) == 0);
        const uint32_t n = ll_frame_begin(0); for (uint32_t i = 0; i < n; i += 4096u) ll_observe_batch(i, 4096u); ll_frame_end();
        check("layer 2 equals its accumulators, audit 0", ll_verify_layer2() == 0 && ll_audit_rows(0, 480) == 0);
        ll_exchange_entity(1, 1, 200 << 8, 40 << 8, 100 << 8, 60u, 0, 0, +1);
        LlMaterial dark; memset(&dark, 0, sizeof dark); dark.tau[0] = dark.tau[1] = dark.tau[2] = 6u; dark.eta = 60u;
        ll_material_set(1, &dark);
        ll_exchange_entity(1, 1, 200 << 8, 40 << 8, 100 << 8, 60u, 0, 0, -1);
        check("fault: an inverse without the plate term is refused", memcmp(k1, ll_debug_ptr(1), n1) != 0);
        free(k0); free(k1); free(a);
    }
    printf("%s\n", fails ? "FAILED" : "all pass");
    return fails ? 1 : 0;
}
