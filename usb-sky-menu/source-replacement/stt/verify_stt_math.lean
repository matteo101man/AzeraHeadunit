/-
  Formal Verification of AzeraSTT (`AZS1`) Streaming Multilingual Speech-to-Text Math
  Target C header/engine: d:\AzeraHeadunit\usb-sky-menu\source-replacement\stt\azera_stt.h
  Compiler: Lean 4.10.0 (core library only — zero Mathlib, zero `sorry`, zero `axiom`,
            zero `native_decide`, zero warnings)

  Verified subsystems:
    Part 0: Machine-integer bounds (`int32`/`int64`/`uint64`), integer algebra, Cauchy-Schwarz
            and Brahmagupta-Fibonacci identities over `Int`
    Part 1: Q15 512-pt Radix-2 FFT Butterfly, Inductive Complex Norm Invariant (exact symmetric
            1/2 scaling AND C arithmetic `>> 1` across all 9 stages), Power Bin `int32`
            non-overflow, and Mel Filterbank `int64`/`uint64` non-overflow
    Part 2: INT8 `SMLAD` 1D-Conv & Depthwise 1D-Conv MAC `int32` non-overflow, safe `SMMULR`
            requantization across `shift ∈ [-20, 31]` (including pre-clamped `shift < 0`
            exactness), ReLU6 clamp invariants, and Q14 Residual ADD non-overflow
    Part 3: Causal Streaming Ring-Buffer Indexing Bounds (`< cap`) and Full Chronological
            Equivalence between chunked streaming windows (`c1` then `c2`) and offline
            left-padded full-sequence indexing (`c1 ++ c2`)
    Part 4: Streaming CTC Greedy Collapse Decoder `B(π)` — no blanks, exact equivalence to
            Graves (2006) `removeBlanks ∘ collapseRuns`, run-collapse / no-adjacent-duplicate
            theorems (plus formal `[1, 0, 1] ↦ [1, 1]` blank-separated double witness),
            streaming chunk-boundary composition, strict length bound, and idempotence laws
-/

namespace AzeraSTTVerify

/-! ===========================================================================
    Part 0: Machine-Integer Constants & Core `Int` Algebraic Lemmas
    =========================================================================== -/

def POW2_14    : Int := 16384
def POW2_15    : Int := 32768
def POW2_30    : Int := 1073741824
def POW2_31    : Int := 2147483648
def POW2_32    : Int := 4294967296
def POW2_46    : Int := 70368744177664
def INT32_MIN  : Int := -2147483648
def INT32_MAX  : Int := 2147483647
def INT64_MIN  : Int := -9223372036854775808
def INT64_MAX  : Int := 9223372036854775807
def UINT64_MAX : Int := 18446744073709551615

private theorem int_sq_nonneg (x : Int) : 0 ≤ x * x := by
  by_cases h : 0 ≤ x
  · exact Int.mul_nonneg h h
  · have hn : 0 ≤ -x := by omega
    have hmul : 0 ≤ (-x) * (-x) := Int.mul_nonneg hn hn
    have heq : (-x) * (-x) = x * x := by
      rw [Int.neg_mul, Int.mul_neg, Int.neg_neg]
    omega

private theorem int_mul_le_mul_of_nonneg_left {a b c : Int} (hc : 0 ≤ c) (hab : a ≤ b) :
    c * a ≤ c * b := by
  have h1 : 0 ≤ b - a := by omega
  have h2 : 0 ≤ c * (b - a) := Int.mul_nonneg hc h1
  rw [Int.mul_sub] at h2
  omega

private theorem int_mul_le_mul_of_nonneg_right {a b c : Int} (hc : 0 ≤ c) (hab : a ≤ b) :
    a * c ≤ b * c := by
  rw [Int.mul_comm a c, Int.mul_comm b c]
  exact int_mul_le_mul_of_nonneg_left hc hab

private theorem int_mul_le_mul_nonneg {a b c d : Int}
    (ha : 0 ≤ a) (hc : 0 ≤ c) (hab : a ≤ b) (hcd : c ≤ d) :
    a * c ≤ b * d := by
  have h1 : a * c ≤ b * c := int_mul_le_mul_of_nonneg_right hc hab
  have hb : 0 ≤ b := by omega
  have h2 : b * c ≤ b * d := int_mul_le_mul_of_nonneg_left hb hcd
  exact Int.le_trans h1 h2

private theorem int_sq_le_sq_of_abs_le {x b : Int} (hlo : -b ≤ x) (hhi : x ≤ b) :
    x * x ≤ b * b := by
  by_cases hx : 0 ≤ x
  · exact int_mul_le_mul_nonneg hx hx hhi hhi
  · have hnx : 0 ≤ -x := by omega
    have hnb : -x ≤ b := by omega
    have hmul : (-x) * (-x) ≤ b * b := int_mul_le_mul_nonneg hnx hnx hnb hnb
    have heq : (-x) * (-x) = x * x := by
      rw [Int.neg_mul, Int.mul_neg, Int.neg_neg]
    omega

private theorem int_abs_le_of_sq_le_sq {x b : Int} (hb : 0 ≤ b) (hsq : x * x ≤ b * b) :
    -b ≤ x ∧ x ≤ b := by
  constructor
  · by_cases h : -b ≤ x
    · exact h
    · exfalso
      have h1 : b * b ≤ (-x) * b := int_mul_le_mul_of_nonneg_right hb (by omega)
      have h2 : (-x) * b < (-x) * (-x) := by
        have hpos : 0 < -x := by omega
        have hdiff : 0 < (-x) - b := by omega
        have hm := Int.mul_pos hpos hdiff
        rw [Int.mul_sub] at hm
        omega
      have heq : (-x) * (-x) = x * x := by
        rw [Int.neg_mul, Int.mul_neg, Int.neg_neg]
      omega
  · by_cases h : x ≤ b
    · exact h
    · exfalso
      have h1 : b * b ≤ x * b := int_mul_le_mul_of_nonneg_right hb (by omega)
      have h2 : x * b < x * x := by
        have hpos : 0 < x := by omega
        have hdiff : 0 < x - b := by omega
        have hm := Int.mul_pos hpos hdiff
        rw [Int.mul_sub] at hm
        omega
      omega

private theorem int_mul_abs_le {a b A B : Int}
    (ha_lo : -A ≤ a) (ha_hi : a ≤ A)
    (hb_lo : -B ≤ b) (hb_hi : b ≤ B) :
    -(A * B) ≤ a * b ∧ a * b ≤ A * B := by
  have hA : 0 ≤ A := by omega
  have hB : 0 ≤ B := by omega
  have hsq_a : a * a ≤ A * A := int_sq_le_sq_of_abs_le ha_lo ha_hi
  have hsq_b : b * b ≤ B * B := int_sq_le_sq_of_abs_le hb_lo hb_hi
  have hsq_ab : (a * b) * (a * b) ≤ (A * B) * (A * B) := by
    have h1 : (a * a) * (b * b) ≤ (A * A) * (B * B) :=
      int_mul_le_mul_nonneg (int_sq_nonneg a) (int_sq_nonneg b) hsq_a hsq_b
    have hl : (a * b) * (a * b) = (a * a) * (b * b) := by ac_rfl
    have hr : (A * B) * (A * B) = (A * A) * (B * B) := by ac_rfl
    omega
  exact int_abs_le_of_sq_le_sq (Int.mul_nonneg hA hB) hsq_ab

private theorem int_mul_sq_const (c z : Int) : (c * z) * (c * z) = (c * c) * (z * z) := by
  ac_rfl

/-- **Brahmagupta-Fibonacci Identity over `Int`** (exact complex norm multiplicativity):
    `(ar*wr - ai*wi)² + (ar*wi + ai*wr)² = (ar² + ai²) * (wr² + wi²)`. -/
theorem brahmagupta_fibonacci (ar ai wr wi : Int) :
    (ar * wr - ai * wi) * (ar * wr - ai * wi) +
    (ar * wi + ai * wr) * (ar * wi + ai * wr) =
    (ar * ar + ai * ai) * (wr * wr + wi * wi) := by
  have h1 : (ar * wr - ai * wi) * (ar * wr - ai * wi) =
      (ar * wr) * (ar * wr) - (ar * wr) * (ai * wi) - (ai * wi) * (ar * wr) + (ai * wi) * (ai * wi) := by
    rw [Int.sub_mul, Int.mul_sub, Int.mul_sub]; omega
  have h2 : (ar * wi + ai * wr) * (ar * wi + ai * wr) =
      (ar * wi) * (ar * wi) + (ar * wi) * (ai * wr) + (ai * wr) * (ar * wi) + (ai * wr) * (ai * wr) := by
    rw [Int.add_mul, Int.mul_add, Int.mul_add]; omega
  have h3 : (ar * ar + ai * ai) * (wr * wr + wi * wi) =
      (ar * ar) * (wr * wr) + (ar * ar) * (wi * wi) + (ai * ai) * (wr * wr) + (ai * ai) * (wi * wi) := by
    rw [Int.add_mul, Int.mul_add, Int.mul_add]; omega
  have hc1 : (ar * wr) * (ai * wi) = (ar * wi) * (ai * wr) := by ac_rfl
  have hc2 : (ai * wi) * (ar * wr) = (ai * wr) * (ar * wi) := by ac_rfl
  have hs1 : (ar * wr) * (ar * wr) = (ar * ar) * (wr * wr) := by ac_rfl
  have hs2 : (ai * wi) * (ai * wi) = (ai * ai) * (wi * wi) := by ac_rfl
  have hs3 : (ar * wi) * (ar * wi) = (ar * ar) * (wi * wi) := by ac_rfl
  have hs4 : (ai * wr) * (ai * wr) = (ai * ai) * (wr * wr) := by ac_rfl
  omega

/-- **2D Cauchy-Schwarz Identity & Inequality over `Int`**:
    `(x1*y1 + x2*y2)² ≤ (x1² + x2²) * (y1² + y2²)`. -/
theorem cauchy_schwarz_2d (x1 x2 y1 y2 : Int) :
    (x1 * y1 + x2 * y2) * (x1 * y1 + x2 * y2) ≤
    (x1 * x1 + x2 * x2) * (y1 * y1 + y2 * y2) := by
  have hid := brahmagupta_fibonacci x1 x2 y2 y1
  have hsub : (x1 * y2 - x2 * y1) * (x1 * y2 - x2 * y1) ≥ 0 := int_sq_nonneg _
  have hcomm : y2 * y2 + y1 * y1 = y1 * y1 + y2 * y2 := by omega
  rw [hcomm] at hid
  omega

/-- Sanity check: Lean 4 `Int.ediv` (`/`) on positive powers of two matches two's-complement
    C arithmetic right shift (`>> 1`, `>> 15`), rounding toward `-∞`. -/
theorem ediv_matches_arith_shr_examples :
    ((-1 : Int) / 2 = -1) ∧
    ((-3 : Int) / 2 = -2) ∧
    ((-32769 : Int) / 32768 = -2) ∧
    ((-16384 : Int) / 32768 = -1) := by
  decide

/-! ===========================================================================
    Part 1: Q15 512-pt Radix-2 FFT Butterfly, Complex Norm Invariants,
            Power Spectrum & Mel Filterbank Non-Overflow
    =========================================================================== -/

section FFTAndMel

/-- Q15 fixed-point rounded multiply matching C `(a * b + 16384) >> 15`. -/
def q15MulRound (a b : Int) : Int :=
  (a * b + POW2_14) / POW2_15

/-- Q15 complex twiddle real part: `(br * wr - bi * wi + 16384) >> 15`. -/
def fftTwiddleRe (br bi wr wi : Int) : Int :=
  (br * wr - bi * wi + POW2_14) / POW2_15

/-- Q15 complex twiddle imaginary part: `(br * wi + bi * wr + 16384) >> 15`. -/
def fftTwiddleIm (br bi wr wi : Int) : Int :=
  (br * wi + bi * wr + POW2_14) / POW2_15

/-- Symmetric truncation-toward-zero division by 2 (exact 1/2 scaling). -/
def symDiv2 (x : Int) : Int :=
  if 0 ≤ x then x / 2 else -((-x) / 2)

/-- **Theorem 1.1 (`q15_hann_product_in_q15`)**:
    For ANY s16 PCM sample `x ∈ [-32768, 32768]` and Q15 Hann window `w ∈ [0, 32767]`:
    1. `x * w + 16384` fits strictly inside signed `int32` (`[-1,073,692,672, +1,073,725,440]`).
    2. The windowed output `q15MulRound x w` lies strictly inside `[-32767, 32767]`,
       establishing the Stage-0 FFT complex-norm base case `re² + 0² ≤ 32767²`. -/
theorem q15_hann_product_in_q15 (x w : Int)
    (hx_lo : -32768 ≤ x) (hx_hi : x ≤ 32768)
    (hw_lo : 0 ≤ w) (hw_hi : w ≤ 32767) :
    (INT32_MIN ≤ x * w + POW2_14 ∧ x * w + POW2_14 ≤ INT32_MAX) ∧
    (-32767 ≤ q15MulRound x w ∧ q15MulRound x w ≤ 32767) := by
  have hprod_lo : -32768 * 32767 ≤ x * w := by
    have h1 : -32768 * w ≤ x * w := int_mul_le_mul_of_nonneg_right hw_lo hx_lo
    omega
  have hprod_hi : x * w ≤ 32768 * 32767 := by
    have h1 : x * w ≤ 32768 * w := int_mul_le_mul_of_nonneg_right hw_lo hx_hi
    omega
  have hi32 : INT32_MIN ≤ x * w + POW2_14 ∧ x * w + POW2_14 ≤ INT32_MAX := by
    unfold INT32_MIN INT32_MAX POW2_14; omega
  have hpos : (0 : Int) < POW2_15 := by decide
  have hq_lo : (-32768 * 32767 + POW2_14) / POW2_15 ≤ q15MulRound x w :=
    Int.ediv_le_ediv hpos (by omega)
  have hq_hi : q15MulRound x w ≤ (32768 * 32767 + POW2_14) / POW2_15 :=
    Int.ediv_le_ediv hpos (by omega)
  have hlo_v : (-32768 * 32767 + POW2_14) / POW2_15 = -32767 := by decide
  have hhi_v : (32768 * 32767 + POW2_14) / POW2_15 = 32767 := by decide
  exact ⟨hi32, by omega, by omega⟩

