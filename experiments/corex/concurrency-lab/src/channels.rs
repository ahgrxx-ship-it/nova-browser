//! Measured channel strategies: bounded (`sync_channel`) vs unbounded
//! (`channel`) for a producer→consumer pipeline.
//!
//! Hypothesis: bounded channels back-pressure the producer (peak in-flight
//! capped at the channel capacity) while unbounded channels let the
//! producer run ahead (peak = how far sends outpace receives). The
//! measurement reports both throughput *and* a **sampled** peak so the
//! trade-off is visible instead of assumed.

use crate::report::{metric, ExperimentResult};
use std::sync::atomic::{AtomicU64, Ordering};
use std::sync::mpsc::{self, Receiver, SyncSender};
use std::sync::Arc;
use std::thread;
use std::time::Instant;

const PAYLOAD: usize = 4096;
const BOUNDED_CAPACITY: usize = 8;

enum Pipe {
    Bounded(SyncSender<Vec<u8>>),
    Unbounded(mpsc::Sender<Vec<u8>>),
}

impl Pipe {
    fn send(&self, bytes: Vec<u8>) -> Result<(), ()> {
        match self {
            Pipe::Bounded(s) => s.send(bytes).map_err(|_| ()),
            Pipe::Unbounded(s) => s.send(bytes).map_err(|_| ()),
        }
    }
}

struct Pipeline {
    sent: u64,
    received: u64,
    peak_in_flight: u64,
    elapsed_ms: f64,
}

/// Runs one producer/consumer pair over `messages` of `PAYLOAD` bytes.
///
/// The consumer publishes its receive count into a shared atomic; after
/// every send the producer samples `sent − received` and keeps the
/// maximum. That is a real observation of queue depth, not a derivation:
/// for the bounded channel it can never exceed the capacity (8).
fn run_pipe(bounded: bool, messages: u64) -> Pipeline {
    let (tx, rx): (Pipe, Receiver<Vec<u8>>) = if bounded {
        let (t, r) = mpsc::sync_channel(BOUNDED_CAPACITY);
        (Pipe::Bounded(t), r)
    } else {
        let (t, r) = mpsc::channel();
        (Pipe::Unbounded(t), r)
    };
    let received = Arc::new(AtomicU64::new(0));
    let received_consumer = Arc::clone(&received);

    let producer = thread::spawn(move || {
        let t0 = Instant::now();
        let mut peak: u64 = 0;
        for i in 0..messages {
            if tx.send(vec![0u8; PAYLOAD]).is_err() {
                break;
            }
            let done = i + 1;
            let inflight = done.saturating_sub(received_consumer.load(Ordering::Relaxed));
            peak = peak.max(inflight);
        }
        let elapsed = t0.elapsed().as_secs_f64() * 1000.0;
        (messages, elapsed, peak)
    });

    let consumer = thread::spawn(move || {
        let mut count: u64 = 0;
        while let Ok(_bytes) = rx.recv() {
            count += 1;
            received.store(count, Ordering::Relaxed);
        }
        count
    });

    let (sent, elapsed_ms, peak_in_flight) = producer.join().expect("producer panicked");
    let received_count = consumer.join().expect("consumer panicked");

    Pipeline {
        sent,
        received: received_count,
        peak_in_flight,
        elapsed_ms,
    }
}

