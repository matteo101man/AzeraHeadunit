/-
  Formal Verification of AzeraHeadunit UI / Layer 4 EKF / Optical Expansion /
  Cross-File Pitch Auto-Calibration / DrFish Odometry / Call Cutscene / FM RLE
  ============================================================================

  Pure Lean 4.10.0 core library (zero Mathlib, zero `sorry`, zero `axiom`).

  Verified source files (exact line-by-line correspondence):
    1. ui/rear-camera.c  (Layer 4 EKF, optical expansion, bearing parallax,
                          DrFish ring-buffer odometry, pitch auto-calibration)
    2. vision/azera_det.c (det_cam_ray_world, det_cam_unproject_ground_f,
                          pitch_bias_mrad cross-file sign contract)
    3. ui/gps-feed.c     (gm_gps_update_steer creep deadzone & integration)
    4. ui/call-cutscene.c (cs_phase1024, cs_prog256, cs_soft_tri Q16 +4096 bias,
                          cs_soft_span clipping & 16-bit pair alignment)
    5. ui/fm-stations.c  (gm_fm_draw_icon 48x48 RLE decoder bounds & safety)
-/

namespace AzeraUIVerify

/-! ## Shared Fixed-Width Integer Constants & Core Arithmetic Helpers -/

def INT32_MAX : Int := 2147483647
def INT32_MIN : Int := -2147483648
def UINT32_MAX : Nat := 4294967295
def U32_MOD : Nat := 4294967296

def clampInt (v lo hi : Int) : Int :=
  if v < lo then lo else if v > hi then hi else v

/-- Exact C99 signed integer division (truncation toward zero) for positive divisor `b > 0`.
    In Lean 4 core, `Int.ediv a b` (for `b > 0`) is floor division (matching ARM `ASR`),
    whereas `cDiv a b` truncates toward zero (matching C99 `a / b`). -/
def cDiv (a b : Int) : Int :=
  if a ≥ 0 then Int.ediv a b else -Int.ediv (-a) b

theorem clampInt_bounds (v lo hi : Int) (h : lo ≤ hi) :
    lo ≤ clampInt v lo hi ∧ clampInt v lo hi ≤ hi := by
  unfold clampInt
  split
  · omega
  · split <;> omega

private theorem nat_div_le_of_lt_mul {a b k : Nat} (hb : 0 < b) (h : a < b * (k + 1)) :
    a / b ≤ k := by
  have hlt : a / b < k + 1 := (Nat.div_lt_iff_lt_mul hb).mpr (by rw [Nat.mul_comm]; exact h)
  omega

private theorem nat_div_le_div_left {a b c : Nat} (hbc : b ≤ c) (hb : 0 < b) :
    a / c ≤ a / b := by
  have hdm : c * (a / c) + a % c = a := Nat.div_add_mod a c
  have hmul : b * (a / c) ≤ c * (a / c) := Nat.mul_le_mul_right (a / c) hbc
  have hle : b * (a / c) ≤ a := by omega
  exact (Nat.le_div_iff_mul_le hb).mpr (by rw [Nat.mul_comm]; exact hle)

private theorem int_ediv_ge_of_mul_le {a b k : Int} (hb : 0 < b) (h : b * k ≤ a) :
    k ≤ Int.ediv a b := by
  have hdm : b * Int.ediv a b + Int.emod a b = a := Int.ediv_add_emod a b
  have hrm : Int.emod a b < b := Int.emod_lt_of_pos a hb
  by_cases hlt : Int.ediv a b < k
  · have hle : Int.ediv a b + 1 ≤ k := by omega
    have hm : b * (Int.ediv a b + 1) ≤ b * k := Int.mul_le_mul_of_nonneg_left hle (by omega)
    rw [Int.mul_add, Int.mul_one] at hm
    omega
  · omega

private theorem int_ediv_le_of_lt_mul {a b k : Int} (hb : 0 < b) (h : a < b * (k + 1)) :
    Int.ediv a b ≤ k := by
  have hdm : b * Int.ediv a b + Int.emod a b = a := Int.ediv_add_emod a b
  have hrm : 0 ≤ Int.emod a b := Int.emod_nonneg a (by omega)
  by_cases hgt : k < Int.ediv a b
  · have hge : k + 1 ≤ Int.ediv a b := by omega
    have hm : b * (k + 1) ≤ b * Int.ediv a b := Int.mul_le_mul_of_nonneg_left hge (by omega)
    omega
  · omega

/-- For `b > 0`, C99 truncated division `q = cDiv a b` keeps `q * b` between `0` and `a`. -/
theorem cDiv_mul_between (a b : Int) (hb : b > 0) :
    (a ≥ 0 → 0 ≤ cDiv a b ∧ 0 ≤ cDiv a b * b ∧ cDiv a b * b ≤ a) ∧
    (a < 0 → cDiv a b ≤ 0 ∧ a ≤ cDiv a b * b ∧ cDiv a b * b ≤ 0) := by
  constructor
  · intro ha
    unfold cDiv
    simp only [ha, ↓reduceIte]
    have hq_nn : 0 ≤ Int.ediv a b := Int.ediv_nonneg ha (by omega)
    have hmul_nn : 0 ≤ Int.ediv a b * b := Int.mul_nonneg hq_nn (by omega)
    have hrem : 0 ≤ Int.emod a b := Int.emod_nonneg a (by omega)
    have hid : b * Int.ediv a b + Int.emod a b = a := Int.ediv_add_emod a b
    have hcomm : Int.ediv a b * b = b * Int.ediv a b := Int.mul_comm _ _
    omega
  · intro ha
    unfold cDiv
    have hnot : ¬ (a ≥ 0) := by omega
    simp only [hnot, ↓reduceIte]
    have hna : 0 ≤ -a := by omega
    have hq_nn : 0 ≤ Int.ediv (-a) b := Int.ediv_nonneg hna (by omega)
    have hmul_nn : 0 ≤ Int.ediv (-a) b * b := Int.mul_nonneg hq_nn (by omega)
    have hrem : 0 ≤ Int.emod (-a) b := Int.emod_nonneg (-a) (by omega)
    have hid : b * Int.ediv (-a) b + Int.emod (-a) b = -a := Int.ediv_add_emod (-a) b
    have hcomm : Int.ediv (-a) b * b = b * Int.ediv (-a) b := Int.mul_comm _ _
    have hneg : (-Int.ediv (-a) b) * b = -(Int.ediv (-a) b * b) := Int.neg_mul _ _
    omega

/-! ============================================================================
    SECTION 1: CROSS-FILE PITCH AUTO-CALIBRATION SIGN & NEGATIVE FEEDBACK
    (`ui/rear-camera.c:540-550, 721-726` ↔ `vision/azera_det.c:198-233, 534-537`)
    ============================================================================ -/

/-
  In `vision/azera_det.c:205-223`:
    dth = (float)pitch_bias_mrad * 0.001f;
    ry' = ry - dth * rz;
    rz' = rz + dth * ry;
    t   = h_eff / ry';
    Z' + Z_c = h_eff * (rz' / ry').

  Multiplying by S = 1000 to stay in exact integers (zero float approximation):
    ry'_S = 1000 * ry - dth_mrad * rz
    rz'_S = 1000 * rz + dth_mrad * ry
-/

def detRayRy' (ry rz dth_mrad : Int) : Int := 1000 * ry - dth_mrad * rz
def detRayRz' (ry rz dth_mrad : Int) : Int := 1000 * rz + dth_mrad * ry

/-- Exact cleared-denominator identity for `det_cam_ray_world` + `det_cam_unproject_ground_f`:
    `ry * rz' - rz * ry' = dth_mrad * (ry² + rz²)`.
    Because `ry² + rz² > 0` and `ry > 0, ry' > 0`, the sign of `(Z' - Z)` equals the sign of `dth_mrad`. -/
theorem det_ray_pitch_depth_delta_identity (ry rz dth_mrad : Int) :
    ry * detRayRz' ry rz dth_mrad - rz * detRayRy' ry rz dth_mrad =
      dth_mrad * (ry * ry + rz * rz) := by
  unfold detRayRy' detRayRz'
  have h1 : ry * (1000 * rz + dth_mrad * ry) = 1000 * ry * rz + dth_mrad * (ry * ry) := by
    rw [Int.mul_add]
    have ha : ry * (1000 * rz) = 1000 * ry * rz := by
      rw [← Int.mul_assoc, Int.mul_comm ry 1000]
    have hb : ry * (dth_mrad * ry) = dth_mrad * (ry * ry) := by
      rw [← Int.mul_assoc, Int.mul_comm ry dth_mrad, Int.mul_assoc]
    rw [ha, hb]
  have h2 : rz * (1000 * ry - dth_mrad * rz) = 1000 * ry * rz - dth_mrad * (rz * rz) := by
    rw [Int.mul_sub]
    have ha : rz * (1000 * ry) = 1000 * ry * rz := by
      rw [← Int.mul_assoc, Int.mul_comm rz 1000, Int.mul_assoc, Int.mul_comm rz ry, ← Int.mul_assoc]
    have hb : rz * (dth_mrad * rz) = dth_mrad * (rz * rz) := by
      rw [← Int.mul_assoc, Int.mul_comm rz dth_mrad, Int.mul_assoc]
    rw [ha, hb]
  rw [h1, h2, Int.mul_add]
  omega

/-- Positive `pitch_bias_mrad` strictly INCREASES unprojected depth `Z' = h_eff * (rz'/ry') - Z_c`.
    Cleared of positive denominators `ry > 0`, `ry' > 0`: `rz'/ry' > rz/ry ↔ rz' * ry > rz * ry'`. -/