/-- **Theorem 1.2 (`fft_twiddle_product_bound`)**:
    For ANY Q15 complex input `|br|, |bi| ≤ 32767` and unit-circle Q15 twiddle
    `wr² + wi² ≤ 32767²`:
    1. Both raw butterfly accumulators `br * wr - bi * wi + 16384` and
       `br * wi + bi * wr + 16384` fit strictly inside `[INT32_MIN, INT32_MAX]`
       (in fact within `±1,518,470,178`, >629M below `INT32_MAX`).
    2. Both rounded twiddle outputs satisfy `|tr|, |ti| ≤ 46341`. -/
theorem fft_twiddle_product_bound (br bi wr wi : Int)
    (hbr : -32767 ≤ br ∧ br ≤ 32767)
    (hbi : -32767 ≤ bi ∧ bi ≤ 32767)
    (hw : wr * wr + wi * wi ≤ 32767 * 32767) :
    let pr := br * wr - bi * wi
    let pi := br * wi + bi * wr
    (INT32_MIN ≤ pr + POW2_14 ∧ pr + POW2_14 ≤ INT32_MAX) ∧
    (INT32_MIN ≤ pi + POW2_14 ∧ pi + POW2_14 ≤ INT32_MAX) ∧
    (-46341 ≤ fftTwiddleRe br bi wr wi ∧ fftTwiddleRe br bi wr wi ≤ 46341) ∧
    (-46341 ≤ fftTwiddleIm br bi wr wi ∧ fftTwiddleIm br bi wr wi ≤ 46341) := by
  intro pr pi
  have hbr_sq : br * br ≤ 32767 * 32767 := int_sq_le_sq_of_abs_le hbr.1 hbr.2
  have hbi_sq : bi * bi ≤ 32767 * 32767 := int_sq_le_sq_of_abs_le hbi.1 hbi.2
  have hb_sum_nonneg : 0 ≤ br * br + bi * bi := by
    have := int_sq_nonneg br; have := int_sq_nonneg bi; omega
  have hw_nonneg : 0 ≤ wr * wr + wi * wi := by
    have := int_sq_nonneg wr; have := int_sq_nonneg wi; omega
  have hbf := brahmagupta_fibonacci br bi wr wi
  have hnorm_le : pr * pr + pi * pi ≤ (2 * (32767 * 32767)) * (32767 * 32767) := by
    have hb_le : br * br + bi * bi ≤ 2 * (32767 * 32767) := by omega
    have hmul := int_mul_le_mul_nonneg hb_sum_nonneg hw_nonneg hb_le hw
    dsimp [pr, pi]; omega
  have hpr_sq : pr * pr ≤ 1518453794 * 1518453794 := by
    have := int_sq_nonneg pi; omega
  have hpi_sq : pi * pi ≤ 1518453794 * 1518453794 := by
    have := int_sq_nonneg pr; omega
  have hpr_abs := int_abs_le_of_sq_le_sq (by decide : (0 : Int) ≤ 1518453794) hpr_sq
  have hpi_abs := int_abs_le_of_sq_le_sq (by decide : (0 : Int) ≤ 1518453794) hpi_sq
  have hpos : (0 : Int) < POW2_15 := by decide
  have htr_lo : (-1518453794 + POW2_14) / POW2_15 ≤ fftTwiddleRe br bi wr wi :=
    Int.ediv_le_ediv hpos (by omega)
  have htr_hi : fftTwiddleRe br bi wr wi ≤ (1518453794 + POW2_14) / POW2_15 :=
    Int.ediv_le_ediv hpos (by omega)
  have hti_lo : (-1518453794 + POW2_14) / POW2_15 ≤ fftTwiddleIm br bi wr wi :=
    Int.ediv_le_ediv hpos (by omega)
  have hti_hi : fftTwiddleIm br bi wr wi ≤ (1518453794 + POW2_14) / POW2_15 :=
    Int.ediv_le_ediv hpos (by omega)
  have hv_lo : (-1518453794 + POW2_14) / POW2_15 = -46340 := by decide
  have hv_hi : (1518453794 + POW2_14) / POW2_15 = 46340 := by decide
  unfold INT32_MIN INT32_MAX POW2_14 at *
  exact ⟨⟨by omega, by omega⟩, ⟨by omega, by omega⟩, ⟨by omega, by omega⟩, ⟨by omega, by omega⟩⟩

/-- **Theorem 1.3 (`fft_twiddle_norm_contraction`)**:
    For ANY radius `R ≥ 25010` (in particular `R = 32767` and every `R_s = 32767 + s`),
    if `br² + bi² ≤ R²` and the Q15 twiddle satisfies `wr² + wi² ≤ 32767²`, then EVEN
    INCLUDING integer Q15 rounding `(· + 16384) >> 15`:
    `tr² + ti² ≤ R²`!
    Proof: The Q15 unit-circle contraction factor `32767 / 32768` shrinks the complex radius
    by `R / 32768 ≥ 0.763`, which strictly dominates the maximum 2D rounding error
    `√((1/2)² + (1/2)²) = √2 / 2 ≈ 0.7071`. -/
theorem fft_twiddle_norm_contraction (br bi wr wi R : Int)
    (hR : 25010 ≤ R)
    (hb : br * br + bi * bi ≤ R * R)
    (hw : wr * wr + wi * wi ≤ 32767 * 32767) :
    let tr := fftTwiddleRe br bi wr wi
    let ti := fftTwiddleIm br bi wr wi
    tr * tr + ti * ti ≤ R * R := by
  intro tr ti
  let P : Int := br * wr - bi * wi
  let Q : Int := br * wi + bi * wr
  let er : Int := POW2_15 * tr - P
  let ei : Int := POW2_15 * ti - Q
  -- Exact floor-division remainder bounds: `-16384 ≤ er ≤ 16384` and `-16384 ≤ ei ≤ 16384`
  have htr_eq : POW2_15 * tr + (P + POW2_14) % POW2_15 = P + POW2_14 :=
    Int.ediv_add_emod (P + POW2_14) POW2_15
  have her_abs : -POW2_14 ≤ er ∧ er ≤ POW2_14 := by
    dsimp [er]; unfold POW2_14 POW2_15 at *; omega
  have hti_eq : POW2_15 * ti + (Q + POW2_14) % POW2_15 = Q + POW2_14 :=
    Int.ediv_add_emod (Q + POW2_14) POW2_15
  have hei_abs : -POW2_14 ≤ ei ∧ ei ≤ POW2_14 := by
    dsimp [ei]; unfold POW2_14 POW2_15 at *; omega
  have her_sq : er * er ≤ POW2_14 * POW2_14 := int_sq_le_sq_of_abs_le her_abs.1 her_abs.2
  have hei_sq : ei * ei ≤ POW2_14 * POW2_14 := int_sq_le_sq_of_abs_le hei_abs.1 hei_abs.2
  have he_sum : er * er + ei * ei ≤ 2 * (POW2_14 * POW2_14) := by omega
  have he_nonneg : 0 ≤ er * er + ei * ei := by
    have := int_sq_nonneg er; have := int_sq_nonneg ei; omega
  -- Exact complex norm bound on `(P, Q)`: `P² + Q² ≤ R² * 32767²`
  have hPQ_nonneg : 0 ≤ P * P + Q * Q := by
    have := int_sq_nonneg P; have := int_sq_nonneg Q; omega
  have hPQ_le : P * P + Q * Q ≤ (R * R) * (32767 * 32767) := by
    have hbf := brahmagupta_fibonacci br bi wr wi
    have hb_nn : 0 ≤ br * br + bi * bi := by
      have := int_sq_nonneg br; have := int_sq_nonneg bi; omega
    have hw_nn : 0 ≤ wr * wr + wi * wi := by
      have := int_sq_nonneg wr; have := int_sq_nonneg wi; omega
    have hmul := int_mul_le_mul_nonneg hb_nn hw_nn hb hw
    dsimp [P, Q]; omega
  -- Cauchy-Schwarz bound on cross term `D = 2 * (P * er + Q * ei)`
  let D : Int := 2 * (P * er + Q * ei)
  have hcs := cauchy_schwarz_2d P Q er ei
  have hD_sq : D * D ≤ (50000 * 32767 * R) * (50000 * 32767 * R) := by
    have hprod := int_mul_le_mul_nonneg hPQ_nonneg he_nonneg hPQ_le he_sum
    have h1 : D * D = 4 * ((P * er + Q * ei) * (P * er + Q * ei)) := by
      dsimp [D]; exact int_mul_sq_const 2 (P * er + Q * ei)
    have hcoeff : 8 * (POW2_14 * POW2_14) ≤ 50000 * 50000 := by decide
    have hR2_nn : 0 ≤ (R * R) * (32767 * 32767) :=
      Int.mul_nonneg (int_sq_nonneg R) (by decide)
    have h3 := int_mul_le_mul_of_nonneg_left hR2_nn hcoeff
    have heq_l : 4 * (((R * R) * (32767 * 32767)) * (2 * (POW2_14 * POW2_14))) =
        ((R * R) * (32767 * 32767)) * (8 * (POW2_14 * POW2_14)) := by ac_rfl
    have heq_r : ((R * R) * (32767 * 32767)) * (50000 * 50000) =
        (50000 * 32767 * R) * (50000 * 32767 * R) := by ac_rfl
    omega
  have hD_le : D ≤ 50000 * 32767 * R :=
    (int_abs_le_of_sq_le_sq (by omega) hD_sq).2
  -- Expand `32768² * (tr² + ti²) = (P + er)² + (Q + ei)² = P² + Q² + D + er² + ei²`
  have hexp_r : (POW2_15 * tr) * (POW2_15 * tr) = P * P + 2 * (P * er) + er * er := by
    have hsum : POW2_15 * tr = P + er := by dsimp [er]; omega
    rw [hsum]
    simp only [Int.add_mul, Int.mul_add]
    have hcm : er * P = P * er := Int.mul_comm er P
    omega
  have hexp_i : (POW2_15 * ti) * (POW2_15 * ti) = Q * Q + 2 * (Q * ei) + ei * ei := by
    have hsum : POW2_15 * ti = Q + ei := by dsimp [ei]; omega
    rw [hsum]
    simp only [Int.add_mul, Int.mul_add]
    have hcm : ei * Q = Q * ei := Int.mul_comm ei Q
    omega
  have hscaled_lhs : (POW2_15 * POW2_15) * (tr * tr + ti * ti) =
      (P * P + Q * Q) + D + (er * er + ei * ei) := by
    have hl1 : (POW2_15 * POW2_15) * (tr * tr) = (POW2_15 * tr) * (POW2_15 * tr) := by ac_rfl
    have hl2 : (POW2_15 * POW2_15) * (ti * ti) = (POW2_15 * ti) * (POW2_15 * ti) := by ac_rfl
    rw [Int.mul_add, hl1, hl2, hexp_r, hexp_i]
    dsimp [D]; omega
  -- Compare margin `65535 * R²` vs `50000 * 32767 * R + 2 * 16384²` for `R ≥ 25010`
  have hmargin : 50000 * 32767 * R + 2 * (POW2_14 * POW2_14) ≤ 65535 * (R * R) := by
    have hlin : 680350 ≤ 65535 * R - 50000 * 32767 := by omega
    have hmul := int_mul_le_mul_nonneg (by omega : (0 : Int) ≤ 25010) (by decide : (0 : Int) ≤ 680350) hR hlin
    rw [Int.mul_sub] at hmul
    have h1 : R * (65535 * R) = 65535 * (R * R) := by ac_rfl
    have h3 : 2 * (POW2_14 * POW2_14) ≤ 25010 * 680350 := by decide
    omega
  have hscaled_le : (POW2_15 * POW2_15) * (tr * tr + ti * ti) ≤ (POW2_15 * POW2_15) * (R * R) := by
    have hdiff : (POW2_15 * POW2_15) * (R * R) - (R * R) * (32767 * 32767) = 65535 * (R * R) := by
      have h1 : (POW2_15 * POW2_15) * (R * R) = (R * R) * (POW2_15 * POW2_15) := Int.mul_comm _ _
      rw [h1, ← Int.mul_sub]
      have hsub : POW2_15 * POW2_15 - 32767 * 32767 = 65535 := by decide
      rw [hsub, Int.mul_comm]
    omega
  -- Cancel positive factor `POW2_15 * POW2_15`
  by_cases hle : tr * tr + ti * ti ≤ R * R
  · exact hle
  · exfalso
    have hgt : 0 < (tr * tr + ti * ti) - R * R := by omega
    have hm := Int.mul_pos (by decide : (0 : Int) < POW2_15 * POW2_15) hgt
    rw [Int.mul_sub] at hm
    omega

/-- **Theorem 1.4 (`fft_butterfly_exact_norm_invariant`)**:
    Core Cauchy-Schwarz + Brahmagupta-Fibonacci butterfly norm invariant!
    If `ar² + ai² ≤ R²`, `br² + bi² ≤ R²` (with `R ≥ 25010`, e.g., `R = 32767`), and
    `wr² + wi² ≤ 32767²`:
    1. Unscaled butterfly sums satisfy `(ar ± tr)² + (ai ± ti)² ≤ (2 * R)²`.
    2. After symmetric 1/2 scaling (`symDiv2`, exact truncation toward zero), BOTH outputs
       satisfy `u_r² + u_i² ≤ R²` and `v_r² + v_i² ≤ R²`! -/
