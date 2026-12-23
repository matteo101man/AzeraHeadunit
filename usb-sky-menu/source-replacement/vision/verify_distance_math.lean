/-
  Formal Verification of Azera Vision Distance Math & AZD2 INT8 Quantization
  Target C source: d:\AzeraHeadunit\usb-sky-menu\source-replacement\vision\azera_det.c
  Compiler: Lean 4.10.0 (core library only — zero Mathlib, zero `sorry`, zero `axiom`)

  Verified subsystems:
    Part 0: Exact rational arithmetic (`Q`) over `Int` with positive denominators
    Part 1: Layer 1 Scaramuzza OCamCalib fisheye polynomial positivity across the full
            800x480 image, exact `R^T` orthogonality (`R^T R ≈ I_3`, `R R^T ≈ I_3`) and
            `det(R^T) ≈ +1` (scaled by `10^7`), plus Lagrange identity for `tan(dpsi/2)`
    Part 2: Exact pitch-bias sign convention (`pitch_bias_mrad`), finite-difference
            quotient `dZ/d(dth) > 0`, `d(rho)/d(dth) < 0`, norm scaling identity, and
            closed-loop EKF negative-feedback stability sign
    Part 3: Ground-plane unprojection denominator safety (`>= 15/1000`), hovering-bumper
            inflation factor `H_cam / (H_cam - h_b)`, overhang subtraction positivity
            (`min(450, 0.35*Z)` keeps `Z > 0`), and final range clamp `[150, 25000]`
    Part 4: Layer 2 sub-pixel prototype logit zero-crossing (`y_sub`), dot-product `int32`
            non-overflow, unique exact root of `L(t) = 0`, pedestrian `want_k` & vehicle
            3-zone `px_span` invariants
    Part 5: Layer 3 MonoFlex inverse-variance Bayesian fusion — convexity, strict variance
            reduction, exact square-completion minimum-variance optimality, truncation
            decoupling, output clamps, and formal counterexample for the `w_tot <= 1e-6`
            `sigma_rho` cliff (`azera_det.c:400`)
    Part 6: AZD2 `SMMULR` INT8 requantization — `int64` / `int32` non-overflow bounds for
            `shift ∈ [1, 31]`, saturation into `[-128, 127]`, MAC accumulator bounds, and
            formal overflow witness for the `shift < 0` left-shift bug (`azera_det.c:882`)
-/

namespace AzeraVisionVerify

/-! ===========================================================================
    Part 0: Exact Rational Numbers `Q` and Integer Algebra Helpers
    =========================================================================== -/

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

private theorem int_mul_lt_mul_of_pos_left {a b c : Int} (hc : 0 < c) (hab : a < b) :
    c * a < c * b := by
  have h1 : 0 < b - a := by omega
  have h2 : 0 < c * (b - a) := Int.mul_pos hc h1
  rw [Int.mul_sub] at h2
  omega

private theorem int_mul_lt_mul_of_pos_right {a b c : Int} (hc : 0 < c) (hab : a < b) :
    a * c < b * c := by
  rw [Int.mul_comm a c, Int.mul_comm b c]
  exact int_mul_lt_mul_of_pos_left hc hab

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

private theorem int_mul_cancel_pos_right {a b c : Int} (hc : 0 < c) (h : a * c = b * c) :
    a = b := by
  by_cases hlt : a < b
  · have := int_mul_lt_mul_of_pos_right hc hlt; omega
  · by_cases hgt : b < a
    · have := int_mul_lt_mul_of_pos_right hc hgt; omega
    · omega

private theorem int_le_of_mul_le_mul_pos_right {a b c : Int} (hc : 0 < c) (h : a * c ≤ b * c) :
    a ≤ b := by
  by_cases hle : a ≤ b
  · exact hle
  · exfalso
    have hgt : b < a := by omega
    have := int_mul_lt_mul_of_pos_right hc hgt
    omega

private theorem int_lt_of_mul_lt_mul_pos_right {a b c : Int} (hc : 0 < c) (h : a * c < b * c) :
    a < b := by
  by_cases hlt : a < b
  · exact hlt
  · exfalso
    have hge : b ≤ a := by omega
    have := int_mul_le_mul_of_nonneg_right (Int.le_of_lt hc) hge
    omega

/-- Exact rational number represented as `num / den` with `den > 0`. -/
structure Q where
  num : Int
  den : Int
  den_pos : 0 < den

namespace Q

def ofInt (n : Int) : Q := ⟨n, 1, by omega⟩

def mkPos (n d : Int) (hd : 0 < d) : Q := ⟨n, d, hd⟩

def eqv (a b : Q) : Prop := a.num * b.den = b.num * a.den

def le (a b : Q) : Prop := a.num * b.den ≤ b.num * a.den

def lt (a b : Q) : Prop := a.num * b.den < b.num * a.den

infix:50 " ≈ " => Q.eqv
instance : LE Q := ⟨Q.le⟩
instance : LT Q := ⟨Q.lt⟩
instance (a b : Q) : Decidable (a ≤ b) := inferInstanceAs (Decidable (a.num * b.den ≤ b.num * a.den))
instance (a b : Q) : Decidable (a < b) := inferInstanceAs (Decidable (a.num * b.den < b.num * a.den))
instance (a b : Q) : Decidable (a ≈ b) := inferInstanceAs (Decidable (a.num * b.den = b.num * a.den))

def add (a b : Q) : Q :=
  ⟨a.num * b.den + b.num * a.den, a.den * b.den, Int.mul_pos a.den_pos b.den_pos⟩

def neg (a : Q) : Q :=
  ⟨-a.num, a.den, a.den_pos⟩

def sub (a b : Q) : Q :=
  ⟨a.num * b.den - b.num * a.den, a.den * b.den, Int.mul_pos a.den_pos b.den_pos⟩

def mul (a b : Q) : Q :=
  ⟨a.num * b.num, a.den * b.den, Int.mul_pos a.den_pos b.den_pos⟩

def invPos (a : Q) (ha : 0 < a.num) : Q :=
  ⟨a.den, a.num, ha⟩

def divPos (a b : Q) (hb : 0 < b.num) : Q :=
  ⟨a.num * b.den, a.den * b.num, Int.mul_pos a.den_pos hb⟩

instance : Add Q := ⟨Q.add⟩
instance : Neg Q := ⟨Q.neg⟩
instance : Sub Q := ⟨Q.sub⟩
instance : Mul Q := ⟨Q.mul⟩

def qmin (a b : Q) : Q := if a.num * b.den ≤ b.num * a.den then a else b
def qmax (a b : Q) : Q := if a.num * b.den ≤ b.num * a.den then b else a
def qclamp (x lo hi : Q) : Q := qmin (qmax x lo) hi

theorem eqv_refl (a : Q) : a ≈ a := rfl

theorem eqv_symm {a b : Q} (h : a ≈ b) : b ≈ a := h.symm

theorem eqv_trans {a b c : Q} (h1 : a ≈ b) (h2 : b ≈ c) : a ≈ c := by
  show a.num * c.den = c.num * a.den
  apply int_mul_cancel_pos_right b.den_pos
  have h1' : a.num * b.den * c.den = b.num * a.den * c.den := congrArg (· * c.den) h1
  have h2' : b.num * c.den * a.den = c.num * b.den * a.den := congrArg (· * a.den) h2
  calc
    a.num * c.den * b.den = a.num * b.den * c.den := by ac_rfl
    _ = b.num * a.den * c.den := h1'
    _ = b.num * c.den * a.den := by ac_rfl
    _ = c.num * b.den * a.den := h2'
    _ = c.num * a.den * b.den := by ac_rfl

theorem le_refl (a : Q) : a ≤ a := Int.le_refl _

theorem le_of_lt {a b : Q} (h : a < b) : a ≤ b := Int.le_of_lt h

theorem le_trans {a b c : Q} (h1 : a ≤ b) (h2 : b ≤ c) : a ≤ c := by
  show a.num * c.den ≤ c.num * a.den
  apply int_le_of_mul_le_mul_pos_right b.den_pos
  have h1' : a.num * b.den * c.den ≤ b.num * a.den * c.den :=
    int_mul_le_mul_of_nonneg_right (Int.le_of_lt c.den_pos) h1
  have h2' : b.num * c.den * a.den ≤ c.num * b.den * a.den :=
    int_mul_le_mul_of_nonneg_right (Int.le_of_lt a.den_pos) h2
  have hl : a.num * c.den * b.den = a.num * b.den * c.den := by ac_rfl
  have hm : b.num * a.den * c.den = b.num * c.den * a.den := by ac_rfl
  have hr : c.num * b.den * a.den = c.num * a.den * b.den := by ac_rfl
  omega

theorem lt_of_lt_of_le {a b c : Q} (h1 : a < b) (h2 : b ≤ c) : a < c := by
  show a.num * c.den < c.num * a.den
  apply int_lt_of_mul_lt_mul_pos_right b.den_pos
  have h1' : a.num * b.den * c.den < b.num * a.den * c.den :=
    int_mul_lt_mul_of_pos_right c.den_pos h1
  have h2' : b.num * c.den * a.den ≤ c.num * b.den * a.den :=
    int_mul_le_mul_of_nonneg_right (Int.le_of_lt a.den_pos) h2
  have hl : a.num * c.den * b.den = a.num * b.den * c.den := by ac_rfl
  have hm : b.num * a.den * c.den = b.num * c.den * a.den := by ac_rfl
  have hr : c.num * b.den * a.den = c.num * a.den * b.den := by ac_rfl
  omega

theorem lt_of_le_of_lt {a b c : Q} (h1 : a ≤ b) (h2 : b < c) : a < c := by
  show a.num * c.den < c.num * a.den
  apply int_lt_of_mul_lt_mul_pos_right b.den_pos
  have h1' : a.num * b.den * c.den ≤ b.num * a.den * c.den :=
    int_mul_le_mul_of_nonneg_right (Int.le_of_lt c.den_pos) h1
  have h2' : b.num * c.den * a.den < c.num * b.den * a.den :=
    int_mul_lt_mul_of_pos_right a.den_pos h2
  have hl : a.num * c.den * b.den = a.num * b.den * c.den := by ac_rfl
  have hm : b.num * a.den * c.den = b.num * c.den * a.den := by ac_rfl
  have hr : c.num * b.den * a.den = c.num * a.den * b.den := by ac_rfl
  omega

theorem le_of_eqv {a b : Q} (h : a ≈ b) : a ≤ b := by
  show a.num * b.den ≤ b.num * a.den
  have h' : a.num * b.den = b.num * a.den := h
  omega

theorem pos_iff_num_pos (a : Q) : ofInt 0 < a ↔ 0 < a.num := by
  show 0 * a.den < a.num * 1 ↔ 0 < a.num
  simp

theorem nonneg_iff_num_nonneg (a : Q) : ofInt 0 ≤ a ↔ 0 ≤ a.num := by
  show 0 * a.den ≤ a.num * 1 ↔ 0 ≤ a.num
  simp

theorem sub_nonneg_iff (a b : Q) : ofInt 0 ≤ a - b ↔ b ≤ a := by
  show 0 * (a.den * b.den) ≤ (a.num * b.den - b.num * a.den) * 1 ↔ b.num * a.den ≤ a.num * b.den
  simp
  omega

theorem sub_pos_iff (a b : Q) : ofInt 0 < a - b ↔ b < a := by
  show 0 * (a.den * b.den) < (a.num * b.den - b.num * a.den) * 1 ↔ b.num * a.den < a.num * b.den
  simp
  omega

theorem add_num_pos {a b : Q} (ha : 0 < a.num) (hb : 0 < b.num) : 0 < (a + b).num := by
  show 0 < a.num * b.den + b.num * a.den
  have h1 := Int.mul_pos ha b.den_pos
  have h2 := Int.mul_pos hb a.den_pos
  omega

theorem add_num_nonneg_pos {a b : Q} (ha : 0 ≤ a.num) (hb : 0 < b.num) : 0 < (a + b).num := by
  show 0 < a.num * b.den + b.num * a.den
  have h1 := Int.mul_nonneg ha (Int.le_of_lt b.den_pos)
  have h2 := Int.mul_pos hb a.den_pos
  omega

theorem qmin_le_left (a b : Q) : qmin a b ≤ a := by
  unfold qmin
  split
  · exact le_refl a
  · next h =>
    show b.num * a.den ≤ a.num * b.den
    omega

theorem qmin_le_right (a b : Q) : qmin a b ≤ b := by
  unfold qmin
  split
  · next h => exact h
  · exact le_refl b

theorem left_le_qmax (a b : Q) : a ≤ qmax a b := by
  unfold qmax
  split
  · next h => exact h
  · exact le_refl a

theorem right_le_qmax (a b : Q) : b ≤ qmax a b := by
  unfold qmax
  split
  · exact le_refl b
  · next h =>
    show b.num * a.den ≤ a.num * b.den
    omega

theorem le_qmin {c a b : Q} (ha : c ≤ a) (hb : c ≤ b) : c ≤ qmin a b := by
  unfold qmin
  split
  · exact ha
  · exact hb

theorem qmax_le {a b c : Q} (ha : a ≤ c) (hb : b ≤ c) : qmax a b ≤ c := by
  unfold qmax
  split
  · exact hb
  · exact ha

theorem qclamp_bounds (x lo hi : Q) (h : lo ≤ hi) :
    lo ≤ qclamp x lo hi ∧ qclamp x lo hi ≤ hi := by
  unfold qclamp
  constructor
  · exact le_qmin (right_le_qmax x lo) h
  · exact qmin_le_right (qmax x lo) hi

theorem sq_nonneg (x : Q) : ofInt 0 ≤ x * x := by
  rw [nonneg_iff_num_nonneg]
  exact int_sq_nonneg x.num

end Q

/-! ===========================================================================
    Part 1: Layer 1 Scaramuzza OCamCalib Fisheye Model & `R^T` Verification
    Source: `azera_det.c:187-263`
    =========================================================================== -/

section Layer1Fisheye

/-- Normalized camera coordinates `(mx, my)` from `det_cam_ray_raw` (`azera_det.c:188-191`):
    `mx = (u_1000 * 0.8 - 382.6) / 400.0 = (8 * u_1000 - 3826) / 4000`
    `my = (v_1000 * 0.48 - 191.5) / 320.0 = (48 * v_1000 - 19150) / 32000`. -/
def camMx (u_1000 : Q) : Q :=
  Q.divPos (Q.mkPos 8 10 (by omega) * u_1000 - Q.mkPos 3826 10 (by omega))
           (Q.ofInt 400) (by decide)

def camMy (v_1000 : Q) : Q :=
  Q.divPos (Q.mkPos 48 100 (by omega) * v_1000 - Q.mkPos 1915 10 (by omega))
           (Q.ofInt 320) (by decide)

/-- Polynomial `rcz(r2) = 0.9377 - 0.1297 * r2 - 0.0812 * r2^2` (`azera_det.c:195`). -/
def rczPoly (r2 : Q) : Q :=
  let c0 := Q.mkPos 9377 10000 (by omega)
  let c2 := Q.mkPos 1297 10000 (by omega)
  let c4 := Q.mkPos 812 10000 (by omega)
  c0 - c2 * r2 - c4 * (r2 * r2)

