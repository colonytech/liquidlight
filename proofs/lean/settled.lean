/-! the settled lattice: an observer keeps the sample of an external law until the law hands it another.

`observe` is one observer of one run. `total` is one point of the seal: each record multiplied by the key of its place and
added. the core never recomputes it. it adds the product of what changed, and each lane holds the part of its own rows. -/

namespace liquidlight.settled

/-- one observer takes a sample: its new record, and whether a byte was written -/
def observe (held sample : Int) : Int × Bool :=
  if held = sample then (held, false) else (sample, true)

/-- an observer that already holds its sample sleeps -/
theorem settled_observer_sleeps (s : Int) : observe s s = (s, false) := by simp [observe]

/-- after a sample the observer holds it, whatever it held -/
theorem observer_holds_its_sample (h s : Int) : (observe h s).1 = s := by
  unfold observe; split <;> simp_all

/-- the same surface twice is the same surface, and the second time writes nothing -/
theorem settle_twice (h s : Int) : observe (observe h s).1 s = (s, false) := by
  rw [observer_holds_its_sample]; exact settled_observer_sleeps s

/-- one point of the seal over a surface: the record at place `i` times the key of `i` -/
def total (key : Nat → Int) : Nat → List Int → Int
  | _, [] => 0
  | i, r :: rs => key i * r + total key (i + 1) rs

/-- writing one record adds the product of its difference, and nothing else is read -/
theorem change_is_difference (key : Nat → Int) (rs : List Int) (i k : Nat) (r : Int) (h : k < rs.length) :
    total key i (rs.set k r) = total key i rs + key (i + k) * (r - rs[k]) := by
  induction rs generalizing i k with
  | nil => simp at h
  | cons a rs ih =>
    cases k with
    | zero => simp [total, Int.mul_sub]; omega
    | succ k =>
      have hk : k < rs.length := by simpa using h
      simp only [List.set_cons_succ, total, List.getElem_cons_succ]
      rw [ih (i + 1) k hk]
      have e : i + 1 + k = i + (k + 1) := by omega
      rw [e]; omega

/-- the part of the seal held by one lane: the records of the rows that are its own -/
def lane_total (key : Nat → Int) (own : Nat → Bool) : Nat → List Int → Int
  | _, [] => 0
  | i, r :: rs => (if own i then key i * r else 0) + lane_total key own (i + 1) rs

/-- the first `k` lanes of a dealing, added -/
def lanes_sum (key : Nat → Int) (deal : Nat → Nat) (rs : List Int) : Nat → Int
  | 0 => 0
  | k + 1 => lanes_sum key deal rs k + lane_total key (fun i => deal i == k) 0 rs

theorem lane_total_split (key : Nat → Int) (p q : Nat → Bool) (h : ∀ i, !(p i && q i)) (rs : List Int) (i : Nat) :
    lane_total key p i rs + lane_total key q i rs = lane_total key (fun j => p j || q j) i rs := by
  induction rs generalizing i with
  | nil => simp [lane_total]
  | cons r rs ih =>
    have t := ih (i + 1)
    have d := h i
    cases hp : p i <;> cases hq : q i <;>
      simp only [lane_total, hp, hq, Bool.or_false, Bool.or_true, Bool.false_eq_true, ite_true, ite_false] <;>
      first | omega | simp [hp, hq] at d

theorem lanes_sum_eq (key : Nat → Int) (deal : Nat → Nat) (rs : List Int) (k : Nat) :
    lanes_sum key deal rs k = lane_total key (fun i => decide (deal i < k)) 0 rs := by
  induction k with
  | zero =>
    have z : ∀ i, lane_total key (fun i => decide (deal i < 0)) i rs = 0 := by
      induction rs with
      | nil => intro i; rfl
      | cons r rs ih => intro i; simp [lane_total] at ih ⊢; exact ih (i + 1)
    exact (z 0).symm
  | succ k ih =>
    rw [lanes_sum, ih, lane_total_split]
    · congr 1; funext i
      by_cases h : deal i < k
      · have : deal i < k + 1 := by omega
        simp [h, this]
      · by_cases e : deal i = k
        · simp [e]
        · have : ¬ deal i < k + 1 := by omega
          simp [h, e, this]
    · intro i
      by_cases h : deal i < k
      · have : deal i ≠ k := by omega
        simp [this]
      · simp [h]

/-- however the rows are dealt to `k` lanes, the sums of the lanes add to the sum of the whole -/
theorem lanes_add (key : Nat → Int) (deal : Nat → Nat) (k : Nat) (h : ∀ i, deal i < k) (rs : List Int) :
    lanes_sum key deal rs k = total key 0 rs := by
  rw [lanes_sum_eq]
  have e : (fun i => decide (deal i < k)) = fun _ => true := by funext i; simp [h i]
  rw [e]
  have w : ∀ i, lane_total key (fun _ => true) i rs = total key i rs := by
    induction rs with
    | nil => intro i; rfl
    | cons r rs ih => intro i; simp [lane_total, total, ih (i + 1)]
  exact w 0

/-- a sample already in the code of the display shows its upper eight bits, and every byte can be shown -/
def shown (v : Nat) : Nat := v / 4
theorem shown_is_a_byte (v : Nat) (h : v < 1024) : shown v < 256 := by unfold shown; omega
theorem every_byte_is_shown (b : Nat) (h : b < 256) : 4 * b + b / 64 < 1024 ∧ shown (4 * b + b / 64) = b := by
  unfold shown; omega

end liquidlight.settled

#print axioms liquidlight.settled.settled_observer_sleeps
#print axioms liquidlight.settled.settle_twice
#print axioms liquidlight.settled.change_is_difference
#print axioms liquidlight.settled.lanes_add
#print axioms liquidlight.settled.shown_is_a_byte
#print axioms liquidlight.settled.every_byte_is_shown
