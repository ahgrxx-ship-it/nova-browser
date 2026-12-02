//! Lock-order graph: flags a would-be deadlock *before* it hangs.
//!
//! Every acquisition of lock `to` while holding lock `from` records the
//! directed edge `from → to`. Requesting an edge that would close a cycle
//! (including re-acquiring the lock you already hold) is reported instead
//! of performed — a static-style check over a dynamic trace, the same
//! idea as Linux's `lockdep`.
//!
//! This is the counterpart to [`crate::litmus::deadlock`]: the litmus
//! *demonstrates* the hang; this module *predicts* it.

use crate::report::{metric, ExperimentResult};
use std::collections::{BTreeMap, BTreeSet};

pub type LockId = u8;

#[derive(Default, Debug)]
pub struct LockOrder {
    /// `held → acquired` edges observed so far.
    edges: BTreeMap<LockId, BTreeSet<LockId>>,
    /// Requests refused because they would close a cycle.
    refused: Vec<(LockId, LockId)>,
}

impl LockOrder {
    pub fn new() -> Self {
        Self::default()
    }

    /// True if adding `from → to` would close a cycle: reachable from
    /// `to` back to `from`, or a self-edge (re-acquiring a held lock).
    pub fn would_cycle(&self, from: LockId, to: LockId) -> bool {
        if from == to {
            return true;
        }
        let mut seen = BTreeSet::new();
        let mut stack = vec![to];
        while let Some(node) = stack.pop() {
            if node == from {
                return true;
            }
            if seen.insert(node) {
                if let Some(next) = self.edges.get(&node) {
                    stack.extend(next.iter().copied());
                }
            }
        }
        false
    }

    /// Records `from → to` unless it would deadlock; returns whether the
    /// edge was accepted (true) or refused as a cycle (false).
    pub fn acquire(&mut self, from: LockId, to: LockId) -> bool {
        if self.would_cycle(from, to) {
            self.refused.push((from, to));
            return false;
        }
        self.edges.entry(from).or_default().insert(to);
        true
    }

    pub fn refused(&self) -> &[(LockId, LockId)] {
        &self.refused
    }

    pub fn edge_count(&self) -> usize {
        self.edges.values().map(BTreeSet::len).sum()
    }
}

/// Exercises the tracker with three scenarios and reports each outcome.
pub fn lock_order_demo() -> ExperimentResult {
    // 1. Consistent global order (A→B everywhere): no cycle.
    let mut consistent = LockOrder::new();
    let c1 = consistent.acquire(0, 1);
    let c2 = consistent.acquire(0, 1);
    let c3 = consistent.acquire(1, 2);

    // 2. Opposite order after the first edge exists: B→A closes A→B.
    let mut opposite = LockOrder::new();
    let o1 = opposite.acquire(0, 1); // thread 0: A then B
    let o2 = opposite.acquire(1, 0); // thread 1: B then A → refused
    let o_refused = opposite.refused().len();

    // 3. Longer loop A→B→C→A plus a self-edge.
    let mut looping = LockOrder::new();
    let l1 = looping.acquire(0, 1);
    let l2 = looping.acquire(1, 2);
    let l3 = looping.acquire(2, 0); // closes the 3-lock loop → refused
    let l4 = looping.acquire(1, 1); // re-acquiring a held lock → refused
    let l_refused = looping.refused().len();

    let all_expected =
        c1 && c2 && c3 && o1 && !o2 && l1 && l2 && !l3 && !l4 && o_refused == 1 && l_refused == 2;

    let verdict = if all_expected {
        "detector correcto: 3/3 adquisiciones aceptadas en orden consistente, 3/3 \
         ciclos rechazados (par, bucle de 3, auto-arista) con 0 falsos positivos"
            .to_string()
    } else {
        format!(
            "resultado inesperado: consistent=[{c1},{c2},{c3}] opposite=[{o1},{o2}] \
             loop=[{l1},{l2},{l3},{l4}] refused={o_refused}/{l_refused}"
        )
    };

    ExperimentResult {
        name: "lock-order-cycle-detector".to_string(),
        hypothesis: "grabar aristas held→wanted y rechazar toda adquisición que cierre un ciclo \
             detecta el deadlock opuesto, el bucle A→B→C→A y el re-acquire, sin rechazar \
             el orden consistente"
            .to_string(),
        verdict,
        measured: vec![
            metric(
                "consistent_accepted",
                if c1 && c2 && c3 { 3.0 } else { 0.0 },
                "acquires",
            ),
            metric("opposite_refused", o_refused as f64, "acquires"),
            metric("loop_refused", l_refused as f64, "acquires"),
            metric("self_edge_refused", if l4 { 0.0 } else { 1.0 }, "acquires"),
            metric("consistent_edges", consistent.edge_count() as f64, "edges"),
            metric("opposite_edges", opposite.edge_count() as f64, "edges"),
            metric("loop_edges", looping.edge_count() as f64, "edges"),
        ],
        notes: vec![
            "false-positive check: the consistent scenario acquires the same pair from \
             both threads and must never be refused"
                .to_string(),
            "the tracker observes a dynamic trace — it sees the orders that actually ran, \
             so an unexercised ordering is not covered (stated limitation)"
                .to_string(),
            "counterpart to the deadlock litmus: that one hangs-and-observes, this one \
             refuses-before"
                .to_string(),
        ],
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn consistent_order_is_never_refused() {
        let mut t = LockOrder::new();
        assert!(t.acquire(0, 1));
        assert!(t.acquire(0, 1));
        assert!(t.acquire(1, 2));
        assert!(t.acquire(0, 2));
        assert!(t.refused().is_empty());
        assert_eq!(t.edge_count(), 3);
    }

    #[test]
    fn opposite_order_is_refused() {
        let mut t = LockOrder::new();
        assert!(t.acquire(0, 1));
        assert!(!t.acquire(1, 0));
        assert_eq!(t.refused(), &[(1, 0)]);
        // The refused edge must not be recorded.
        assert_eq!(t.edge_count(), 1);
    }

    #[test]
    fn three_lock_loop_is_refused() {
        let mut t = LockOrder::new();
        assert!(t.acquire(0, 1));
        assert!(t.acquire(1, 2));
        assert!(!t.acquire(2, 0));
        assert_eq!(t.refused().len(), 1);
    }

    #[test]
    fn self_edge_is_a_cycle() {
        let mut t = LockOrder::new();
        assert!(t.would_cycle(3, 3));
        assert!(!t.acquire(3, 3));
        assert_eq!(t.refused().len(), 1);
    }

    #[test]
    fn demo_reports_expected_shape() {
        let r = lock_order_demo();
        assert!(r.verdict.contains("detector correcto"), "{}", r.verdict);
        assert_eq!(r.metric("opposite_refused"), Some(1.0));
        assert_eq!(r.metric("loop_refused"), Some(2.0));
        assert_eq!(r.metric("consistent_accepted"), Some(3.0));
    }
}