/-- For every pixel `(u_1000, v_1000) ∈ [0, 1000]^2`, `r2 = mx^2 + my^2` satisfies `0 ≤ r2 ≤ 2`. -/
theorem image_r2_in_0_2 (u_1000 v_1000 : Q)
    (hu0 : Q.ofInt 0 ≤ u_1000) (hu1 : u_1000 ≤ Q.ofInt 1000)
    (hv0 : Q.ofInt 0 ≤ v_1000) (hv1 : v_1000 ≤ Q.ofInt 1000) :
    let mx := camMx u_1000
    let my := camMy v_1000
    let r2 := mx * mx + my * my
    Q.ofInt 0 ≤ r2 ∧ r2 ≤ Q.ofInt 2 := by
  intro mx my r2
  have hu_lo : 0 ≤ u_1000.num := (Q.nonneg_iff_num_nonneg u_1000).mp hu0
  have hu_hi : u_1000.num ≤ 1000 * u_1000.den := by
    have h : u_1000.num * 1 ≤ 1000 * u_1000.den := hu1
    omega
  have hv_lo : 0 ≤ v_1000.num := (Q.nonneg_iff_num_nonneg v_1000).mp hv0
  have hv_hi : v_1000.num ≤ 1000 * v_1000.den := by
    have h : v_1000.num * 1 ≤ 1000 * v_1000.den := hv1
    omega
  -- Prove `|mx| ≤ 10435/10000` (so `mx^2 ≤ 109/100`) and `|my| ≤ 902/1000` (so `my^2 ≤ 82/100`).
  -- Specifically: `mx^2 ≤ 11/10` and `my^2 ≤ 9/10`, whose sum is `20/10 = 2`.
  have hmx_abs : -(1044 * (mx.den : Int)) ≤ 1000 * mx.num ∧ 1000 * mx.num ≤ 1044 * mx.den := by
    -- Simplify `mx.num` and `mx.den` directly from `camMx`
    have hnum : mx.num = (8 * u_1000.num * 10 - 3826 * (10 * u_1000.den)) * 1 := rfl
    have hden : mx.den = 10 * u_1000.den * 10 * 400 := rfl
    rw [hnum, hden]
    omega
  have hmy_abs : -(902 * (my.den : Int)) ≤ 1000 * my.num ∧ 1000 * my.num ≤ 902 * my.den := by
    have hnum : my.num = (48 * v_1000.num * 10 - 1915 * (100 * v_1000.den)) * 1 := rfl
    have hden : my.den = 100 * v_1000.den * 10 * 320 := rfl
    rw [hnum, hden]
    omega
  have hmx_sq : (1000 * mx.num) * (1000 * mx.num) ≤ (1044 * mx.den) * (1044 * mx.den) :=
    int_sq_le_sq_of_abs_le hmx_abs.1 hmx_abs.2
  have hmy_sq : (1000 * my.num) * (1000 * my.num) ≤ (902 * my.den) * (902 * my.den) :=
    int_sq_le_sq_of_abs_le hmy_abs.1 hmy_abs.2
  have hmx2 : mx * mx ≤ Q.mkPos 11 10 (by omega) := by
    show mx.num * mx.num * 10 ≤ 11 * (mx.den * mx.den)
    have h1 : 1000000 * (mx.num * mx.num) ≤ 1089936 * (mx.den * mx.den) := by
      have hl : (1000 * mx.num) * (1000 * mx.num) = 1000000 * (mx.num * mx.num) := by
        calc
          (1000 * mx.num) * (1000 * mx.num) = (1000 * 1000) * (mx.num * mx.num) := by ac_rfl
          _ = 1000000 * (mx.num * mx.num) := by rfl
      have hr : (1044 * mx.den) * (1044 * mx.den) = 1089936 * (mx.den * mx.den) := by
        calc
          (1044 * mx.den) * (1044 * mx.den) = (1044 * 1044) * (mx.den * mx.den) := by ac_rfl
          _ = 1089936 * (mx.den * mx.den) := by rfl
      omega
    have hd2 : 0 ≤ mx.den * mx.den := int_sq_nonneg mx.den
    omega
  have hmy2 : my * my ≤ Q.mkPos 9 10 (by omega) := by
    show my.num * my.num * 10 ≤ 9 * (my.den * my.den)
    have h1 : 1000000 * (my.num * my.num) ≤ 813604 * (my.den * my.den) := by
      have hl : (1000 * my.num) * (1000 * my.num) = 1000000 * (my.num * my.num) := by
        calc
          (1000 * my.num) * (1000 * my.num) = (1000 * 1000) * (my.num * my.num) := by ac_rfl
          _ = 1000000 * (my.num * my.num) := by rfl
      have hr : (902 * my.den) * (902 * my.den) = 813604 * (my.den * my.den) := by
        calc
          (902 * my.den) * (902 * my.den) = (902 * 902) * (my.den * my.den) := by ac_rfl
          _ = 813604 * (my.den * my.den) := by rfl
      omega
    have hd2 : 0 ≤ my.den * my.den := int_sq_nonneg my.den
    omega
  constructor
  · rw [Q.nonneg_iff_num_nonneg]
    show 0 ≤ (mx.num * mx.num) * (my.den * my.den) + (my.num * my.num) * (mx.den * mx.den)
    have h1 := Int.mul_nonneg (int_sq_nonneg mx.num) (int_sq_nonneg my.den)
    have h2 := Int.mul_nonneg (int_sq_nonneg my.num) (int_sq_nonneg mx.den)
    omega
  · show ((mx.num * mx.num) * (my.den * my.den) + (my.num * my.num) * (mx.den * mx.den)) * 1 ≤
      2 * ((mx.den * mx.den) * (my.den * my.den))
    have hx' : mx.num * mx.num * 10 * (my.den * my.den) ≤ 11 * (mx.den * mx.den) * (my.den * my.den) :=
      int_mul_le_mul_of_nonneg_right (int_sq_nonneg my.den) hmx2
    have hy' : my.num * my.num * 10 * (mx.den * mx.den) ≤ 9 * (my.den * my.den) * (mx.den * mx.den) :=
      int_mul_le_mul_of_nonneg_right (int_sq_nonneg mx.den) hmy2
    have ha : mx.num * mx.num * 10 * (my.den * my.den) = 10 * (mx.num * mx.num * (my.den * my.den)) := by ac_rfl
    have hb : my.num * my.num * 10 * (mx.den * mx.den) = 10 * (my.num * my.num * (mx.den * mx.den)) := by ac_rfl
    have hc : 9 * (my.den * my.den) * (mx.den * mx.den) = 9 * ((mx.den * mx.den) * (my.den * my.den)) := by ac_rfl
    have hd : 11 * (mx.den * mx.den) * (my.den * my.den) = 11 * ((mx.den * mx.den) * (my.den * my.den)) := by ac_rfl
    omega

/-- For all `r2 ∈ [0, 2]`, `rcz(r2) = 0.9377 - 0.1297*r2 - 0.0812*r2^2 ≥ 0.3535 > 0`. -/
theorem rcz_pos_for_r2_le_2 (r2 : Q) (h0 : Q.ofInt 0 ≤ r2) (h2 : r2 ≤ Q.ofInt 2) :
    Q.mkPos 3535 10000 (by omega) ≤ rczPoly r2 ∧ Q.ofInt 0 < rczPoly r2 := by
  have hr0 : 0 ≤ r2.num := (Q.nonneg_iff_num_nonneg r2).mp h0
  have hr2 : r2.num ≤ 2 * r2.den := by
    have h : r2.num * 1 ≤ 2 * r2.den := h2
    omega
  have hd : 0 < r2.den := r2.den_pos
  have hd_nn : 0 ≤ r2.den := Int.le_of_lt hd
  have hr2_sq : r2.num * r2.num ≤ (2 * r2.den) * (2 * r2.den) :=
    int_mul_le_mul_nonneg hr0 hr0 hr2 hr2
  have h_lin : 1297 * r2.num * r2.den ≤ 1297 * (2 * r2.den) * r2.den := by
    have := int_mul_le_mul_of_nonneg_left (by omega : (0 : Int) ≤ 1297) hr2
    exact int_mul_le_mul_of_nonneg_right hd_nn this
  have hA : 1297 * (2 * r2.den) * r2.den = 2594 * (r2.den * r2.den) := by
    calc
      1297 * (2 * r2.den) * r2.den = (1297 * 2) * (r2.den * r2.den) := by ac_rfl
      _ = 2594 * (r2.den * r2.den) := by rfl
  have hB : 812 * ((2 * r2.den) * (2 * r2.den)) = 3248 * (r2.den * r2.den) := by
    calc
      812 * ((2 * r2.den) * (2 * r2.den)) = (812 * 2 * 2) * (r2.den * r2.den) := by ac_rfl
      _ = 3248 * (r2.den * r2.den) := by rfl
  have h_main : 3535 * (r2.den * r2.den) ≤
      9377 * (r2.den * r2.den) - 1297 * r2.num * r2.den - 812 * (r2.num * r2.num) := by
    omega
  have h_le : Q.mkPos 3535 10000 (by omega) ≤ rczPoly r2 := by
    show 3535 * (10000 * (10000 * r2.den) * (10000 * (r2.den * r2.den))) ≤
      ((9377 * (10000 * r2.den) - 1297 * r2.num * 10000) * (10000 * (r2.den * r2.den)) -
       812 * (r2.num * r2.num) * (10000 * (10000 * r2.den))) * 10000
    have hf : 0 ≤ (1000000000000 : Int) * r2.den := Int.mul_nonneg (by omega) hd_nn
    have hmul := int_mul_le_mul_of_nonneg_left hf h_main
    rw [Int.mul_sub, Int.mul_sub] at hmul
    rw [Int.sub_mul, Int.sub_mul, Int.sub_mul]
    have t0 : (1000000000000 : Int) * r2.den * (3535 * (r2.den * r2.den)) =
        3535 * (10000 * (10000 * r2.den) * (10000 * (r2.den * r2.den))) := by
      have hC : (1000000000000 : Int) = 10000 * 10000 * 10000 := by rfl
      rw [hC]; ac_rfl
    have t1 : (1000000000000 : Int) * r2.den * (9377 * (r2.den * r2.den)) =
        9377 * (10000 * r2.den) * (10000 * (r2.den * r2.den)) * 10000 := by
      have hC : (1000000000000 : Int) = 10000 * 10000 * 10000 := by rfl
      rw [hC]; ac_rfl
    have t2 : (1000000000000 : Int) * r2.den * (1297 * r2.num * r2.den) =
        1297 * r2.num * 10000 * (10000 * (r2.den * r2.den)) * 10000 := by
      have hC : (1000000000000 : Int) = 10000 * 10000 * 10000 := by rfl
      rw [hC]; ac_rfl
    have t3 : (1000000000000 : Int) * r2.den * (812 * (r2.num * r2.num)) =
        812 * (r2.num * r2.num) * (10000 * (10000 * r2.den)) * 10000 := by
      have hC : (1000000000000 : Int) = 10000 * 10000 * 10000 := by rfl
      rw [hC]; ac_rfl
    rw [t0, t1, t2, t3] at hmul
    exact hmul
  have hpos : Q.ofInt 0 < Q.mkPos 3535 10000 (by omega) := by
    show (0 : Int) * 10000 < 3535 * 1; omega
  exact ⟨h_le, Q.lt_of_lt_of_le hpos h_le⟩

/-- Exact integer-scaled `R^T` matrix (`M = 10^7 * R^T`) from `det_cam_ray_world` (`azera_det.c:202-204`). -/
def RT_S : Int := 10000000
def RT00 : Int :=  9994196
def RT01 : Int :=   -77293
def RT02 : Int :=  -331762
def RT10 : Int :=   195848
def RT11 : Int :=  9272383
def RT12 : Int :=  3739592
def RT20 : Int :=   278718
def RT21 : Int := -3743919
def RT22 : Int :=  9268516

def dot3 (a0 a1 a2 b0 b1 b2 : Int) : Int := a0 * b0 + a1 * b1 + a2 * b2

def det3 (a00 a01 a02 a10 a11 a12 a20 a21 a22 : Int) : Int :=
  a00 * (a11 * a22 - a12 * a21) -
  a01 * (a10 * a22 - a12 * a20) +
  a02 * (a10 * a21 - a11 * a20)

/-- `R^T * R ≈ I_3` (row orthogonality): every entry of `M * M^T - 10^14 * I_3` has `|err| < 10^7`
    (relative error `< 10^-7`, exact to full 7-digit float32 precision). -/
theorem RT_row_orthogonality :
    let S2 := RT_S * RT_S
    let tol := RT_S  -- 10^7 out of 10^14 = 10^-7
    (-tol < dot3 RT00 RT01 RT02 RT00 RT01 RT02 - S2 ∧ dot3 RT00 RT01 RT02 RT00 RT01 RT02 - S2 < tol) ∧
    (-tol < dot3 RT10 RT11 RT12 RT10 RT11 RT12 - S2 ∧ dot3 RT10 RT11 RT12 RT10 RT11 RT12 - S2 < tol) ∧
    (-tol < dot3 RT20 RT21 RT22 RT20 RT21 RT22 - S2 ∧ dot3 RT20 RT21 RT22 RT20 RT21 RT22 - S2 < tol) ∧
    (-tol < dot3 RT00 RT01 RT02 RT10 RT11 RT12      ∧ dot3 RT00 RT01 RT02 RT10 RT11 RT12      < tol) ∧
    (-tol < dot3 RT00 RT01 RT02 RT20 RT21 RT22      ∧ dot3 RT00 RT01 RT02 RT20 RT21 RT22      < tol) ∧
    (-tol < dot3 RT10 RT11 RT12 RT20 RT21 RT22      ∧ dot3 RT10 RT11 RT12 RT20 RT21 RT22      < tol) := by
  decide

/-- `R * R^T ≈ I_3` (column orthogonality): every entry of `M^T * M - 10^14 * I_3` has `|err| < 10^7`
    (relative error `< 10^-7`). -/
theorem RT_col_orthogonality :
    let S2 := RT_S * RT_S
    let tol := RT_S
    (-tol < dot3 RT00 RT10 RT20 RT00 RT10 RT20 - S2 ∧ dot3 RT00 RT10 RT20 RT00 RT10 RT20 - S2 < tol) ∧
    (-tol < dot3 RT01 RT11 RT21 RT01 RT11 RT21 - S2 ∧ dot3 RT01 RT11 RT21 RT01 RT11 RT21 - S2 < tol) ∧
    (-tol < dot3 RT02 RT12 RT22 RT02 RT12 RT22 - S2 ∧ dot3 RT02 RT12 RT22 RT02 RT12 RT22 - S2 < tol) ∧
    (-tol < dot3 RT00 RT10 RT20 RT01 RT11 RT21      ∧ dot3 RT00 RT10 RT20 RT01 RT11 RT21      < tol) ∧
    (-tol < dot3 RT00 RT10 RT20 RT02 RT12 RT22      ∧ dot3 RT00 RT10 RT20 RT02 RT12 RT22      < tol) ∧
    (-tol < dot3 RT01 RT11 RT21 RT02 RT12 RT22      ∧ dot3 RT01 RT11 RT21 RT02 RT12 RT22      < tol) := by
  decide