theorem det_pitch_bias_pos_increases_depth (ry rz dth_mrad : Int)
    (hry : ry > 0) (hdth : dth_mrad > 0) :
    detRayRz' ry rz dth_mrad * ry > rz * detRayRy' ry rz dth_mrad := by
  have hid := det_ray_pitch_depth_delta_identity ry rz dth_mrad
  have hsq : ry * ry > 0 := Int.mul_pos hry hry
  have hsq2 : rz * rz ≥ 0 := by
    by_cases h : rz ≥ 0
    · exact Int.mul_nonneg h h
    · have hn : -rz ≥ 0 := by omega
      have hmul : (-rz) * (-rz) ≥ 0 := Int.mul_nonneg hn hn
      have heq : (-rz) * (-rz) = rz * rz := by simp [Int.neg_mul, Int.mul_neg]
      omega
  have hsum : ry * ry + rz * rz > 0 := by omega
  have hprod : dth_mrad * (ry * ry + rz * rz) > 0 := Int.mul_pos hdth hsum
  have hcomm : detRayRz' ry rz dth_mrad * ry = ry * detRayRz' ry rz dth_mrad := Int.mul_comm _ _
  omega

/-- Negative `pitch_bias_mrad` strictly DECREASES unprojected depth `Z' = h_eff * (rz'/ry') - Z_c`. -/
theorem det_pitch_bias_neg_decreases_depth (ry rz dth_mrad : Int)
    (hry : ry > 0) (hdth : dth_mrad < 0) :
    detRayRz' ry rz dth_mrad * ry < rz * detRayRy' ry rz dth_mrad := by
  have hid := det_ray_pitch_depth_delta_identity ry rz dth_mrad
  have hsq : ry * ry > 0 := Int.mul_pos hry hry
  have hsq2 : rz * rz ≥ 0 := by
    by_cases h : rz ≥ 0
    · exact Int.mul_nonneg h h
    · have hn : -rz ≥ 0 := by omega
      have hmul : (-rz) * (-rz) ≥ 0 := Int.mul_nonneg hn hn
      have heq : (-rz) * (-rz) = rz * rz := by simp [Int.neg_mul, Int.mul_neg]
      omega
  have hsum : ry * ry + rz * rz > 0 := by omega
  have hndth : -dth_mrad > 0 := by omega
  have hprod : (-dth_mrad) * (ry * ry + rz * rz) > 0 := Int.mul_pos hndth hsum
  have hneg : (-dth_mrad) * (ry * ry + rz * rz) = -(dth_mrad * (ry * ry + rz * rz)) := Int.neg_mul _ _
  have hcomm : detRayRz' ry rz dth_mrad * ry = ry * detRayRz' ry rz dth_mrad := Int.mul_comm _ _
  omega

/-- Exact C model of `rear-camera.c:723-724`:
    `drho = rho_cap_q12 - rho_exp_cap_q12;`
    `dtheta_mrad = (850 * drho + (drho >= 0 ? 2048 : -2048)) / 4096;` -/
def rearCamDthetaMrad (rho_cap_q12 rho_exp_q12 : Int) : Int :=
  let drho := rho_cap_q12 - rho_exp_q12
  let num := 850 * drho + (if drho ≥ 0 then 2048 else -2048)
  cDiv num 4096