theorem fft_butterfly_exact_norm_invariant (ar ai br bi wr wi R : Int)
    (hR : 25010 ≤ R)
    (ha : ar * ar + ai * ai ≤ R * R)
    (hb : br * br + bi * bi ≤ R * R)
    (hw : wr * wr + wi * wi ≤ 32767 * 32767) :
    let tr := fftTwiddleRe br bi wr wi
    let ti := fftTwiddleIm br bi wr wi
    let ur := symDiv2 (ar + tr)
    let ui := symDiv2 (ai + ti)
    let vr := symDiv2 (ar - tr)
    let vi := symDiv2 (ai - ti)
    ((ar + tr) * (ar + tr) + (ai + ti) * (ai + ti) ≤ (2 * R) * (2 * R)) ∧
    ((ar - tr) * (ar - tr) + (ai - ti) * (ai - ti) ≤ (2 * R) * (2 * R)) ∧
    (ur * ur + ui * ui ≤ R * R) ∧
    (vr * vr + vi * vi ≤ R * R) := by
  intro tr ti ur ui vr vi
  have ht : tr * tr + ti * ti ≤ R * R := fft_twiddle_norm_contraction br bi wr wi R hR hb hw
  have ha_nn : 0 ≤ ar * ar + ai * ai := by
    have := int_sq_nonneg ar; have := int_sq_nonneg ai; omega
  have ht_nn : 0 ≤ tr * tr + ti * ti := by
    have := int_sq_nonneg tr; have := int_sq_nonneg ti; omega
  have hcs := cauchy_schwarz_2d ar ai tr ti
  have hdot_sq : (ar * tr + ai * ti) * (ar * tr + ai * ti) ≤ (R * R) * (R * R) :=
    Int.le_trans hcs (int_mul_le_mul_nonneg ha_nn ht_nn ha ht)
  have hdot_abs := int_abs_le_of_sq_le_sq (int_sq_nonneg R) hdot_sq
  have hexp_p : (ar + tr) * (ar + tr) + (ai + ti) * (ai + ti) =
      (ar * ar + ai * ai) + (tr * tr + ti * ti) + 2 * (ar * tr + ai * ti) := by
    rw [Int.add_mul, Int.mul_add, Int.mul_add, Int.add_mul, Int.mul_add, Int.mul_add]
    have h1 : tr * ar = ar * tr := Int.mul_comm _ _
    have h2 : ti * ai = ai * ti := Int.mul_comm _ _
    omega
  have hexp_m : (ar - tr) * (ar - tr) + (ai - ti) * (ai - ti) =
      (ar * ar + ai * ai) + (tr * tr + ti * ti) - 2 * (ar * tr + ai * ti) := by
    rw [Int.sub_mul, Int.mul_sub, Int.mul_sub, Int.sub_mul, Int.mul_sub, Int.mul_sub]
    have h1 : tr * ar = ar * tr := Int.mul_comm _ _
    have h2 : ti * ai = ai * ti := Int.mul_comm _ _
    omega
  have h4R2 : (2 * R) * (2 * R) = 4 * (R * R) := int_mul_sq_const 2 R
  have hsum_p : (ar + tr) * (ar + tr) + (ai + ti) * (ai + ti) ≤ (2 * R) * (2 * R) := by omega
  have hsum_m : (ar - tr) * (ar - tr) + (ai - ti) * (ai - ti) ≤ (2 * R) * (2 * R) := by omega
  have hsym_sq : ∀ x : Int, 4 * (symDiv2 x * symDiv2 x) ≤ x * x := by
    intro x
    unfold symDiv2
    by_cases hx : 0 ≤ x
    · simp only [hx, ↓reduceIte]
      have hdiv_nn : 0 ≤ x / 2 := Int.ediv_nonneg hx (by omega)
      have hdiv_le : 2 * (x / 2) ≤ x := by omega
      have hsq := int_mul_le_mul_nonneg (by omega) (by omega) hdiv_le hdiv_le
      have h4 : (2 * (x / 2)) * (2 * (x / 2)) = 4 * ((x / 2) * (x / 2)) :=
        int_mul_sq_const 2 (x / 2)
      omega
    · simp only [hx, ↓reduceIte]
      have hnx : 0 ≤ -x := by omega
      have hdiv_nn : 0 ≤ (-x) / 2 := Int.ediv_nonneg hnx (by omega)
      have hdiv_le : 2 * ((-x) / 2) ≤ -x := by omega
      have hsq := int_mul_le_mul_nonneg (by omega) (by omega) hdiv_le hdiv_le
      have hneg1 : (-((-x) / 2)) * (-((-x) / 2)) = ((-x) / 2) * ((-x) / 2) := by
        rw [Int.neg_mul, Int.mul_neg, Int.neg_neg]
      have hneg2 : (-x) * (-x) = x * x := by
        rw [Int.neg_mul, Int.mul_neg, Int.neg_neg]
      have h4 : (2 * ((-x) / 2)) * (2 * ((-x) / 2)) = 4 * (((-x) / 2) * ((-x) / 2)) :=
        int_mul_sq_const 2 ((-x) / 2)
      omega
  have hu_sq : ur * ur + ui * ui ≤ R * R := by
    have h1 := hsym_sq (ar + tr)
    have h2 := hsym_sq (ai + ti)
    dsimp [ur, ui]; omega
  have hv_sq : vr * vr + vi * vi ≤ R * R := by
    have h1 := hsym_sq (ar - tr)
    have h2 := hsym_sq (ai - ti)
    dsimp [vr, vi]; omega
  exact ⟨hsum_p, hsum_m, hu_sq, hv_sq⟩

/-- **Theorem 1.5 (`fft_all_stages_exact_norm_invariant`)**:
    Inductive proof across ALL `s : Nat` radix-2 FFT stages (in particular all 9 stages
    of our 512-pt FFT): starting from Hann-windowed Q15 PCM (`|X[k]|² ≤ 32767²`),
    every bin at every stage preserves `re² + im² ≤ 32767²` and `|re|, |im| ≤ 32767`! -/
theorem fft_all_stages_exact_norm_invariant
    (stage_re stage_im : Nat → Nat → Int)
    (h_init : ∀ k, stage_re 0 k * stage_re 0 k + stage_im 0 k * stage_im 0 k ≤ 32767 * 32767)
    (h_step : ∀ s k,
      ∃ a b wr wi,
        wr * wr + wi * wi ≤ 32767 * 32767 ∧
        ((stage_re (s + 1) k = symDiv2 (stage_re s a + fftTwiddleRe (stage_re s b) (stage_im s b) wr wi) ∧
          stage_im (s + 1) k = symDiv2 (stage_im s a + fftTwiddleIm (stage_re s b) (stage_im s b) wr wi)) ∨
         (stage_re (s + 1) k = symDiv2 (stage_re s a - fftTwiddleRe (stage_re s b) (stage_im s b) wr wi) ∧
          stage_im (s + 1) k = symDiv2 (stage_im s a - fftTwiddleIm (stage_re s b) (stage_im s b) wr wi)))) :
    ∀ s k,
      stage_re s k * stage_re s k + stage_im s k * stage_im s k ≤ 32767 * 32767 ∧
      (-32767 ≤ stage_re s k ∧ stage_re s k ≤ 32767) ∧
      (-32767 ≤ stage_im s k ∧ stage_im s k ≤ 32767) := by
  have hnorm : ∀ s k, stage_re s k * stage_re s k + stage_im s k * stage_im s k ≤ 32767 * 32767 := by
    intro s
    induction s with
    | zero => exact h_init
    | succ s ih =>
      intro k
      rcases h_step s k with ⟨a, b, wr, wi, hw, hbr⟩
      have inv := fft_butterfly_exact_norm_invariant
        (stage_re s a) (stage_im s a) (stage_re s b) (stage_im s b) wr wi 32767
        (by decide) (ih a) (ih b) hw
      rcases hbr with ⟨hre, him⟩ | ⟨hre, him⟩
      · rw [hre, him]; exact inv.2.2.1
      · rw [hre, him]; exact inv.2.2.2
  intro s k
  have hn := hnorm s k
  have hre_sq : stage_re s k * stage_re s k ≤ 32767 * 32767 := by
    have := int_sq_nonneg (stage_im s k); omega
  have him_sq : stage_im s k * stage_im s k ≤ 32767 * 32767 := by
    have := int_sq_nonneg (stage_re s k); omega
  exact ⟨hn,
    int_abs_le_of_sq_le_sq (by decide : (0 : Int) ≤ 32767) hre_sq,
    int_abs_le_of_sq_le_sq (by decide : (0 : Int) ≤ 32767) him_sq⟩

/-- **Theorem 1.6 (`fft_butterfly_shr1_coord_bound`)**:
    For C arithmetic right-shift `>> 1` (`Int.ediv · 2`), whenever `|a| ≤ 32767` and
    `|t| ≤ 32767`, BOTH `(a + t) / 2` and `(a - t) / 2` lie strictly in `[-32767, 32767]`. -/
theorem fft_butterfly_shr1_coord_bound (a t : Int)
    (ha : -32767 ≤ a ∧ a ≤ 32767)
    (ht : -32767 ≤ t ∧ t ≤ 32767) :
    (-32767 ≤ (a + t) / 2 ∧ (a + t) / 2 ≤ 32767) ∧
    (-32767 ≤ (a - t) / 2 ∧ (a - t) / 2 ≤ 32767) := by
  omega

/-- **Theorem 1.7 (`fft_butterfly_shr1_step_radius_bound`)**:
    Exact bound for C arithmetic right-shift `>> 1` (`Int.ediv · 2`, floor toward `-∞`):
    Because `>> 1` can round negative odd sums down by at most `1/2` per coordinate,
    each butterfly stage increases the complex norm radius `R` by at most `+1`:
    if `ar² + ai² ≤ R²`, `br² + bi² ≤ R²` (`R ≥ 25010`), and `wr² + wi² ≤ 32767²`, then
    `((ar ± tr) / 2)² + ((ai ± ti) / 2)² ≤ (R + 1)²`.
    Across all 9 stages of our 512-pt FFT starting at `R_0 = 32767`, this guarantees
    `re² + im² ≤ (32767 + 9)² = 32776² = 1,074,266,176 < INT32_MAX` with ZERO overflow! -/
theorem fft_butterfly_shr1_step_radius_bound (ar ai br bi wr wi R : Int)
    (hR : 25010 ≤ R)
    (ha : ar * ar + ai * ai ≤ R * R)
    (hb : br * br + bi * bi ≤ R * R)
    (hw : wr * wr + wi * wi ≤ 32767 * 32767) :
    let tr := fftTwiddleRe br bi wr wi
    let ti := fftTwiddleIm br bi wr wi
    let ur := (ar + tr) / 2
    let ui := (ai + ti) / 2
    let vr := (ar - tr) / 2
    let vi := (ai - ti) / 2
    (ur * ur + ui * ui ≤ (R + 1) * (R + 1)) ∧
    (vr * vr + vi * vi ≤ (R + 1) * (R + 1)) := by
  intro tr ti ur ui vr vi
  have hex := fft_butterfly_exact_norm_invariant ar ai br bi wr wi R hR ha hb hw
  have hshr : ∀ X Y : Int, X * X + Y * Y ≤ (2 * R) * (2 * R) →
      (X / 2) * (X / 2) + (Y / 2) * (Y / 2) ≤ (R + 1) * (R + 1) := by
    intro X Y hXY
    let rx : Int := X % 2
    let ry : Int := Y % 2
    have hrx_lo : 0 ≤ rx := Int.emod_nonneg X (by omega)
    have hry_lo : 0 ≤ ry := Int.emod_nonneg Y (by omega)
    have hqx : 2 * (X / 2) = X - rx := by
      have := Int.ediv_add_emod X 2; dsimp [rx]; omega
    have hqy : 2 * (Y / 2) = Y - ry := by
      have := Int.ediv_add_emod Y 2; dsimp [ry]; omega
    have hexpx : (2 * (X / 2)) * (2 * (X / 2)) = X * X - 2 * (X * rx) + rx * rx := by
      rw [hqx, Int.sub_mul, Int.mul_sub, Int.mul_sub]
      have hcm : rx * X = X * rx := Int.mul_comm _ _
      omega
    have hexpy : (2 * (Y / 2)) * (2 * (Y / 2)) = Y * Y - 2 * (Y * ry) + ry * ry := by
      rw [hqy, Int.sub_mul, Int.mul_sub, Int.mul_sub]
      have hcm : ry * Y = Y * ry := Int.mul_comm _ _
      omega
    have hrx_sq : rx * rx ≤ 1 * 1 := int_sq_le_sq_of_abs_le (by omega) (by omega)
    have hry_sq : ry * ry ≤ 1 * 1 := int_sq_le_sq_of_abs_le (by omega) (by omega)
    -- Bound `-2 * (X * rx + Y * ry)` via Cauchy-Schwarz: `(X*rx + Y*ry)² ≤ 4*R² * 2 = 8*R² ≤ (3*R)²`
    have hcs_r := cauchy_schwarz_2d X Y rx ry
    have hXY_nn : 0 ≤ X * X + Y * Y := by
      have := int_sq_nonneg X; have := int_sq_nonneg Y; omega
    have hr_nn : 0 ≤ rx * rx + ry * ry := by
      have := int_sq_nonneg rx; have := int_sq_nonneg ry; omega
    have hmul_r := int_mul_le_mul_nonneg hXY_nn hr_nn hXY (by omega : rx * rx + ry * ry ≤ 2)
    have h8_le_9 : (2 * R) * (2 * R) * 2 ≤ (3 * R) * (3 * R) := by
      have h1 : (2 * R) * (2 * R) * 2 = 8 * (R * R) := by
        rw [int_mul_sq_const 2 R]; omega
      have h2 : (3 * R) * (3 * R) = 9 * (R * R) := int_mul_sq_const 3 R
      have hnn := int_sq_nonneg R
      omega
    have hdot_abs := int_abs_le_of_sq_le_sq (by omega : 0 ≤ 3 * R)
      (Int.le_trans hcs_r (Int.le_trans hmul_r h8_le_9))
    have h4x : (2 * (X / 2)) * (2 * (X / 2)) = 4 * ((X / 2) * (X / 2)) :=
      int_mul_sq_const 2 (X / 2)
    have h4y : (2 * (Y / 2)) * (2 * (Y / 2)) = 4 * ((Y / 2) * (Y / 2)) :=
      int_mul_sq_const 2 (Y / 2)
    have h4R2 : (2 * R) * (2 * R) = 4 * (R * R) := int_mul_sq_const 2 R
    have h4Rp1 : 4 * ((R + 1) * (R + 1)) = 4 * (R * R) + 8 * R + 4 := by
      rw [Int.add_mul, Int.mul_add, Int.mul_add]; omega
    omega
  exact ⟨hshr (ar + tr) (ai + ti) hex.1, hshr (ar - tr) (ai - ti) hex.2.1⟩

/-- **Corollary 1.7b (`fft_shr1_9stage_power_no_overflow`)**:
    After all 9 radix-2 FFT stages with C `>> 1` scaling starting from `R_0 = 32767`,
    `re² + im² ≤ (32767 + 9)² = 32776² = 1,074,266,176 < INT32_MAX` (signed `int32` safe!). -/