/-- Proper right-handed rotation `SO(3)`: `det(R^T) = +1` within `< 10^-7` (`|det(M) - 10^21| < 10^14`). -/
theorem RT_det_pos_unit :
    let S3 := RT_S * RT_S * RT_S
    let tol := RT_S * RT_S
    let d := det3 RT00 RT01 RT02 RT10 RT11 RT12 RT20 RT21 RT22
    0 < d ∧ -tol < d - S3 ∧ d - S3 < tol := by
  decide

/-- Lagrange's 3D cross/dot identity underlying `det_cam_ray_angle_and_tanhalf` (`azera_det.c:252-262`):
    `(a · b)^2 + ||a × b||^2 = ||a||^2 * ||b||^2`. -/
theorem lagrange_cross_dot_identity (x1 y1 z1 x2 y2 z2 : Int) :
    let dot := x1 * x2 + y1 * y2 + z1 * z2
    let cx  := y1 * z2 - z1 * y2
    let cy  := z1 * x2 - x1 * z2
    let cz  := x1 * y2 - y1 * x2
    dot * dot + (cx * cx + cy * cy + cz * cz) =
      (x1 * x1 + y1 * y1 + z1 * z1) * (x2 * x2 + y2 * y2 + z2 * z2) := by
  simp only [Int.mul_add, Int.add_mul, Int.mul_sub, Int.sub_mul]
  -- Cancel the 6 opposite cross-product mixed terms pairwise
  have c1 : (y1 * z2) * (z1 * y2) = (y1 * y2) * (z1 * z2) := by ac_rfl
  have c2 : (z1 * y2) * (y1 * z2) = (y1 * y2) * (z1 * z2) := by ac_rfl
  have c3 : (z1 * x2) * (x1 * z2) = (x1 * x2) * (z1 * z2) := by ac_rfl
  have c4 : (x1 * z2) * (z1 * x2) = (x1 * x2) * (z1 * z2) := by ac_rfl
  have c5 : (x1 * y2) * (y1 * x2) = (x1 * x2) * (y1 * y2) := by ac_rfl
  have c6 : (y1 * x2) * (x1 * y2) = (x1 * x2) * (y1 * y2) := by ac_rfl
  have s1 : (x1 * x2) * (x1 * x2) = (x1 * x1) * (x2 * x2) := by ac_rfl
  have s2 : (y1 * y2) * (y1 * y2) = (y1 * y1) * (y2 * y2) := by ac_rfl
  have s3 : (z1 * z2) * (z1 * z2) = (z1 * z1) * (z2 * z2) := by ac_rfl
  have s4 : (y1 * z2) * (y1 * z2) = (y1 * y1) * (z2 * z2) := by ac_rfl
  have s5 : (z1 * y2) * (z1 * y2) = (z1 * z1) * (y2 * y2) := by ac_rfl
  have s6 : (z1 * x2) * (z1 * x2) = (z1 * z1) * (x2 * x2) := by ac_rfl
  have s7 : (x1 * z2) * (x1 * z2) = (x1 * x1) * (z2 * z2) := by ac_rfl
  have s8 : (x1 * y2) * (x1 * y2) = (x1 * x1) * (y2 * y2) := by ac_rfl
  have s9 : (y1 * x2) * (y1 * x2) = (y1 * y1) * (x2 * x2) := by ac_rfl
  have m1 : (y1 * y2) * (x1 * x2) = (x1 * x2) * (y1 * y2) := by ac_rfl
  have m2 : (z1 * z2) * (x1 * x2) = (x1 * x2) * (z1 * z2) := by ac_rfl
  have m3 : (z1 * z2) * (y1 * y2) = (y1 * y2) * (z1 * z2) := by ac_rfl
  omega

/-- Half-angle denominator safety in `det_cam_ray_angle_and_tanhalf` (`azera_det.c:262`):
    `cos_a > -0.95 -> 1 + cos_a > 0.05 > 0`. -/
theorem tanhalf_denom_pos (cos_a : Q) (h : Q.mkPos (-95) 100 (by omega) < cos_a) :
    Q.mkPos 5 100 (by omega) < Q.ofInt 1 + cos_a := by
  have h1 : (-95 : Int) * cos_a.den < cos_a.num * 100 := h
  show (5 : Int) * (1 * cos_a.den) < (1 * cos_a.den + cos_a.num * 1) * 100
  omega

end Layer1Fisheye

/-! ===========================================================================
    Part 2: Exact Pitch-Bias Sign Convention & Derivative (`dZ/d(dth)`, `d(rho)/d(dth)`)
    Source: `azera_det.c:205-223`, closed-loop EKF feedback `rear-camera.c:722-725`
    =========================================================================== -/

section PitchBiasSign

/-- Linearized pitch rotation (`azera_det.c:209-210`): `ry' = ry - dth * rz`, `rz' = rz + dth * ry`. -/
def pitchRy (ry rz dth : Q) : Q := ry - dth * rz
def pitchRz (ry rz dth : Q) : Q := rz + dth * ry

/-- Pitch-bias clamp (`azera_det.c:206-207`): `dth ∈ [-55/1000, +55/1000]`. -/
def clampPitch (dth : Q) : Q :=
  Q.qclamp dth (Q.mkPos (-55) 1000 (by omega)) (Q.mkPos 55 1000 (by omega))

theorem clampPitch_bounds (dth : Q) :
    Q.mkPos (-55) 1000 (by omega) ≤ clampPitch dth ∧
    clampPitch dth ≤ Q.mkPos 55 1000 (by omega) :=
  Q.qclamp_bounds dth _ _ (by show (-55 : Int) * 1000 ≤ 55 * 1000; omega)

/-- Exact 2D norm scaling of the linearized pitch rotation (`azera_det.c:209-210`):
    `(ry - dth*rz)^2 + (rz + dth*ry)^2 = (1 + dth^2) * (ry^2 + rz^2)`. -/
theorem pitch_bias_norm_identity (ry rz dth : Q) :
    pitchRy ry rz dth * pitchRy ry rz dth + pitchRz ry rz dth * pitchRz ry rz dth ≈
      (Q.ofInt 1 + dth * dth) * (ry * ry + rz * rz) := by
  unfold pitchRy pitchRz Q.eqv
  show
    (((ry.num * (dth.den * rz.den) - dth.num * rz.num * ry.den) *
      (ry.num * (dth.den * rz.den) - dth.num * rz.num * ry.den)) *
     ((rz.den * (dth.den * ry.den)) * (rz.den * (dth.den * ry.den))) +
     ((rz.num * (dth.den * ry.den) + dth.num * ry.num * rz.den) *
      (rz.num * (dth.den * ry.den) + dth.num * ry.num * rz.den)) *
     ((ry.den * (dth.den * rz.den)) * (ry.den * (dth.den * rz.den)))) *
    ((1 * (dth.den * dth.den)) * ((ry.den * ry.den) * (rz.den * rz.den))) =
    ((1 * (dth.den * dth.den) + dth.num * dth.num * 1) *
     (ry.num * ry.num * (rz.den * rz.den) + rz.num * rz.num * (ry.den * ry.den))) *
    (((ry.den * (dth.den * rz.den)) * (ry.den * (dth.den * rz.den))) *
     ((rz.den * (dth.den * ry.den)) * (rz.den * (dth.den * ry.den))))
  -- Both sides equal `(dth.den^2 + dth.num^2) * (ry.num^2 * rz.den^2 + rz.num^2 * ry.den^2) * (ry.den^4 * rz.den^4 * dth.den^4)`.
  have hden : ry.den * (dth.den * rz.den) = rz.den * (dth.den * ry.den) := by ac_rfl
  rw [← hden]
  let D := ry.den * (dth.den * rz.den)
  let A := ry.num * (dth.den * rz.den)
  let B := dth.num * rz.num * ry.den
  let C := rz.num * (dth.den * ry.den)
  let E := dth.num * ry.num * rz.den
  have hcross : A * B = C * E := by
    dsimp only [A, B, C, E]; ac_rfl
  have hsum : (A - B) * (A - B) + (C + E) * (C + E) = A * A + B * B + C * C + E * E := by
    simp only [Int.sub_mul, Int.mul_sub, Int.add_mul, Int.mul_add]
    have h1 : B * A = A * B := by ac_rfl
    have h2 : E * C = C * E := by ac_rfl
    omega
  have hLHS : ((A - B) * (A - B) * (D * D) + (C + E) * (C + E) * (D * D)) =
      (A * A + B * B + C * C + E * E) * (D * D) := by
    rw [← Int.add_mul, hsum]
  change ((A - B) * (A - B) * (D * D) + (C + E) * (C + E) * (D * D)) *
      (1 * (dth.den * dth.den) * (ry.den * ry.den * (rz.den * rz.den))) = _
  rw [hLHS]
  dsimp only [A, B, C, E, D]
  simp only [Int.one_mul, Int.mul_one, Int.add_mul, Int.mul_add]
  -- Match the 4 monomials pairwise via `ac_rfl`
  have m1 : ry.num * (dth.den * rz.den) * (ry.num * (dth.den * rz.den)) *
      (ry.den * (dth.den * rz.den) * (ry.den * (dth.den * rz.den))) *
      (dth.den * dth.den * (ry.den * ry.den * (rz.den * rz.den))) =
      dth.den * dth.den * (ry.num * ry.num * (rz.den * rz.den)) *
      (ry.den * (dth.den * rz.den) * (ry.den * (dth.den * rz.den)) *
       (ry.den * (dth.den * rz.den) * (ry.den * (dth.den * rz.den)))) := by ac_rfl
  have m2 : dth.num * rz.num * ry.den * (dth.num * rz.num * ry.den) *
      (ry.den * (dth.den * rz.den) * (ry.den * (dth.den * rz.den))) *
      (dth.den * dth.den * (ry.den * ry.den * (rz.den * rz.den))) =
      dth.num * dth.num * (rz.num * rz.num * (ry.den * ry.den)) *
      (ry.den * (dth.den * rz.den) * (ry.den * (dth.den * rz.den)) *
       (ry.den * (dth.den * rz.den) * (ry.den * (dth.den * rz.den)))) := by ac_rfl
  have m3 : rz.num * (dth.den * ry.den) * (rz.num * (dth.den * ry.den)) *
      (ry.den * (dth.den * rz.den) * (ry.den * (dth.den * rz.den))) *
      (dth.den * dth.den * (ry.den * ry.den * (rz.den * rz.den))) =
      dth.den * dth.den * (rz.num * rz.num * (ry.den * ry.den)) *
      (ry.den * (dth.den * rz.den) * (ry.den * (dth.den * rz.den)) *
       (ry.den * (dth.den * rz.den) * (ry.den * (dth.den * rz.den)))) := by ac_rfl
  have m4 : dth.num * ry.num * rz.den * (dth.num * ry.num * rz.den) *
      (ry.den * (dth.den * rz.den) * (ry.den * (dth.den * rz.den))) *
      (dth.den * dth.den * (ry.den * ry.den * (rz.den * rz.den))) =
      dth.num * dth.num * (ry.num * ry.num * (rz.den * rz.den)) *
      (ry.den * (dth.den * rz.den) * (ry.den * (dth.den * rz.den)) *
       (ry.den * (dth.den * rz.den) * (ry.den * (dth.den * rz.den)))) := by ac_rfl
  omega

/-- Exact core rational algebraic identity for the pitch-bias finite-difference quotient:
    For integer coordinates `(ry, rz)` and `d1, d2`, the numerator of
    `(rz + d2*ry)/(ry - d2*rz) - (rz + d1*ry)/(ry - d1*rz)` is EXACTLY `(d2 - d1) * (ry^2 + rz^2)`! -/
theorem pitch_ratio_diff_int (ry rz d1 d2 : Int) :
    (rz + d2 * ry) * (ry - d1 * rz) - (rz + d1 * ry) * (ry - d2 * rz) =
      (d2 - d1) * (ry * ry + rz * rz) := by
  simp only [Int.add_mul, Int.mul_sub, Int.sub_mul, Int.mul_add]
  have h1 : d2 * ry * (d1 * rz) = d1 * ry * (d2 * rz) := by ac_rfl
  have h2 : rz * (d1 * rz) = d1 * (rz * rz) := by ac_rfl
  have h3 : rz * (d2 * rz) = d2 * (rz * rz) := by ac_rfl
  have h4 : d2 * ry * ry = d2 * (ry * ry) := by ac_rfl
  have h5 : d1 * ry * ry = d1 * (ry * ry) := by ac_rfl
  omega

/-- Unclamped camera-frame depth `Z_cam(dth) = Z(dth) + Z_c = h_eff * rz'(dth) / ry'(dth)`. -/
def zCamOfPitch (h_eff ry rz dth : Q) (hry : 0 < (pitchRy ry rz dth).num) : Q :=
  Q.divPos (h_eff * pitchRz ry rz dth) (pitchRy ry rz dth) hry

/-- Exact finite-difference derivative of `Z(dth) = h_eff * rz'/ry' - Z_c`:
    `Z(d2) - Z(d1) = h_eff * (d2 - d1) * (ry^2 + rz^2) / (ry'(d1) * ry'(d2))`.
    Taking `d2 → d1` yields the exact derivative `dZ/d(dth) = h_eff * (ry^2 + rz^2) / (ry - dth*rz)^2 > 0`. -/