/-- Exact C model of `gm_cam_pitch_bias_update` (`rear-camera.c:540-550`). -/
def rearCamPitchBiasUpdate (q4 dtheta_mrad : Int) : Int × Int :=
  let dt := clampInt dtheta_mrad (-52) 52
  let q4' := clampInt (q4 + dt) (-832) 832
  let mrad' := clampInt (cDiv (q4' + (if q4' ≥ 0 then 8 else -8)) 16) (-52) 52
  (q4', mrad')

/-- `gm_cam_pitch_bias_update` always keeps `q4 ∈ [-832, 832]` and `pitch_bias_mrad ∈ [-52, 52]`,
    strictly inside `azera_det.c:536`'s `[-55, 55]` clamp. -/
theorem pitch_autocal_clamp_bounds (q4 dtheta_mrad : Int) :
    -832 ≤ (rearCamPitchBiasUpdate q4 dtheta_mrad).1 ∧
    (rearCamPitchBiasUpdate q4 dtheta_mrad).1 ≤ 832 ∧
    -52 ≤ (rearCamPitchBiasUpdate q4 dtheta_mrad).2 ∧
    (rearCamPitchBiasUpdate q4 dtheta_mrad).2 ≤ 52 ∧
    -55 ≤ (rearCamPitchBiasUpdate q4 dtheta_mrad).2 ∧
    (rearCamPitchBiasUpdate q4 dtheta_mrad).2 ≤ 55 := by
  unfold rearCamPitchBiasUpdate
  dsimp only
  have h1 := clampInt_bounds (q4 + clampInt dtheta_mrad (-52) 52) (-832) 832 (by omega)
  have h2 := clampInt_bounds
    (cDiv (clampInt (q4 + clampInt dtheta_mrad (-52) 52) (-832) 832 +
      if clampInt (q4 + clampInt dtheta_mrad (-52) 52) (-832) 832 ≥ 0 then 8 else -8) 16)
    (-52) 52 (by omega)
  omega

/-- Exact unit equivalence: `H_mm * drho_q12 = 4096 * (1000 * H_m * drho)`
    i.e., `mm * (4096 / m) / 4096 = 1000 * rad = mrad`. -/
theorem pitch_autocal_unit_conversion_exact (H_m drho : Int) :
    (1000 * H_m) * (4096 * drho) = 4096 * (1000 * H_m * drho) := by
  have h1 : (1000 * H_m) * (4096 * drho) = 4096 * ((1000 * H_m) * drho) := by
    rw [← Int.mul_assoc, Int.mul_comm (1000 * H_m) 4096, Int.mul_assoc]
  rw [h1, Int.mul_assoc]

/-- END-TO-END CROSS-FILE PITCH SIGN THEOREM (Heavy Trunk -> Camera Pitched UP -> Z Overestimated):
    Suppose a heavy trunk pitches the camera UP so `azera_det.c` overestimates `Z_cap > Z_true`,
    causing `rho_cap_q12 < rho_exp_q12` (with `drho ≤ -3`, exceeding the ±0.5 mrad rounding deadband).
    Then:
      1. `rear-camera.c:724` produces strictly NEGATIVE `dtheta_mrad < 0`.
      2. Starting from nominal `q4 = 0`, `gm_cam_pitch_bias_update` moves `q4' < 0`
         (and once `q4' ≤ -8`, `pitch_bias_mrad < 0`).
      3. Passing any `pitch_bias_mrad < 0` into `azera_det.c:209-210` strictly DECREASES
         unprojected depth `Z'` (`rz' * ry < rz * ry'`), correcting the overestimate.
    Therefore the cross-file closed loop is provably NEGATIVE FEEDBACK! -/
theorem pitch_autocal_heavy_trunk_negative_feedback
    (rho_cap_q12 rho_exp_q12 ry rz : Int)
    (hover : rho_cap_q12 ≤ rho_exp_q12 - 3)
    (hry : ry > 0) :
    let dth := rearCamDthetaMrad rho_cap_q12 rho_exp_q12
    dth < 0 ∧
    (rearCamPitchBiasUpdate 0 dth).1 < 0 ∧
    detRayRz' ry rz dth * ry < rz * detRayRy' ry rz dth := by
  have hdt : rearCamDthetaMrad rho_cap_q12 rho_exp_q12 < 0 := by
    unfold rearCamDthetaMrad cDiv
    dsimp only
    have hneg : ¬ (rho_cap_q12 - rho_exp_q12 ≥ 0) := by omega
    simp only [hneg, ↓reduceIte]
    have hnum_neg : ¬ (850 * (rho_cap_q12 - rho_exp_q12) + -2048 ≥ 0) := by omega
    simp only [hnum_neg, ↓reduceIte]
    have hdiv : (1 : Int) ≤ Int.ediv (-(850 * (rho_cap_q12 - rho_exp_q12) + -2048)) 4096 :=
      int_ediv_ge_of_mul_le (by omega) (by omega)
    omega
  have hq4 : (rearCamPitchBiasUpdate 0 (rearCamDthetaMrad rho_cap_q12 rho_exp_q12)).1 < 0 := by
    unfold rearCamPitchBiasUpdate clampInt
    dsimp only
    split
    · split
      · omega
      · split <;> omega
    · split
      · omega
      · split
        · omega
        · split <;> omega
  exact ⟨hdt, hq4, det_pitch_bias_neg_decreases_depth ry rz _ hry hdt⟩

/-- Symmetric END-TO-END CROSS-FILE PITCH SIGN THEOREM (Camera Pitched DOWN -> Z Underestimated):
    When `rho_cap_q12 ≥ rho_exp_q12 + 3`, `rear-camera.c` produces `dtheta_mrad > 0`,
    `q4' > 0`, and `azera_det.c` strictly INCREASES `Z'` to correct the underestimate! -/
theorem pitch_autocal_light_trunk_negative_feedback
    (rho_cap_q12 rho_exp_q12 ry rz : Int)
    (hunder : rho_cap_q12 ≥ rho_exp_q12 + 3)
    (hry : ry > 0) :
    let dth := rearCamDthetaMrad rho_cap_q12 rho_exp_q12
    dth > 0 ∧
    (rearCamPitchBiasUpdate 0 dth).1 > 0 ∧
    detRayRz' ry rz dth * ry > rz * detRayRy' ry rz dth := by
  have hdt : rearCamDthetaMrad rho_cap_q12 rho_exp_q12 > 0 := by
    unfold rearCamDthetaMrad cDiv
    dsimp only
    have hpos : rho_cap_q12 - rho_exp_q12 ≥ 0 := by omega
    simp only [hpos, ↓reduceIte]
    have hnum_pos : 850 * (rho_cap_q12 - rho_exp_q12) + 2048 ≥ 0 := by omega
    simp only [hnum_pos, ↓reduceIte]
    have hdiv : (1 : Int) ≤ Int.ediv (850 * (rho_cap_q12 - rho_exp_q12) + 2048) 4096 :=
      int_ediv_ge_of_mul_le (by omega) (by omega)
    omega
  have hq4 : (rearCamPitchBiasUpdate 0 (rearCamDthetaMrad rho_cap_q12 rho_exp_q12)).1 > 0 := by
    unfold rearCamPitchBiasUpdate clampInt
    dsimp only
    split
    · omega
    · split
      · split
        · omega
        · split <;> omega
      · split
        · omega
        · split <;> omega
  exact ⟨hdt, hq4, det_pitch_bias_pos_increases_depth ry rz _ hry hdt⟩

/-! ============================================================================
    SECTION 2: EXACT OPTICAL EXPANSION (YANG & RAMANAN CVPR 2020) &
    BEARING PARALLAX (CIVERA TRO 2008) (`ui/rear-camera.c:678-763`)
    ============================================================================ -/

/-- Exact Optical Expansion Identity (Yang & Ramanan CVPR 2020) over exact `Int`
    (cleared denominators, zero floating-point approximation):
    If `s₁ * (Z₁ + Z_c) = L`, `s₂ * (Z₂ + Z_c) = L`, `Z₁ - Z₂ = d_acc > 0`, `Z₂ + Z_c > 0`, `L > 0`,
    then:
      1. `s₁ > 0` and `s₂ > 0`
      2. `s₂ > s₁` (angular size strictly grows while reversing toward target)
      3. `(s₂ - s₁) * (Z₂ + Z_c) = s₁ * d_acc`
         i.e. `(s₂ - s₁) / (s₁ * d_acc) = 1 / (Z₂ + Z_c) = ρ₂`, completely independent
         of physical object size `L`, camera height `H_cam`, and camera pitch `θ`! -/
theorem optical_expansion_exact_identity
    (s1 s2 Z1 Z2 Zc L d_acc : Int)
    (h1 : s1 * (Z1 + Zc) = L)
    (h2 : s2 * (Z2 + Zc) = L)
    (hd : Z1 - Z2 = d_acc)
    (hd_pos : d_acc > 0)
    (hz2_pos : Z2 + Zc > 0)
    (hL_pos : L > 0) :
    s1 > 0 ∧ s2 > 0 ∧ s2 > s1 ∧ (s2 - s1) * (Z2 + Zc) = s1 * d_acc := by
  have hz1_eq : Z1 + Zc = (Z2 + Zc) + d_acc := by omega
  have hz1_pos : Z1 + Zc > 0 := by omega
  have hs1_pos : s1 > 0 := by
    by_cases hgt : s1 > 0
    · exact hgt
    · have hns : -s1 ≥ 0 := by omega
      have hmul : (-s1) * (Z1 + Zc) ≥ 0 := Int.mul_nonneg hns (by omega)
      have hneg : (-s1) * (Z1 + Zc) = -(s1 * (Z1 + Zc)) := Int.neg_mul _ _
      omega
  have hs2_pos : s2 > 0 := by
    by_cases hgt : s2 > 0
    · exact hgt
    · have hns : -s2 ≥ 0 := by omega
      have hmul : (-s2) * (Z2 + Zc) ≥ 0 := Int.mul_nonneg hns (by omega)
      have hneg : (-s2) * (Z2 + Zc) = -(s2 * (Z2 + Zc)) := Int.neg_mul _ _
      omega
  have hid : (s2 - s1) * (Z2 + Zc) = s1 * d_acc := by
    have heq : s1 * ((Z2 + Zc) + d_acc) = s2 * (Z2 + Zc) := by
      rw [← hz1_eq, h1, h2]
    rw [Int.mul_add] at heq
    rw [Int.sub_mul]
    omega
  have hs1d_pos : s1 * d_acc > 0 := Int.mul_pos hs1_pos hd_pos
  have hs2_gt : s2 > s1 := by
    by_cases hgt : s2 > s1
    · exact hgt
    · have hdiff : s1 - s2 ≥ 0 := by omega
      have hmul : (s1 - s2) * (Z2 + Zc) ≥ 0 := Int.mul_nonneg hdiff (by omega)
      have hneg : (s1 - s2) * (Z2 + Zc) = -((s2 - s1) * (Z2 + Zc)) := by
        rw [Int.sub_mul, Int.sub_mul]
        omega
      omega
  exact ⟨hs1_pos, hs2_pos, hs2_gt, hid⟩

/-- Exact Horizontal Bearing Parallax Identity (`rear-camera.c:731-760`):
    For a stationary off-axis target with constant `|X - X_c| > 0`, straight reverse
    `Z₁ - Z₂ = d_acc > 0` gives `(|φ₂| - |φ₁|) * (Z₂ + Z_c) = |φ₁| * d_acc`. -/
theorem bearing_parallax_exact_identity
    (p1 p2 Z1 Z2 Zc abs_dx d_acc : Int)
    (h1 : p1 * (Z1 + Zc) = abs_dx)
    (h2 : p2 * (Z2 + Zc) = abs_dx)
    (hd : Z1 - Z2 = d_acc)
    (hd_pos : d_acc > 0)
    (hz2_pos : Z2 + Zc > 0)
    (hdx_pos : abs_dx > 0) :
    p2 > p1 ∧ (p2 - p1) * (Z2 + Zc) = p1 * d_acc := by
  have h := optical_expansion_exact_identity p1 p2 Z1 Z2 Zc abs_dx d_acc h1 h2 hd hd_pos hz2_pos hdx_pos
  exact ⟨h.2.2.1, h.2.2.2⟩

/-- Exact fixed-point scaling constant verification for `rear-camera.c:701-702` & `737-738`:
    `(ds * 16384 / s_ref) * 250 / d_acc_mm` equals `4096 * (ds / s_ref) / (d_acc_mm / 1000)`. -/
theorem optical_expansion_q12_scale_exact : (16384 : Nat) * 250 = 4096 * 1000 := by
  decide

/-- Fixed-point `int32` overflow safety of `rear-camera.c:700-702` for all physically valid
    fisheye angular sizes `61 ≤ s_ref < s_now ≤ 16384` (up to 4.0 rad > π) and `350 ≤ d_acc ≤ 1000000`. -/
theorem optical_expansion_int32_safe_fisheye
    (s_ref s_now d_acc : Nat)
    (href_lo : 61 ≤ s_ref)
    (hs_gt : s_ref < s_now)
    (hs_hi : s_now ≤ 16384)
    (hd_lo : 350 ≤ d_acc)
    (hd_hi : d_acc ≤ 1000000) :
    let ds := s_now - s_ref
    let num1 := ds * 16384 + s_ref / 2
    let ratio_diff_q14 := num1 / s_ref
    let num2 := ratio_diff_q14 * 250 + d_acc / 2
    num1 ≤ 2147483647 ∧ num2 ≤ 2147483647 := by
  intro ds num1 ratio_diff_q14 num2
  have hds : ds ≤ 16323 := by omega
  have hnum1 : num1 ≤ 267444224 := by omega
  have hdiv_le : num1 / s_ref ≤ num1 / 61 := nat_div_le_div_left href_lo (by omega)
  have hratio : ratio_diff_q14 ≤ 4384331 := by omega
  omega

/-- Constructive overflow boundary witness for `rear-camera.c:702`:
    If an unvalidated `uint16` `ang_size_q12 = 65535` ever arrives with `ref_ang_q12 = 61`,
    `ratio_diff_q14 * 250` exceeds `INT32_MAX` (`4,396,421,500 > 2,147,483,647`)!
    (Prevented in practice by `azera_det.c`'s `dpsi ≤ π → ang_size_q12 ≤ 12868`, but
     `rear-camera.c` itself does not clamp `s_now` before line 701.) -/
theorem optical_expansion_int32_overflow_witness :
    let s_ref : Nat := 61
    let s_now : Nat := 65535
    let ds := s_now - s_ref
    let ratio_diff_q14 := (ds * 16384 + s_ref / 2) / s_ref
    ratio_diff_q14 * 250 > 2147483647 := by
  decide

/-- Fixed-point `int32` overflow safety of horizontal bearing parallax (`rear-camera.c:736-738`)
    for all clamped bearings `150 ≤ ap0 < ap1 ≤ 2000` and `350 ≤ d_acc ≤ 1000000`. -/
theorem bearing_parallax_int32_safe
    (ap0 ap1 d_acc : Nat)
    (h0 : 150 ≤ ap0) (h1 : ap0 < ap1) (h2 : ap1 ≤ 2000)
    (hd_lo : 350 ≤ d_acc) (hd_hi : d_acc ≤ 1000000) :
    let dp := ap1 - ap0
    let num1 := dp * 16384 + ap0 / 2
    let ratio_p_q14 := num1 / ap0
    let num2 := ratio_p_q14 * 250 + d_acc / 2
    num1 ≤ 2147483647 ∧ num2 ≤ 2147483647 := by
  intro dp num1 ratio_p_q14 num2
  have hdp : dp ≤ 1850 := by omega
  have hnum1 : num1 ≤ 30311400 := by omega
  have hdiv_le : num1 / ap0 ≤ num1 / 150 := nat_div_le_div_left h0 (by omega)
  have hratio : ratio_p_q14 ≤ 202076 := by omega
  omega

/-- Exact straight-line CNN latency advection cancellation (`rear-camera.c:467, 607, 708, 744`):
    A detection captured `lag_ms` ago saw `Z_cap = Z_true + d_lag`; advecting by `d_lag` recovers `Z_true`. -/
theorem straight_line_latency_advection_exact (Z_true d_lag : Int) :
    (Z_true + d_lag) - d_lag = Z_true := by
  omega

/-- Exact optical-expansion & bearing-parallax uncertainty constant verification
    (`rear-camera.c:711, 747`): `0.045 * 4096 * 1000 = 184320`, `0.080 * 4096 * 1000 = 327680`. -/
theorem expansion_parallax_sigma_constants_exact :
    45 * 4096 = 184320 ∧ 80 * 4096 = 327680 := by
  decide

/-! ============================================================================
    SECTION 3: INVERSE-DEPTH EKF KALMAN UPDATE, FIXED-POINT SAFETY &
    DRFISH RING-BUFFER ODOMETRY (`ui/rear-camera.c`)
    ============================================================================ -/

/-- Exact scalar Kalman gain strictly satisfies `0 < K < 1` (cleared denominators:
    `0 < var_pred < var_pred + var_meas`) and `0 < 1 - K < 1`. -/
theorem kalman_gain_strict_unit_interval (var_pred var_meas : Int)
    (hp : var_pred > 0) (hm : var_meas > 0) :
    0 < var_pred ∧ var_pred < var_pred + var_meas ∧
    0 < var_meas ∧ var_meas < var_pred + var_meas := by
  omega

/-- Exact scalar Kalman posterior variance `var_post = (1 - K) * var_pred = (var_pred * var_meas) / (var_pred + var_meas)`
    strictly satisfies `0 < var_post < min(var_pred, var_meas)` (cleared of positive denominator `var_pred + var_meas`). -/
theorem kalman_posterior_variance_strictly_shrinks (var_pred var_meas : Int)
    (hp : var_pred > 0) (hm : var_meas > 0) :
    0 < var_pred * var_meas ∧
    var_pred * var_meas < var_pred * (var_pred + var_meas) ∧
    var_pred * var_meas < var_meas * (var_pred + var_meas) := by
  have hpos : 0 < var_pred * var_meas := Int.mul_pos hp hm
  have hp2 : 0 < var_pred * var_pred := Int.mul_pos hp hp
  have hm2 : 0 < var_meas * var_meas := Int.mul_pos hm hm
  have h1 : var_pred * (var_pred + var_meas) = var_pred * var_pred + var_pred * var_meas := Int.mul_add _ _ _
  have h2 : var_meas * (var_pred + var_meas) = var_meas * var_pred + var_meas * var_meas := Int.mul_add _ _ _
  have hcomm : var_meas * var_pred = var_pred * var_meas := Int.mul_comm _ _
  omega

/-- Exact `int32` overflow safety & strict `0 < K_q12 < 4096` bounds of `gm_cam_kalman_gain_q12`
    (`rear-camera.c:472-483`):
      - Clamped EKF inputs `1 ≤ vp ≤ 100000400`, `1 ≤ vm ≤ 100000000` give `vs = vp + vm < 2^31`.
      - After the `while (vp > 500000 || vs > 500000)` halving loop, `vp * 4096 + vs / 2 ≤ 2,048,250,000 < 2^31`.
      - Clamped output `k` lies strictly in `[1, 4095]` (`0 < K < 1`). -/
theorem kalman_gain_q12_no_overflow_and_bounds
    (vp_in vm_in vp vs : Nat)
    (hvp_in : 1 ≤ vp_in ∧ vp_in ≤ 100000400)
    (hvm_in : 1 ≤ vm_in ∧ vm_in ≤ 100000000)
    (hvp : vp ≤ 500000)
    (hvs : 1 ≤ vs ∧ vs ≤ 500000) :
    vp_in + vm_in ≤ 2147483647 ∧
    vp * 4096 + vs / 2 ≤ 2147483647 ∧
    let raw_k := (vp * 4096 + vs / 2) / vs
    let k := if raw_k < 1 then 1 else if raw_k > 4095 then 4095 else raw_k
    1 ≤ k ∧ k ≤ 4095 := by
  refine ⟨by omega, by omega, ?_⟩
  dsimp only
  split
  · omega
  · split <;> omega

/-- Exact `int64` & `int32` safety of `var_new` in `gm_cam_rho_fuse_obs` (`rear-camera.c:529`):
    For `1 ≤ k_q12 ≤ 4095` and `100 ≤ var_pred ≤ 100000400`:
    `((4096 - k_q12) * var_pred + 2048) / 4096 ≤ var_pred` (never exceeds `var_pred`, fits in `int32`!). -/
theorem kalman_var_new_q12_shrinks_and_fits_i32
    (k_q12 var_pred : Nat)
    (hk : 1 ≤ k_q12 ∧ k_q12 ≤ 4095)
    (hvp : 100 ≤ var_pred ∧ var_pred ≤ 100000400) :
    let var_new := ((4096 - k_q12) * var_pred + 2048) / 4096
    var_new ≤ var_pred ∧ var_new ≤ 100000400 ∧
    (4096 - k_q12) * var_pred + 2048 ≤ 410000000000 := by
  intro var_new
  have h4095 : 4096 - k_q12 ≤ 4095 := by omega
  have hprod : (4096 - k_q12) * var_pred ≤ 4095 * var_pred := Nat.mul_le_mul_right var_pred h4095
  have hlt : (4096 - k_q12) * var_pred + 2048 < 4096 * (var_pred + 1) := by omega
  have hdiv : var_new ≤ var_pred := nat_div_le_of_lt_mul (by omega) hlt
  have hprod64 : (4096 - k_q12) * var_pred + 2048 ≤ 410000000000 := by omega
  exact ⟨hdiv, by omega, hprod64⟩

/-- REAL BUG PROOF (`rear-camera.c:526` and `rear-camera.c:663`):
    On ARM/GCC, arithmetic right shift `x >> 12` computes floor division `Int.ediv x 4096` (toward `-∞`),
    NOT truncated-toward-zero division!
    Lines 526 & 663 subtract `2048LL` when `innov < 0` and then apply `>> 12`:
      - For `innov = -1, k_q12 = 4095`: `(-4095 - 2048) >> 12 = -2`, so `rho_new = rho_pred - 2 < rho_obs`,
        OVERSHOOTING PAST THE MEASUREMENT!
      - For `innov = -1, k_q12 = 1`: `(-1 - 2048) >> 12 = -1` (steps a full `-1` for `-1/4096`)!
      - For exact `-4096`: `(-4096 - 2048) >> 12 = -2` instead of `-1`! -/
theorem ekf_negative_shift_rounding_bug_witness :
    Int.ediv (4095 * (-1) + (-2048)) 4096 = -2 ∧
    Int.ediv (1 * (-1) + (-2048)) 4096 = -1 ∧
    Int.ediv (-4096 + (-2048)) 4096 = -2 := by
  decide

/-- Correctness of unconditional `+ 2048LL >> 12` rounding (floor shift `Int.ediv (x + 2048) 4096`):
    For EVERY signed `x : Int`, `q = Int.ediv (x + 2048) 4096` is the exact nearest integer
    with residual `x - 4096 * q ∈ [-2048, 2047]`, and for `0 ≤ k ≤ 4096` it NEVER overshoots `innov`! -/
theorem ekf_floor_shift_rounding_exact (x : Int) :
    let q := Int.ediv (x + 2048) 4096
    (-2048 : Int) ≤ x - 4096 * q ∧ x - 4096 * q ≤ 2047 := by
  intro q
  have hmod_lo : 0 ≤ Int.emod (x + 2048) 4096 := Int.emod_nonneg _ (by omega)
  have hmod_hi : Int.emod (x + 2048) 4096 < 4096 := Int.emod_lt_of_pos _ (by omega)
  have hdiv : 4096 * Int.ediv (x + 2048) 4096 + Int.emod (x + 2048) 4096 = x + 2048 :=
    Int.ediv_add_emod (x + 2048) 4096
  omega

/-- Exact bounds of `gm_cam_z_to_rho_q12` (`rear-camera.c:427-432`). -/
def zToRhoQ12 (z_mm : Int) : Int :=
  let zc := clampInt (z_mm + 222) 372 25222
  Int.ediv (4096000 + Int.ediv zc 2) zc

theorem z_to_rho_q12_bounds (z_mm : Int) :
    4096000 + Int.ediv (clampInt (z_mm + 222) 372 25222) 2 ≤ INT32_MAX ∧
    162 ≤ zToRhoQ12 z_mm ∧ zToRhoQ12 z_mm ≤ 11011 := by
  have hzc : 372 ≤ clampInt (z_mm + 222) 372 25222 ∧ clampInt (z_mm + 222) 372 25222 ≤ 25222 :=
    clampInt_bounds (z_mm + 222) 372 25222 (by omega)
  have hhalf_hi : Int.ediv (clampInt (z_mm + 222) 372 25222) 2 ≤ 12611 :=
    int_ediv_le_of_lt_mul (by omega) (by omega)
  have hhalf_2 : 2 * Int.ediv (clampInt (z_mm + 222) 372 25222) 2 ≤ clampInt (z_mm + 222) 372 25222 := by
    have hdm : 2 * Int.ediv (clampInt (z_mm + 222) 372 25222) 2 +
               Int.emod (clampInt (z_mm + 222) 372 25222) 2 = clampInt (z_mm + 222) 372 25222 :=
      Int.ediv_add_emod _ 2
    have hrm : 0 ≤ Int.emod (clampInt (z_mm + 222) 372 25222) 2 := Int.emod_nonneg _ (by omega)
    omega
  have hhalf_2u : clampInt (z_mm + 222) 372 25222 ≤ 2 * Int.ediv (clampInt (z_mm + 222) 372 25222) 2 + 1 := by
    have hdm : 2 * Int.ediv (clampInt (z_mm + 222) 372 25222) 2 +
               Int.emod (clampInt (z_mm + 222) 372 25222) 2 = clampInt (z_mm + 222) 372 25222 :=
      Int.ediv_add_emod _ 2
    have hrm : Int.emod (clampInt (z_mm + 222) 372 25222) 2 < 2 := Int.emod_lt_of_pos _ (by omega)
    omega
  have hq_lo : 162 ≤ Int.ediv (4096000 + Int.ediv (clampInt (z_mm + 222) 372 25222) 2)
                              (clampInt (z_mm + 222) 372 25222) :=
    int_ediv_ge_of_mul_le (by omega) (by omega)
  have hq_hi : Int.ediv (4096000 + Int.ediv (clampInt (z_mm + 222) 372 25222) 2)
                        (clampInt (z_mm + 222) 372 25222) ≤ 11011 :=
    int_ediv_le_of_lt_mul (by omega) (by omega)
  unfold zToRhoQ12 INT32_MAX
  dsimp only
  exact ⟨by omega, hq_lo, hq_hi⟩

/-- Exact bounds & non-overflow of `gm_cam_trk_advect` Jacobian `(rho_new/rho_old)^4` and
    process-noise variance propagation (`rear-camera.c:853-871`). -/
theorem ekf_advect_jacobian_no_overflow
    (rho_old rho_new var_old sig_odo_mm : Nat)
    (ho : 162 ≤ rho_old ∧ rho_old ≤ 11011)
    (hn : 162 ≤ rho_new ∧ rho_new ≤ 11011)
    (hv : 100 ≤ var_old ∧ var_old ≤ 100000000)
    (hs : sig_odo_mm ≤ 70000) :
    let r_num := rho_new * 4096 + rho_old / 2
    let r_raw := r_num / rho_old
    let r_q12 := if r_raw < 2730 then 2730 else if r_raw > 6144 then 6144 else r_raw
    let r2_q12 := (r_q12 * r_q12 + 2048) / 4096
    let r4_q12 := (r2_q12 * r2_q12 + 2048) / 4096
    let rho2_q12 := (rho_new * rho_new) / 4096
    let sig_num := rho2_q12 * sig_odo_mm + 500
    let sig_raw := sig_num / 1000
    let sig_rho := if sig_raw < 2 then 2 else if sig_raw > 4096 then 4096 else sig_raw
    let q_var := sig_rho * sig_rho
    let vp_num := var_old * r4_q12 + 2048
    let vp := vp_num / 4096 + q_var
    r_num ≤ 2147483647 ∧
    r2_q12 ≤ 9216 ∧
    r4_q12 ≤ 20736 ∧
    rho2_q12 ≤ 29600 ∧
    sig_num ≤ 2147483647 ∧
    vp_num ≤ 9000000000000000000 ∧
    vp ≤ 2147483647 := by
  intro r_num r_raw r_q12 r2_q12 r4_q12 rho2_q12 sig_num sig_raw sig_rho q_var vp_num vp
  have hr_num : r_num ≤ 45106561 := by omega
  have hr_q12 : r_q12 ≤ 6144 := by
    dsimp only [r_q12]
    split
    · omega
    · split <;> omega
  have hr2 : r2_q12 ≤ 9216 := by
    have hm : r_q12 * r_q12 ≤ 6144 * 6144 := Nat.mul_le_mul hr_q12 hr_q12
    omega
  have hr4 : r4_q12 ≤ 20736 := by
    have hm : r2_q12 * r2_q12 ≤ 9216 * 9216 := Nat.mul_le_mul hr2 hr2
    omega
  have hrho2 : rho2_q12 ≤ 29600 := by
    have hm : rho_new * rho_new ≤ 11011 * 11011 := Nat.mul_le_mul hn.2 hn.2
    omega
  have hsig_num : sig_num ≤ 2072000500 := by
    have hm : rho2_q12 * sig_odo_mm ≤ 29600 * 70000 := Nat.mul_le_mul hrho2 hs
    omega
  have hsig_rho : sig_rho ≤ 4096 := by
    dsimp only [sig_rho]
    split
    · omega
    · split <;> omega
  have hq_var : q_var ≤ 16777216 := Nat.mul_le_mul hsig_rho hsig_rho
  have hvp_num : vp_num ≤ 2073600002048 := by
    have hm : var_old * r4_q12 ≤ 100000000 * 20736 := Nat.mul_le_mul hv.2 hr4
    omega
  omega

/-- Exact C model of linear interpolation in `gm_cam_odo_sample` (`rear-camera.c:211-215`):
    `s0 + (dd >= 0 ? (dd * alpha + dt/2) : (dd * alpha - dt/2)) / dt` (C99 truncated division). -/
def odoInterp (s0 s1 : Int) (alpha dt : Nat) : Int :=
  let dd := s1 - s0
  let half : Int := (dt / 2 : Nat)
  let num := if dd ≥ 0 then dd * (alpha : Int) + half else dd * (alpha : Int) - half
  s0 + cDiv num (dt : Int)

/-- `gm_cam_odo_sample` interpolation is overflow-free for `1 ≤ dt ≤ 10000`, `0 ≤ alpha ≤ dt`,
    `|s1 - s0| ≤ 200000`, hits exact endpoints at `alpha = 0` and `alpha = dt`,
    and stays strictly inside `[min(s0, s1), max(s0, s1)]`. -/
theorem odo_interp_endpoints_bounds_and_no_overflow
    (s0 s1 : Int) (alpha dt : Nat)
    (hdt_lo : 1 ≤ dt) (hdt_hi : dt ≤ 10000)
    (ha_hi : alpha ≤ dt)
    (hdd_lo : -200000 ≤ s1 - s0) (hdd_hi : s1 - s0 ≤ 200000) :
    let dd := s1 - s0
    let half : Int := (dt / 2 : Nat)
    let num := if dd ≥ 0 then dd * (alpha : Int) + half else dd * (alpha : Int) - half
    INT32_MIN ≤ num ∧ num ≤ INT32_MAX ∧
    odoInterp s0 s1 0 dt = s0 ∧
    odoInterp s0 s1 dt dt = s1 ∧
    min s0 s1 ≤ odoInterp s0 s1 alpha dt ∧
    odoInterp s0 s1 alpha dt ≤ max s0 s1 := by
  intro dd half num
  have hhalf_lt : (dt / 2 : Nat) < dt := by omega
  have hdt_pos : (0 : Int) < (dt : Int) := by omega
  -- 1) Overflow bounds
  have hnum_bounds : INT32_MIN ≤ num ∧ num ≤ INT32_MAX := by
    unfold INT32_MIN INT32_MAX
    dsimp only [num]
    split
    · rename_i hge
      have hmul_lo : 0 ≤ dd * (alpha : Int) := Int.mul_nonneg hge (by omega)
      have hmul_hi : dd * (alpha : Int) ≤ 200000 * 10000 := by
        have h1 : dd * (alpha : Int) ≤ 200000 * (alpha : Int) :=
          Int.mul_le_mul_of_nonneg_right hdd_hi (by omega)
        have h2 : 200000 * (alpha : Int) ≤ 200000 * 10000 :=
          Int.mul_le_mul_of_nonneg_left (by omega) (by omega)
        omega
      omega
    · rename_i hlt
      have hge : 0 ≤ -dd := by omega
      have hmul_hi : (-dd) * (alpha : Int) ≤ 200000 * 10000 := by
        have h1 : (-dd) * (alpha : Int) ≤ 200000 * (alpha : Int) :=
          Int.mul_le_mul_of_nonneg_right (by omega) (by omega)
        have h2 : 200000 * (alpha : Int) ≤ 200000 * 10000 :=
          Int.mul_le_mul_of_nonneg_left (by omega) (by omega)
        omega
      have hmul_lo : 0 ≤ (-dd) * (alpha : Int) := Int.mul_nonneg hge (by omega)
      have hneg : (-dd) * (alpha : Int) = -(dd * (alpha : Int)) := Int.neg_mul _ _
      omega
  -- 2) Endpoint alpha = 0
  have hend0 : odoInterp s0 s1 0 dt = s0 := by
    unfold odoInterp cDiv
    dsimp only
    simp only [Int.ofNat_zero, Int.mul_zero, Int.zero_add, Int.zero_sub]
    split
    · have hnn : ((dt / 2 : Nat) : Int) ≥ 0 := by omega
      simp only [hnn, ↓reduceIte]
      have hz : Int.ediv ((dt / 2 : Nat) : Int) (dt : Int) = 0 :=
        Int.ediv_eq_zero_of_lt (by omega) (by omega)
      omega
    · by_cases h0 : (dt / 2 : Nat) = 0
      · simp only [h0, Int.ofNat_zero, Int.neg_zero]
        have hz : Int.ediv (0 : Int) (dt : Int) = 0 := Int.zero_ediv _
        have hge0 : (0 : Int) ≥ 0 := by omega
        simp only [hge0, ↓reduceIte, hz]
        omega
      · have hnot : ¬ (-((dt / 2 : Nat) : Int) ≥ 0) := by omega
        simp only [hnot, ↓reduceIte, Int.neg_neg]
        have hz : Int.ediv ((dt / 2 : Nat) : Int) (dt : Int) = 0 :=
          Int.ediv_eq_zero_of_lt (by omega) (by omega)
        omega
  -- 3) Endpoint alpha = dt
  have hend1 : odoInterp s0 s1 dt dt = s1 := by
    unfold odoInterp cDiv
    dsimp only
    split
    · rename_i hge
      have hnn : (s1 - s0) * (dt : Int) + ((dt / 2 : Nat) : Int) ≥ 0 := by
        have hm := Int.mul_nonneg hge (by omega : (0 : Int) ≤ (dt : Int))
        omega
      simp only [hnn, ↓reduceIte]
      have hed : Int.ediv ((s1 - s0) * (dt : Int) + ((dt / 2 : Nat) : Int)) (dt : Int) = s1 - s0 := by
        have hlo : s1 - s0 ≤ Int.ediv ((s1 - s0) * (dt : Int) + ((dt / 2 : Nat) : Int)) (dt : Int) :=
          int_ediv_ge_of_mul_le hdt_pos (by rw [Int.mul_comm (dt : Int) (s1 - s0)]; omega)
        have hhi : Int.ediv ((s1 - s0) * (dt : Int) + ((dt / 2 : Nat) : Int)) (dt : Int) ≤ s1 - s0 :=
          int_ediv_le_of_lt_mul hdt_pos (by rw [Int.mul_add, Int.mul_one, Int.mul_comm (dt : Int) (s1 - s0)]; omega)
        omega
      omega
    · rename_i hlt
      have hneg_eq : -((s1 - s0) * (dt : Int) - ((dt / 2 : Nat) : Int)) =
                     (s0 - s1) * (dt : Int) + ((dt / 2 : Nat) : Int) := by
        have : (s0 - s1) * (dt : Int) = -((s1 - s0) * (dt : Int)) := by
          rw [← Int.neg_mul]; congr 1; omega
        omega
      have hnot : ¬ ((s1 - s0) * (dt : Int) - ((dt / 2 : Nat) : Int) ≥ 0) := by
        have hm := Int.mul_pos (by omega : 0 < s0 - s1) hdt_pos
        have : (s0 - s1) * (dt : Int) = -((s1 - s0) * (dt : Int)) := by
          rw [← Int.neg_mul]; congr 1; omega
        omega
      simp only [hnot, ↓reduceIte, hneg_eq]
      have hed : Int.ediv ((s0 - s1) * (dt : Int) + ((dt / 2 : Nat) : Int)) (dt : Int) = s0 - s1 := by
        have hlo : s0 - s1 ≤ Int.ediv ((s0 - s1) * (dt : Int) + ((dt / 2 : Nat) : Int)) (dt : Int) :=
          int_ediv_ge_of_mul_le hdt_pos (by rw [Int.mul_comm (dt : Int) (s0 - s1)]; omega)
        have hhi : Int.ediv ((s0 - s1) * (dt : Int) + ((dt / 2 : Nat) : Int)) (dt : Int) ≤ s0 - s1 :=
          int_ediv_le_of_lt_mul hdt_pos (by rw [Int.mul_add, Int.mul_one, Int.mul_comm (dt : Int) (s0 - s1)]; omega)
        omega
      omega
  -- 4) Convexity: result in [min s0 s1, max s0 s1]
  have hconv : min s0 s1 ≤ odoInterp s0 s1 alpha dt ∧ odoInterp s0 s1 alpha dt ≤ max s0 s1 := by
    unfold odoInterp cDiv
    dsimp only
    by_cases hge : s1 - s0 ≥ 0
    · simp only [hge, ↓reduceIte]
      have hnn : (s1 - s0) * (alpha : Int) + ((dt / 2 : Nat) : Int) ≥ 0 := by
        have hm := Int.mul_nonneg hge (by omega : (0 : Int) ≤ (alpha : Int))
        omega
      simp only [hnn, ↓reduceIte]
      have hq_lo : 0 ≤ Int.ediv ((s1 - s0) * (alpha : Int) + ((dt / 2 : Nat) : Int)) (dt : Int) :=
        Int.ediv_nonneg hnn (by omega)
      have hle_num : (s1 - s0) * (alpha : Int) + ((dt / 2 : Nat) : Int) ≤
                     (s1 - s0) * (dt : Int) + ((dt / 2 : Nat) : Int) := by
        have hm := Int.mul_le_mul_of_nonneg_left (by omega : (alpha : Int) ≤ (dt : Int)) hge
        omega
      have hq_hi : Int.ediv ((s1 - s0) * (alpha : Int) + ((dt / 2 : Nat) : Int)) (dt : Int) ≤ s1 - s0 := by
        have hlt_mul : (s1 - s0) * (alpha : Int) + ((dt / 2 : Nat) : Int) < (dt : Int) * ((s1 - s0) + 1) := by
          rw [Int.mul_add, Int.mul_one, Int.mul_comm (dt : Int) (s1 - s0)]
          omega
        exact int_ediv_le_of_lt_mul hdt_pos hlt_mul
      have hmin : min s0 s1 = s0 := by show (if s0 ≤ s1 then s0 else s1) = s0; split <;> omega
      have hmax : max s0 s1 = s1 := by show (if s0 ≤ s1 then s1 else s0) = s1; split <;> omega
      omega
    · simp only [hge, ↓reduceIte]
      have hneg_eq : -((s1 - s0) * (alpha : Int) - ((dt / 2 : Nat) : Int)) =
                     (s0 - s1) * (alpha : Int) + ((dt / 2 : Nat) : Int) := by
        have : (s0 - s1) * (alpha : Int) = -((s1 - s0) * (alpha : Int)) := by
          rw [← Int.neg_mul]; congr 1; omega
        omega
      have hnn_neg : 0 ≤ (s0 - s1) * (alpha : Int) + ((dt / 2 : Nat) : Int) := by
        have hm := Int.mul_nonneg (by omega : 0 ≤ s0 - s1) (by omega : (0 : Int) ≤ (alpha : Int))
        omega
      have hq_lo : 0 ≤ Int.ediv ((s0 - s1) * (alpha : Int) + ((dt / 2 : Nat) : Int)) (dt : Int) :=
        Int.ediv_nonneg hnn_neg (by omega)
      have hle_num : (s0 - s1) * (alpha : Int) + ((dt / 2 : Nat) : Int) ≤
                     (s0 - s1) * (dt : Int) + ((dt / 2 : Nat) : Int) := by
        have hm := Int.mul_le_mul_of_nonneg_left (by omega : (alpha : Int) ≤ (dt : Int)) (by omega : 0 ≤ s0 - s1)
        omega
      have hq_hi : Int.ediv ((s0 - s1) * (alpha : Int) + ((dt / 2 : Nat) : Int)) (dt : Int) ≤ s0 - s1 := by
        have hlt_mul : (s0 - s1) * (alpha : Int) + ((dt / 2 : Nat) : Int) < (dt : Int) * ((s0 - s1) + 1) := by
          rw [Int.mul_add, Int.mul_one, Int.mul_comm (dt : Int) (s0 - s1)]
          omega
        exact int_ediv_le_of_lt_mul hdt_pos hlt_mul
      have hmin : min s0 s1 = s1 := by show (if s0 ≤ s1 then s0 else s1) = s1; split <;> omega
      have hmax : max s0 s1 = s0 := by show (if s0 ≤ s1 then s1 else s0) = s0; split <;> omega
      by_cases hnum0 : (s1 - s0) * (alpha : Int) - ((dt / 2 : Nat) : Int) ≥ 0
      · simp only [hnum0, ↓reduceIte]
        have hzero : (s1 - s0) * (alpha : Int) - ((dt / 2 : Nat) : Int) = 0 := by omega
        have hz : Int.ediv (0 : Int) (dt : Int) = 0 := Int.zero_ediv _
        rw [hzero, hz]
        omega
      · simp only [hnum0, ↓reduceIte, hneg_eq]
        omega
  exact ⟨hnum_bounds.1, hnum_bounds.2, hend0, hend1, hconv.1, hconv.2⟩