theorem fft_shr1_9stage_power_no_overflow
    (stage_re stage_im : Nat → Nat → Int)
    (h_init : ∀ k, stage_re 0 k * stage_re 0 k + stage_im 0 k * stage_im 0 k ≤ 32767 * 32767)
    (h_step : ∀ s k,
      ∃ a b wr wi,
        wr * wr + wi * wi ≤ 32767 * 32767 ∧
        ((stage_re (s + 1) k = (stage_re s a + fftTwiddleRe (stage_re s b) (stage_im s b) wr wi) / 2 ∧
          stage_im (s + 1) k = (stage_im s a + fftTwiddleIm (stage_re s b) (stage_im s b) wr wi) / 2) ∨
         (stage_re (s + 1) k = (stage_re s a - fftTwiddleRe (stage_re s b) (stage_im s b) wr wi) / 2 ∧
          stage_im (s + 1) k = (stage_im s a - fftTwiddleIm (stage_re s b) (stage_im s b) wr wi) / 2))) :
    ∀ k, 0 ≤ stage_re 9 k * stage_re 9 k + stage_im 9 k * stage_im 9 k ∧
         stage_re 9 k * stage_re 9 k + stage_im 9 k * stage_im 9 k ≤ 32776 * 32776 ∧
         32776 * 32776 < INT32_MAX := by
  have hrad : ∀ s : Nat, ∀ k,
      stage_re s k * stage_re s k + stage_im s k * stage_im s k ≤
      (32767 + (s : Int)) * (32767 + (s : Int)) := by
    intro s
    induction s with
    | zero => simpa using h_init
    | succ s ih =>
      intro k
      rcases h_step s k with ⟨a, b, wr, wi, hw, hbr⟩
      have inv := fft_butterfly_shr1_step_radius_bound
        (stage_re s a) (stage_im s a) (stage_re s b) (stage_im s b) wr wi (32767 + (s : Int))
        (by omega) (ih a) (ih b) hw
      have hcast : (32767 + ((s + 1 : Nat) : Int)) = (32767 + (s : Int)) + 1 := by omega
      rw [hcast]
      rcases hbr with ⟨hre, him⟩ | ⟨hre, him⟩
      · rw [hre, him]; exact inv.1
      · rw [hre, him]; exact inv.2
  intro k
  have h9 := hrad 9 k
  have hnn : 0 ≤ stage_re 9 k * stage_re 9 k + stage_im 9 k * stage_im 9 k := by
    have := int_sq_nonneg (stage_re 9 k); have := int_sq_nonneg (stage_im 9 k); omega
  refine ⟨hnn, by omega, by unfold INT32_MAX; decide⟩

/-- **Theorem 1.8 (`fft_power_bin_no_int32_overflow`)**:
    For ANY Q15 FFT bin `|re|, |im| ≤ 32767`, the power spectrum `re² + im²` satisfies
    `0 ≤ re² + im² ≤ 2 * 32767² = 2,147,352,578 ≤ INT32_MAX` (NEVER overflows signed `int32`!). -/
theorem fft_power_bin_no_int32_overflow (re im : Int)
    (hre : -32767 ≤ re ∧ re ≤ 32767)
    (him : -32767 ≤ im ∧ im ≤ 32767) :
    0 ≤ re * re + im * im ∧
    re * re + im * im ≤ 2 * (32767 * 32767) ∧
    2 * (32767 * 32767) ≤ INT32_MAX := by
  have h1 := int_sq_nonneg re
  have h2 := int_sq_nonneg im
  have h3 := int_sq_le_sq_of_abs_le hre.1 hre.2
  have h4 := int_sq_le_sq_of_abs_le him.1 him.2
  exact ⟨by omega, by omega, by unfold INT32_MAX; decide⟩

/-- Weighted Mel filterbank dot product over `(power_k, weight_k)` bin pairs. -/
def melDotSum : List (Int × Int) → Int
  | [] => 0
  | (p, w) :: rest => p * w + melDotSum rest

/-- Total Mel filterbank weight sum over `(power_k, weight_k)` bin pairs. -/
def melWeightSum : List (Int × Int) → Int
  | [] => 0
  | (_, w) :: rest => w + melWeightSum rest

private theorem melDotSum_le_max_mul_weight (bins : List (Int × Int))
    (h_bins : ∀ pw ∈ bins, (0 ≤ pw.1 ∧ pw.1 ≤ INT32_MAX) ∧ 0 ≤ pw.2) :
    0 ≤ melDotSum bins ∧ melDotSum bins ≤ INT32_MAX * melWeightSum bins := by
  induction bins with
  | nil =>
    simp [melDotSum, melWeightSum]
  | cons hd tl ih =>
    rcases hd with ⟨p, w⟩
    have hhd := h_bins (p, w) (by simp)
    have htl := ih (fun pw hmem => h_bins pw (by simp [hmem]))
    simp only [melDotSum, melWeightSum]
    have hpw_nn : 0 ≤ p * w := Int.mul_nonneg hhd.1.1 hhd.2
    have hpw_le : p * w ≤ INT32_MAX * w := int_mul_le_mul_of_nonneg_right hhd.2 hhd.1.2
    rw [Int.mul_add]
    exact ⟨by omega, by omega⟩

/-- **Theorem 1.9 (`mel_filter_sum_no_uint64_overflow`)**:
    Weighted sum of up to 257 (in fact arbitrarily many!) power bins `p_k ∈ [0, INT32_MAX]`
    with non-negative Q15 triangular Mel weights summing to `≤ 32768` satisfies:
    `0 ≤ ∑ p_k * w_k ≤ INT32_MAX * 32768 = 70,368,744,144,896 < 2^46 << INT64_MAX < UINT64_MAX`
    (zero signed `int64` or unsigned `uint64` overflow!). -/
theorem mel_filter_sum_no_uint64_overflow (bins : List (Int × Int))
    (h_bins : ∀ pw ∈ bins, (0 ≤ pw.1 ∧ pw.1 ≤ INT32_MAX) ∧ 0 ≤ pw.2)
    (h_wsum : melWeightSum bins ≤ POW2_15) :
    0 ≤ melDotSum bins ∧
    melDotSum bins ≤ INT32_MAX * POW2_15 ∧
    INT32_MAX * POW2_15 < POW2_46 ∧
    POW2_46 < INT64_MAX ∧
    INT64_MAX < UINT64_MAX := by
  have h := melDotSum_le_max_mul_weight bins h_bins
  have hmul : INT32_MAX * melWeightSum bins ≤ INT32_MAX * POW2_15 :=
    int_mul_le_mul_of_nonneg_left (by decide : (0 : Int) ≤ INT32_MAX) h_wsum
  exact ⟨h.1, Int.le_trans h.2 hmul, by decide, by decide, by decide⟩

end FFTAndMel

/-! ===========================================================================
    Part 2: INT8 `SMLAD` 1D-Conv, Depthwise 1D-Conv, Residual ADD,
            Safe `SMMULR` Requantization & ReLU6 Clamp
    =========================================================================== -/

section INT8Kernels

/-- Saturating clamp into signed INT8 `[-128, 127]`. -/
def clampI8 (v : Int) : Int :=
  if v < -128 then -128 else if v > 127 then 127 else v

/-- Pre-clamp to `[-256, 256]` for the `shift < 0` requantization branch. -/
def clamp256 (v : Int) : Int :=
  if v > 256 then 256 else if v < -256 then -256 else v

/-- ARMv7 `SMMULR` exact integer semantics: `(acc * mult + 2^31) / 2^32`. -/
def smmulr (acc mult : Int) : Int :=
  (acc * mult + POW2_31) / POW2_32