pub fn channel_strategies(messages: u64) -> ExperimentResult {
    let messages = messages.max(100);

    let bounded = run_pipe(true, messages);
    let unbounded = run_pipe(false, messages);

    let bounded_ok = bounded.sent == messages && bounded.received == messages;
    let unbounded_ok = unbounded.sent == messages && unbounded.received == messages;

    let bounded_msgs_per_s = if bounded.elapsed_ms > 0.0 {
        messages as f64 / (bounded.elapsed_ms / 1000.0)
    } else {
        0.0
    };
    let unbounded_msgs_per_s = if unbounded.elapsed_ms > 0.0 {
        messages as f64 / (unbounded.elapsed_ms / 1000.0)
    } else {
        0.0
    };

    // Tolerance: the sample is `sent − received`, and a message can sit
    // in the consumer's hand after `recv()` returns but before it stores
    // the count — so the bounded peak may transiently read capacity+1.
    // Anything above that means back-pressure is not actually holding.
    let cap = BOUNDED_CAPACITY as u64 + 1;
    let verdict = if !bounded_ok || !unbounded_ok {
        "FALLO DE CORRECTITUD: mensajes perdidos (investigar)".to_string()
    } else if bounded.peak_in_flight <= cap && unbounded.peak_in_flight > cap {
        format!(
            "backpressure confirmado: acotado pico {} ≤ {cap} en vuelo (capacidad {BOUNDED_CAPACITY} + 1 \
             en tránsito), sin acotado pico {} ({:.1} ms vs {:.1} ms)",
            bounded.peak_in_flight,
            unbounded.peak_in_flight,
            bounded.elapsed_ms,
            unbounded.elapsed_ms,
        )
    } else {
        format!(
            "picos no separados: acotado {} vs sin acotado {} — revisar ({:.1} vs {:.1} ms)",
            bounded.peak_in_flight,
            unbounded.peak_in_flight,
            bounded.elapsed_ms,
            unbounded.elapsed_ms
        )
    };

    ExperimentResult {
        name: "channel-bounded-vs-unbounded".to_string(),
        hypothesis: format!(
            "{messages} mensajes de {PAYLOAD} B: sync_channel({BOUNDED_CAPACITY}) limita el \
             pico en vuelo a {BOUNDED_CAPACITY} (backpressure), channel() deja al productor \
             adelantarse (pico = sent−received)"
        ),
        verdict,
        measured: vec![
            metric("messages", messages as f64, "count"),
            metric("payload_bytes", PAYLOAD as f64, "bytes"),
            metric("bounded_sent", bounded.sent as f64, "count"),
            metric("bounded_received", bounded.received as f64, "count"),
            metric(
                "bounded_peak_in_flight",
                bounded.peak_in_flight as f64,
                "count",
            ),
            metric("bounded_ms", bounded.elapsed_ms, "ms"),
            metric("bounded_msgs_per_s", bounded_msgs_per_s, "msg/s"),
            metric("unbounded_sent", unbounded.sent as f64, "count"),
            metric("unbounded_received", unbounded.received as f64, "count"),
            metric(
                "unbounded_peak_in_flight",
                unbounded.peak_in_flight as f64,
                "count",
            ),
            metric("unbounded_ms", unbounded.elapsed_ms, "ms"),
            metric("unbounded_msgs_per_s", unbounded_msgs_per_s, "msg/s"),
        ],
        notes: vec![
            "peak in-flight is sampled after every send as sent−received (the consumer \
             publishes its count atomically), not derived post-hoc"
                .to_string(),
            "each message allocates a fresh 4 KiB payload in both strategies, so the \
             allocation cost is symmetric"
                .to_string(),
            "wall time is context only; the correctness anchor is sent==received==messages"
                .to_string(),
        ],
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn every_message_arrives_on_both_pipelines() {
        let r = channel_strategies(5_000);
        assert_eq!(r.metric("bounded_sent"), Some(5_000.0));
        assert_eq!(r.metric("bounded_received"), Some(5_000.0));
        assert_eq!(r.metric("unbounded_sent"), Some(5_000.0));
        assert_eq!(r.metric("unbounded_received"), Some(5_000.0));
        assert!(!r.verdict.contains("FALLO DE CORRECTITUD"));
    }

    #[test]
    fn bounded_peak_never_exceeds_capacity_plus_transit() {
        let r = channel_strategies(5_000);
        let peak = r.metric("bounded_peak_in_flight").unwrap();
        // capacity 8 + at most 1 message held by the consumer between
        // `recv()` returning and the count store.
        let limit = (BOUNDED_CAPACITY + 1) as f64;
        assert!(
            peak <= limit,
            "bounded peak {peak} exceeded capacity+transit {limit}"
        );
        assert!(peak >= 1.0, "producer must have had something in flight");
    }

    #[test]
    fn small_counts_are_clamped() {
        let r = channel_strategies(1);
        assert!(r.metric("messages").unwrap() >= 100.0);
    }
}
