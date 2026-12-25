# repository invariants (read first)

- **display observer** `liquidlight` transports light to the display observer on `softspace` and `softerspace`. read `draft-lmtlssss-liquidlight-01`, `draft-lmtlssss-softspace-05` and `draft-lmtlssss-highwayman-00` together. the earlier references are `draft-lmtlssss-liquidlight-00` and `draft-lmtlssss-softspace-04`.
- **zero-float, zero-dependency reference core:** `native/liquidlight_core.c` and `native/liquidlight_query.h` remain strict ISO C11 with zero floating-point operations and zero external dependencies; `wasm/liquidlight_core.wasm` and `wasm/liquidlight_bench.wasm` remain zero-import (`WebAssembly.Module.imports(mod).length === 0`).
- **bit-exact parity & reversibility:** `-O0`, `-O3`, `wasm32-simd128`, and Metal 4 hosts must produce byte-identical core transcripts and equal experiment result vectors; every unfold to an anchor restores state with `restore_abs_err = 0.0`, zero leaked slots, and zero parity errors.
- **single-surface display discipline:** `driver/liquidlight-driver.mjs` stays a single zero-import ESM module that writes display memory strictly inside the display frame callback, at most once per display opportunity, and requests zero frames at rest.
- **lowercase brand, affirmative metrology & verification:** Keep all ecosystem names lowercase (`colony`, `colony.technology`, `softspace`, `softerspace`, `aquarius`, `liquidlight`, `water`, `beach`, `brot`, `fluid`, `denserender`), frame test tokens affirmatively (`negative_control`, `state_mismatch`, `altered`, `nonconforming_peer`), and run `make test` and `~/.local/bin/colony-invariant-gate --all` before committing.

## agent note (short form for reviewers)

The 16-byte per-pixel observer layout, k = 12 layer-2 read bound, and four-backend C11/WASM/Metal parity checks verify zero-work sleep on unchanged pixels and exact radiance accumulation on active collision fronts.

The bundled display grids test cross-backend determinism; the three-layer observer protocol generalizes to arbitrary display resolutions, refresh cadences, and optical scene complexity.