theorem pitch_bias_exact_dZ_quotient (h_eff ry rz d1 d2 : Q)
    (h1 : 0 < (pitchRy ry rz d1).num) (h2 : 0 < (pitchRy ry rz d2).num) :
    zCamOfPitch h_eff ry rz d2 h2 - zCamOfPitch h_eff ry rz d1 h1 ≈
      Q.divPos (h_eff * (d2 - d1) * (ry * ry + rz * rz))
               (pitchRy ry rz d1 * pitchRy ry rz d2)
               (Int.mul_pos h1 h2) := by
  unfold zCamOfPitch pitchRy pitchRz Q.divPos Q.eqv
  let Y1 := ry.num * (d1.den * rz.den) - d1.num * rz.num * ry.den
  let Y2 := ry.num * (d2.den * rz.den) - d2.num * rz.num * ry.den
  let Z1 := rz.num * (d1.den * ry.den) + d1.num * ry.num * rz.den
  let Z2 := rz.num * (d2.den * ry.den) + d2.num * ry.num * rz.den
  have hcore : Z2 * Y1 - Z1 * Y2 =
      (d2.num * d1.den - d1.num * d2.den) *
      (ry.num * ry.num * (rz.den * rz.den) + rz.num * rz.num * (ry.den * ry.den)) := by
    dsimp only [Y1, Y2, Z1, Z2]
    simp only [Int.add_mul, Int.mul_sub, Int.sub_mul, Int.mul_add]
    have t1 : rz.num * (d2.den * ry.den) * (ry.num * (d1.den * rz.den)) =
              rz.num * (d1.den * ry.den) * (ry.num * (d2.den * rz.den)) := by ac_rfl
    have t2 : d2.num * ry.num * rz.den * (d1.num * rz.num * ry.den) =
              d1.num * ry.num * rz.den * (d2.num * rz.num * ry.den) := by ac_rfl
    have t3 : rz.num * (d2.den * ry.den) * (d1.num * rz.num * ry.den) =
              d1.num * d2.den * (rz.num * rz.num * (ry.den * ry.den)) := by ac_rfl
    have t4 : d2.num * ry.num * rz.den * (ry.num * (d1.den * rz.den)) =
              d2.num * d1.den * (ry.num * ry.num * (rz.den * rz.den)) := by ac_rfl
    have t5 : rz.num * (d1.den * ry.den) * (d2.num * rz.num * ry.den) =
              d2.num * d1.den * (rz.num * rz.num * (ry.den * ry.den)) := by ac_rfl
    have t6 : d1.num * ry.num * rz.den * (ry.num * (d2.den * rz.den)) =
              d1.num * d2.den * (ry.num * ry.num * (rz.den * rz.den)) := by ac_rfl
    omega
  show
    (h_eff.num * Z2 * (ry.den * (d2.den * rz.den)) *
       (h_eff.den * (rz.den * (d1.den * ry.den)) * Y1) -
     h_eff.num * Z1 * (ry.den * (d1.den * rz.den)) *
       (h_eff.den * (rz.den * (d2.den * ry.den)) * Y2)) *
    (h_eff.den * (d2.den * d1.den) * (ry.den * ry.den * (rz.den * rz.den)) * (Y1 * Y2)) =
    h_eff.num * (d2.num * d1.den - d1.num * d2.den) *
      (ry.num * ry.num * (rz.den * rz.den) + rz.num * rz.num * (ry.den * ry.den)) *
      (ry.den * (d1.den * rz.den) * (ry.den * (d2.den * rz.den))) *
    (h_eff.den * (rz.den * (d2.den * ry.den)) * Y2 *
       (h_eff.den * (rz.den * (d1.den * ry.den)) * Y1))
  -- Factor the common positive product `K` out of the left difference
  have h1 : h_eff.num * Z2 * (ry.den * (d2.den * rz.den)) *
      (h_eff.den * (rz.den * (d1.den * ry.den)) * Y1) =
      (Z2 * Y1) * (h_eff.num * h_eff.den * (ry.den * ry.den) * (rz.den * rz.den) * d1.den * d2.den) := by
    ac_rfl
  have h2 : h_eff.num * Z1 * (ry.den * (d1.den * rz.den)) *
      (h_eff.den * (rz.den * (d2.den * ry.den)) * Y2) =
      (Z1 * Y2) * (h_eff.num * h_eff.den * (ry.den * ry.den) * (rz.den * rz.den) * d1.den * d2.den) := by
    ac_rfl
  rw [h1, h2, ← Int.sub_mul, hcore]
  ac_rfl

/-- Sign theorem (`dZ/d(dth) > 0`): Increasing `pitch_bias_mrad` (`d2 > d1`, in particular `dth > 0`)
    STRICTLY INCREASES ground-unprojected distance `Z` (when unclamped and `ry'(d) > 0`). -/
theorem pitch_bias_pos_increases_Z (h_eff ry rz d1 d2 : Q)
    (hh : Q.ofInt 0 < h_eff)
    (hnorm : Q.ofInt 0 < ry * ry + rz * rz)
    (hd : d1 < d2)
    (h1 : 0 < (pitchRy ry rz d1).num) (h2 : 0 < (pitchRy ry rz d2).num) :
    zCamOfPitch h_eff ry rz d1 h1 < zCamOfPitch h_eff ry rz d2 h2 := by
  rw [← Q.sub_pos_iff]
  have heqv := pitch_bias_exact_dZ_quotient h_eff ry rz d1 d2 h1 h2
  -- Show RHS has strictly positive numerator
  have hhh : 0 < h_eff.num := (Q.pos_iff_num_pos h_eff).mp hh
  have hdd : 0 < (d2 - d1).num := (Q.pos_iff_num_pos (d2 - d1)).mp ((Q.sub_pos_iff d2 d1).mpr hd)
  have hnn : 0 < (ry * ry + rz * rz).num := (Q.pos_iff_num_pos _).mp hnorm
  have hrhs_pos : 0 < (Q.divPos (h_eff * (d2 - d1) * (ry * ry + rz * rz))
                                (pitchRy ry rz d1 * pitchRy ry rz d2)
                                (Int.mul_pos h1 h2)).num := by
    show 0 < (h_eff.num * (d2 - d1).num * (ry * ry + rz * rz).num) *
             ((pitchRy ry rz d1).den * (pitchRy ry rz d2).den)
    exact Int.mul_pos
      (Int.mul_pos (Int.mul_pos hhh hdd) hnn)
      (Int.mul_pos (pitchRy ry rz d1).den_pos (pitchRy ry rz d2).den_pos)
  rw [Q.pos_iff_num_pos]
  -- From `lhs ≈ rhs` and `rhs.num > 0`, deduce `lhs.num > 0`
  have hprod : 0 < (zCamOfPitch h_eff ry rz d2 h2 - zCamOfPitch h_eff ry rz d1 h1).num *
      (Q.divPos (h_eff * (d2 - d1) * (ry * ry + rz * rz))
                (pitchRy ry rz d1 * pitchRy ry rz d2)
                (Int.mul_pos h1 h2)).den := by
    rw [heqv]
    exact Int.mul_pos hrhs_pos (zCamOfPitch h_eff ry rz d2 h2 - zCamOfPitch h_eff ry rz d1 h1).den_pos
  have hden_pos := (Q.divPos (h_eff * (d2 - d1) * (ry * ry + rz * rz))
                             (pitchRy ry rz d1 * pitchRy ry rz d2)
                             (Int.mul_pos h1 h2)).den_pos
  by_cases hpos : 0 < (zCamOfPitch h_eff ry rz d2 h2 - zCamOfPitch h_eff ry rz d1 h1).num
  · exact hpos
  · exfalso
    have hle : (zCamOfPitch h_eff ry rz d2 h2 - zCamOfPitch h_eff ry rz d1 h1).num ≤ 0 := by omega
    have hmul := int_mul_le_mul_of_nonneg_right (Int.le_of_lt hden_pos) hle
    simp at hmul
    omega

/-- Inverse-depth sign theorem (`d(rho)/d(dth) < 0`):
    Because `Z_cam(d2) > Z_cam(d1) > 0`, inverse depth `rho(dth) = 1 / Z_cam(dth)` STRICTLY DECREASES
    when `dth` increases (`rho(d2) < rho(d1)`).
    This confirms the EKF pitch-bias loop `dtheta = +H_cam * (rho_cap - rho_exp)` (`rear-camera.c:723-725`)
    provides convergent NEGATIVE feedback! -/
theorem pitch_bias_pos_decreases_rho (h_eff ry rz d1 d2 : Q)
    (hh : Q.ofInt 0 < h_eff)
    (hnorm : Q.ofInt 0 < ry * ry + rz * rz)
    (hd : d1 < d2)
    (h1 : 0 < (pitchRy ry rz d1).num) (h2 : 0 < (pitchRy ry rz d2).num)
    (hz1 : 0 < (pitchRz ry rz d1).num) (hz2 : 0 < (pitchRz ry rz d2).num) :
    have hzc1 : 0 < (zCamOfPitch h_eff ry rz d1 h1).num :=
      Int.mul_pos (Int.mul_pos ((Q.pos_iff_num_pos h_eff).mp hh) hz1) (pitchRy ry rz d1).den_pos
    have hzc2 : 0 < (zCamOfPitch h_eff ry rz d2 h2).num :=
      Int.mul_pos (Int.mul_pos ((Q.pos_iff_num_pos h_eff).mp hh) hz2) (pitchRy ry rz d2).den_pos
    Q.invPos (zCamOfPitch h_eff ry rz d2 h2) hzc2 <
      Q.invPos (zCamOfPitch h_eff ry rz d1 h1) hzc1 := by
  intro hzc1 hzc2
  have hlt := pitch_bias_pos_increases_Z h_eff ry rz d1 d2 hh hnorm hd h1 h2
  -- `a < b` with `0 < a, b` implies `1/b < 1/a` directly by cross-multiplication
  show (zCamOfPitch h_eff ry rz d2 h2).den * (zCamOfPitch h_eff ry rz d1 h1).num <
       (zCamOfPitch h_eff ry rz d1 h1).den * (zCamOfPitch h_eff ry rz d2 h2).num
  have hlt' : (zCamOfPitch h_eff ry rz d1 h1).num * (zCamOfPitch h_eff ry rz d2 h2).den <
              (zCamOfPitch h_eff ry rz d2 h2).num * (zCamOfPitch h_eff ry rz d1 h1).den := hlt
  rw [Int.mul_comm (zCamOfPitch h_eff ry rz d2 h2).den _,
      Int.mul_comm (zCamOfPitch h_eff ry rz d1 h1).den _]
  exact hlt'

end PitchBiasSign

/-! ===========================================================================
    Part 3: Ground-Plane Unprojection, Hovering Bumper Inflation & Overhang Clamping
    Source: `azera_det.c:218-227, 297-302`
    =========================================================================== -/

section GroundUnprojection

def H_cam_mm : Q := Q.ofInt 950
def Z_c_mm   : Q := Q.ofInt 222

