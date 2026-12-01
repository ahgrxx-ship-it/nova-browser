//! Process tree construction and rendering.
//!
//! Parent links are only accepted when the parent exists in the same sample
//! and its creation time is not newer than the child's. Anything else is
//! reported as an orphan instead of being silently attached to a recycled PID.

use crate::platform::CollectedProcess;
use std::collections::{HashMap, HashSet};

#[derive(Debug, Clone)]
pub struct TreeNode {
    pub process: CollectedProcess,
    pub children: Vec<TreeNode>,
    /// True when no trustworthy parent link exists in this sample.
    pub orphan: bool,
}

/// Builds the process forest for one sample.
///
/// Traversal is guarded against cyclic parent links (possible only with
/// synthetic data, since Windows never creates one) so rendering always
/// terminates.
pub fn build(procs: &[CollectedProcess]) -> Vec<TreeNode> {
    let pid_to_idx: HashMap<u32, usize> = procs
        .iter()
        .enumerate()
        .map(|(i, p)| (p.identity.pid, i))
        .collect();

    let parent_of: Vec<Option<usize>> = procs
        .iter()
        .map(|p| {
            let parent_pid = p.identity.parent_pid;
            if parent_pid == 0 || parent_pid == p.identity.pid {
                return None;
            }
            pid_to_idx.get(&parent_pid).copied().filter(|&pi| {
                procs[pi].identity.creation_time_100ns <= p.identity.creation_time_100ns
            })
        })
        .collect();

    let mut children_of: HashMap<usize, Vec<usize>> = HashMap::new();
    for (idx, parent) in parent_of.iter().enumerate() {
        if let Some(pi) = parent {
            children_of.entry(*pi).or_default().push(idx);
        }
    }

    let mut visited: HashSet<usize> = HashSet::with_capacity(procs.len());
    let mut roots: Vec<TreeNode> = Vec::new();

    // First pass: nodes with no trustworthy parent link. A node that *claims*
    // a parent which is missing or newer (recycled PID) is an orphan root.
    for idx in 0..procs.len() {
        if parent_of[idx].is_none() && !visited.contains(&idx) {
            let mut node = dfs(idx, procs, &children_of, &mut visited);
            let pp = procs[idx].identity.parent_pid;
            node.orphan = pp != 0 && pp != procs[idx].identity.pid;
            roots.push(node);
        }
    }
    // Second pass: members of cycles (synthetic data) still unvisited.
    for idx in 0..procs.len() {
        if !visited.contains(&idx) {
            let mut node = dfs(idx, procs, &children_of, &mut visited);
            node.orphan = true;
            roots.push(node);
        }
    }
    roots.sort_by(cmp_name_pid);
    for root in &mut roots {
        root.sort_recursive();
    }
    roots
}

fn cmp_name_pid(a: &TreeNode, b: &TreeNode) -> std::cmp::Ordering {
    let an = a.process.identity.name.to_lowercase();
    let bn = b.process.identity.name.to_lowercase();
    an.cmp(&bn)
        .then_with(|| a.process.identity.pid.cmp(&b.process.identity.pid))
}

fn dfs(
    idx: usize,
    procs: &[CollectedProcess],
    children_of: &HashMap<usize, Vec<usize>>,
    visited: &mut HashSet<usize>,
) -> TreeNode {
    visited.insert(idx);
    let kids: Vec<usize> = children_of
        .get(&idx)
        .map(|v| v.iter().copied().filter(|c| !visited.contains(c)).collect())
        .unwrap_or_default();
    let children = kids
        .into_iter()
        .map(|c| dfs(c, procs, children_of, visited))
        .collect();
    TreeNode {
        process: procs[idx].clone(),
        children,
        orphan: false,
    }
}

impl TreeNode {
    /// Deterministic ordering: case-insensitive name, then PID.
    pub fn sort_recursive(&mut self) {
        self.children.sort_by(cmp_name_pid);
        for child in &mut self.children {
            child.sort_recursive();
        }
    }
}