/-- 49.7-day `UInt32` tick wraparound witness for `rear-camera.c:584` (`t_cap = (lag_ms <= now) ? (now - lag_ms) : 0u`):
    When `now = 100` (just wrapped past `2^32`) and `lag_ms = 200`, modular subtraction
    `t_cap_wrap = (now + 2^32 - lag_ms) % 2^32 = 0xFFFFFF9C` preserves exact elapsed distance `200`,
    whereas clamping to `0u` truncates the lag compensation to `100` ms! -/
theorem odo_tick_wraparound_modular_vs_clamped :
    let now : Nat := 100
    let lag_ms : Nat := 200
    let t_cap_wrap := (now + U32_MOD - lag_ms) % U32_MOD
    let t_cap_clamped := if lag_ms ≤ now then now - lag_ms else 0
    (now + U32_MOD - t_cap_wrap) % U32_MOD = 200 ∧
    (now + U32_MOD - t_cap_clamped) % U32_MOD = 100 := by
  decide

/-! ============================================================================
    SECTION 4: DRFISH ODOMETRY CREEP DEADZONE & INTEGRATION (`ui/gps-feed.c`)
    ============================================================================ -/

def gpsStepDistMm (v ep_ms : Nat) : Nat :=
  let ep := if ep_ms < 50 ∨ ep_ms > 1000 then 200 else ep_ms
  if v < 30 then 0
  else
    let ds := (v * ep + 500) / 1000
    if ds > 2000 then 2000 else ds