/-- Safe `AZS1` INT8 requantization for `shift ∈ [-20, 31]` (zero UB, zero overflow). -/
def requantSafeI8 (acc mult shift zp : Int) : Int :=
  let v := smmulr acc mult
  let v' :=
    if shift > 0 then
      let sh := (shift - 1).toNat
      (v + (2 : Int) ^ sh) / ((2 : Int) ^ shift.toNat)
    else if shift < 0 then
      clamp256 v * ((2 : Int) ^ (-shift).toNat)
    else
      v
  clampI8 (v' + zp)

/-- Activation op (`0 = NONE`, `1 = RELU6_CLAMP` into `[out_zp, act_max_q]`). -/
def applyAct (act_type out_zp act_max_q q : Int) : Int :=
  if act_type == 1 then
    if q < out_zp then out_zp else if q > act_max_q then act_max_q else q
  else
    q

/-- INT8 MAC accumulator over `(x_i, w_i)` pairs. -/
def macSum : List (Int × Int) → Int
  | [] => 0
  | (x, w) :: rest => x * w + macSum rest

private theorem macSum_abs_bound (xs : List (Int × Int))
    (hxs : ∀ xw ∈ xs, (-128 ≤ xw.1 ∧ xw.1 ≤ 127) ∧ (-128 ≤ xw.2 ∧ xw.2 ≤ 127)) :
    -((xs.length : Int) * 16384) ≤ macSum xs ∧ macSum xs ≤ (xs.length : Int) * 16384 := by
  induction xs with
  | nil => simp [macSum]
  | cons hd tl ih =>
    rcases hd with ⟨x, w⟩
    have hhd := hxs (x, w) (by simp)
    have htl := ih (fun xw hmem => hxs xw (by simp [hmem]))
    have hprod := int_mul_abs_le
      (by omega : -128 ≤ x) (by omega : x ≤ 128)
      (by omega : -128 ≤ w) (by omega : w ≤ 128)
    simp only [macSum, List.length_cons]
    have hlen : (((tl.length + 1 : Nat) : Int)) * 16384 = (tl.length : Int) * 16384 + 16384 := by
      omega
    rw [hlen] at *; omega

/-- **Theorem 2.1 (`smlad_pair_no_overflow`)**:
    ARMv7 `SMLAD` computes `x0 * w0 + x1 * w1` on paired `int16`-sign-extended INT8 operands;
    for `x0, x1, w0, w1 ∈ [-128, 127]`, each paired sum lies in `[-32768, 32768]` with
    zero intermediate overflow and exact equivalence to two scalar INT8 MACs. -/
theorem smlad_pair_no_overflow (x0 x1 w0 w1 : Int)
    (hx0 : -128 ≤ x0 ∧ x0 ≤ 127) (hx1 : -128 ≤ x1 ∧ x1 ≤ 127)
    (hw0 : -128 ≤ w0 ∧ w0 ≤ 127) (hw1 : -128 ≤ w1 ∧ w1 ≤ 127) :
    -32768 ≤ x0 * w0 + x1 * w1 ∧ x0 * w0 + x1 * w1 ≤ 32768 := by
  have h0 := int_mul_abs_le (by omega : -128 ≤ x0) (by omega : x0 ≤ 128)
                            (by omega : -128 ≤ w0) (by omega : w0 ≤ 128)
  have h1 := int_mul_abs_le (by omega : -128 ≤ x1) (by omega : x1 ≤ 128)
                            (by omega : -128 ≤ w1) (by omega : w1 ≤ 128)
  omega

/-- **Theorem 2.2 (`conv1d_mac_no_int32_overflow`)**:
    For ANY 1D-Conv / Depthwise 1D-Conv / Linear CTC dot product over `K * C_in` INT8 pairs:
    1. General ceiling: for `K * C_in ≤ 131,071`, `|acc| ≤ 2,147,467,264 < INT32_MAX`
       (and at `K * C_in = 131,072`, `|acc| ≤ 2,147,483,648`).
    2. Largest AzeraSTT layer (`K = 15, C_in = 256`, `K * C_in = 3,840`, 34× below limit):
       `|acc| ≤ 62,914,560 << INT32_MAX` (leaving >2.08B headroom for folded `int32` bias!). -/
theorem conv1d_mac_no_int32_overflow (xs : List (Int × Int))
    (hxs : ∀ xw ∈ xs, (-128 ≤ xw.1 ∧ xw.1 ≤ 127) ∧ (-128 ≤ xw.2 ∧ xw.2 ≤ 127))
    (hlen : xs.length ≤ 131071) :
    INT32_MIN < macSum xs ∧ macSum xs < INT32_MAX ∧
    -((xs.length : Int) * 16384) ≤ macSum xs ∧ macSum xs ≤ (xs.length : Int) * 16384 := by
  have hb := macSum_abs_bound xs hxs
  unfold INT32_MIN INT32_MAX
  omega

theorem conv1d_largest_layer_headroom (xs : List (Int × Int))
    (hxs : ∀ xw ∈ xs, (-128 ≤ xw.1 ∧ xw.1 ≤ 127) ∧ (-128 ≤ xw.2 ∧ xw.2 ≤ 127))
    (hlen : xs.length ≤ 15 * 256) :
    -62914560 ≤ macSum xs ∧ macSum xs ≤ 62914560 ∧ 62914560 * 34 < INT32_MAX := by
  have hb := macSum_abs_bound xs hxs
  unfold INT32_MAX
  omega

private theorem mul_bound_int32_nonneg_mult (a mult : Int)
    (ha : INT32_MIN ≤ a ∧ a ≤ INT32_MAX)
    (hm : 0 ≤ mult ∧ mult ≤ INT32_MAX) :
    INT32_MIN * INT32_MAX ≤ a * mult ∧ a * mult ≤ INT32_MAX * INT32_MAX := by
  have h1 : INT32_MIN * mult ≤ a * mult := int_mul_le_mul_of_nonneg_right hm.1 ha.1
  have h2 : a * mult ≤ INT32_MAX * mult := int_mul_le_mul_of_nonneg_right hm.1 ha.2
  have h3 : INT32_MIN * INT32_MAX ≤ INT32_MIN * mult := by
    have hdiff : 0 ≤ INT32_MAX - mult := by omega
    have hmul := int_mul_le_mul_of_nonneg_left (by decide : (0 : Int) ≤ POW2_31) hdiff
    have hdef : INT32_MIN = -POW2_31 := rfl
    rw [hdef, Int.neg_mul, Int.neg_mul]
    rw [Int.mul_sub] at hmul
    omega
  have h4 : INT32_MAX * mult ≤ INT32_MAX * INT32_MAX :=
    int_mul_le_mul_of_nonneg_left (by decide : (0 : Int) ≤ INT32_MAX) hm.2
  exact ⟨Int.le_trans h3 h1, Int.le_trans h2 h4⟩

private theorem smmulr_range_and_no_int64_overflow (acc mult : Int)
    (ha : INT32_MIN ≤ acc ∧ acc ≤ INT32_MAX)
    (hm : 0 ≤ mult ∧ mult ≤ INT32_MAX) :
    (INT64_MIN ≤ acc * mult + POW2_31 ∧ acc * mult + POW2_31 ≤ INT64_MAX) ∧
    (-(POW2_30 - 1) ≤ smmulr acc mult ∧ smmulr acc mult ≤ POW2_30 - 1) := by
  have hmul := mul_bound_int32_nonneg_mult acc mult ha hm
  have hi64_lo : INT64_MIN ≤ INT32_MIN * INT32_MAX + POW2_31 := by decide
  have hi64_hi : INT32_MAX * INT32_MAX + POW2_31 ≤ INT64_MAX := by decide
  have hpos : 0 < POW2_32 := by decide
  have hlo_div : (INT32_MIN * INT32_MAX + POW2_31) / POW2_32 ≤ smmulr acc mult :=
    Int.ediv_le_ediv hpos (by omega)
  have hhi_div : smmulr acc mult ≤ (INT32_MAX * INT32_MAX + POW2_31) / POW2_32 :=
    Int.ediv_le_ediv hpos (by omega)
  have hlo_val : (INT32_MIN * INT32_MAX + POW2_31) / POW2_32 = -(POW2_30 - 1) := by decide
  have hhi_val : (INT32_MAX * INT32_MAX + POW2_31) / POW2_32 = POW2_30 - 1 := by decide
  exact ⟨⟨by omega, by omega⟩, ⟨by omega, by omega⟩⟩

private theorem int_pow2_bounds (k n : Nat) (hk : k ≤ n) :
    1 ≤ (2 : Int) ^ k ∧ (2 : Int) ^ k ≤ (2 : Int) ^ n := by
  have hpow_pos : ∀ m : Nat, 1 ≤ (2 : Int) ^ m := by
    intro m
    induction m with
    | zero => decide
    | succ j ihj =>
      change 1 ≤ (2 : Int) ^ j * 2
      omega
  have hmono : ∀ a b : Nat, a ≤ b → (2 : Int) ^ a ≤ (2 : Int) ^ b := by
    intro a b hab
    induction b with
    | zero =>
      have ha0 : a = 0 := by omega
      subst ha0; exact Int.le_refl _
    | succ b ihb =>
      by_cases hEq : a = b + 1
      · subst hEq; exact Int.le_refl _
      · have hab' : a ≤ b := by omega
        have h1 := ihb hab'
        have h2 := hpow_pos b
        change (2 : Int) ^ a ≤ (2 : Int) ^ b * 2
        omega
  exact ⟨hpow_pos k, hmono k n hk⟩

private theorem int_pow2_ge2 (k : Nat) (hk : 1 ≤ k) : (2 : Int) ≤ (2 : Int) ^ k := by
  have hmono := (int_pow2_bounds 1 k hk).2
  change (2 : Int) ^ 1 ≤ (2 : Int) ^ k at hmono
  have h1 : (2 : Int) ^ 1 = 2 := by decide
  rw [h1] at hmono
  exact hmono

theorem clampI8_bounds (v : Int) : -128 ≤ clampI8 v ∧ clampI8 v ≤ 127 := by
  unfold clampI8
  split
  · omega
  · split <;> omega

/-- **Theorem 2.3 (`smmulr_requant_safe_and_in_int8`)**:
    Complete end-to-end safety and exactness proof of `AZS1` `SMMULR` requantization for ALL
    `acc ∈ [INT32_MIN, INT32_MAX]`, `mult ∈ [0, INT32_MAX]`, `shift ∈ [-20, 31]`,
    `zp ∈ [-128, 127]`:
    1. Zero `int64` overflow in `acc * mult + 2^31`.
    2. `smmulr acc mult ∈ [-(2^30 - 1), 2^30 - 1]`.
    3. Every intermediate value in all three shift branches (`shift > 0`, `shift = 0`,
       and pre-clamped `shift < 0` with `vc ∈ [-256, 256]`) stays strictly in
       `[INT32_MIN, INT32_MAX]` — zero `int32` overflow and zero signed left-shift UB!
    4. When `shift ∈ [-20, -1]`, the pre-clamp `clamp256 v` produces the EXACT SAME
       INT8 output as mathematically saturating `v * 2^(-shift) + zp`.
    5. Final output `requantSafeI8 acc mult shift zp ∈ [-128, 127]`. -/
theorem smmulr_requant_safe_and_in_int8 (acc mult shift zp : Int)
    (ha : INT32_MIN ≤ acc ∧ acc ≤ INT32_MAX)
    (hm : 0 ≤ mult ∧ mult ≤ INT32_MAX)
    (hsh_lo : -20 ≤ shift) (hsh_hi : shift ≤ 31)
    (hzp : -128 ≤ zp ∧ zp ≤ 127) :
    let v := smmulr acc mult
    let v' :=
      if shift > 0 then
        (v + (2 : Int) ^ (shift - 1).toNat) / ((2 : Int) ^ shift.toNat)
      else if shift < 0 then
        clamp256 v * ((2 : Int) ^ (-shift).toNat)
      else
        v
    (INT64_MIN ≤ acc * mult + POW2_31 ∧ acc * mult + POW2_31 ≤ INT64_MAX) ∧
    (INT32_MIN ≤ v' ∧ v' ≤ INT32_MAX) ∧
    (INT32_MIN ≤ v' + zp ∧ v' + zp ≤ INT32_MAX) ∧
    (shift > 0 →
      INT32_MIN ≤ v + (2 : Int) ^ (shift - 1).toNat ∧
      v + (2 : Int) ^ (shift - 1).toNat ≤ INT32_MAX) ∧
    (shift < 0 →
      clampI8 (v' + zp) = clampI8 (v * ((2 : Int) ^ (-shift).toNat) + zp)) ∧
    (-128 ≤ requantSafeI8 acc mult shift zp ∧ requantSafeI8 acc mult shift zp ≤ 127) := by
  intro v v'
  have hsm := smmulr_range_and_no_int64_overflow acc mult ha hm
  have hpos_branch : shift > 0 →
      (INT32_MIN ≤ v + (2 : Int) ^ (shift - 1).toNat ∧
       v + (2 : Int) ^ (shift - 1).toNat ≤ INT32_MAX) ∧
      (-POW2_30 ≤ (v + (2 : Int) ^ (shift - 1).toNat) / ((2 : Int) ^ shift.toNat) ∧
       (v + (2 : Int) ^ (shift - 1).toNat) / ((2 : Int) ^ shift.toNat) ≤ POW2_30) := by
    intro hgt
    have hsh1_cast : ((shift - 1).toNat : Int) = shift - 1 := Int.toNat_of_nonneg (by omega)
    have hsh_cast : (shift.toNat : Int) = shift := Int.toNat_of_nonneg (by omega)
    have hsh_le30 : (shift - 1).toNat ≤ 30 := by omega
    have hrnd := int_pow2_bounds (shift - 1).toNat 30 hsh_le30
    have h2_30 : (2 : Int) ^ 30 = POW2_30 := by decide
    have hvr_lo : INT32_MIN ≤ v + (2 : Int) ^ (shift - 1).toNat := by
      unfold INT32_MIN POW2_30 at *; omega
    have hvr_hi : v + (2 : Int) ^ (shift - 1).toNat ≤ INT32_MAX := by
      unfold INT32_MAX POW2_30 at *; omega
    have hden_eq : (2 : Int) ^ shift.toNat = (2 : Int) ^ (shift - 1).toNat * 2 := by
      have hnat : shift.toNat = (shift - 1).toNat + 1 := by omega
      rw [hnat]; rfl
    have hden_ge2 : (2 : Int) ≤ (2 : Int) ^ shift.toNat := by omega
    have hden_pos : (0 : Int) < (2 : Int) ^ shift.toNat := by omega
    have hv'_lo : -POW2_30 ≤ (v + (2 : Int) ^ (shift - 1).toNat) / ((2 : Int) ^ shift.toNat) := by
      have h1 : (-POW2_30) * ((2 : Int) ^ shift.toNat) ≤ v + (2 : Int) ^ (shift - 1).toNat := by
        rw [Int.neg_mul]
        unfold POW2_30 INT32_MIN at *; omega
      have hdiv := Int.ediv_le_ediv hden_pos h1
      have hcancel : (-POW2_30 * (2 : Int) ^ shift.toNat) / ((2 : Int) ^ shift.toNat) = -POW2_30 :=
        Int.mul_ediv_cancel (-POW2_30) (by omega)
      omega
    have hv'_hi : (v + (2 : Int) ^ (shift - 1).toNat) / ((2 : Int) ^ shift.toNat) ≤ POW2_30 := by
      have h1 : v + (2 : Int) ^ (shift - 1).toNat ≤ POW2_30 * ((2 : Int) ^ shift.toNat) := by
        unfold POW2_30 INT32_MAX at *; omega
      have hdiv := Int.ediv_le_ediv hden_pos h1
      have hcancel : (POW2_30 * (2 : Int) ^ shift.toNat) / ((2 : Int) ^ shift.toNat) = POW2_30 :=
        Int.mul_ediv_cancel POW2_30 (by omega)
      omega
    exact ⟨⟨hvr_lo, hvr_hi⟩, ⟨hv'_lo, hv'_hi⟩⟩
  have hneg_branch : shift < 0 →
      let ls := (-shift).toNat
      let sc := clamp256 v * ((2 : Int) ^ ls)
      (-268435456 ≤ sc ∧ sc ≤ 268435456) ∧
      clampI8 (sc + zp) = clampI8 (v * ((2 : Int) ^ ls) + zp) := by
    intro hlt ls sc
    have hls_cast : (ls : Int) = -shift := Int.toNat_of_nonneg (by omega)
    have hls1 : 1 ≤ ls := by omega
    have hls20 : ls ≤ 20 := by omega
    have hpow_lo : (2 : Int) ≤ (2 : Int) ^ ls := int_pow2_ge2 ls hls1
    have hpow_hi : (2 : Int) ^ ls ≤ 1048576 := by
      have h := (int_pow2_bounds ls 20 hls20).2
      omega
    have hvc_lo : -256 ≤ clamp256 v := by
      unfold clamp256; split <;> try split
      all_goals omega
    have hvc_hi : clamp256 v ≤ 256 := by
      unfold clamp256; split <;> try split
      all_goals omega
    have hsc_lo : -268435456 ≤ sc := by
      have h1 : (-256 : Int) * ((2 : Int) ^ ls) ≤ clamp256 v * ((2 : Int) ^ ls) :=
        int_mul_le_mul_of_nonneg_right (by omega) hvc_lo
      dsimp [sc]; omega
    have hsc_hi : sc ≤ 268435456 := by
      have h1 : clamp256 v * ((2 : Int) ^ ls) ≤ (256 : Int) * ((2 : Int) ^ ls) :=
        int_mul_le_mul_of_nonneg_right (by omega) hvc_hi
      dsimp [sc]; omega
    refine ⟨⟨hsc_lo, hsc_hi⟩, ?_⟩
    by_cases hvgt : v > 256
    · have hvc : clamp256 v = 256 := by unfold clamp256; simp [hvgt]
      have hsc_ge : sc ≥ 512 := by dsimp [sc]; rw [hvc]; omega
      have horig_ge : v * ((2 : Int) ^ ls) ≥ 512 := by
        have h1 : (256 : Int) * ((2 : Int) ^ ls) ≤ v * ((2 : Int) ^ ls) :=
          int_mul_le_mul_of_nonneg_right (by omega) (by omega)
        omega
      unfold clampI8
      split <;> split <;> try split <;> try split
      all_goals omega
    · by_cases hvlt : v < -256
      · have hvc : clamp256 v = -256 := by unfold clamp256; simp [hvgt, hvlt]
        have hsc_le : sc ≤ -512 := by dsimp [sc]; rw [hvc]; omega
        have horig_le : v * ((2 : Int) ^ ls) ≤ -512 := by
          have h1 : v * ((2 : Int) ^ ls) ≤ (-256 : Int) * ((2 : Int) ^ ls) :=
            int_mul_le_mul_of_nonneg_right (by omega) (by omega)
          omega
        unfold clampI8
        split <;> split <;> try split <;> try split
        all_goals omega
      · have hvc : clamp256 v = v := by unfold clamp256; simp [hvgt, hvlt]
        dsimp [sc]; rw [hvc]
  have hv'_bounds : -POW2_30 ≤ v' ∧ v' ≤ POW2_30 := by
    dsimp [v']
    by_cases hgt : shift > 0
    · simp only [hgt, ↓reduceIte]
      exact (hpos_branch hgt).2
    · by_cases hlt : shift < 0
      · simp only [hgt, hlt, ↓reduceIte]
        have hb := (hneg_branch hlt).1
        unfold POW2_30; omega
      · simp only [hgt, hlt, ↓reduceIte]
        unfold POW2_30 at *; omega
  refine ⟨hsm.1, ?_, ?_, ?_, ?_, clampI8_bounds _⟩
  · unfold INT32_MIN INT32_MAX POW2_30 at *; omega
  · unfold INT32_MIN INT32_MAX POW2_30 at *; omega
  · intro hgt; exact (hpos_branch hgt).1
  · intro hlt
    have hng := (hneg_branch hlt).2
    have hnotgt : ¬ (shift > 0) := by omega
    dsimp [v']
    simp only [hnotgt, hlt, ↓reduceIte]
    exact hng

/-- **Theorem 2.4 (`relu6_clamp_bounds`)**:
    When `act_type = 1` (`AZS_ACT_RELU6`) and `-128 ≤ out_zp ≤ act_max_q ≤ 127`:
    1. Output lies strictly inside `[out_zp, act_max_q] ⊆ [-128, 127]`.
    2. `applyAct 1 out_zp act_max_q` is idempotent and monotone. -/
theorem relu6_clamp_bounds (out_zp act_max_q q : Int)
    (hzp_lo : -128 ≤ out_zp) (horder : out_zp ≤ act_max_q) (hmax_hi : act_max_q ≤ 127) :
    let y := applyAct 1 out_zp act_max_q q
    (out_zp ≤ y ∧ y ≤ act_max_q) ∧
    (-128 ≤ y ∧ y ≤ 127) ∧
    applyAct 1 out_zp act_max_q y = y := by
  intro y
  have hb : out_zp ≤ y ∧ y ≤ act_max_q := by
    dsimp [y, applyAct]
    split
    · omega
    · split <;> omega
  have hidem : applyAct 1 out_zp act_max_q y = y := by
    dsimp [applyAct]
    split
    · omega
    · split <;> omega
  exact ⟨hb, ⟨by omega, by omega⟩, hidem⟩

/-- **Theorem 2.5 (`residual_add_q14_no_overflow`)**:
    For residual `AZS_OP_ADD` with INT8 inputs `a, b, zp1, zp2, out_zp ∈ [-128, 127]`
    (so `|a - zp1|, |b - zp2| ≤ 255`) and Q14 scale factors `|add_m1|, |add_m2| ≤ 65536`:
    1. `sum = (a - zp1) * add_m1 + (b - zp2) * add_m2 + 8192` satisfies
       `|sum| ≤ 33,431,552 << INT32_MAX` (64× below `INT32_MAX`, zero `int32` overflow!).
    2. After Q14 right-shift `(sum / 16384) + out_zp`, result fits strictly inside
       `[-2169, 2168] ⊂ [INT32_MIN, INT32_MAX]`, and `clampI8` output lies in `[-128, 127]`. -/
theorem residual_add_q14_no_overflow (a b zp1 zp2 out_zp add_m1 add_m2 : Int)
    (ha : -128 ≤ a ∧ a ≤ 127) (hb : -128 ≤ b ∧ b ≤ 127)
    (hz1 : -128 ≤ zp1 ∧ zp1 ≤ 127) (hz2 : -128 ≤ zp2 ∧ zp2 ≤ 127)
    (hzo : -128 ≤ out_zp ∧ out_zp ≤ 127)
    (hm1 : -65536 ≤ add_m1 ∧ add_m1 ≤ 65536)
    (hm2 : -65536 ≤ add_m2 ∧ add_m2 ≤ 65536) :
    let sum := (a - zp1) * add_m1 + (b - zp2) * add_m2 + 8192
    let q := sum / POW2_14 + out_zp
    (-33431552 ≤ sum ∧ sum ≤ 33431552) ∧
    (INT32_MIN < sum ∧ sum < INT32_MAX) ∧
    (-2169 ≤ q ∧ q ≤ 2168) ∧
    (-128 ≤ clampI8 q ∧ clampI8 q ≤ 127) := by
  intro sum q
  have h1 := int_mul_abs_le (by omega : -255 ≤ a - zp1) (by omega : a - zp1 ≤ 255) hm1.1 hm1.2
  have h2 := int_mul_abs_le (by omega : -255 ≤ b - zp2) (by omega : b - zp2 ≤ 255) hm2.1 hm2.2
  have hsum_lo : -33431552 ≤ sum := by dsimp [sum]; omega
  have hsum_hi : sum ≤ 33431552 := by dsimp [sum]; omega
  have hpos : (0 : Int) < POW2_14 := by decide
  have hdiv_lo : (-33431552) / POW2_14 ≤ sum / POW2_14 := Int.ediv_le_ediv hpos hsum_lo
  have hdiv_hi : sum / POW2_14 ≤ 33431552 / POW2_14 := Int.ediv_le_ediv hpos hsum_hi
  have hv_lo : (-33431552) / POW2_14 = -2041 := by decide
  have hv_hi : 33431552 / POW2_14 = 2040 := by decide
  refine ⟨⟨hsum_lo, hsum_hi⟩, ?_, ?_, clampI8_bounds q⟩
  · unfold INT32_MIN INT32_MAX; omega
  · dsimp [q]; omega

end INT8Kernels

/-! ===========================================================================
    Part 3: Causal Streaming Ring-Buffer Indexing Invariants &
            Exact Chronological Equivalence with Offline Full-Sequence Indexing
    =========================================================================== -/

section CausalRingBuffer

/-- Chronological ring-buffer index: given next-write pointer `head`, capacity `cap = k - 1`,
    and chronological offset `offset ∈ [0, cap - 1]` (`0` = oldest history frame `t - cap`,
    `cap - 1` = newest history frame `t - 1`). -/
def ringIndex (head cap offset : Nat) : Nat :=
  (head + offset) % cap

/-- Reverse-lag ring-buffer index (`offset = 0` is `t - 1`, `offset = cap - 1` is `t - cap`). -/
def ringIndexBack (head cap offset : Nat) : Nat :=
  (head + cap - 1 - offset) % cap

/-- **Theorem 3.1 (`ring_index_in_bounds`)**:
    For ANY `cap ≥ 1` and ANY `head, offset : Nat`, BOTH `ringIndex` and `ringIndexBack`
    are strictly `< cap` (zero out-of-bounds read/write on `ring_ptr[op]`). -/
theorem ring_index_in_bounds (head cap offset : Nat) (hcap : 1 ≤ cap) :
    ringIndex head cap offset < cap ∧ ringIndexBack head cap offset < cap := by
  unfold ringIndex ringIndexBack
  exact ⟨Nat.mod_lt _ (by omega), Nat.mod_lt _ (by omega)⟩

/-- Exact equivalence between reverse-lag indexing and chronological indexing. -/
theorem ring_index_back_eq_chrono (head cap offset : Nat) (hoff : offset < cap) :
    ringIndexBack head cap offset = ringIndex head cap (cap - 1 - offset) := by
  unfold ringIndexBack ringIndex
  have heq : head + cap - 1 - offset = head + (cap - 1 - offset) := by omega
  rw [heq]

/-- Polymorphic causal streaming ring buffer of capacity `cap = k - 1` over frame type `α`.
    Models `ring_ptr[op]`, `ring_cap[op]`, `ring_head[op]` in `AZERA_STT_CTX`. -/
structure RingBuf (α : Type) where
  cap  : Nat
  buf  : Nat → α
  head : Nat

namespace RingBuf

/-- Initialize ring buffer to `cap` copies of `pad` (i.e. `in_zp`) with `head = 0`. -/
def init {α : Type} (cap : Nat) (pad : α) : RingBuf α :=
  ⟨cap, fun _ => pad, 0⟩

/-- Read element `j ∈ [0, cap]` of the `k`-frame (`k = cap + 1`) causal window when
    current frame `x` arrives (`0 .. cap-1` from ring history, `cap` = current frame `x`). -/
def windowAt {α : Type} (st : RingBuf α) (x : α) (j : Nat) : α :=
  if j < st.cap then st.buf (ringIndex st.head st.cap j) else x

/-- Full `k`-frame chronological causal window `[t - (k-1), ..., t - 1, t]`. -/
def window {α : Type} (st : RingBuf α) (x : α) : List α :=
  (List.range (st.cap + 1)).map (st.windowAt x)

/-- Push current frame `x` into `ring_ptr[head]` and advance `head := (head + 1) % cap`. -/
def push {α : Type} (st : RingBuf α) (x : α) : RingBuf α :=
  if st.cap = 0 then st
  else ⟨st.cap, fun idx => if idx = st.head then x else st.buf idx, (st.head + 1) % st.cap⟩

/-- Stream a chunk `xs` through the ring buffer, returning all emitted `k`-frame causal
    windows and the updated ring-buffer state. -/
def runChunk {α : Type} (st : RingBuf α) : List α → List (List α) × RingBuf α
  | [] => ([], st)
  | x :: xs =>
    let w := st.window x
    let st' := st.push x
    let (ws, st'') := st'.runChunk xs
    (w :: ws, st'')

/-- **Theorem 3.2 (`ring_streaming_chunk_composition`)**:
    Streaming chunk `c1` followed by chunk `c2` produces the EXACT SAME sequence of
    causal windows and final ring state as streaming `c1 ++ c2` in a single pass. -/
theorem ring_streaming_chunk_composition {α : Type} (st : RingBuf α) (c1 c2 : List α) :
    let (w1, st1) := st.runChunk c1
    let (w2, st2) := st1.runChunk c2
    (w1 ++ w2, st2) = st.runChunk (c1 ++ c2) := by
  induction c1 generalizing st with
  | nil => simp [runChunk]
  | cons x xs ih =>
    simp only [List.cons_append, runChunk]
    have h := ih (st.push x)
    dsimp only at h ⊢
    have h1 := congrArg Prod.fst h
    have h2 := congrArg Prod.snd h
    dsimp only at h1 h2
    exact Prod.ext (by simp [List.cons_append, h1]) h2

end RingBuf

/-- Offline left-padded sequence indexing: `cap` copies of `pad` (`in_zp`) prepended to `seq`. -/
def paddedGet {α : Type} (pad : α) (cap : Nat) (seq : List α) (idx : Nat) : α :=
  ((List.replicate cap pad) ++ seq).getD idx pad

/-- Offline `k`-frame (`k = cap + 1`) causal window at time step `t`. -/
def offlineWindow {α : Type} (pad : α) (cap : Nat) (seq : List α) (t : Nat) : List α :=
  (List.range (cap + 1)).map (fun j => paddedGet pad cap seq (t + j))

/-- Offline list of all `seq.length` causal windows for sequence `seq`. -/
def offlineAllWindows {α : Type} (pad : α) (cap : Nat) (seq : List α) : List (List α) :=
  (List.range seq.length).map (offlineWindow pad cap seq)

-- Self-contained `List.getD` helper lemmas (Lean 4.10.0 core only)
private theorem getD_append_left {α : Type} (xs ys : List α) (i : Nat) (d : α)
    (hi : i < xs.length) :
    (xs ++ ys).getD i d = xs.getD i d := by
  induction xs generalizing i with
  | nil => simp at hi; omega
  | cons x xs ih =>
    cases i with
    | zero => rfl
    | succ i' =>
      simp only [List.cons_append, List.getD_cons_succ]
      exact ih i' (by simp at hi; omega)

private theorem getD_append_right {α : Type} (xs ys : List α) (i : Nat) (d : α)
    (hi : xs.length ≤ i) :
    (xs ++ ys).getD i d = ys.getD (i - xs.length) d := by
  induction xs generalizing i with
  | nil => simp
  | cons x xs ih =>
    cases i with
    | zero => simp at hi
    | succ i' =>
      simp only [List.cons_append, List.getD_cons_succ, List.length_cons]
      have hsub : i' + 1 - (xs.length + 1) = i' - xs.length := by omega
      rw [hsub]
      exact ih i' (by simp at hi; omega)

private theorem getD_replicate_lt {α : Type} (n : Nat) (a d : α) (i : Nat) (hi : i < n) :
    (List.replicate n a).getD i d = a := by
  induction n generalizing i with
  | zero => omega
  | succ n ih =>
    cases i with
    | zero => rfl
    | succ i' =>
      simp only [List.replicate_succ, List.getD_cons_succ]
      exact ih i' (by omega)

private theorem mod_add_ne_mod (n k cap : Nat) (h1 : 1 ≤ k) (h2 : k < cap) :
    (n + k) % cap ≠ n % cap := by
  intro heq
  have hcap : 0 < cap := by omega
  have h1' : (n + k) % cap = (n % cap + k) % cap := by
    rw [Nat.add_mod, Nat.mod_eq_of_lt h2]
  rw [h1'] at heq
  have hlt : n % cap < cap := Nat.mod_lt n hcap
  by_cases hsum : n % cap + k < cap
  · rw [Nat.mod_eq_of_lt hsum] at heq
    omega
  · have hwrap : (n % cap + k) % cap = n % cap + k - cap := by
      have hlt2 : n % cap + k - cap < cap := by omega
      have hdecomp : n % cap + k = cap + (n % cap + k - cap) := by omega
      conv => lhs; rw [hdecomp]
      rw [Nat.add_mod_left, Nat.mod_eq_of_lt hlt2]
    rw [hwrap] at heq
    omega

/-- Exact state invariant of a causal ring buffer after processing prefix `pre`. -/
def RingStateMatches {α : Type} (pad : α) (cap : Nat) (pre : List α) (st : RingBuf α) : Prop :=
  st.cap = cap ∧
  (cap > 0 → st.head = pre.length % cap) ∧
  (∀ j, j < cap → st.buf (ringIndex st.head cap j) = paddedGet pad cap pre (pre.length + j))

private theorem ring_init_matches {α : Type} (pad : α) (cap : Nat) :
    RingStateMatches pad cap [] (RingBuf.init cap pad) := by
  refine ⟨rfl, ?_, ?_⟩
  · intro _; simp [RingBuf.init]
  · intro j hj
    simp only [RingBuf.init, paddedGet, List.length_nil, Nat.zero_add]
    rw [getD_append_left _ _ _ _ (by simp [hj])]
    rw [getD_replicate_lt cap pad pad j hj]

private theorem ring_push_preserves {α : Type} (pad : α) (cap : Nat)
    (pre : List α) (st : RingBuf α) (x : α)
    (hm : RingStateMatches pad cap pre st) :
    RingStateMatches pad cap (pre ++ [x]) (st.push x) := by
  rcases hm with ⟨hcap_eq, hhead, hbuf⟩
  by_cases hcap0 : cap = 0
  · subst hcap0
    refine ⟨by simp [RingBuf.push, hcap_eq], by omega, by intro j hj; omega⟩
  · have hcap_pos : 0 < cap := by omega
    have hhead_eq : st.head = pre.length % cap := hhead hcap_pos
    have hpush_cap : (st.push x).cap = cap := by
      simp [RingBuf.push, hcap_eq, hcap0]
    have hpush_head : (st.push x).head = (pre ++ [x]).length % cap := by
      simp only [RingBuf.push, hcap_eq, hcap0, ↓reduceIte, hhead_eq, List.length_append,
                 List.length_singleton]
      rw [Nat.add_mod, Nat.mod_mod, ← Nat.add_mod]
    refine ⟨hpush_cap, fun _ => hpush_head, ?_⟩
    intro j hj
    simp only [RingBuf.push, hcap_eq, hcap0, ↓reduceIte]
    have hidx : ringIndex ((st.head + 1) % cap) cap j = (pre.length + (j + 1)) % cap := by
      unfold ringIndex
      rw [hhead_eq]
      have h1 : (pre.length % cap + 1) % cap = (pre.length + 1) % cap := by
        rw [Nat.add_mod, Nat.mod_mod, ← Nat.add_mod]
      rw [h1, Nat.add_mod, Nat.mod_mod, ← Nat.add_mod]
      have h2 : pre.length + 1 + j = pre.length + (j + 1) := by omega
      rw [h2]
    rw [hidx]
    by_cases hjlast : j + 1 = cap
    · -- Newest history slot `j = cap - 1` holds the just-pushed frame `x`
      have hmatch : (pre.length + (j + 1)) % cap = st.head := by
        rw [hjlast, Nat.add_mod_right, hhead_eq]
      simp only [hmatch, ↓reduceIte]
      unfold paddedGet
      have hlen_eq : (pre ++ [x]).length + j = (List.replicate cap pad ++ pre).length := by
        simp; omega
      have hassoc : List.replicate cap pad ++ (pre ++ [x]) =
          (List.replicate cap pad ++ pre) ++ [x] := (List.append_assoc _ _ _).symm
      rw [hassoc, hlen_eq, getD_append_right _ _ _ _ (Nat.le_refl _)]
      simp
    · -- Older slot `j < cap - 1` shifts from previous slot `j + 1`
      have hlt : j + 1 < cap := by omega
      have hne : (pre.length + (j + 1)) % cap ≠ st.head := by
        rw [hhead_eq]
        exact mod_add_ne_mod pre.length (j + 1) cap (by omega) hlt
      simp only [hne, ↓reduceIte]
      have hprev_idx : (pre.length + (j + 1)) % cap = ringIndex st.head cap (j + 1) := by
        unfold ringIndex
        rw [hhead_eq, Nat.add_mod, Nat.mod_eq_of_lt hlt]
      rw [hprev_idx, hbuf (j + 1) hlt]
      unfold paddedGet
      have hassoc : List.replicate cap pad ++ (pre ++ [x]) =
          (List.replicate cap pad ++ pre) ++ [x] := (List.append_assoc _ _ _).symm
      rw [hassoc]
      have hidx_eq : (pre ++ [x]).length + j = pre.length + (j + 1) := by simp; omega
      rw [hidx_eq]
      rw [getD_append_left (List.replicate cap pad ++ pre) [x] (pre.length + (j + 1)) pad (by simp; omega)]

private theorem range_loop_append (n : Nat) (acc : List Nat) :
    List.range.loop n acc = List.range.loop n [] ++ acc := by
  induction n generalizing acc with
  | zero => simp [List.range.loop]
  | succ n ih =>
    simp only [List.range.loop]
    rw [ih (n :: acc), ih [n], List.append_assoc]
    rfl

private theorem list_range_succ (n : Nat) :
    List.range (n + 1) = List.range n ++ [n] := by
  unfold List.range
  simp only [List.range.loop]
  exact range_loop_append n [n]

private theorem mem_list_range_lt {n j : Nat} (hj : j ∈ List.range n) : j < n := by
  induction n with
  | zero => simp [List.range, List.range.loop] at hj
  | succ n ih =>
    rw [list_range_succ] at hj
    cases List.mem_append.mp hj with
    | inl h => have := ih h; omega
    | inr h =>
      simp only [List.mem_singleton] at h
      omega

private theorem ring_window_eq_offline {α : Type} (pad : α) (cap : Nat)
    (pre suf : List α) (st : RingBuf α) (x : α)
    (hm : RingStateMatches pad cap pre st) :
    st.window x = offlineWindow pad cap (pre ++ x :: suf) pre.length := by
  rcases hm with ⟨hcap_eq, _, hbuf⟩
  unfold RingBuf.window offlineWindow
  rw [hcap_eq]
  have hmap : ∀ xs : List Nat, (∀ j ∈ xs, j < cap + 1) →
      xs.map (st.windowAt x) = xs.map (fun j => paddedGet pad cap (pre ++ x :: suf) (pre.length + j)) := by
    intro xs hxs
    induction xs with
    | nil => rfl
    | cons j js ih =>
      have hj : j < cap + 1 := hxs j (by simp)
      simp only [List.map_cons]
      congr 1
      · unfold RingBuf.windowAt
        rw [hcap_eq]
        by_cases hlt : j < cap
        · simp only [hlt, ↓reduceIte]
          rw [hbuf j hlt]
          unfold paddedGet
          have hassoc : List.replicate cap pad ++ (pre ++ x :: suf) =
              (List.replicate cap pad ++ pre) ++ (x :: suf) := (List.append_assoc _ _ _).symm
          rw [hassoc, getD_append_left (List.replicate cap pad ++ pre) (x :: suf) (pre.length + j) pad (by simp; omega)]
        · have heq : j = cap := by omega
          simp only [hlt, ↓reduceIte]
          rw [heq]
          unfold paddedGet
          have hassoc : List.replicate cap pad ++ (pre ++ x :: suf) =
              (List.replicate cap pad ++ pre) ++ (x :: suf) := (List.append_assoc _ _ _).symm
          have hlen : (List.replicate cap pad ++ pre).length = pre.length + cap := by simp; omega
          rw [hassoc, getD_append_right (List.replicate cap pad ++ pre) (x :: suf) (pre.length + cap) pad (by omega)]
          have hzero : pre.length + cap - (List.replicate cap pad ++ pre).length = 0 := by omega
          rw [hzero]; rfl
      · exact ih (fun k hk => hxs k (by simp [hk]))
  exact hmap (List.range (cap + 1)) (fun _ hj => mem_list_range_lt hj)

private theorem range_map_shift {α : Type} (f : Nat → α) (base n : Nat) :
    (List.range n).map (fun i => f (base + i)) =
    match n with
    | 0 => []
    | m + 1 => f base :: (List.range m).map (fun i => f ((base + 1) + i)) := by
  cases n with
  | zero => rfl
  | succ m =>
    have hrange : ∀ k : Nat, List.range (k + 1) = 0 :: (List.range k).map (· + 1) := by
      intro k
      induction k with
      | zero => rfl
      | succ k ih =>
        calc
          List.range (k + 1 + 1) = List.range (k + 1) ++ [k + 1] := list_range_succ (k + 1)
          _ = (0 :: (List.range k).map (· + 1)) ++ [k + 1] := by rw [ih]
          _ = 0 :: ((List.range k).map (· + 1) ++ [k + 1]) := List.cons_append _ _ _
          _ = 0 :: (List.range k ++ [k]).map (· + 1) := by simp [List.map_append]
          _ = 0 :: (List.range (k + 1)).map (· + 1) := by rw [← list_range_succ k]
    rw [hrange m]
    simp only [List.map_cons, List.map_map, Nat.add_zero]
    congr 1
    have hfn : (fun i => f (base + i)) ∘ (· + 1) = (fun i => f (base + 1 + i)) := by
      funext i
      simp only [Function.comp_apply]
      have h : base + (i + 1) = base + 1 + i := by omega
      rw [h]
    rw [hfn]

private theorem ring_runChunk_eq_offline_suffix {α : Type} (pad : α) (cap : Nat)
    (pre suf : List α) (st : RingBuf α)
    (hm : RingStateMatches pad cap pre st) :
    (st.runChunk suf).1 =
      (List.range suf.length).map (fun i => offlineWindow pad cap (pre ++ suf) (pre.length + i)) := by
  induction suf generalizing pre st with
  | nil => simp [RingBuf.runChunk]
  | cons x xs ih =>
    simp only [RingBuf.runChunk, List.length_cons]
    rw [range_map_shift (offlineWindow pad cap (pre ++ x :: xs)) pre.length (xs.length + 1)]
    congr 1
    · exact ring_window_eq_offline pad cap pre xs st x hm
    · have hm' := ring_push_preserves pad cap pre st x hm
      have hrec := ih (pre ++ [x]) (st.push x) hm'
      have happ : (pre ++ [x]) ++ xs = pre ++ x :: xs := by simp [List.append_assoc]
      have hlen : (pre ++ [x]).length = pre.length + 1 := by simp
      rw [happ, hlen] at hrec
      exact hrec

/-- **Theorem 3.3 (`causal_window_chronological_equivalence`)**:
    Master streaming equivalence theorem for causal 1D-Conv & Depthwise 1D-Conv layers:
    For ANY kernel width `k = cap + 1` (`cap = 0` for `k = 1`, or any `cap ≥ 1`),
    ANY left-padding value `pad` (`in_zp`), and ANY two streaming chunks `c1, c2 : List α`,
    feeding `c1` then `c2` through the streaming causal ring buffer emits the **EXACT SAME**
    `k`-frame causal window at every time step `t` as offline full-sequence indexing on
    `c1 ++ c2` left-padded with `k - 1` copies of `pad`! -/
theorem causal_window_chronological_equivalence {α : Type} (pad : α) (cap : Nat)
    (c1 c2 : List α) :
    let (w1, st1) := (RingBuf.init cap pad).runChunk c1
    let (w2, _)   := st1.runChunk c2
    w1 ++ w2 = offlineAllWindows pad cap (c1 ++ c2) := by
  have hcomp := RingBuf.ring_streaming_chunk_composition (RingBuf.init cap pad) c1 c2
  have hfst : ((RingBuf.init cap pad).runChunk c1).1 ++
              (((RingBuf.init cap pad).runChunk c1).2.runChunk c2).1 =
              ((RingBuf.init cap pad).runChunk (c1 ++ c2)).1 := by
    exact congrArg Prod.fst hcomp
  dsimp only
  rw [hfst]
  have hfull := ring_runChunk_eq_offline_suffix pad cap [] (c1 ++ c2)
                  (RingBuf.init cap pad) (ring_init_matches pad cap)
  simpa [offlineAllWindows] using hfull

end CausalRingBuffer

/-! ===========================================================================
    Part 4: Streaming CTC Greedy Collapse Decoder `B(π)`
    =========================================================================== -/

section StreamingCTC

/-- Streaming CTC greedy collapse state machine (Graves et al. 2006 `B(π)`),
    where token `0` is `<blank>` and `prev` is `ctx->ctc_prev_tok` (initialized to `0`):
    - On `x = 0` (`<blank>`): emit `[]`, reset `prev' = 0` (enables blank-separated doubles!).
    - On `x = prev` (non-blank repeat): emit `[]`, keep `prev' = x`.
    - Otherwise: emit `[x]`, update `prev' = x`. -/
def ctcCollapseState (prev : Nat) : List Nat → List Nat × Nat
  | [] => ([], prev)
  | x :: xs =>
    if x == 0 then
      ctcCollapseState 0 xs
    else if x == prev then
      ctcCollapseState x xs
    else
      let (rest, st) := ctcCollapseState x xs
      (x :: rest, st)

/-- Offline CTC greedy collapse `B(π)` starting from `prev = 0` (`<blank>`). -/
def ctcCollapse (xs : List Nat) : List Nat :=
  (ctcCollapseState 0 xs).1

/-- Pass 1 of textbook Graves (2006) CTC: collapse consecutive identical frames
    (including blanks), tracking the previous raw token as `Option Nat`. -/
def ctcDedupState (prev : Option Nat) : List Nat → List Nat × Option Nat
  | [] => ([], prev)
  | x :: xs =>
    if prev == some x then
      ctcDedupState (some x) xs
    else
      let (rest, st) := ctcDedupState (some x) xs
      (x :: rest, st)

/-- Offline consecutive-run collapse (Stage 1 of `B(π) = removeBlanks ∘ collapseRuns`). -/
def ctcDedup (xs : List Nat) : List Nat :=
  (ctcDedupState none xs).1

/-- Predicate stating that no two consecutive elements of a list are equal. -/
def NoAdjDup : List Nat → Prop
  | [] => True
  | [_] => True
  | a :: b :: rest => a ≠ b ∧ NoAdjDup (b :: rest)

/-- **Theorem 4.1 (`ctc_no_blanks`)**:
    Blank token `0` is NEVER emitted by `ctcCollapseState` for ANY initial state `prev`
    and ANY token stream `xs`. -/
theorem ctc_no_blanks (prev : Nat) (xs : List Nat) :
    0 ∉ (ctcCollapseState prev xs).1 := by
  induction xs generalizing prev with
  | nil => simp [ctcCollapseState]
  | cons x xs ih =>
    unfold ctcCollapseState
    by_cases hx0 : x == 0
    · simp only [hx0, ↓reduceIte]
      exact ih 0
    · by_cases hxp : x == prev
      · simp only [hx0, hxp, ↓reduceIte]
        exact ih x
      · simp only [hx0, hxp, ↓reduceIte]
        have hx_ne0 : x ≠ 0 := by
          intro h; subst h; simp at hx0
        have hih := ih x
        intro hmem
        cases hmem with
        | head => exact hx_ne0 rfl
        | tail _ htail => exact hih htail

/-- **Theorem 4.2 (`ctc_eq_graves_filter_dedup`)**:
    Exact specification equivalence: our 1-register streaming state machine `ctcCollapseState`
    (tracking only `int ctc_prev_tok`, initialized to `0`) produces the **BIT-EXACT** same
    token sequence as the textbook 2-pass Graves (2006) CTC collapse operator
    `B(π) = (collapseRuns(π)).filter (· != 0)`! -/
private theorem ctcCollapseState_eq_filter_dedup (prev : Nat) (xs : List Nat) :
    (ctcCollapseState prev xs).1 =
      (ctcDedupState (if prev == 0 then none else some prev) xs).1.filter (· != 0) := by
  -- Helper: when `prev` is `some 0` vs `none`, filtering out `0` yields identical outputs
  have hzero_equiv : ∀ ys : List Nat,
      (ctcDedupState (some 0) ys).1.filter (· != 0) =
      (ctcDedupState none ys).1.filter (· != 0) := by
    intro ys
    induction ys with
    | nil => rfl
    | cons y ys' ih =>
      unfold ctcDedupState
      by_cases hy0 : y = 0
      · subst hy0
        simp [ih]
      · have hne : (some 0 == some y) = false := by
          have h0y : (0 : Nat) ≠ y := fun h => hy0 h.symm
          simp [h0y]
        simp [hne]
  induction xs generalizing prev with
  | nil => simp [ctcCollapseState, ctcDedupState]
  | cons x xs ih =>
    unfold ctcCollapseState ctcDedupState
    by_cases hx0 : x = 0
    · subst hx0
      simp only [beq_self_eq_true, ↓reduceIte]
      have hrec := ih 0
      simp only [beq_self_eq_true, ↓reduceIte] at hrec
      rw [hrec]
      by_cases hp0 : prev = 0
      · subst hp0; simp [hzero_equiv]
      · have hpf : (prev == 0) = false := by simp [hp0]
        have hne : (some prev == some 0) = false := by simp [hp0]
        simp [hpf, hne, hzero_equiv]
    · have hxf : (x == 0) = false := by simp [hx0]
      have hxne : (x != 0) = true := by simp [hx0]
      simp only [hxf, ↓reduceIte]
      by_cases hxp : x = prev
      · subst hxp
        simp only [beq_self_eq_true, hxf, ↓reduceIte]
        have hrec := ih x
        simp only [hxf, ↓reduceIte] at hrec
        exact hrec
      · have hxpf : (x == prev) = false := by simp [hxp]
        simp only [hxpf, ↓reduceIte]
        have hrec := ih x
        simp only [hxf, ↓reduceIte] at hrec
        by_cases hp0 : prev = 0
        · subst hp0
          simp only [beq_self_eq_true, ↓reduceIte]
          have hne : (none == some x) = false := rfl
          simp only [hne, ↓reduceIte, List.filter_cons, hxne, hrec]
        · have hpf : (prev == 0) = false := by simp [hp0]
          have hne : (some prev == some x) = false := by
            have : prev ≠ x := fun h => hxp h.symm
            simp [this]
          simp only [hpf, hne, ↓reduceIte, List.filter_cons, hxne, hrec]

theorem ctc_eq_graves_filter_dedup (xs : List Nat) :
    ctcCollapse xs = (ctcDedup xs).filter (· != 0) := by
  unfold ctcCollapse ctcDedup
  simpa using ctcCollapseState_eq_filter_dedup 0 xs

private theorem ctcDedupState_head_ne_prev (prev : Option Nat) (xs : List Nat) (y : Nat) (ys : List Nat)
    (heq : (ctcDedupState prev xs).1 = y :: ys) :
    prev ≠ some y := by
  induction xs generalizing prev with
  | nil => simp [ctcDedupState] at heq
  | cons x xs ih =>
    unfold ctcDedupState at heq
    by_cases hpx : prev == some x
    · simp only [hpx, ↓reduceIte] at heq
      have hpeq : prev = some x := by simpa using hpx
      rw [hpeq]
      exact ih (some x) heq
    · simp only [hpx, ↓reduceIte] at heq
      have hxy : x = y := by injection heq
      subst hxy
      intro hcontra
      rw [hcontra] at hpx
      simp at hpx

/-- **Theorem 4.3a (`ctc_dedup_no_adjacent_duplicates`)**:
    Pass 1 (`ctcDedup`) unconditionally collapses every consecutive run of identical tokens,
    so NO two consecutive tokens in `ctcDedup xs` are ever equal! -/
theorem ctc_dedup_no_adjacent_duplicates (prev : Option Nat) (xs : List Nat) :
    NoAdjDup (ctcDedupState prev xs).1 := by
  induction xs generalizing prev with
  | nil => simp [ctcDedupState, NoAdjDup]
  | cons x xs ih =>
    unfold ctcDedupState
    by_cases hpx : prev == some x
    · simp only [hpx, ↓reduceIte]
      exact ih (some x)
    · simp only [hpx, ↓reduceIte]
      have htail := ih (some x)
      cases hrest : (ctcDedupState (some x) xs).1 with
      | nil => simp [NoAdjDup]
      | cons y ys =>
        have hne : some x ≠ some y := ctcDedupState_head_ne_prev (some x) xs y ys hrest
        have hxy : x ≠ y := fun h => hne (congrArg some h)
        rw [hrest] at htail
        exact ⟨hxy, htail⟩

private theorem ctcCollapseState_head_ne_prev_blank_free (prev : Nat) (xs : List Nat)
    (hnb : 0 ∉ xs) (y : Nat) (ys : List Nat)
    (heq : (ctcCollapseState prev xs).1 = y :: ys) :
    y ≠ prev := by
  induction xs generalizing prev with
  | nil => simp [ctcCollapseState] at heq
  | cons x xs ih =>
    have hx_ne0 : x ≠ 0 := fun h => hnb (by simp [h])
    have hxs_nb : 0 ∉ xs := fun h => hnb (by simp [h])
    have hxf : (x == 0) = false := by simp [hx_ne0]
    unfold ctcCollapseState at heq
    simp only [hxf, ↓reduceIte] at heq
    by_cases hxp : x = prev
    · subst hxp
      simp only [beq_self_eq_true, ↓reduceIte] at heq
      exact ih x hxs_nb heq
    · have hxpf : (x == prev) = false := by simp [hxp]
      simp only [hxpf, ↓reduceIte] at heq
      have hxy : x = y := by injection heq
      subst hxy
      exact hxp

/-- **Theorem 4.3b (`ctc_no_adjacent_duplicates_blank_free`)**:
    For ANY blank-free segment `xs` (`0 ∉ xs`) and ANY initial state `prev`, NO two
    consecutive tokens in `(ctcCollapseState prev xs).1` are equal! -/
theorem ctc_no_adjacent_duplicates_blank_free (prev : Nat) (xs : List Nat) (hnb : 0 ∉ xs) :
    NoAdjDup (ctcCollapseState prev xs).1 := by
  induction xs generalizing prev with
  | nil => simp [ctcCollapseState, NoAdjDup]
  | cons x xs ih =>
    have hx_ne0 : x ≠ 0 := fun h => hnb (by simp [h])
    have hxs_nb : 0 ∉ xs := fun h => hnb (by simp [h])
    have hxf : (x == 0) = false := by simp [hx_ne0]
    unfold ctcCollapseState
    simp only [hxf, ↓reduceIte]
    by_cases hxp : x = prev
    · subst hxp
      simp only [beq_self_eq_true, ↓reduceIte]
      exact ih x hxs_nb
    · have hxpf : (x == prev) = false := by simp [hxp]
      simp only [hxpf, ↓reduceIte]
      have htail := ih x hxs_nb
      cases hrest : (ctcCollapseState x xs).1 with
      | nil => simp [NoAdjDup]
      | cons y ys =>
        have hyx := ctcCollapseState_head_ne_prev_blank_free x xs hxs_nb y ys hrest
        rw [hrest] at htail
        exact ⟨fun h => hyx h.symm, htail⟩

/-- **Theorem 4.3c (`ctc_run_collapse_exact`)**:
    Any contiguous run of `n ≥ 1` identical non-blank tokens `a ≠ 0` collapses to `[a]`. -/
theorem ctc_run_collapse_exact (a : Nat) (ha : a ≠ 0) (n : Nat) :
    ctcCollapse (List.replicate (n + 1) a) = [a] := by
  have hsame : ∀ m : Nat, (ctcCollapseState a (List.replicate m a)).1 = [] := by
    intro m
    induction m with
    | zero => rfl
    | succ m ih =>
      simp only [List.replicate_succ, ctcCollapseState]
      have haf : (a == 0) = false := by simp [ha]
      simp only [haf, beq_self_eq_true, ↓reduceIte]
      exact ih
  unfold ctcCollapse
  simp only [List.replicate_succ, ctcCollapseState]
  have haf : (a == 0) = false := by simp [ha]
  simp only [haf, ↓reduceIte]
  rw [hsame n]

/-- **Theorem 4.3d (`ctc_blank_separated_double_witness`)**:
    Formal witness of Graves (2006) CTC semantics: blank-separated repeats like `[1, 0, 1]`
    (required to spell doubled letters such as `"ll"` in `"hello"`) collapse to `[1, 1]`,
    and applying `ctcCollapse` a second time collapses `[1, 1]` to `[1] ≠ [1, 1]`.
    This proves why `NoAdjDup` and `B(B(xs)) = B(xs)` hold precisely on `ctcDedup` and
    blank-free / double-free outputs, while `B³ = B²` holds unconditionally! -/
theorem ctc_blank_separated_double_witness :
    ctcCollapse [1, 0, 1] = [1, 1] ∧
    ¬ NoAdjDup (ctcCollapse [1, 0, 1]) ∧
    ctcCollapse (ctcCollapse [1, 0, 1]) = [1] ∧
    ctcCollapse (ctcCollapse [1, 0, 1]) ≠ ctcCollapse [1, 0, 1] := by
  refine ⟨by decide, ?_, by decide, by decide⟩
  have heq : ctcCollapse [1, 0, 1] = [1, 1] := by decide
  rw [heq]
  simp [NoAdjDup]

/-- **Theorem 4.4 (`ctc_streaming_composition`) — THE KEY STREAMING THEOREM**:
    For ANY initial CTC state `prev : Nat` and ANY arbitrary chunk split `xs, ys : List Nat`:
    running streaming CTC on chunk `xs`, carrying ONLY the single integer `st1`
    (`ctx->ctc_prev_tok`), and then running on chunk `ys` produces the **EXACT SAME**
    transcript and final state as offline full-utterance CTC on `xs ++ ys`! -/
theorem ctc_streaming_composition (prev : Nat) (xs ys : List Nat) :
    let (out1, st1) := ctcCollapseState prev xs
    let (out2, st2) := ctcCollapseState st1 ys
    (out1 ++ out2, st2) = ctcCollapseState prev (xs ++ ys) := by
  induction xs generalizing prev with
  | nil =>
    simp [ctcCollapseState]
  | cons x xs ih =>
    simp only [List.cons_append, ctcCollapseState]
    by_cases hx0 : x == 0
    · simp only [hx0, ↓reduceIte]
      exact ih 0
    · by_cases hxp : x == prev
      · simp only [hx0, hxp, ↓reduceIte]
        exact ih x
      · simp only [hx0, hxp, ↓reduceIte]
        have h := ih x
        dsimp only at h
        have h1 := congrArg Prod.fst h
        have h2 := congrArg Prod.snd h
        dsimp only at h1 h2
        exact Prod.ext (by simp [List.cons_append, h1]) h2

/-- Multi-chunk streaming CTC fold over an arbitrary list of variable-size chunks. -/
def ctcRunChunks (prev : Nat) : List (List Nat) → List Nat × Nat
  | [] => ([], prev)
  | c :: cs =>
    let (out1, st1) := ctcCollapseState prev c
    let (out2, st2) := ctcRunChunks st1 cs
    (out1 ++ out2, st2)

/-- **Corollary 4.4b (`ctc_streaming_multi_chunk_equivalence`)**:
    Feeding ANY list of variable-size chunks `chunks : List (List Nat)` into streaming CTC
    yields the exact same transcript as offline CTC on `chunks.join`. -/
theorem ctc_streaming_multi_chunk_equivalence (prev : Nat) (chunks : List (List Nat)) :
    ctcRunChunks prev chunks = ctcCollapseState prev chunks.join := by
  induction chunks generalizing prev with
  | nil => rfl
  | cons c cs ih =>
    simp only [ctcRunChunks, List.join_cons]
    rw [ih (ctcCollapseState prev c).2]
    exact ctc_streaming_composition prev c cs.join

/-- **Theorem 4.5 (`ctc_length_bounded`)**:
    Strict output buffer bound: streaming CTC NEVER emits more tokens than input frames. -/
theorem ctc_length_bounded (prev : Nat) (xs : List Nat) :
    (ctcCollapseState prev xs).1.length ≤ xs.length := by
  induction xs generalizing prev with
  | nil => simp [ctcCollapseState]
  | cons x xs ih =>
    unfold ctcCollapseState
    by_cases hx0 : x == 0
    · simp only [hx0, ↓reduceIte, List.length_cons]
      have := ih 0; omega
    · by_cases hxp : x == prev
      · simp only [hx0, hxp, ↓reduceIte, List.length_cons]
        have := ih x; omega
      · simp only [hx0, hxp, ↓reduceIte, List.length_cons]
        have := ih x; omega

private theorem ctcCollapseState_id_of_no_blanks_no_adj_dup (prev : Nat) (xs : List Nat)
    (hnb : 0 ∉ xs) (hnad : NoAdjDup xs)
    (hhead : ∀ y ys, xs = y :: ys → y ≠ prev) :
    (ctcCollapseState prev xs).1 = xs := by
  induction xs generalizing prev with
  | nil => rfl
  | cons x xs ih =>
    have hx_ne0 : x ≠ 0 := fun h => hnb (by simp [h])
    have hxs_nb : 0 ∉ xs := fun h => hnb (by simp [h])
    have hx_ne_prev : x ≠ prev := hhead x xs rfl
    have hxf : (x == 0) = false := by simp [hx_ne0]
    have hxpf : (x == prev) = false := by simp [hx_ne_prev]
    unfold ctcCollapseState
    simp only [hxf, hxpf, ↓reduceIte]
    congr 1
    apply ih x hxs_nb
    · cases xs with
      | nil => trivial
      | cons y ys => exact hnad.2
    · intro y ys hxs_eq
      subst hxs_eq
      exact fun h => hnad.1 h.symm

/-- **Theorem 4.6a (`ctc_idempotent_of_no_adj_dup`)**:
    Whenever `ctcCollapse xs` has no blank-separated doubles (`NoAdjDup (ctcCollapse xs)`),
    `ctcCollapse (ctcCollapse xs) = ctcCollapse xs`. -/
theorem ctc_idempotent_of_no_adj_dup (xs : List Nat)
    (hnad : NoAdjDup (ctcCollapse xs)) :
    ctcCollapse (ctcCollapse xs) = ctcCollapse xs := by
  unfold ctcCollapse
  have hnb : 0 ∉ (ctcCollapseState 0 xs).1 := ctc_no_blanks 0 xs
  apply ctcCollapseState_id_of_no_blanks_no_adj_dup 0 (ctcCollapseState 0 xs).1 hnb hnad
  intro y ys heq
  intro hy0
  subst hy0
  exact hnb (by rw [heq]; simp)

/-- **Theorem 4.6b (`ctc_idempotent_blank_free`)**:
    For ANY blank-free token sequence `xs` (`0 ∉ xs`), `ctcCollapse (ctcCollapse xs) = ctcCollapse xs`. -/
theorem ctc_idempotent_blank_free (xs : List Nat) (hnb : 0 ∉ xs) :
    ctcCollapse (ctcCollapse xs) = ctcCollapse xs :=
  ctc_idempotent_of_no_adj_dup xs (ctc_no_adjacent_duplicates_blank_free 0 xs hnb)

/-- **Theorem 4.6c (`ctc_collapse_cubic_idempotent`)**:
    Unconditional idempotence of `B ∘ B` for ALL `xs : List Nat` (even with arbitrary blanks
    and blank-separated doubles!):
    `ctcCollapse (ctcCollapse (ctcCollapse xs)) = ctcCollapse (ctcCollapse xs)`! -/
theorem ctc_collapse_cubic_idempotent (xs : List Nat) :
    ctcCollapse (ctcCollapse (ctcCollapse xs)) = ctcCollapse (ctcCollapse xs) :=
  ctc_idempotent_blank_free (ctcCollapse xs) (ctc_no_blanks 0 xs)

/-- **Theorem 4.6d (`ctc_dedup_idempotent`)**:
    Unconditional idempotence of consecutive-run collapse (Stage 1 of `B(π)`) for ALL `xs : List Nat`:
    `ctcDedup (ctcDedup xs) = ctcDedup xs`! -/
theorem ctc_dedup_idempotent (xs : List Nat) :
    ctcDedup (ctcDedup xs) = ctcDedup xs := by
  have hfix : ∀ (prev : Option Nat) (ys : List Nat),
      NoAdjDup ys → (∀ z zs, ys = z :: zs → prev ≠ some z) → (ctcDedupState prev ys).1 = ys := by
    intro prev ys hnad hhead
    induction ys generalizing prev with
    | nil => rfl
    | cons y ys ih =>
      have hne : prev ≠ some y := hhead y ys rfl
      have hbf : (prev == some y) = false := by
        cases prev with
        | none => rfl
        | some p =>
          have hp : p ≠ y := fun h => hne (congrArg some h)
          simp [hp]
      unfold ctcDedupState
      simp only [hbf, ↓reduceIte]
      congr 1
      apply ih (some y)
      · cases ys with
        | nil => trivial
        | cons z zs => exact hnad.2
      · intro z zs heq
        subst heq
        exact fun h => hnad.1 (by injection h)
  unfold ctcDedup
  apply hfix none (ctcDedupState none xs).1 (ctc_dedup_no_adjacent_duplicates none xs)
  intro z zs _
  simp

end StreamingCTC

end AzeraSTTVerify
