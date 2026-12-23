/* test_settled.c: the settled lattice, its lanes, its seal and the unlogged entity exchange.
 *
 *   settled   samples of an external law, frames of random sparse change: every observer equals its sample, parity,
 *             seal and envelope hold at every frame, and an unchanged surface costs 0 writes
 *   coded     the same samples shown as they are: the present buffer is their upper eight bits
 *   lanes     the same frames dealt to 1 to 6 lanes: the pixels are those of the whole and the sums of the lanes add to
 *             the sum of the whole
 *   entity    1,000,000 random entities in and out leave every accumulator byte as it was
 *   faults    single flipped bits anywhere in the observers are refused by the seal, a flipped payload bit by parity,
 *             and a dropped plate term by the bytes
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
    void *a = aligned_alloc(16, *bytes);
    if (!a || ll_init(a, *bytes, &c) != 0) { check("init", 0); exit(1); }
    return a;
}
static uint32_t settle(const uint32_t *samples) {
    uint32_t n = 0;
    ll_frame_begin(0);
    for (uint32_t y = 0; y < H; y++) if (ll_settled_row(y) >= 0) n += ll_settle_run(0, y, W, samples + (size_t)y * W);
    ll_frame_end();
    return n;
}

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
            for (int f = 0; f <= FRAMES; f++) {
                uint32_t expect = 0;
                for (uint32_t y = 0; y < H; y++) if (ll_settled_row(y) >= 0) for (int x = 0; x < W; x++) expect += f == 0 || world[f][y * W + (uint32_t)x] != world[f - 1][y * W + (uint32_t)x];
                bad += settle(world[f]) != expect;
                for (uint32_t y = 0; y < H; y++) {
                    const int32_t r = ll_settled_row(y);
                    if (r < 0) continue;
                    bad += (int)ll_settled_audit_row(y, world[f] + (size_t)y * W);
                    memcpy(glass[f] + (size_t)y * W * 4u, ll_framebuffer() + (size_t)r * W * 4u, (size_t)W * 4u);
                }
                bad += (int)ll_parity_scan() + (ll_seal_audit() != 1) + (ll_seal_verify_envelope() != 1);
                ll_settled_sum_add(sum[f], ll_frame_header()->sum_obs);
            }
            if (k == 1) {
                check("an unchanged surface costs 0 writes", settle(world[FRAMES]) == 0 && ll_seal_audit() == 1);
                uint32_t *w = ll_observer_words(), caught = 0;
                for (int t = 0; t < 300; t++) {
                    const uint64_t r = sm(&s); const uint32_t at = (uint32_t)(r % (W * H * 4u)), bit = 1u << ((r >> 40) & 31u);
                    w[at] ^= bit; caught += ll_seal_audit() == 0; w[at] ^= bit;
                }
                check("fault: 300 single flipped bits, each refused by the seal", caught == 300 && ll_seal_audit() == 1);
                w[4 * 7777 + 1] ^= 1u << 2;
                check("fault: one flipped payload bit is refused by parity", ll_parity_scan() == 1);
                w[4 * 7777 + 1] ^= 1u << 2;
            }
            free(a);
        }
        for (int f = 0; f <= FRAMES; f++) {
            const uint64_t px = fnv(glass[f], sizeof glass[f]);
            if (k == 1) { memcpy(whole[f], sum[f], 16); pixels[f] = px; }
            else bad += px != pixels[f] || memcmp(whole[f], sum[f], 16) != 0;
        }
        char name[128];
        snprintf(name, sizeof name, "%u lane(s): observers equal samples, parity 0, pixels and sums of the whole", k);
        check(name, bad == 0);
        printf("     arena %llu B, %.2f B per device pixel\n", (unsigned long long)arena, (double)arena / (W * H));
    }
    printf("     sum %016llx%016llx\n", (unsigned long long)whole[FRAMES][0], (unsigned long long)whole[FRAMES][1]);
    {
        void *a = mount(0, 1, LL_CFG_CODED, &bytes);
        settle(world[3]);
        const uint8_t *p = ll_framebuffer(); int bad = 0;
        for (int i = 0; i < W * H; i++) bad += p[4 * i] != ((world[3][i] >> 2) & 255u) || p[4 * i + 1] != ((world[3][i] >> 12) & 255u) || p[4 * i + 2] != ((world[3][i] >> 22) & 255u) || p[4 * i + 3] != 255u;
        check("coded samples are shown as they are", bad == 0);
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