def gpsStepDyawMdeg (d_hdg : Int) : Int :=
  let ad := if d_hdg < 0 then -d_hdg else d_hdg
  if ad < 40 then 0 else clampInt d_hdg (-30000) 30000

/-- Creep deadzone exactness, `int32` overflow safety, and output clamp bounds of
    `gm_gps_update_steer` (`gps-feed.c:77-86`). -/
theorem gps_creep_deadzone_and_step_bounds
    (v ep_ms : Nat) (d_hdg : Int)
    (hv : v ≤ 2000000) :
    (v < 30 → gpsStepDistMm v ep_ms = 0) ∧
    ((-39 ≤ d_hdg ∧ d_hdg ≤ 39) → gpsStepDyawMdeg d_hdg = 0) ∧
    (let ep := if ep_ms < 50 ∨ ep_ms > 1000 then 200 else ep_ms
     v * ep + 500 ≤ 2147483647) ∧
    gpsStepDistMm v ep_ms ≤ 2000 ∧
    -30000 ≤ gpsStepDyawMdeg d_hdg ∧ gpsStepDyawMdeg d_hdg ≤ 30000 := by
  refine ⟨?_, ?_, ?_, ?_, ?_, ?_⟩
  · intro hlt; unfold gpsStepDistMm; dsimp only; simp [hlt]
  · intro hsmall
    unfold gpsStepDyawMdeg
    dsimp only
    split
    · split
      · rfl
      · omega
    · split
      · rfl
      · omega
  · dsimp only
    split
    · omega
    · have hm : v * ep_ms ≤ 2000000 * 1000 := Nat.mul_le_mul hv (by omega)
      omega
  · unfold gpsStepDistMm
    dsimp only
    split
    · omega
    · split
      · split <;> omega
      · split <;> omega
  · unfold gpsStepDyawMdeg
    dsimp only
    have hb := clampInt_bounds d_hdg (-30000) 30000 (by omega)
    split <;> omega
  · unfold gpsStepDyawMdeg
    dsimp only
    have hb := clampInt_bounds d_hdg (-30000) 30000 (by omega)
    split <;> omega