/-- `denom = max(ry', 0.015)` (`azera_det.c:218`). -/
def unprojDenom (ry' : Q) : Q :=
  Q.qmax ry' (Q.mkPos 15 1000 (by omega))

/-- `h_eff = max(950 - h_obj_mm, 50)` (`azera_det.c:219-220`). -/
def unprojHeff (h_obj : Q) : Q :=
  Q.qmax (H_cam_mm - h_obj) (Q.ofInt 50)

/-- Denominator safety: `denom ≥ 15/1000 > 0` for ALL `ry'`. -/
theorem unproj_denom_strictly_pos (ry' : Q) :
    Q.mkPos 15 1000 (by omega) ≤ unprojDenom ry' ∧ Q.ofInt 0 < unprojDenom ry' := by
  have hle : Q.mkPos 15 1000 (by omega) ≤ unprojDenom ry' := Q.right_le_qmax ry' _
  have h0  : Q.ofInt 0 < Q.mkPos 15 1000 (by omega) := by
    show (0 : Int) * 1000 < 15 * 1; omega
  exact ⟨hle, Q.lt_of_lt_of_le h0 hle⟩

/-- Effective height safety: `h_eff ≥ 50 > 0` for ALL `h_obj`, so `t = h_eff / denom > 0`. -/
theorem unproj_t_strictly_pos (h_obj ry' : Q) :
    let d := unprojDenom ry'
    let h := unprojHeff h_obj
    have hd : 0 < d.num := (Q.pos_iff_num_pos d).mp (unproj_denom_strictly_pos ry').2
    Q.ofInt 0 < Q.divPos h d hd := by
  intro d h hd
  have hh50 : Q.ofInt 50 ≤ h := Q.right_le_qmax _ _
  have h050 : Q.ofInt 0 < Q.ofInt 50 := by show (0 : Int) * 1 < 50 * 1; omega
  have hhpos : 0 < h.num := (Q.pos_iff_num_pos h).mp (Q.lt_of_lt_of_le h050 hh50)
  rw [Q.pos_iff_num_pos]
  exact Int.mul_pos hhpos d.den_pos

/-- Hovering bumper inflation theorem:
    A bumper at true height `h_b ∈ (0, H_cam)` projected onto `Y = 0` (`h_obj = 0`)
    inflates `Z + Z_c` by the EXACT factor `H_cam / (H_cam - h_b)`. -/
theorem hovering_bumper_inflation (H_cam h_b ry' rz' : Q)
    (hry : 0 < ry'.num) (hh : 0 < (H_cam - h_b).num) :
    let z_true_cam := Q.divPos ((H_cam - h_b) * rz') ry' hry
    let z_gnd_cam  := Q.divPos (H_cam * rz') ry' hry
    let factor     := Q.divPos H_cam (H_cam - h_b) hh
    z_gnd_cam ≈ factor * z_true_cam := by
  intro z_true_cam z_gnd_cam factor
  unfold Q.eqv
  show
    (H_cam.num * rz'.num * ry'.den) *
      ((H_cam.den * (H_cam - h_b).num) * ((H_cam - h_b).den * rz'.den * ry'.num)) =
    ((H_cam.num * (H_cam - h_b).den) * ((H_cam - h_b).num * rz'.num * ry'.den)) *
      (H_cam.den * rz'.den * ry'.num)
  ac_rfl

/-- Concrete Azera Case B hovering-bumper inflation (`H_cam = 950 mm`, `h_b = 220 mm`):
    the exact inflation factor is `950 / 730 = 95 / 73 > 13/10` (> +30% distance inflation!). -/
theorem azera_bumper_inflation_factor :
    let factor := Q.divPos H_cam_mm (H_cam_mm - Q.ofInt 220) (by decide)
    factor ≈ Q.mkPos 95 73 (by omega) ∧ Q.mkPos 13 10 (by omega) < factor := by
  decide

/-- Overhang subtraction (`azera_det.c:297-302`):
    `sub = min(overhang, 0.35 * Z)`, `Z_sub = Z - sub`, `Z_final = clamp(Z_sub, 150, 25000)`. -/
def overhangSub (Z overhang : Q) : Q :=
  Z - Q.qmin overhang (Q.mkPos 35 100 (by omega) * Z)

def clampDistMm (Z : Q) : Q :=
  Q.qclamp Z (Q.ofInt 150) (Q.ofInt 25000)

/-- Overhang subtraction strictly preserves positivity BEFORE clamping (`Z_sub ≥ 0.65 * Z > 0`),
    never exceeds `Z ≤ 25000` (when `overhang ≥ 0`), and after final clamp stays strictly in `[150, 25000]`. -/
theorem overhang_subtraction_pos_and_clamped (Z overhang : Q)
    (hlo : Q.ofInt 150 ≤ Z) (hhi : Z ≤ Q.ofInt 25000) (hov : Q.ofInt 0 ≤ overhang) :
    Q.mkPos 65 100 (by omega) * Z ≤ overhangSub Z overhang ∧
    Q.ofInt 0 < overhangSub Z overhang ∧
    overhangSub Z overhang ≤ Q.ofInt 25000 ∧
    Q.ofInt 150 ≤ clampDistMm (overhangSub Z overhang) ∧
    clampDistMm (overhangSub Z overhang) ≤ Q.ofInt 25000 := by
  have hsub_le : Q.qmin overhang (Q.mkPos 35 100 (by omega) * Z) ≤
                 Q.mkPos 35 100 (by omega) * Z :=
    Q.qmin_le_right _ _
  have h65 : Q.mkPos 65 100 (by omega) * Z ≤ overhangSub Z overhang := by
    let s := Q.qmin overhang (Q.mkPos 35 100 (by omega) * Z)
    have hs : s.num * (100 * Z.den) ≤ (35 * Z.num) * s.den := hsub_le
    show (65 * Z.num) * (Z.den * s.den) ≤ (Z.num * s.den - s.num * Z.den) * (100 * Z.den)
    rw [Int.sub_mul]
    have ha : (65 * Z.num) * (Z.den * s.den) = 65 * (Z.num * s.den * Z.den) := by ac_rfl
    have hb : Z.num * s.den * (100 * Z.den) = 100 * (Z.num * s.den * Z.den) := by ac_rfl
    have hc : s.num * Z.den * (100 * Z.den) = (s.num * (100 * Z.den)) * Z.den := by ac_rfl
    have hd : 35 * Z.num * s.den * Z.den = 35 * (Z.num * s.den * Z.den) := by ac_rfl
    have hs' : s.num * (100 * Z.den) * Z.den ≤ 35 * Z.num * s.den * Z.den :=
      int_mul_le_mul_of_nonneg_right (Int.le_of_lt Z.den_pos) hs
    omega
  have hZpos : Q.ofInt 0 < Z :=
    Q.lt_of_lt_of_le (by show (0 : Int) * 1 < 150 * 1; omega) hlo
  have hsub_nn : Q.ofInt 0 ≤ Q.qmin overhang (Q.mkPos 35 100 (by omega) * Z) := by
    apply Q.le_qmin hov
    rw [Q.nonneg_iff_num_nonneg]
    exact Int.mul_nonneg (by decide) (Int.le_of_lt ((Q.pos_iff_num_pos Z).mp hZpos))
  have hleZ : overhangSub Z overhang ≤ Z := by
    let s := Q.qmin overhang (Q.mkPos 35 100 (by omega) * Z)
    have hs0 : 0 ≤ s.num := (Q.nonneg_iff_num_nonneg s).mp hsub_nn
    show (Z.num * s.den - s.num * Z.den) * Z.den ≤ Z.num * (Z.den * s.den)
    rw [Int.sub_mul]
    have h1 : Z.num * s.den * Z.den = Z.num * (Z.den * s.den) := by ac_rfl
    have h2 : 0 ≤ s.num * Z.den * Z.den :=
      Int.mul_nonneg (Int.mul_nonneg hs0 (Int.le_of_lt Z.den_pos)) (Int.le_of_lt Z.den_pos)
    omega
  have h65pos : Q.ofInt 0 < Q.mkPos 65 100 (by omega) * Z := by
    rw [Q.pos_iff_num_pos]
    exact Int.mul_pos (by decide) ((Q.pos_iff_num_pos Z).mp hZpos)
  have hclamp := Q.qclamp_bounds (overhangSub Z overhang) (Q.ofInt 150) (Q.ofInt 25000)
    (by show (150 : Int) * 1 ≤ 25000 * 1; omega)
  exact ⟨h65, Q.lt_of_lt_of_le h65pos h65, Q.le_trans hleZ hhi, hclamp.1, hclamp.2⟩

end GroundUnprojection

/-! ===========================================================================
    Part 4: Layer 2 Sub-Pixel Prototype Logit Zero-Crossing & Mask Zone Invariants
    Source: `azera_det.c:1693-1698, 1854-1998`
    =========================================================================== -/

section SubpixelZeroCrossing

/-- `azd2_proto_dot` (`azera_det.c:1693-1698`) sums 32 terms of `(pv[k] - p_zp) * (mc[k] - m_zp)`,
    each bounded by `255 * 255 = 65025`, so `|dot| ≤ 2,080,800` and `|d_in - d_out| ≤ 4,161,600 << INT32_MAX`. -/
theorem proto_dot_term_bound (pv p_zp mc m_zp : Int)
    (hpv : -128 ≤ pv ∧ pv ≤ 127) (hpz : -128 ≤ p_zp ∧ p_zp ≤ 127)
    (hmc : -128 ≤ mc ∧ mc ≤ 127) (hmz : -128 ≤ m_zp ∧ m_zp ≤ 127) :
    -65025 ≤ (pv - p_zp) * (mc - m_zp) ∧ (pv - p_zp) * (mc - m_zp) ≤ 65025 := by
  have ha : -255 ≤ pv - p_zp ∧ pv - p_zp ≤ 255 := by omega
  have hb : -255 ≤ mc - m_zp ∧ mc - m_zp ≤ 255 := by omega
  let a := pv - p_zp
  let b := mc - m_zp
  change -65025 ≤ a * b ∧ a * b ≤ 65025
  by_cases hsa : 0 ≤ a
  · have h1 : a * (-255) ≤ a * b := int_mul_le_mul_of_nonneg_left hsa hb.1
    have h2 : a * b ≤ a * 255 := int_mul_le_mul_of_nonneg_left hsa hb.2
    omega
  · have hna : 0 ≤ -a := by omega
    have h1 : (-a) * (-255) ≤ (-a) * b := int_mul_le_mul_of_nonneg_left hna hb.1
    have h2 : (-a) * b ≤ (-a) * 255 := int_mul_le_mul_of_nonneg_left hna hb.2
    have hneg : (-a) * b = -(a * b) := Int.neg_mul a b
    omega

theorem proto_dot_diff_no_int32_overflow (d_in d_out : Int)
    (hin : -2080800 ≤ d_in ∧ d_in ≤ 2080800)
    (hout : -2080800 ≤ d_out ∧ d_out ≤ 2080800) :
    -2147483648 ≤ d_in - d_out ∧ d_in - d_out ≤ 2147483647 := by
  omega

/-- Linear logit interpolation `L(t) = d_in + (d_out - d_in) * t` (`azera_det.c:1859-1860`). -/
def logitInterp (d_in d_out : Int) (t : Q) : Q :=
  Q.ofInt d_in + Q.ofInt (d_out - d_in) * t

/-- Exact sub-pixel offset `t* = d_in / (d_in - d_out)`. -/
def logitZeroCrossing (d_in d_out : Int) (hin : 0 < d_in) (hout : d_out ≤ 0) : Q :=
  Q.mkPos d_in (d_in - d_out) (by omega)

/-- Denominator is strictly positive, `0 < t* ≤ 1`, `L(t*) = 0`, and `t*` is the UNIQUE root of `L(t) = 0`. -/
theorem logit_zero_crossing_correct (d_in d_out : Int) (hin : 0 < d_in) (hout : d_out ≤ 0) :
    let tStar := logitZeroCrossing d_in d_out hin hout
    0 < d_in - d_out ∧
    Q.ofInt 0 < tStar ∧
    tStar ≤ Q.ofInt 1 ∧
    logitInterp d_in d_out tStar ≈ Q.ofInt 0 ∧
    (∀ t : Q, logitInterp d_in d_out t ≈ Q.ofInt 0 → t ≈ tStar) := by
  intro tStar
  refine ⟨by omega, ?_, ?_, ?_, ?_⟩
  · show (0 : Int) * (d_in - d_out) < d_in * 1; omega
  · show d_in * 1 ≤ 1 * (d_in - d_out); omega
  · show (d_in * (1 * (d_in - d_out)) + (d_out - d_in) * d_in * 1) * 1 =
         0 * (1 * (1 * (d_in - d_out)))
    simp only [Int.one_mul, Int.mul_one, Int.mul_sub, Int.sub_mul]
    have hc : d_in * d_out = d_out * d_in := Int.mul_comm d_in d_out
    omega
  · intro t ht
    unfold logitInterp Q.eqv at ht
    have h0 : d_in * (1 * t.den) + (d_out - d_in) * t.num * 1 = 0 := by
      have : (d_in * (1 * t.den) + (d_out - d_in) * t.num * 1) * 1 = 0 * (1 * (1 * t.den)) := ht
      omega
    show t.num * (d_in - d_out) = d_in * t.den
    simp only [Int.one_mul, Int.mul_one, Int.sub_mul, Int.mul_sub] at h0 ⊢
    have hc1 : t.num * d_in = d_in * t.num := Int.mul_comm t.num d_in
    have hc2 : t.num * d_out = d_out * t.num := Int.mul_comm t.num d_out
    omega

/-- `y_sub = py_max + 0.5 + t*` lies strictly in `(py_max + 0.5, py_max + 1.5]` (`azera_det.c:1860`). -/
theorem y_sub_interval (py_max d_in d_out : Int) (hin : 0 < d_in) (hout : d_out ≤ 0) :
    let y_sub := Q.ofInt py_max + Q.mkPos 1 2 (by omega) + logitZeroCrossing d_in d_out hin hout
    Q.ofInt py_max + Q.mkPos 1 2 (by omega) < y_sub ∧
    y_sub ≤ Q.ofInt py_max + Q.mkPos 3 2 (by omega) := by
  intro y_sub
  constructor
  · show (py_max * 2 + 1 * 1) * (1 * 2 * (d_in - d_out)) <
         ((py_max * 2 + 1 * 1) * (d_in - d_out) + d_in * (1 * 2)) * (1 * 2)
    have h1 : (py_max * 2 + 1 * 1) * (1 * 2 * (d_in - d_out)) =
              (py_max * 2 + 1 * 1) * (d_in - d_out) * (1 * 2) := by ac_rfl
    rw [h1, Int.add_mul]
    omega
  · show ((py_max * 2 + 1 * 1) * (d_in - d_out) + d_in * (1 * 2)) * (1 * 2) ≤
         (py_max * 2 + 3 * 1) * (1 * 2 * (d_in - d_out))
    have h1 : (py_max * 2 + 3 * 1) * (1 * 2 * (d_in - d_out)) =
              (py_max * 2 + 1 * 1) * (d_in - d_out) * (1 * 2) + (d_in - d_out) * (1 * 2) * (1 * 2) := by
      have h2 : (py_max * 2 + 3 * 1) = (py_max * 2 + 1 * 1) + 2 := by omega
      rw [h2, Int.add_mul]
      have ha : (py_max * 2 + 1 * 1) * (1 * 2 * (d_in - d_out)) =
                (py_max * 2 + 1 * 1) * (d_in - d_out) * (1 * 2) := by ac_rfl
      omega
    rw [h1, Int.add_mul]
    omega

/-- Pedestrian shoe-tip `want_k` invariant (`azera_det.c:1891`): `1 ≤ want_k ≤ n_cols` for all `n_cols ≥ 1`. -/
theorem pedestrian_want_k_valid (n_cols : Int) (h : 1 ≤ n_cols) :
    let want_k : Int := if n_cols ≥ 6 then 3 else if n_cols ≥ 2 then 2 else 1
    1 ≤ want_k ∧ want_k ≤ n_cols := by
  intro want_k
  dsimp only [want_k]
  split <;> try split
  all_goals omega

/-- Vehicle 3-zone partition `pct` bounds (`azera_det.c:1917-1925`):
    when `px_span ≥ 3` and `px_min ≤ px ≤ px_max`, `px_span > 0` and `0 ≤ pct ≤ 100`. -/
theorem vehicle_3zone_pct_bounds (px px_min px_max : Int)
    (hspan : 3 ≤ px_max - px_min) (hlo : px_min ≤ px) (hhi : px ≤ px_max) :
    let px_span := px_max - px_min
    let pct := ((px - px_min) * 100) / px_span
    0 < px_span ∧ 0 ≤ pct ∧ pct ≤ 100 := by
  intro px_span pct
  have hpos : 0 < px_span := by omega
  have hnum0 : 0 ≤ (px - px_min) * 100 := by omega
  have hnum1 : (px - px_min) * 100 ≤ 100 * px_span := by omega
  refine ⟨hpos, Int.ediv_nonneg hnum0 (Int.le_of_lt hpos), ?_⟩
  have hle : (px - px_min) * 100 / px_span ≤ (100 * px_span) / px_span :=
    Int.ediv_le_ediv hpos hnum1
  have h100 : (100 * px_span) / px_span = 100 := Int.mul_ediv_cancel 100 (by omega)
  omega

/-- `azera_det_refine_contact_y1_bias` (`azera_det.c:442, 475-479, 466`):
    row indices `r` and `r + 2` stay strictly within `[0, h - 1]` for all `h ≥ 32`,
    and RGB565 luma is strictly bounded in `[0, 250]`. -/
theorem refine_contact_row_and_luma_bounds (h y_est r5 g6 b5 : Int)
    (hh : 32 ≤ h)
    (hr5 : 0 ≤ r5 ∧ r5 ≤ 31) (hg6 : 0 ≤ g6 ∧ g6 ≤ 63) (hb5 : 0 ≤ b5 ∧ b5 ≤ 31) :
    let clampI (v lo hi : Int) := if v < lo then lo else if v > hi then hi else v
    let r_lo := clampI (y_est - 5) 18 (h - 5)
    let r_hi := clampI (y_est + 5) r_lo (h - 4)
    let luma := (r5 * 77 * 8 + g6 * 150 * 4 + b5 * 29 * 8) / 256
    0 ≤ r_lo ∧ r_lo ≤ r_hi ∧ r_hi + 2 < h ∧ 0 ≤ luma ∧ luma ≤ 250 := by
  intro clampI r_lo r_hi luma
  have hr_bounds : 0 ≤ r_lo ∧ r_lo ≤ r_hi ∧ r_hi + 2 < h := by
    dsimp only [r_lo, r_hi, clampI]
    split <;> split <;> try split <;> try split
    all_goals omega
  have hl_bounds : 0 ≤ luma ∧ luma ≤ 250 := by
    dsimp only [luma]
    have hnum0 : 0 ≤ r5 * 77 * 8 + g6 * 150 * 4 + b5 * 29 * 8 := by omega
    have hnum1 : r5 * 77 * 8 + g6 * 150 * 4 + b5 * 29 * 8 ≤ 64088 := by omega
    have hdiv0 := Int.ediv_nonneg hnum0 (by decide : (0 : Int) ≤ 256)
    have hdiv1 : (r5 * 77 * 8 + g6 * 150 * 4 + b5 * 29 * 8) / 256 ≤ 64088 / 256 :=
      Int.ediv_le_ediv (by decide : (0 : Int) < 256) hnum1
    omega
  exact ⟨hr_bounds.1, hr_bounds.2.1, hr_bounds.2.2, hl_bounds.1, hl_bounds.2⟩

end SubpixelZeroCrossing

/-! ===========================================================================
    Part 5: Layer 3 MonoFlex Inverse-Variance Bayesian Fusion
    Source: `azera_det.c:269-416`
    =========================================================================== -/

section MonoFlexFusion

/-- Exact weighted inverse-depth fusion `rho_fused = (rho_g * w_g + rho_s * w_s) / (w_g + w_s)`
    (`azera_det.c:398-399`). -/
def fuseRho (rho_g rho_s w_g w_s : Q) (hwt : 0 < (w_g + w_s).num) : Q :=
  Q.divPos (rho_g * w_g + rho_s * w_s) (w_g + w_s) hwt

/-- Exact fused inverse-depth variance `var_fused = (var_g * var_s) / (var_g + var_s) = 1 / (1/var_g + 1/var_s)`. -/
def fuseVar (var_g var_s : Q) (hg : 0 < var_g.num) (hs : 0 < var_s.num) : Q :=
  Q.divPos (var_g * var_s) (var_g + var_s) (Q.add_num_pos hg hs)

/-- Equivalence of `fuseVar` with `1 / (1/var_g + 1/var_s)` (`azera_det.c:345, 398, 400`). -/
theorem fuseVar_eq_inv_sum_weights (var_g var_s : Q) (hg : 0 < var_g.num) (hs : 0 < var_s.num) :
    let w_g := Q.invPos var_g hg
    let w_s := Q.invPos var_s hs
    have hwt : 0 < (w_g + w_s).num := Q.add_num_pos var_g.den_pos var_s.den_pos
    fuseVar var_g var_s hg hs ≈ Q.invPos (w_g + w_s) hwt := by
  intro w_g w_s hwt
  unfold fuseVar Q.invPos Q.divPos Q.eqv
  show
    (var_g.num * var_s.num * (var_g.den * var_s.den)) *
      (var_g.den * var_s.num + var_s.den * var_g.num) =
    (var_g.num * var_s.num) *
      ((var_g.den * var_s.den) * (var_g.num * var_s.den + var_s.num * var_g.den))
  simp only [Int.mul_add, Int.add_mul]
  have t1 : var_g.num * var_s.num * (var_g.den * var_s.den) * (var_g.den * var_s.num) =
            var_g.num * var_s.num * (var_g.den * var_s.den * (var_s.num * var_g.den)) := by ac_rfl
  have t2 : var_g.num * var_s.num * (var_g.den * var_s.den) * (var_s.den * var_g.num) =
            var_g.num * var_s.num * (var_g.den * var_s.den * (var_g.num * var_s.den)) := by ac_rfl
  omega

/-- Helper: weighted average lies between `lo` and `hi` whenever `lo ≤ rho_g, rho_s ≤ hi`. -/
private theorem fuseRho_bounds_aux (rho_g rho_s w_g w_s lo hi : Q)
    (hwg : 0 ≤ w_g.num) (hws : 0 ≤ w_s.num) (hwt : 0 < (w_g + w_s).num)
    (hlg : lo ≤ rho_g) (hls : lo ≤ rho_s) (hgh : rho_g ≤ hi) (hsh : rho_s ≤ hi) :
    lo ≤ fuseRho rho_g rho_s w_g w_s hwt ∧ fuseRho rho_g rho_s w_g w_s hwt ≤ hi := by
  have hwg_nn : 0 ≤ w_g.num := hwg
  have hws_nn : 0 ≤ w_s.num := hws
  have hdg : 0 ≤ rho_g.den := Int.le_of_lt rho_g.den_pos
  have hds : 0 ≤ rho_s.den := Int.le_of_lt rho_s.den_pos
  have hdwg : 0 ≤ w_g.den := Int.le_of_lt w_g.den_pos
  have hdws : 0 ≤ w_s.den := Int.le_of_lt w_s.den_pos
  constructor
  · show lo.num * (rho_g.den * w_g.den * (rho_s.den * w_s.den) * (w_g.num * w_s.den + w_s.num * w_g.den)) ≤
      (rho_g.num * w_g.num * (rho_s.den * w_s.den) + rho_s.num * w_s.num * (rho_g.den * w_g.den)) *
      (w_g.den * w_s.den) * lo.den
    have hg1 : lo.num * rho_g.den * (w_g.num * rho_s.den * w_s.den * (w_g.den * w_s.den)) ≤
               rho_g.num * lo.den * (w_g.num * rho_s.den * w_s.den * (w_g.den * w_s.den)) :=
      int_mul_le_mul_of_nonneg_right
        (Int.mul_nonneg (Int.mul_nonneg (Int.mul_nonneg hwg_nn hds) hdws) (Int.mul_nonneg hdwg hdws))
        hlg
    have hs1 : lo.num * rho_s.den * (w_s.num * rho_g.den * w_g.den * (w_g.den * w_s.den)) ≤
               rho_s.num * lo.den * (w_s.num * rho_g.den * w_g.den * (w_g.den * w_s.den)) :=
      int_mul_le_mul_of_nonneg_right
        (Int.mul_nonneg (Int.mul_nonneg (Int.mul_nonneg hws_nn hdg) hdwg) (Int.mul_nonneg hdwg hdws))
        hls
    simp only [Int.mul_add, Int.add_mul]
    have l1 : lo.num * (rho_g.den * w_g.den * (rho_s.den * w_s.den) * (w_g.num * w_s.den)) =
              lo.num * rho_g.den * (w_g.num * rho_s.den * w_s.den * (w_g.den * w_s.den)) := by ac_rfl
    have l2 : lo.num * (rho_g.den * w_g.den * (rho_s.den * w_s.den) * (w_s.num * w_g.den)) =
              lo.num * rho_s.den * (w_s.num * rho_g.den * w_g.den * (w_g.den * w_s.den)) := by ac_rfl
    have r1 : rho_g.num * w_g.num * (rho_s.den * w_s.den) * (w_g.den * w_s.den) * lo.den =
              rho_g.num * lo.den * (w_g.num * rho_s.den * w_s.den * (w_g.den * w_s.den)) := by ac_rfl
    have r2 : rho_s.num * w_s.num * (rho_g.den * w_g.den) * (w_g.den * w_s.den) * lo.den =
              rho_s.num * lo.den * (w_s.num * rho_g.den * w_g.den * (w_g.den * w_s.den)) := by ac_rfl
    omega
  · show (rho_g.num * w_g.num * (rho_s.den * w_s.den) + rho_s.num * w_s.num * (rho_g.den * w_g.den)) *
      (w_g.den * w_s.den) * hi.den ≤
      hi.num * (rho_g.den * w_g.den * (rho_s.den * w_s.den) * (w_g.num * w_s.den + w_s.num * w_g.den))
    have hg1 : rho_g.num * hi.den * (w_g.num * rho_s.den * w_s.den * (w_g.den * w_s.den)) ≤
               hi.num * rho_g.den * (w_g.num * rho_s.den * w_s.den * (w_g.den * w_s.den)) :=
      int_mul_le_mul_of_nonneg_right
        (Int.mul_nonneg (Int.mul_nonneg (Int.mul_nonneg hwg_nn hds) hdws) (Int.mul_nonneg hdwg hdws))
        hgh
    have hs1 : rho_s.num * hi.den * (w_s.num * rho_g.den * w_g.den * (w_g.den * w_s.den)) ≤
               hi.num * rho_s.den * (w_s.num * rho_g.den * w_g.den * (w_g.den * w_s.den)) :=
      int_mul_le_mul_of_nonneg_right
        (Int.mul_nonneg (Int.mul_nonneg (Int.mul_nonneg hws_nn hdg) hdwg) (Int.mul_nonneg hdwg hdws))
        hsh
    simp only [Int.mul_add, Int.add_mul]
    have l1 : rho_g.num * w_g.num * (rho_s.den * w_s.den) * (w_g.den * w_s.den) * hi.den =
              rho_g.num * hi.den * (w_g.num * rho_s.den * w_s.den * (w_g.den * w_s.den)) := by ac_rfl
    have l2 : rho_s.num * w_s.num * (rho_g.den * w_g.den) * (w_g.den * w_s.den) * hi.den =
              rho_s.num * hi.den * (w_s.num * rho_g.den * w_g.den * (w_g.den * w_s.den)) := by ac_rfl
    have r1 : hi.num * (rho_g.den * w_g.den * (rho_s.den * w_s.den) * (w_g.num * w_s.den)) =
              hi.num * rho_g.den * (w_g.num * rho_s.den * w_s.den * (w_g.den * w_s.den)) := by ac_rfl
    have r2 : hi.num * (rho_g.den * w_g.den * (rho_s.den * w_s.den) * (w_s.num * w_g.den)) =
              hi.num * rho_s.den * (w_s.num * rho_g.den * w_g.den * (w_g.den * w_s.den)) := by ac_rfl
    omega

/-- **MonoFlex Theorem 1 (Convexity)**:
    `min(rho_g, rho_s) ≤ rho_fused ≤ max(rho_g, rho_s)` for all `w_g ≥ 0, w_s ≥ 0` with `w_g + w_s > 0`. -/
theorem monoflex_convexity (rho_g rho_s w_g w_s : Q)
    (hwg : Q.ofInt 0 ≤ w_g) (hws : Q.ofInt 0 ≤ w_s) (hwt : 0 < (w_g + w_s).num) :
    Q.qmin rho_g rho_s ≤ fuseRho rho_g rho_s w_g w_s hwt ∧
    fuseRho rho_g rho_s w_g w_s hwt ≤ Q.qmax rho_g rho_s :=
  fuseRho_bounds_aux rho_g rho_s w_g w_s (Q.qmin rho_g rho_s) (Q.qmax rho_g rho_s)
    ((Q.nonneg_iff_num_nonneg w_g).mp hwg)
    ((Q.nonneg_iff_num_nonneg w_s).mp hws)
    hwt
    (Q.qmin_le_left rho_g rho_s) (Q.qmin_le_right rho_g rho_s)
    (Q.left_le_qmax rho_g rho_s) (Q.right_le_qmax rho_g rho_s)

/-- **MonoFlex Theorem 2 (Strict Variance Reduction)**:
    For any `var_g > 0, var_s > 0`, `var_fused < var_g` and `var_fused < var_s` (and hence `≤`). -/
theorem monoflex_variance_reduction (var_g var_s : Q)
    (hg : 0 < var_g.num) (hs : 0 < var_s.num) :
    fuseVar var_g var_s hg hs < var_g ∧ fuseVar var_g var_s hg hs < var_s := by
  have hdg := var_g.den_pos
  have hds := var_s.den_pos
  constructor
  · show (var_g.num * var_s.num * (var_g.den * var_s.den)) * var_g.den <
         var_g.num * (var_g.den * var_s.den * (var_g.num * var_s.den + var_s.num * var_g.den))
    rw [Int.mul_add, Int.mul_add]
    have hpos : 0 < var_g.num * (var_g.den * var_s.den * (var_g.num * var_s.den)) :=
      Int.mul_pos hg (Int.mul_pos (Int.mul_pos hdg hds) (Int.mul_pos hg hds))
    have heq : var_g.num * var_s.num * (var_g.den * var_s.den) * var_g.den =
               var_g.num * (var_g.den * var_s.den * (var_s.num * var_g.den)) := by ac_rfl
    omega
  · show (var_g.num * var_s.num * (var_g.den * var_s.den)) * var_s.den <
         var_s.num * (var_g.den * var_s.den * (var_g.num * var_s.den + var_s.num * var_g.den))
    rw [Int.mul_add, Int.mul_add]
    have hpos : 0 < var_s.num * (var_g.den * var_s.den * (var_s.num * var_g.den)) :=
      Int.mul_pos hs (Int.mul_pos (Int.mul_pos hdg hds) (Int.mul_pos hs hdg))
    have heq : var_g.num * var_s.num * (var_g.den * var_s.den) * var_s.den =
               var_s.num * (var_g.den * var_s.den * (var_g.num * var_s.den)) := by ac_rfl
    omega

/-- Exact integer square-completion identity for minimum-variance linear combination:
    `(vg + vs) * (a^2 * vg + (d - a)^2 * vs) - d^2 * vg * vs = ((vg + vs) * a - d * vs)^2`. -/
private theorem square_completion_int (a d vg vs : Int) :
    (vg + vs) * (a * a * vg + (d - a) * (d - a) * vs) - d * d * (vg * vs) =
      ((vg + vs) * a - d * vs) * ((vg + vs) * a - d * vs) := by
  simp only [Int.add_mul, Int.mul_add, Int.sub_mul, Int.mul_sub]
  have e1 : vg * (a * a * vg) = vg * a * (vg * a) := by ac_rfl
  have e2 : vs * (a * a * vg) = vg * a * (vs * a) := by ac_rfl
  have e3 : vg * (d * d * vs) = d * d * (vg * vs) := by ac_rfl
  have e4 : vs * (d * d * vs) = d * vs * (d * vs) := by ac_rfl
  have e5 : vg * (d * a * vs) = vg * a * (d * vs) := by ac_rfl
  have e6 : vg * (a * d * vs) = vg * a * (d * vs) := by ac_rfl
  have e7 : vs * (d * a * vs) = vs * a * (d * vs) := by ac_rfl
  have e8 : vs * (a * d * vs) = vs * a * (d * vs) := by ac_rfl
  have e9 : vg * (a * a * vs) = vg * a * (vs * a) := by ac_rfl
  have e10 : vs * (a * a * vs) = vs * a * (vs * a) := by ac_rfl
  have e11 : vs * a * (vg * a) = vg * a * (vs * a) := by ac_rfl
  have e12 : d * vs * (vg * a) = vg * a * (d * vs) := by ac_rfl
  have e13 : d * vs * (vs * a) = vs * a * (d * vs) := by ac_rfl
  omega

/-- **MonoFlex Theorem 3 (Exact Minimum-Variance Optimality via Square Completion)**:
    For ANY weight `alpha : Q` and any `var_g > 0, var_s > 0`,
      `alpha^2 * var_g + (1 - alpha)^2 * var_s ≥ (var_g * var_s) / (var_g + var_s)`,
    proved via the exact square-completion identity
      `(var_g + var_s) * (alpha^2 * var_g + (1 - alpha)^2 * var_s) - var_g * var_s`
      `= ((var_g + var_s) * alpha - var_s)^2 ≥ 0`!
    Moreover, exact equality holds at `alpha* = var_s / (var_g + var_s)`. -/
theorem monoflex_min_variance_optimal (alpha var_g var_s : Q)
    (hg : 0 < var_g.num) (hs : 0 < var_s.num) :
    let var_alpha := alpha * alpha * var_g + (Q.ofInt 1 - alpha) * (Q.ofInt 1 - alpha) * var_s
    fuseVar var_g var_s hg hs ≤ var_alpha ∧
    (let alpha_opt := Q.divPos var_s (var_g + var_s) (Q.add_num_pos hg hs)
     alpha_opt * alpha_opt * var_g +
       (Q.ofInt 1 - alpha_opt) * (Q.ofInt 1 - alpha_opt) * var_s ≈
     fuseVar var_g var_s hg hs) := by
  intro var_alpha
  let vg := var_g.num * var_s.den
  let vs := var_s.num * var_g.den
  constructor
  · -- Prove `fuseVar ≤ var_alpha` directly from `square_completion_int`
    have hsq : 0 ≤ ((vg + vs) * alpha.num - alpha.den * vs) *
                    ((vg + vs) * alpha.num - alpha.den * vs) := int_sq_nonneg _
    have hsc := square_completion_int alpha.num alpha.den vg vs
    have hineq : alpha.den * alpha.den * (vg * vs) ≤
        (vg + vs) * (alpha.num * alpha.num * vg +
                     (alpha.den - alpha.num) * (alpha.den - alpha.num) * vs) := by
      omega
    -- Multiply both sides by the positive common denominator factor `var_g.den * var_s.den * alpha.den^2`
    have hfac : 0 ≤ (var_g.den * var_s.den) * (alpha.den * alpha.den) :=
      Int.mul_nonneg (Int.le_of_lt (Int.mul_pos var_g.den_pos var_s.den_pos)) (int_sq_nonneg alpha.den)
    have hmul := int_mul_le_mul_of_nonneg_left hfac hineq
    show (var_g.num * var_s.num * (var_g.den * var_s.den)) *
         ((alpha.den * alpha.den * var_g.den) * ((1 * alpha.den) * (1 * alpha.den) * var_s.den)) ≤
         ((alpha.num * alpha.num * var_g.num) * ((1 * alpha.den) * (1 * alpha.den) * var_s.den) +
          ((1 * alpha.den - alpha.num * 1) * (1 * alpha.den - alpha.num * 1) * var_s.num) *
          (alpha.den * alpha.den * var_g.den)) *
         (var_g.den * var_s.den * (var_g.num * var_s.den + var_s.num * var_g.den))
    have hl : (var_g.den * var_s.den) * (alpha.den * alpha.den) *
        (alpha.den * alpha.den * (vg * vs)) =
        (var_g.num * var_s.num * (var_g.den * var_s.den)) *
        ((alpha.den * alpha.den * var_g.den) * ((1 * alpha.den) * (1 * alpha.den) * var_s.den)) := by
      dsimp only [vg, vs]; simp only [Int.one_mul]; ac_rfl
    have hr : (var_g.den * var_s.den) * (alpha.den * alpha.den) *
        ((vg + vs) * (alpha.num * alpha.num * vg +
                      (alpha.den - alpha.num) * (alpha.den - alpha.num) * vs)) =
        ((alpha.num * alpha.num * var_g.num) * ((1 * alpha.den) * (1 * alpha.den) * var_s.den) +
         ((1 * alpha.den - alpha.num * 1) * (1 * alpha.den - alpha.num * 1) * var_s.num) *
         (alpha.den * alpha.den * var_g.den)) *
        (var_g.den * var_s.den * (var_g.num * var_s.den + var_s.num * var_g.den)) := by
      dsimp only [vg, vs]
      simp only [Int.one_mul, Int.mul_one, Int.mul_add, Int.add_mul]
      have p1 : var_g.den * var_s.den * (alpha.den * alpha.den) *
          (var_g.num * var_s.den * (alpha.num * alpha.num * (var_g.num * var_s.den))) =
          alpha.num * alpha.num * var_g.num * (alpha.den * alpha.den * var_s.den) *
          (var_g.den * var_s.den * (var_g.num * var_s.den)) := by ac_rfl
      have p2 : var_g.den * var_s.den * (alpha.den * alpha.den) *
          (var_g.num * var_s.den * ((alpha.den - alpha.num) * (alpha.den - alpha.num) * (var_s.num * var_g.den))) =
          (alpha.den - alpha.num) * (alpha.den - alpha.num) * var_s.num * (alpha.den * alpha.den * var_g.den) *
          (var_g.den * var_s.den * (var_g.num * var_s.den)) := by ac_rfl
      have p3 : var_g.den * var_s.den * (alpha.den * alpha.den) *
          (var_s.num * var_g.den * (alpha.num * alpha.num * (var_g.num * var_s.den))) =
          alpha.num * alpha.num * var_g.num * (alpha.den * alpha.den * var_s.den) *
          (var_g.den * var_s.den * (var_s.num * var_g.den)) := by ac_rfl
      have p4 : var_g.den * var_s.den * (alpha.den * alpha.den) *
          (var_s.num * var_g.den * ((alpha.den - alpha.num) * (alpha.den - alpha.num) * (var_s.num * var_g.den))) =
          (alpha.den - alpha.num) * (alpha.den - alpha.num) * var_s.num * (alpha.den * alpha.den * var_g.den) *
          (var_g.den * var_s.den * (var_s.num * var_g.den)) := by ac_rfl
      omega
    omega
  · -- Prove exact equality at `alpha_opt = var_s / (var_g + var_s)`
    intro alpha_opt
    unfold fuseVar Q.divPos Q.eqv
    let S := var_g.num * var_s.den + var_s.num * var_g.den
    have hdiff : 1 * (var_s.den * S) - var_s.num * (var_g.den * var_s.den) * 1 =
                 var_g.num * (var_s.den * var_s.den) := by
      dsimp only [S]; simp only [Int.one_mul, Int.mul_one, Int.mul_add]
      have h1 : var_s.den * (var_s.num * var_g.den) = var_s.num * (var_g.den * var_s.den) := by ac_rfl
      have h2 : var_s.den * (var_g.num * var_s.den) = var_g.num * (var_s.den * var_s.den) := by ac_rfl
      omega
    show
      ((var_s.num * (var_g.den * var_s.den) * (var_s.num * (var_g.den * var_s.den)) * var_g.num) *
         ((1 * (var_s.den * S)) * (1 * (var_s.den * S)) * var_s.den) +
       ((1 * (var_s.den * S) - var_s.num * (var_g.den * var_s.den) * 1) *
        (1 * (var_s.den * S) - var_s.num * (var_g.den * var_s.den) * 1) * var_s.num) *
         (var_s.den * S * (var_s.den * S) * var_g.den)) *
      (var_g.den * var_s.den * S) =
      (var_g.num * var_s.num * (var_g.den * var_s.den)) *
      ((var_s.den * S * (var_s.den * S) * var_g.den) *
       ((1 * (var_s.den * S)) * (1 * (var_s.den * S)) * var_s.den))
    rw [hdiff]
    simp only [Int.one_mul]
    rw [Int.add_mul]
    have hA : var_s.num * (var_g.den * var_s.den) * (var_s.num * (var_g.den * var_s.den)) * var_g.num *
        (var_s.den * S * (var_s.den * S) * var_s.den) * (var_g.den * var_s.den * S) =
        (var_s.num * var_g.den) *
        ((var_g.num * var_s.num * (var_g.den * var_s.den)) *
         (var_s.den * S * (var_s.den * S) * var_g.den * (var_s.den * (var_s.den * S) * var_s.den))) := by
      ac_rfl
    have hB : var_g.num * (var_s.den * var_s.den) * (var_g.num * (var_s.den * var_s.den)) * var_s.num *
        (var_s.den * S * (var_s.den * S) * var_g.den) * (var_g.den * var_s.den * S) =
        (var_g.num * var_s.den) *
        ((var_g.num * var_s.num * (var_g.den * var_s.den)) *
         (var_s.den * S * (var_s.den * S) * var_g.den * (var_s.den * (var_s.den * S) * var_s.den))) := by
      ac_rfl
    rw [hA, hB, ← Int.add_mul]
    have hS : var_s.num * var_g.den + var_g.num * var_s.den = S := by
      dsimp only [S]; omega
    rw [hS]
    ac_rfl

/-- **MonoFlex Theorem 4 (Truncation Decoupling)**:
    When ground-plane weight `w_g = 0` and angular-size weight `w_s > 0`, `rho_fused ≈ rho_s` exactly! -/
theorem monoflex_truncation_decoupling (rho_g rho_s w_s : Q) (hws : 0 < w_s.num) :
    have hwt : 0 < (Q.ofInt 0 + w_s).num := Q.add_num_nonneg_pos (by decide) hws
    fuseRho rho_g rho_s (Q.ofInt 0) w_s hwt ≈ rho_s := by
  intro hwt
  unfold fuseRho Q.divPos Q.eqv
  show
    (rho_g.num * 0 * (rho_s.den * w_s.den) + rho_s.num * w_s.num * (rho_g.den * 1)) *
      (1 * w_s.den) * rho_s.den =
    rho_s.num * (rho_g.den * 1 * (rho_s.den * w_s.den) * (0 * w_s.den + w_s.num * 1))
  simp only [Int.mul_zero, Int.zero_mul, Int.zero_add, Int.one_mul, Int.mul_one]
  ac_rfl

/-- Symmetric fallback: when `w_s = 0` and `w_g > 0`, `rho_fused ≈ rho_g` exactly. -/
theorem monoflex_ground_only_fallback (rho_g rho_s w_g : Q) (hwg : 0 < w_g.num) :
    have hwt : 0 < (w_g + Q.ofInt 0).num := by
      show 0 < w_g.num * 1 + 0 * w_g.den; omega
    fuseRho rho_g rho_s w_g (Q.ofInt 0) hwt ≈ rho_g := by
  intro hwt
  unfold fuseRho Q.divPos Q.eqv
  show
    (rho_g.num * w_g.num * (rho_s.den * 1) + rho_s.num * 0 * (rho_g.den * w_g.den)) *
      (w_g.den * 1) * rho_g.den =
    rho_g.num * (rho_g.den * w_g.den * (rho_s.den * 1) * (w_g.num * 1 + 0 * w_g.den))
  simp only [Int.mul_zero, Int.zero_mul, Int.add_zero, Int.mul_one]
  ac_rfl

/-- **Formal Audit Witness (Non-monotonic `sigma_rho` cliff in `azera_det.c:400`)**:
    In `det_fuse_measurement` (`azera_det.c:336-345, 400`), for bottom-clipped corner detections
    (`v_c = 1000`, `w_s = 0`), truncation decoupling inflates `var_g` by `(28.5)^2 * (57.5)^2 = 2,685,501.5625`.
    Whenever initial `var_g0 ≥ 1` (e.g. `u=1000, v=1000` where `var_g0 ≈ 4.61`), `var_g > 10^6`,
    so `w_tot = w_g = 1 / var_g < 10^-6`, triggering the fallback `sigma_rho = 1.0f` instead of
    `1 / sqrt(w_tot) > 1000.0f` (a 16x discontinuous confidence jump in `out_sigma_rho_q12`!). -/
theorem audit_sigma_rho_cliff_witness :
    let ramp  := Q.mkPos 285 10 (by omega)    -- 1 + (1000 - 890)*0.25 = 28.5
    let extra := Q.mkPos 575 10 (by omega)    -- 10 + (1000 - 905)*0.5 = 57.5
    let infl  := (ramp * ramp) * (extra * extra)
    let var_g := Q.ofInt 1 * infl
    have hvg : 0 < var_g.num := by decide
    let w_g   := Q.invPos var_g hvg
    Q.ofInt 1000000 < var_g ∧ w_g < Q.mkPos 1 1000000 (by omega) := by
  decide

end MonoFlexFusion

/-! ===========================================================================
    Part 6: AZD2 `SMMULR` INT8 Requantization & Saturation
    Source: `azera_det.c:866-888, 1119-1123`
    =========================================================================== -/

section AZD2Requant

def INT32_MIN : Int := -2147483648
def INT32_MAX : Int :=  2147483647
def INT64_MIN : Int := -9223372036854775808
def INT64_MAX : Int :=  9223372036854775807
def POW2_30   : Int :=  1073741824
def POW2_31   : Int :=  2147483648
def POW2_32   : Int :=  4294967296

/-- Exact mathematical model of ARMv7 `SMMULR rd, rn, rm` (`azera_det.c:866-875`):
    `((int64)a * (int64)b + 0x80000000LL) >> 32` (arithmetic right shift = Euclidean floor div). -/
def smmulr (a b : Int) : Int :=
  (a * b + POW2_31) / POW2_32

/-- Saturation clamp to signed INT8 `[-128, 127]` (`azera_det.c:885-886`). -/
def clampI8 (v : Int) : Int :=
  if v < -128 then -128 else if v > 127 then 127 else v

/-- Exact mathematical model of `det_requant_i8` (`azera_det.c:877-888`). -/
def requantI8 (acc mult : Int) (shift zp : Int) : Int :=
  let v := smmulr acc mult
  let v' :=
    if shift > 0 then
      let sh := (shift - 1).toNat
      (v + (2 : Int) ^ sh) / ((2 : Int) ^ shift.toNat)
    else if shift < 0 then
      v * ((2 : Int) ^ (-shift).toNat)
    else
      v
  clampI8 (v' + zp)

/-- Helper: product of `a ∈ [-2^31, 2^31-1]` and `b ∈ [0, 2^31-1]` is bounded tightly. -/
theorem mul_bound_int32_nonneg_mult (a mult : Int)
    (ha : INT32_MIN ≤ a ∧ a ≤ INT32_MAX)
    (hm : 0 ≤ mult ∧ mult ≤ INT32_MAX) :
    INT32_MIN * INT32_MAX ≤ a * mult ∧ a * mult ≤ INT32_MAX * INT32_MAX := by
  have h1 : INT32_MIN * mult ≤ a * mult := int_mul_le_mul_of_nonneg_right hm.1 ha.1
  have h2 : a * mult ≤ INT32_MAX * mult := int_mul_le_mul_of_nonneg_right hm.1 ha.2
  have h3 : INT32_MIN * INT32_MAX ≤ INT32_MIN * mult := by
    have : 0 ≤ INT32_MAX - mult := by omega
    have hmul := int_mul_le_mul_of_nonneg_left (by decide : (0 : Int) ≤ POW2_31) this
    -- `-2^31 * (INT32_MAX - mult) ≤ 0`
    have hdef : INT32_MIN = -POW2_31 := rfl
    rw [hdef, Int.neg_mul, Int.neg_mul]
    rw [Int.mul_sub] at hmul
    omega
  have h4 : INT32_MAX * mult ≤ INT32_MAX * INT32_MAX :=
    int_mul_le_mul_of_nonneg_left (by decide : (0 : Int) ≤ INT32_MAX) hm.2
  exact ⟨Int.le_trans h3 h1, Int.le_trans h2 h4⟩

/-- `det_smmulr` intermediate 64-bit product `a * b + 2^31` NEVER overflows `int64`
    for ALL `a, b ∈ [INT32_MIN, INT32_MAX]`. -/
theorem smmulr_no_int64_overflow (a b : Int)
    (ha : INT32_MIN ≤ a ∧ a ≤ INT32_MAX)
    (hb : INT32_MIN ≤ b ∧ b ≤ INT32_MAX) :
    INT64_MIN ≤ a * b + POW2_31 ∧ a * b + POW2_31 ≤ INT64_MAX := by
  have hab : a * b ≤ POW2_31 * POW2_31 ∧ -(POW2_31 * POW2_31) ≤ a * b := by
    by_cases hsa : 0 ≤ a
    · have h1 : a * INT32_MIN ≤ a * b := int_mul_le_mul_of_nonneg_left hsa hb.1
      have h2 : a * b ≤ a * INT32_MAX := int_mul_le_mul_of_nonneg_left hsa hb.2
      have h3 : -(POW2_31 * POW2_31) ≤ a * INT32_MIN := by
        have : a * POW2_31 ≤ POW2_31 * POW2_31 :=
          int_mul_le_mul_of_nonneg_right (by decide : (0 : Int) ≤ POW2_31) (by unfold INT32_MAX POW2_31 at *; omega)
        have hd : INT32_MIN = -POW2_31 := rfl
        rw [hd, Int.mul_neg]; omega
      have h4 : a * INT32_MAX ≤ POW2_31 * POW2_31 := by
        have := int_mul_le_mul_nonneg hsa (by decide : (0 : Int) ≤ INT32_MAX)
          (by unfold INT32_MAX POW2_31 at *; omega : a ≤ POW2_31)
          (by decide : INT32_MAX ≤ POW2_31)
        exact this
      omega
    · have hna : 0 ≤ -a := by omega
      have hna_le : -a ≤ POW2_31 := by unfold INT32_MIN POW2_31 at *; omega
      have h1 : (-a) * INT32_MIN ≤ (-a) * b := int_mul_le_mul_of_nonneg_left hna hb.1
      have h2 : (-a) * b ≤ (-a) * INT32_MAX := int_mul_le_mul_of_nonneg_left hna hb.2
      have hneg : (-a) * b = -(a * b) := Int.neg_mul a b
      have h3 : -(POW2_31 * POW2_31) ≤ (-a) * INT32_MIN := by
        have : (-a) * POW2_31 ≤ POW2_31 * POW2_31 :=
          int_mul_le_mul_of_nonneg_right (by decide : (0 : Int) ≤ POW2_31) hna_le
        have hd : INT32_MIN = -POW2_31 := rfl
        rw [hd, Int.mul_neg]; omega
      have h4 : (-a) * INT32_MAX ≤ POW2_31 * POW2_31 :=
        int_mul_le_mul_nonneg hna (by decide : (0 : Int) ≤ INT32_MAX) hna_le
          (by decide : INT32_MAX ≤ POW2_31)
      omega
  have hlo : INT64_MIN ≤ -(POW2_31 * POW2_31) + POW2_31 := by decide
  have hhi : POW2_31 * POW2_31 + POW2_31 ≤ INT64_MAX := by decide
  omega

/-- Tight range of `smmulr(acc, mult)` for `mult ∈ [0, INT32_MAX]` (`export_seg_int8.py:404`
    guarantees `mult ∈ [2^30, 2^31 - 1]`):
    `-(2^30 - 1) ≤ smmulr(acc, mult) ≤ 2^30 - 1`. -/
theorem smmulr_range_nonneg_mult (acc mult : Int)
    (ha : INT32_MIN ≤ acc ∧ acc ≤ INT32_MAX)
    (hm : 0 ≤ mult ∧ mult ≤ INT32_MAX) :
    -(POW2_30 - 1) ≤ smmulr acc mult ∧ smmulr acc mult ≤ POW2_30 - 1 := by
  have hmul := mul_bound_int32_nonneg_mult acc mult ha hm
  have hpos : 0 < POW2_32 := by decide
  have hlo_div : (INT32_MIN * INT32_MAX + POW2_31) / POW2_32 ≤ smmulr acc mult :=
    Int.ediv_le_ediv hpos (by omega)
  have hhi_div : smmulr acc mult ≤ (INT32_MAX * INT32_MAX + POW2_31) / POW2_32 :=
    Int.ediv_le_ediv hpos (by omega)
  have hlo_val : (INT32_MIN * INT32_MAX + POW2_31) / POW2_32 = -(POW2_30 - 1) := by decide
  have hhi_val : (INT32_MAX * INT32_MAX + POW2_31) / POW2_32 = POW2_30 - 1 := by decide
  omega

/-- Helper: `1 ≤ 2^k ≤ 2^30` for all `k ≤ 30`. -/
private theorem int_pow2_le_pow30 (k : Nat) (hk : k ≤ 30) :
    1 ≤ (2 : Int) ^ k ∧ (2 : Int) ^ k ≤ POW2_30 := by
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
  have h30 : (2 : Int) ^ 30 = POW2_30 := by decide
  exact ⟨hpow_pos k, by rw [← h30]; exact hmono k 30 hk⟩

/-- **Tight `int32` non-overflow proof for `shift ∈ [1, 31]` (`azera_det.c:880`)**:
    When `mult ∈ [0, 2^31 - 1]` and `1 ≤ shift ≤ 31`:
    1. Rounding addend `1 << (shift - 1) ∈ [1, 2^30]` (no shift UB!).
    2. `v + (1 << (shift - 1)) ∈ [-2^30 + 2, 2^31 - 1]` (hits `INT32_MAX` tightly at `shift = 31`, ZERO overflow!).
    3. Shifted result `v' ∈ [-2^29, 2^29]` and `v' + zp ∈ [INT32_MIN, INT32_MAX]` for `zp ∈ [-128, 127]`. -/
theorem requant_pos_shift_no_int32_overflow (acc mult : Int) (shift : Nat) (zp : Int)
    (ha : INT32_MIN ≤ acc ∧ acc ≤ INT32_MAX)
    (hm : 0 ≤ mult ∧ mult ≤ INT32_MAX)
    (hsh_lo : 1 ≤ shift) (hsh_hi : shift ≤ 31)
    (hzp : -128 ≤ zp ∧ zp ≤ 127) :
    let v := smmulr acc mult
    let rnd : Int := (2 : Int) ^ (shift - 1)
    let den : Int := (2 : Int) ^ shift
    let v' := (v + rnd) / den
    (INT32_MIN ≤ v + rnd ∧ v + rnd ≤ INT32_MAX) ∧
    (INT32_MIN ≤ v' + zp ∧ v' + zp ≤ INT32_MAX) := by
  intro v rnd den v'
  have hv := smmulr_range_nonneg_mult acc mult ha hm
  have hrnd := int_pow2_le_pow30 (shift - 1) (by omega)
  have hvr_lo : INT32_MIN ≤ v + rnd := by
    unfold INT32_MIN POW2_30 at *; omega
  have hvr_hi : v + rnd ≤ INT32_MAX := by
    unfold INT32_MAX POW2_30 at *; omega
  -- `den = 2 * rnd ≥ 2`, so `|v'| ≤ INT32_MAX / 2 < 2^30`, hence `v' + zp` cannot overflow `int32`.
  have hden_eq : den = rnd * 2 := by
    show (2 : Int) ^ shift = (2 : Int) ^ (shift - 1) * 2
    have hshift : shift = (shift - 1) + 1 := by omega
    conv => lhs; rw [hshift]
    rfl
  have hden_pos : 0 < den := by omega
  have hden_ge2 : 2 ≤ den := by omega
  -- `-(POW2_30) ≤ v' ≤ POW2_30` (since `|v + rnd| ≤ 2^31 - 1` and `den ≥ 2`)
  have hv'_lo : -POW2_30 ≤ v' := by
    have h1 : (-POW2_30) * den ≤ v + rnd := by
      have _ := int_mul_le_mul_of_nonneg_left (by decide : (0 : Int) ≤ POW2_30) hden_ge2
      rw [Int.neg_mul]
      unfold POW2_30 INT32_MIN at *
      omega
    have hdiv := Int.ediv_le_ediv hden_pos h1
    have hcancel : (-POW2_30 * den) / den = -POW2_30 := Int.mul_ediv_cancel (-POW2_30) (by omega)
    omega
  have hv'_hi : v' ≤ POW2_30 := by
    have h1 : v + rnd ≤ POW2_30 * den := by
      have _ := int_mul_le_mul_of_nonneg_left (by decide : (0 : Int) ≤ POW2_30) hden_ge2
      unfold POW2_30 INT32_MAX at *
      omega
    have hdiv := Int.ediv_le_ediv hden_pos h1
    have hcancel : (POW2_30 * den) / den = POW2_30 := Int.mul_ediv_cancel POW2_30 (by omega)
    omega
  refine ⟨⟨hvr_lo, hvr_hi⟩, ?_⟩
  unfold INT32_MIN INT32_MAX POW2_30 at *
  omega

/-- Saturation guarantees output ALWAYS lies in `[-128, 127]` (`azera_det.c:885-887`). -/
theorem clampI8_bounds (v : Int) : -128 ≤ clampI8 v ∧ clampI8 v ≤ 127 := by
  unfold clampI8
  split
  · omega
  · split <;> omega

theorem requantI8_in_int8 (acc mult shift zp : Int) :
    -128 ≤ requantI8 acc mult shift zp ∧ requantI8 acc mult shift zp ≤ 127 :=
  clampI8_bounds _

theorem clampI8_idempotent (v : Int) (hlo : -128 ≤ v) (hhi : v ≤ 127) :
    clampI8 v = v := by
  unfold clampI8
  split
  · omega
  · split <;> omega

theorem clampI8_monotone {v1 v2 : Int} (h : v1 ≤ v2) :
    clampI8 v1 ≤ clampI8 v2 := by
  unfold clampI8
  split <;> split <;> try split <;> try split
  all_goals omega

/-- AZD2 Conv3x3 MAC accumulator non-overflow (`ic ≤ 256`, `kdim = 9 * ic ≤ 2304`):
    `|acc| ≤ 2304 * 128 * 128 = 37,748,736 << INT32_MAX`. -/
theorem azd2_conv_mac_bound (n_macs : Int) (hn0 : 0 ≤ n_macs) (hn : n_macs ≤ 2304) :
    n_macs * (128 * 128) ≤ 37748736 ∧ 37748736 < INT32_MAX := by
  unfold INT32_MAX; omega

/-- **Formal Audit Witness (`shift < 0` signed left-shift UB & `int32` overflow in `azera_det.c:882`)**:
    For valid `acc = INT32_MAX`, `mult = 1610612736 ∈ [2^30, 2^31 - 1]`, and `shift = -2`:
    - `v = smmulr(acc, mult) = 805,306,368 > 0`
    - `v * 2^2 = 3,221,225,472 > INT32_MAX` (signed 32-bit left-shift UB; wraps mod 2^32 to `-1,073,741,824`,
      which then saturates to `-128` instead of `+127`!).
    Furthermore, for ANY `v < 0` and `shift < 0`, `v << (-shift)` is C99/C11 §6.5.7/4 Undefined Behavior. -/
theorem audit_requant_neg_shift_overflow_witness :
    let acc  : Int := INT32_MAX
    let mult : Int := 1610612736  -- 1.5 * 2^30 ∈ [2^30, 2^31 - 1]
    let v    : Int := smmulr acc mult
    POW2_30 ≤ mult ∧ mult ≤ INT32_MAX ∧
    v = 805306368 ∧
    v * 4 > INT32_MAX ∧
    clampI8 (v * 4) = 127 ∧
    clampI8 (v * 4 - POW2_32) = -128 := by
  decide

/-- **Post-Fix Verification (`det_requant_i8` patched `shift < 0` branch)**:
    Clamping `v` to `[-256, 256]` and `ls = min(-shift, 20)` before multiplying by `2^ls`
    guarantees `|v_c * 2^ls| ≤ 256 * 2^20 = 268,435,456 << INT32_MAX`, zero signed left-shift UB,
    and exact equivalence to mathematically saturating `v * 2^(-shift) + zp` into `[-128, 127]`
    for all `zp ∈ [-128, 127]` and `ls ≥ 1`! -/
theorem patched_requant_neg_shift_safe_and_exact (v zp : Int) (ls : Nat)
    (hls1 : 1 ≤ ls) (hls20 : ls ≤ 20)
    (hzp : -128 ≤ zp ∧ zp ≤ 127) :
    let vc : Int := if v > 256 then 256 else if v < -256 then -256 else v
    let scaled : Int := vc * (2 ^ ls : Int)
    INT32_MIN ≤ scaled ∧ scaled ≤ INT32_MAX ∧
    INT32_MIN ≤ scaled + zp ∧ scaled + zp ≤ INT32_MAX ∧
    clampI8 (scaled + zp) = clampI8 (v * (2 ^ ls : Int) + zp) := by
  intro vc scaled
  have hpow_nat : ∀ k : Nat, ((2 ^ k : Nat) : Int) = (2 : Int) ^ k := by
    intro k
    induction k with
    | zero => rfl
    | succ k ih =>
      rw [Nat.pow_succ, Int.pow_succ, Int.ofNat_mul, ih]
      rfl
  have hpow_lo : (2 : Int) ≤ (2 : Int) ^ ls := by
    have h1 : (2 : Nat) ≤ 2 ^ ls := by
      have h := Nat.pow_le_pow_right (by omega : 0 < 2) hls1
      simpa using h
    rw [← hpow_nat ls]
    exact Int.ofNat_le.mpr h1
  have hpow_hi : (2 : Int) ^ ls ≤ 1048576 := by
    have h2 : 2 ^ ls ≤ (1048576 : Nat) := by
      have h := Nat.pow_le_pow_right (by omega : 0 < 2) hls20
      simpa using h
    rw [← hpow_nat ls]
    exact Int.ofNat_le.mpr h2
  have hvc_lo : -256 ≤ vc := by
    dsimp [vc]; split <;> try split
    all_goals omega
  have hvc_hi : vc ≤ 256 := by
    dsimp [vc]; split <;> try split
    all_goals omega
  have hsc_lo : -268435456 ≤ scaled := by
    dsimp [scaled]
    have h1 : (-256 : Int) * (2 ^ ls : Int) ≤ vc * (2 ^ ls : Int) :=
      int_mul_le_mul_of_nonneg_right (by omega) hvc_lo
    omega
  have hsc_hi : scaled ≤ 268435456 := by
    dsimp [scaled]
    have h1 : vc * (2 ^ ls : Int) ≤ (256 : Int) * (2 ^ ls : Int) :=
      int_mul_le_mul_of_nonneg_right (by omega) hvc_hi
    omega
  refine ⟨by unfold INT32_MIN; omega, by unfold INT32_MAX; omega,
          by unfold INT32_MIN; omega, by unfold INT32_MAX; omega, ?_⟩
  by_cases hgt : v > 256
  · have hvc : vc = 256 := by dsimp [vc]; simp [hgt]
    have hsc : scaled ≥ 512 := by
      dsimp [scaled]; rw [hvc]; omega
    have horig : v * (2 ^ ls : Int) ≥ 512 := by
      have h1 : (256 : Int) * (2 ^ ls : Int) ≤ v * (2 ^ ls : Int) :=
        int_mul_le_mul_of_nonneg_right (by omega) (by omega)
      omega
    unfold clampI8
    split <;> split <;> try split <;> try split
    all_goals omega
  · by_cases hlt : v < -256
    · have hvc : vc = -256 := by dsimp [vc]; simp [hgt, hlt]
      have hsc : scaled ≤ -512 := by
        dsimp [scaled]; rw [hvc]; omega
      have horig : v * (2 ^ ls : Int) ≤ -512 := by
        have h1 : v * (2 ^ ls : Int) ≤ (-256 : Int) * (2 ^ ls : Int) :=
          int_mul_le_mul_of_nonneg_right (by omega) (by omega)
        omega
      unfold clampI8
      split <;> split <;> try split <;> try split
      all_goals omega
    · have hvc : vc = v := by dsimp [vc]; simp [hgt, hlt]
      dsimp [scaled]; rw [hvc]

/-- **Post-Fix Verification (`azera_det.c:400` `sigma_rho` fallback = `16.0f`)**:
    When `w_tot ≤ 1e-6`, fallback `sigma_rho = 16.0` maps to `16 * 4096 = 65536`, which saturates
    cleanly at `65535` (max Q12 uncertainty) — eliminating the non-monotonic `1.0f` trust cliff! -/
theorem patched_sigma_rho_fallback_saturates_q12 :
    let q12_raw : Int := 16 * 4096
    let q12_clamped : Int := if q12_raw < 16 then 16 else if q12_raw > 65535 then 65535 else q12_raw
    q12_clamped = 65535 := by
  decide

end AZD2Requant

end AzeraVisionVerify
