#include <inttypes.h>
#include <stdio.h>
#include <string.h>

/* the core held to the law. hilbert3.inc is what glean prints for laws/hilbert3.glean (make laws): each law out and its way
   back. the same numbers go through the law and through the core's own functions, and the two agree on every one. */
#include "hilbert3.inc"
#include "../native/liquidlight_core.c"

static uint64_t fnv64(uint64_t h, uint64_t v) {
    for (int i = 0; i < 8; i++) {
        h ^= (v >> (i * 8)) & 0xFFu;
        h *= 1099511628211ULL;
    }
    return h;
}

int main(void) {
    uint64_t digest = 1469598103934665603ULL;
    uint64_t rng = 0x4c49515549444c54ULL;

    for (uint32_t bits = 1u; bits <= 21u; bits++) {
        const uint32_t mask = (1u << bits) - 1u;
        for (int t = 0; t < 128; t++) {
            rng = ll_splitmix64(rng + ((uint64_t)bits << 16) + (uint64_t)t);
            const uint32_t qx = (t == 0) ? 0u : (t == 1) ? mask : ((uint32_t)rng & mask);
            const uint32_t qy = (t == 0) ? 0u : (t == 1) ? mask : ((uint32_t)(rng >> 21) & mask);
            const uint32_t qz = (t == 0) ? 0u : (t == 1) ? mask : ((uint32_t)(rng >> 42) & mask);

            ll_transport w;
            memset(&w, 0, sizeof(w));
            w.x[0] = qx; w.x[1] = qy; w.x[2] = qz;
            const ll_transport orig = w;

            ll_hilbert3(&w, (int64_t)bits);
            const uint64_t ref_k = ll_hilbert3_encode(qx, qy, qz, bits);
            if (w.key[0] != ref_k || w.x[0] != 0u || w.x[1] != 0u || w.x[2] != 0u) {
                fprintf(stderr, "forward mismatch bits=%u t=%d\n", bits, t);
                return 1;
            }
            digest = fnv64(digest, w.key[0]);

            uint32_t dx = 0u, dy = 0u, dz = 0u;
            ll_hilbert3_decode(ref_k, bits, &dx, &dy, &dz);
            ll_hilbert3_back(&w, (int64_t)bits);
            if (w.key[0] != 0u || w.x[0] != qx || w.x[1] != qy || w.x[2] != qz ||
                dx != qx || dy != qy || dz != qz || memcmp(&w, &orig, sizeof(w)) != 0) {
                fprintf(stderr, "reverse mismatch bits=%u t=%d\n", bits, t);
                return 2;
            }
        }
    }

    /* C16 Pass H normal-shell carrier parity vs ll_c16_pack */
    for (int t = 0; t < 256; t++) {
        rng = ll_splitmix64(rng ^ (uint64_t)t);
        const uint64_t plo = rng;
        const uint32_t phi9 = (uint32_t)((rng >> 17) & 0x1FFu);
        const uint32_t trit = (uint32_t)(t & 3u);
        const uint32_t crc17 = ll_crc17_c16(plo, phi9, trit);
        uint32_t ref_c16[4];
        ll_c16_pack(ref_c16, plo, phi9, trit);

        ll_transport w;
        memset(&w, 0, sizeof(w));
        for (int i = 0; i < 4; i++) w.lane[i] = LL_VACUUM_WORD;
        const ll_transport vac = w;

        ll_c16_overlay(&w, (int64_t)plo, (int64_t)phi9, (int64_t)trit, (int64_t)crc17);
        for (int i = 0; i < 4; i++) {
            if (w.lane[i] != ref_c16[i]) return 3;
        }
        digest = fnv64(digest, ((uint64_t)w.lane[0] << 32) | w.lane[3]);
        ll_c16_overlay_back(&w, (int64_t)plo, (int64_t)phi9, (int64_t)trit, (int64_t)crc17);
        if (memcmp(&w, &vac, sizeof(w)) != 0) return 4;
    }

    printf("%zu bytes, 2688 hilbert3 (1..21 bits) and 256 c16 vectors, %016" PRIx64 ", returned\n",
           sizeof(ll_transport), digest);
    return 0;
}