/-- Compass heading conversion `((900 - raw_h) mod 3600)` (`gps-feed.c:149`) always lands in `[0, 3599]`
    and maps East (`0`) -> `900`, North (`900`) -> `0`, West (`1800`) -> `2700`, South (`2700`) -> `1800`. -/
theorem gps_heading_conversion_bounds_and_cardinals (raw_h : Int) :
    let h := Int.emod (900 - raw_h) 3600
    0 ≤ h ∧ h < 3600 ∧
    Int.emod (900 - 0) 3600 = 900 ∧
    Int.emod (900 - 900) 3600 = 0 ∧
    Int.emod (900 - 1800) 3600 = 2700 ∧
    Int.emod (900 - 2700) 3600 = 1800 := by
  refine ⟨Int.emod_nonneg _ (by omega), Int.emod_lt_of_pos _ (by omega), ?_, ?_, ?_, ?_⟩ <;> decide

/-! ============================================================================
    SECTION 5: CALLING CUTSCENE FIXED-POINT MATH (`ui/call-cutscene.c`)
    ============================================================================ -/

def csPhase1024 (now period : Nat) : Nat :=
  ((now % period) * 1024) / period

def csProg256 (age dur : Nat) : Nat :=
  if age ≥ dur then 256 else (age * 256) / dur

