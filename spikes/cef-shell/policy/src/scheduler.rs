//! Bounded single-consumer scheduling. Accepted work retains one permit until
//! its completion is consumed, so the reply backlog is bounded as well.
#![deny(unsafe_op_in_unsafe_fn)]
use std::collections::VecDeque;
use std::sync::{Condvar, Mutex};

#[derive(Clone, Copy)]
pub enum Priority {
    High,
    Normal,
    Low,
}
struct State<T> {
    queues: [VecDeque<T>; 3],
    outstanding: usize,
    closed: bool,
    high_run: usize,
    normal_run: usize,
}
pub struct Scheduler<T> {
    state: Mutex<State<T>>,
    wake: Condvar,
    capacity: usize,
}
impl<T> Scheduler<T> {
    pub fn new(capacity: usize) -> Self {
        assert!((1..=128).contains(&capacity));
        Self {
            state: Mutex::new(State {
                queues: std::array::from_fn(|_| VecDeque::new()),
                outstanding: 0,
                closed: false,
                high_run: 0,
                normal_run: 0,
            }),
            wake: Condvar::new(),
            capacity,
        }
    }
    pub fn submit(&self, value: T, priority: Priority) -> Result<(), T> {
        let mut state = self.state.lock().unwrap_or_else(|e| e.into_inner());
        if state.closed || state.outstanding == self.capacity {
            return Err(value);
        }
        state.queues[priority as usize].push_back(value);
        state.outstanding += 1;
        self.wake.notify_one();
        Ok(())
    }
    pub fn recv(&self) -> Option<T> {
        let mut state = self.state.lock().unwrap_or_else(|e| e.into_inner());
        loop {
            // Weighted fairness: at most four high requests before a normal,
            // and four normal admissions before a waiting low request.
            let index = if !state.queues[2].is_empty() && state.normal_run >= 4 {
                2
            } else if !state.queues[0].is_empty()
                && (state.high_run < 4 || state.queues[1].is_empty())
            {
                0
            } else if !state.queues[1].is_empty() {
                1
            } else if !state.queues[2].is_empty() {
                2
            } else if state.closed {
                return None;
            } else {
                state = self.wake.wait(state).unwrap_or_else(|e| e.into_inner());
                continue;
            };
            if index == 0 {
                state.high_run = state.high_run.saturating_add(1);
                state.normal_run = state.normal_run.saturating_add(1);
            } else if index == 1 {
                state.high_run = 0;
                state.normal_run = state.normal_run.saturating_add(1);
            } else {
                state.normal_run = 0;
            }
            return state.queues[index].pop_front();
        }
    }
    pub fn complete(&self) {
        let mut state = self.state.lock().unwrap_or_else(|e| e.into_inner());
        state.outstanding = state
            .outstanding
            .checked_sub(1)
            .expect("completion owns a permit");
    }
    pub fn close(&self) {
        self.state.lock().unwrap_or_else(|e| e.into_inner()).closed = true;
        self.wake.notify_all();
    }
}
#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn saturation_includes_inflight_replies() {
        let q = Scheduler::new(1);
        assert!(q.submit(1, Priority::Normal).is_ok());
        assert_eq!(q.recv(), Some(1));
        assert_eq!(q.submit(2, Priority::High), Err(2));
        q.complete();
        assert!(q.submit(2, Priority::High).is_ok());
    }
    #[test]
    fn close_drains_accepted_work_and_wakes_waiter() {
        let q = std::sync::Arc::new(Scheduler::new(2));
        q.submit(1, Priority::Normal).unwrap();
        q.close();
        assert_eq!(q.submit(2, Priority::High), Err(2));
        assert_eq!(q.recv(), Some(1));
        q.complete();
        assert_eq!(q.recv(), None);
        let q = std::sync::Arc::new(Scheduler::<u32>::new(2));
        let other = q.clone();
        let worker = std::thread::spawn(move || other.recv());
        q.close();
        assert_eq!(worker.join().unwrap(), None);
    }
    #[test]
    fn priorities_do_not_starve_persistence() {
        let q = Scheduler::new(16);
        q.submit(99, Priority::Normal).unwrap();
        q.submit(100, Priority::Low).unwrap();
        for n in 0..8 {
            q.submit(n, Priority::High).unwrap();
        }
        for n in 0..4 {
            assert_eq!(q.recv(), Some(n));
            q.complete();
        }
        assert_eq!(q.recv(), Some(100));
        q.complete();
        assert_eq!(q.recv(), Some(99));
    }
}
