import glean.speak
open glean

/-! closed-world variable-width 3D Skilling Hilbert map (bits in 1..21) and C16 Pass H carrier law for liquidlight.
    written once and forward: ll_hilbert3 matches ll_hilbert3_encode, and
    compiler-generated ll_hilbert3_back matches ll_hilbert3_decode bit-for-bit. -/

world ll_transport closed where
  registers
    key[k < 1]  : u64
    lane[k < 4] : u32
    x[k < 4]    : u32
    tmp[k]      : u32 lent
  fns
    ll_bit_at(v, b) = (v >> b) & 1
    ll_low_mask(b) = (1 << b) - 1
    ll_tri_bit(v, b, sh) = ((v >> b) & 1) << (b * 3 + sh)
    ll_key_axis(k, b, sh) = ((k >> (b * 3 + sh)) & 1) << b

/-- bijective 3D Skilling Hilbert transform parameterized by bits in 1..21 -/
law ll_hilbert3(bits) of ll_transport {
  each s < bits - 1 {
    let b = bits - 1 - s
    let mask = ll_low_mask(b)
    borrow tmp[1] {
      tmp[0] ^= ll_bit_at(x[0], b)
      when tmp[0] == 1 { x[0] ^= mask }
      tmp[0] ^= ll_bit_at(x[0], b)
    }
    borrow tmp[1] {
      tmp[0] ^= ll_bit_at(x[1], b)
      when tmp[0] == 1 { x[0] ^= mask }
      when tmp[0] == 0 {
        x[0] ^= x[1] & mask
        x[1] ^= x[0] & mask
        x[0] ^= x[1] & mask
      }
      tmp[0] ^= ll_bit_at(x[1], b)
    }
    borrow tmp[1] {
      tmp[0] ^= ll_bit_at(x[2], b)
      when tmp[0] == 1 { x[0] ^= mask }
      when tmp[0] == 0 {
        x[0] ^= x[2] & mask
        x[2] ^= x[0] & mask
        x[0] ^= x[2] & mask
      }
      tmp[0] ^= ll_bit_at(x[2], b)
    }
  }
  x[1] ^= x[0]
  x[2] ^= x[1]
  borrow tmp[1] {
    each s < bits - 1 {
      let b = bits - 1 - s
      when ll_bit_at(x[2], b) == 1 { tmp[0] ^= ll_low_mask(b) }
    }
    x[0] ^= tmp[0]
    x[1] ^= tmp[0]
    x[2] ^= tmp[0]
    tmp[0] ^= x[2] >> 1
  }
  each b < bits {
    key[0] ^= ll_tri_bit(x[0], b, 2) | ll_tri_bit(x[1], b, 1) | ll_tri_bit(x[2], b, 0)
  }
  each b < bits {
    x[0] ^= ll_key_axis(key[0], b, 2)
    x[1] ^= ll_key_axis(key[0], b, 1)
    x[2] ^= ll_key_axis(key[0], b, 0)
  }
}

/-- reversible C16 normal-shell carrier XOR overlay around vacuum 0x3F800000 -/
law ll_c16_overlay(plo, phi9, trit, crc17) of ll_transport {
  lane[0] ^= plo & 8388607
  lane[1] ^= (plo >> 23) & 8388607
  lane[2] ^= ((plo >> 46) & 262143) | ((phi9 & 31) << 18)
  lane[3] ^= ((phi9 >> 5) & 15) | ((trit & 3) << 4) | ((crc17 & 131071) << 6)
}

def main : IO Unit := speak "" ll_transport [ll_hilbert3.c, ll_c16_overlay.c]