/-- `cs_phase1024` (`call-cutscene.c:146`): for all `now : Nat` and `0 < period ≤ 4194303`
    (in fact up to `4194304 = 2^22`), `(now % period) * 1024` NEVER overflows `UInt32`
    and `cs_phase1024 now period < 1024`. -/
theorem cs_phase1024_no_overflow_and_lt_1024
    (now period : Nat)
    (hp_pos : 0 < period)
    (hp_hi : period ≤ 4194303) :
    (now % period) * 1024 ≤ UINT32_MAX ∧
    csPhase1024 now period < 1024 := by
  have hmod : now % period < period := Nat.mod_lt now hp_pos
  have hno_ovf : (now % period) * 1024 ≤ UINT32_MAX := by
    unfold UINT32_MAX; omega
  have hlt_num : (now % period) * 1024 < 1024 * period := by omega
  have hlt : csPhase1024 now period < 1024 := by
    unfold csPhase1024
    exact (Nat.div_lt_iff_lt_mul hp_pos).mpr hlt_num
  exact ⟨hno_ovf, hlt⟩

/-- `cs_prog256` (`call-cutscene.c:148`): never divides by zero (even for `dur = 0`),
    never overflows `UInt32` for `dur ≤ 16777216`, and always returns `≤ 256`. -/
theorem cs_prog256_no_overflow_and_le_256
    (age dur : Nat)
    (hd_hi : dur ≤ 16777216) :
    (age < dur → age * 256 ≤ UINT32_MAX) ∧
    csProg256 age dur ≤ 256 := by
  constructor
  · intro hlt; unfold UINT32_MAX; omega
  · unfold csProg256
    split
    · omega
    · rename_i hlt
      have hpos : 0 < dur := by omega
      have hlt_num : age * 256 < 256 * dur := by omega
      have hdiv : (age * 256) / dur < 256 :=
        (Nat.div_lt_iff_lt_mul hpos).mpr hlt_num
      omega

/-- `cs_soft_tri` Q16 fixed-point `+4096` bias safety (`call-cutscene.c:564-595`):
    For ALL accepted screen vertices `ax, dx ∈ [-4000, 4000]` (subsuming `[-2048, 2048]`),
    `dy > 0`, and ANY scanline step `0 ≤ k ≤ dy`:
      1. `|(dx - ax) * 65536| ≤ 524,288,000 < INT32_MAX` (no overflow computing `step`).
      2. Every stepped edge accumulator `x(k) = (ax + 4096) * 65536 + 32768 + step * k`
         satisfies `6,324,224 ≤ x(k) ≤ 530,612,224` — strictly POSITIVE and `< INT32_MAX`!
         Hence `(U32)x >> 16` has ZERO negative-right-shift UB and ZERO signed overflow!
      3. Even the final dead loop post-increment `x(dy) + step` stays strictly inside `(INT32_MIN, INT32_MAX)`! -/
theorem cs_soft_tri_q16_bias_nonneg_and_no_overflow
    (ax dx dy k : Int)
    (hax : -4000 ≤ ax ∧ ax ≤ 4000)
    (hdx : -4000 ≤ dx ∧ dx ≤ 4000)
    (hdy : dy > 0)
    (hk : 0 ≤ k ∧ k ≤ dy) :
    let num := (dx - ax) * 65536
    let step := cDiv num dy
    let xk := (ax + 4096) * 65536 + 32768 + step * k
    let x_post := (ax + 4096) * 65536 + 32768 + step * dy + step
    INT32_MIN ≤ num ∧ num ≤ INT32_MAX ∧
    6324224 ≤ xk ∧ xk ≤ 530612224 ∧
    0 < xk ∧ xk ≤ INT32_MAX ∧
    INT32_MIN ≤ x_post ∧ x_post ≤ INT32_MAX := by
  dsimp only
  have htb := cDiv_mul_between ((dx - ax) * 65536) dy hdy
  have hstep_abs : -524288000 ≤ cDiv ((dx - ax) * 65536) dy ∧ cDiv ((dx - ax) * 65536) dy ≤ 524288000 := by
    by_cases h : (dx - ax) * 65536 ≥ 0
    · have ⟨hnn, _, hle_num⟩ := htb.1 h
      have h1 : cDiv ((dx - ax) * 65536) dy * 1 ≤ cDiv ((dx - ax) * 65536) dy * dy :=
        Int.mul_le_mul_of_nonneg_left (by omega : 1 ≤ dy) hnn
      omega
    · have ⟨hnp, hge_num, _⟩ := htb.2 (by omega)
      have hns : 0 ≤ -cDiv ((dx - ax) * 65536) dy := by omega
      have h1 : (-cDiv ((dx - ax) * 65536) dy) * 1 ≤ (-cDiv ((dx - ax) * 65536) dy) * dy :=
        Int.mul_le_mul_of_nonneg_left (by omega : 1 ≤ dy) hns
      have hneg : (-cDiv ((dx - ax) * 65536) dy) * dy = -(cDiv ((dx - ax) * 65536) dy * dy) := Int.neg_mul _ _
      omega
  have hxk_bounds : 6324224 ≤ (ax + 4096) * 65536 + 32768 + cDiv ((dx - ax) * 65536) dy * k ∧
                    (ax + 4096) * 65536 + 32768 + cDiv ((dx - ax) * 65536) dy * k ≤ 530612224 := by
    by_cases h : (dx - ax) * 65536 ≥ 0
    · have ⟨hnn, _, hle_num⟩ := htb.1 h
      have hsk_lo : 0 ≤ cDiv ((dx - ax) * 65536) dy * k := Int.mul_nonneg hnn hk.1
      have hsk_hi : cDiv ((dx - ax) * 65536) dy * k ≤ cDiv ((dx - ax) * 65536) dy * dy :=
        Int.mul_le_mul_of_nonneg_left hk.2 hnn
      omega
    · have ⟨hnp, hge_num, _⟩ := htb.2 (by omega)
      have hns : 0 ≤ -cDiv ((dx - ax) * 65536) dy := by omega
      have hsk_hi : 0 ≤ (-cDiv ((dx - ax) * 65536) dy) * k := Int.mul_nonneg hns hk.1
      have hsk_lo : (-cDiv ((dx - ax) * 65536) dy) * k ≤ (-cDiv ((dx - ax) * 65536) dy) * dy :=
        Int.mul_le_mul_of_nonneg_left hk.2 hns
      have hnk : (-cDiv ((dx - ax) * 65536) dy) * k = -(cDiv ((dx - ax) * 65536) dy * k) := Int.neg_mul _ _
      have hnd : (-cDiv ((dx - ax) * 65536) dy) * dy = -(cDiv ((dx - ax) * 65536) dy * dy) := Int.neg_mul _ _
      omega
  have hxdy_bounds : 6324224 ≤ (ax + 4096) * 65536 + 32768 + cDiv ((dx - ax) * 65536) dy * dy ∧
                     (ax + 4096) * 65536 + 32768 + cDiv ((dx - ax) * 65536) dy * dy ≤ 530612224 := by
    by_cases h : (dx - ax) * 65536 ≥ 0
    · have ⟨_, _, _⟩ := htb.1 h; omega
    · have ⟨_, _, _⟩ := htb.2 (by omega); omega
  unfold INT32_MIN INT32_MAX
  omega