/// Renders the forest as indented text (used by `--tree`).
pub fn render(nodes: &[TreeNode], out: &mut String) {
    for node in nodes {
        render_node(node, "", out);
    }
}

fn render_node(node: &TreeNode, prefix: &str, out: &mut String) {
    let m = &node.process.metrics;
    let priv_str = m
        .private_bytes
        .map(|v| v.to_string())
        .unwrap_or_else(|| "-".to_string());
    out.push_str(prefix);
    out.push_str(&node.process.identity.name);
    out.push_str(&format!(" ({})", node.process.identity.pid));
    if node.orphan {
        out.push_str(" [orphan]");
    }
    out.push_str(&format!(
        " ws={} priv={} handles={} threads={}",
        m.working_set_bytes
            .map(|v| v.to_string())
            .unwrap_or_else(|| "-".into()),
        priv_str,
        m.handles
            .map(|v| v.to_string())
            .unwrap_or_else(|| "-".into()),
        m.threads
    ));
    out.push('\n');
    let child_prefix = format!("{prefix}   ");
    for child in &node.children {
        render_node(child, &child_prefix, out);
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::model::{ProcessIdentity, ProcessMetrics};

    fn proc(pid: u32, parent: u32, creation: u64, name: &str) -> CollectedProcess {
        CollectedProcess {
            identity: ProcessIdentity {
                pid,
                parent_pid: parent,
                creation_time_100ns: creation,
                name: name.to_string(),
                image_path: String::new(),
            },
            metrics: ProcessMetrics::default(),
        }
    }

    #[test]
    fn attaches_children_when_parent_is_older_or_equal() {
        let procs = vec![
            proc(1, 0, 100, "system"),
            proc(2, 1, 200, "parent"),
            proc(3, 2, 300, "child"),
        ];
        let roots = build(&procs);
        assert_eq!(roots.len(), 1);
        assert_eq!(roots[0].process.identity.pid, 1);
        assert_eq!(roots[0].children.len(), 1);
        assert_eq!(roots[0].children[0].children.len(), 1);
        assert!(!roots[0].orphan);
    }

    #[test]
    fn missing_parent_becomes_orphan_root() {
        let procs = vec![proc(9, 42, 300, "stray")];
        let roots = build(&procs);
        assert_eq!(roots.len(), 1);
        assert!(roots[0].orphan);
    }

    #[test]
    fn recycled_parent_pid_with_newer_creation_is_rejected() {
        // Child claims parent PID 5, but the live PID 5 started *after* the
        // child: the original parent died and Windows reused the PID.
        let procs = vec![proc(5, 0, 500, "impostor"), proc(9, 5, 300, "child")];
        let roots = build(&procs);
        assert_eq!(roots.len(), 2);
        let child = roots
            .iter()
            .find(|n| n.process.identity.pid == 9)
            .expect("child root");
        assert!(child.orphan);
    }

    #[test]
    fn cyclic_links_terminate_and_are_marked() {
        let procs = vec![proc(1, 2, 100, "a"), proc(2, 1, 100, "b")];
        let mut roots = build(&procs);
        assert!(!roots.is_empty(), "cycle must still yield renderable roots");
        for r in &mut roots {
            r.sort_recursive();
        }
        let mut out = String::new();
        render(&roots, &mut out);
        assert!(out.contains("a (1)"));
        assert!(out.contains("b (2)"));
    }

    #[test]
    fn sort_is_case_insensitive_by_name_then_pid() {
        let mut roots = build(&procs_for_sort());
        for r in &mut roots {
            r.sort_recursive();
        }
        let names: Vec<String> = roots
            .iter()
            .map(|n| n.process.identity.name.clone())
            .collect();
        assert_eq!(names, vec!["alpha.exe".to_string(), "Zeta.exe".to_string()]);
    }

    fn procs_for_sort() -> Vec<CollectedProcess> {
        vec![proc(1, 0, 1, "Zeta.exe"), proc(2, 0, 2, "alpha.exe")]
    }
}