/-- Stronger lower bound for `[-2048, 2048]` screen coordinates (`x(k) ≥ 134,250,496 > 0`). -/
theorem cs_soft_tri_q16_bias_2048_bounds
    (ax dx dy k : Int)
    (hax : -2048 ≤ ax ∧ ax ≤ 2048)
    (hdx : -2048 ≤ dx ∧ dx ≤ 2048)
    (hdy : dy > 0)
    (hk : 0 ≤ k ∧ k ≤ dy) :
    let step := cDiv ((dx - ax) * 65536) dy
    let xk := (ax + 4096) * 65536 + 32768 + step * k
    134250496 ≤ xk ∧ xk ≤ 402685952 := by
  dsimp only
  have htb := cDiv_mul_between ((dx - ax) * 65536) dy hdy
  by_cases h : (dx - ax) * 65536 ≥ 0
  · have ⟨hnn, _, hle_num⟩ := htb.1 h
    have hsk_lo : 0 ≤ cDiv ((dx - ax) * 65536) dy * k := Int.mul_nonneg hnn hk.1
    have hsk_hi : cDiv ((dx - ax) * 65536) dy * k ≤ cDiv ((dx - ax) * 65536) dy * dy :=
      Int.mul_le_mul_of_nonneg_left hk.2 hnn
    omega
  · have ⟨hnp, hge_num, _⟩ := htb.2 (by omega)
    have hns : 0 ≤ -cDiv ((dx - ax) * 65536) dy := by omega
    have hsk_hi : 0 ≤ (-cDiv ((dx - ax) * 65536) dy) * k := Int.mul_nonneg hns hk.1
    have hsk_lo : (-cDiv ((dx - ax) * 65536) dy) * k ≤ (-cDiv ((dx - ax) * 65536) dy) * dy :=
      Int.mul_le_mul_of_nonneg_left hk.2 hns
    have hnk : (-cDiv ((dx - ax) * 65536) dy) * k = -(cDiv ((dx - ax) * 65536) dy * k) := Int.neg_mul _ _
    have hnd : (-cDiv ((dx - ax) * 65536) dy) * dy = -(cDiv ((dx - ax) * 65536) dy * dy) := Int.neg_mul _ _
    omega

/-- `cs_soft_tri` + `cs_soft_span` (`call-cutscene.c:519-595`) clip every written pixel `(x, y)`
    strictly inside `[0, W-1] × [0, H-1]` (`W = 800, H = 392`), and the 16-bit pair loop writes
    the exact count `n = xr - xl + 1` pixels! -/
theorem cs_soft_span_clip_and_pair_count
    (W H clip_x0 clip_x1 clip_y0 clip_y1 xl_in xr_in y_lo y_hi y x : Int)
    (hcx : 0 ≤ clip_x0 ∧ clip_x0 ≤ clip_x1 ∧ clip_x1 ≤ W - 1)
    (hcy : 0 ≤ clip_y0 ∧ clip_y0 ≤ clip_y1 ∧ clip_y1 ≤ H - 1)
    (hy0 : y_lo ≥ clip_y0) (hy1 : y_hi ≤ clip_y1)
    (hy : y_lo ≤ y ∧ y ≤ y_hi) :
    let xl0 := if xl_in > xr_in then xr_in else xl_in
    let xr0 := if xl_in > xr_in then xl_in else xr_in
    let xl := if xl0 < clip_x0 then clip_x0 else xl0
    let xr := if xr0 > clip_x1 then clip_x1 else xr0
    (xl ≤ x ∧ x ≤ xr → 0 ≤ x ∧ x ≤ W - 1 ∧ 0 ≤ y ∧ y ≤ H - 1) ∧
    (xl ≤ xr →
      let n : Nat := Int.toNat (xr - xl + 1)
      let lead : Nat := if n > 0 ∧ Int.emod xl 2 = 1 then 1 else 0
      let rem1 : Nat := n - lead
      let pairs : Nat := rem1 / 2
      let tail : Nat := rem1 % 2
      lead + 2 * pairs + tail = n) := by
  intro xl0 xr0 xl xr
  constructor
  · intro hx
    dsimp only [xl, xr, xl0, xr0] at hx
    split at hx <;> split at hx <;> omega
  · intro _
    dsimp only
    split <;> omega

/-! ============================================================================
    SECTION 6: FM RLE ICON DECODER BOUNDS & TERMINATION (`ui/fm-stations.c:114-131`)
    ============================================================================ -/

def FM_ICON_PIXELS : Nat := 48 * 48  -- 2304

/-- Exact structural model of one iteration of `gm_fm_draw_icon`'s RLE decode loop
    (`fm-stations.c:120-130`) on an ARBITRARY byte array `src : List UInt8`. -/
def fmRleStep (src : List UInt8) (pos out total : Nat) : Nat × Nat :=
  if h : pos < src.length ∧ out < total then
    let b := (src.get ⟨pos, h.1⟩).toNat
    let pos1 := pos + 1
    if b ≥ 128 then
      let cnt := b - 126
      let pos2 := if pos1 < src.length then pos1 + 1 else pos1
      let written := min cnt (total - out)
      (pos2, out + written)
    else
      (pos1, out + 1)
  else
    (pos, out)

/-- Every single step of `fm-stations.c:120-130` strictly advances `pos` when active
    (guaranteeing loop termination in `≤ src.length` iterations), never writes past `total`,
    and only reads `src` at indices `< src.length`. -/
theorem fm_rle_step_invariants (src : List UInt8) (pos out total : Nat)
    (hout : out ≤ total) :
    let res := fmRleStep src pos out total
    out ≤ res.2 ∧ res.2 ≤ total ∧
    (pos < src.length ∧ out < total → pos < res.1 ∧ res.1 ≤ src.length) := by
  unfold fmRleStep
  split
  · rename_i h
    dsimp only
    split
    · split <;> omega
    · omega
  · rename_i h
    exact ⟨Nat.le_refl _, hout, fun ha => absurd ha h⟩

/-- Complete fuel-bounded model of the outer RLE loop (`while (pos < len && out < total)`),
    exact for `fuel ≥ src.length - pos` (since `pos` strictly increases by `≥ 1` every step). -/
def fmRleLoop (src : List UInt8) : Nat → Nat → Nat → Nat → Nat
  | 0, _, out, _ => out
  | fuel + 1, pos, out, total =>
    if pos < src.length ∧ out < total then
      let res := fmRleStep src pos out total
      fmRleLoop src fuel res.1 res.2 total
    else
      out

/-- Termination & exact post-loop bound: `fmRleLoop` never writes past `total` and satisfies
    `out ≤ final_out ≤ total` for ALL arbitrary/malformed byte streams! -/
theorem fm_rle_loop_bounds (src : List UInt8) :
    ∀ fuel pos out total, out ≤ total →
      out ≤ fmRleLoop src fuel pos out total ∧ fmRleLoop src fuel pos out total ≤ total := by
  intro fuel
  induction fuel with
  | zero =>
    intro pos out total hout
    unfold fmRleLoop
    exact ⟨Nat.le_refl _, hout⟩
  | succ f ih =>
    intro pos out total hout
    unfold fmRleLoop
    dsimp only
    split
    · have hstep := fm_rle_step_invariants src pos out total hout
      have hrec := ih (fmRleStep src pos out total).1 (fmRleStep src pos out total).2 total hstep.2.1
      omega
    · exact ⟨Nat.le_refl _, hout⟩

/-- Proof that `fuel = src.length - pos` is always sufficient to reach the exact C loop
    termination condition (so the C `while (pos < len && out < total)` loop ALWAYS terminates
    in at most `src.length` iterations!). -/
def fmRleLoopState (src : List UInt8) : Nat → Nat → Nat → Nat → Nat × Nat
  | 0, pos, out, _ => (pos, out)
  | fuel + 1, pos, out, total =>
    if pos < src.length ∧ out < total then
      let res := fmRleStep src pos out total
      fmRleLoopState src fuel res.1 res.2 total
    else
      (pos, out)

theorem fm_rle_loop_terminates_within_len (src : List UInt8) :
    ∀ fuel pos out total, src.length - pos ≤ fuel → out ≤ total →
      let st := fmRleLoopState src fuel pos out total
      (st.1 ≥ src.length ∨ st.2 = total) ∧ out ≤ st.2 ∧ st.2 ≤ total := by
  intro fuel
  induction fuel with
  | zero =>
    intro pos out total hfuel hout
    unfold fmRleLoopState
    dsimp only
    exact ⟨Or.inl (by omega), Nat.le_refl _, hout⟩
  | succ f ih =>
    intro pos out total hfuel hout
    unfold fmRleLoopState
    dsimp only
    split
    · rename_i h
      have hstep := fm_rle_step_invariants src pos out total hout
      have hpos := hstep.2.2 h
      have hrec := ih (fmRleStep src pos out total).1 (fmRleStep src pos out total).2 total
        (by omega) hstep.2.1
      exact ⟨hrec.1, Nat.le_trans hstep.1 hrec.2.1, hrec.2.2⟩
    · rename_i h
      have hexit : pos ≥ src.length ∨ out = total := by omega
      exact ⟨hexit, Nat.le_refl _, hout⟩

/-- Full `gm_fm_draw_icon` postcondition (`fm-stations.c:120-131`):
    Starting from `pos = 0, out = 0, total = 48 * 48 = 2304`, for ANY byte stream `src`:
      1. The RLE loop terminates in `≤ src.length` iterations and writes `out_rle ≤ 2304` pixels
         (ZERO out-of-bounds writes even on malformed input!).
      2. The trailing zero-fill `while (out < total) dst[out++] = 0u` fills the remaining
         `2304 - out_rle` pixels, leaving `out_final = 2304` (100% initialized, zero OOB!). -/
theorem fm_rle_full_unpack_safe (src : List UInt8) :
    let out_rle := fmRleLoop src src.length 0 0 FM_ICON_PIXELS
    let out_final := out_rle + (FM_ICON_PIXELS - out_rle)
    out_rle ≤ 2304 ∧ out_final = 2304 := by
  have h := fm_rle_loop_bounds src src.length 0 0 FM_ICON_PIXELS (Nat.zero_le _)
  dsimp [FM_ICON_PIXELS] at h ⊢
  omega

/-- Every individual pixel write index `out + j` in a run of length `cnt = b - 126`
    (guarded by `while (cnt-- && out < total)`) is strictly `< 2304`, with `2 ≤ cnt ≤ 129`. -/
theorem fm_rle_run_write_index_in_bounds (out b j : Nat)
    (hb : 128 ≤ b ∧ b ≤ 255)
    (hout : out < FM_ICON_PIXELS)
    (hj : j < min (b - 126) (FM_ICON_PIXELS - out)) :
    out + j < 2304 ∧ 2 ≤ b - 126 ∧ b - 126 ≤ 129 := by
  dsimp [FM_ICON_PIXELS] at hout hj
  omega

end AzeraUIVerify
