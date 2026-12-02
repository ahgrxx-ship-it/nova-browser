//! Evidencia del Windows Lab — schema `corex-windows-lab/1`.

use serde::Serialize;
use windows_sys::Wdk::System::SystemServices::RtlGetVersion;
use windows_sys::Win32::System::SystemInformation::OSVERSIONINFOW;

#[derive(Debug, Serialize)]
pub struct OsInfo {
    pub major: u32,
    pub minor: u32,
    pub build: u32,
    /// El SO responde a `GetThreadInformation(ThreadPowerThrottling)`.
    pub eco_qos_supported: bool,
    /// `CreateWaitableTimerExW(CREATE_WAITABLE_TIMER_HIGH_RESOLUTION)` crea
    /// el timer sin error.
    pub hires_timer_supported: bool,
}

pub fn os_info(eco_qos_supported: bool, hires_timer_supported: bool) -> OsInfo {
    let mut info = OSVERSIONINFOW {
        dwOSVersionInfoSize: size_of::<OSVERSIONINFOW>() as u32,
        dwMajorVersion: 0,
        dwMinorVersion: 0,
        dwBuildNumber: 0,
        dwPlatformId: 0,
        szCSDVersion: [0; 128],
    };
    let status = unsafe { RtlGetVersion(&mut info) };
    // STATUS_SUCCESS == 0; si falla, se reportan ceros en vez de adivinar.
    let (major, minor, build) = if status == 0 {
        (info.dwMajorVersion, info.dwMinorVersion, info.dwBuildNumber)
    } else {
        (0, 0, 0)
    };
    OsInfo {
        major,
        minor,
        build,
        eco_qos_supported,
        hires_timer_supported,
    }
}

#[derive(Debug, Serialize)]
pub struct TimerEntry {
    pub method: String,
    pub requested_ms: u64,
    pub samples: usize,
    pub median_ms: f64,
    pub p95_ms: f64,
    pub jitter_ms: f64,
    pub cv_percent: f64,
    pub error_ms: f64,
    pub overslept_percent: f64,
}

#[derive(Debug, Serialize)]
pub struct QosEntry {
    pub name: String,
    pub applied_ok: bool,
    pub error: Option<String>,
    pub throughput_mops: f64,
    pub relative_percent: f64,
    pub cv_percent: f64,
}

#[derive(Debug, Serialize)]
pub struct Report {
    pub schema: &'static str,
    pub os: OsInfo,
    pub timer_reps: usize,
    pub timers: Vec<TimerEntry>,
    pub qos_rounds: u64,
    pub qos_reps: usize,
    pub qos: Vec<QosEntry>,
    pub notes: Vec<String>,
}

impl Report {
    pub fn to_pretty_json(&self) -> String {
        // serde_json no falla aquí: todos los campos son tipos JSON
        // nativos. Si lo hiciera, se devuelve un JSON de error explícito
        // en lugar de paniquear en medio de una corrida.
        serde_json::to_string_pretty(self)
            .unwrap_or_else(|e| format!("{{\"schema\":\"corex-windows-lab/1\",\"error\":\"{e}\"}}"))
    }
}

/// Aviso que aparece siempre en la evidencia: el ordenador puede estar
/// ejecutando otros procesos (otros agentes, antivirus), así que las
/// mediciones de throughput son de esta sesión y este estado de carga.
pub fn default_notes() -> Vec<String> {
    vec![
        "Las mediciones de throughput se hicieron en una sesión compartida; \
         la carga externa puede mover los porcentajes varios puntos."
            .to_string(),
        "No se llamó a timeBeginPeriod: sleep se midió con la resolución \
         por defecto del sistema."
            .to_string(),
        "EcoQoS es una recomendación al planificador, no una garantía de \
         frecuencia: el resultado depende del hardware."
            .to_string(),
    ]
}

/// Comprueba que el JSON producido sigue el schema mínimo.
pub fn schema_is_valid(json: &str) -> bool {
    json.contains("\"schema\": \"corex-windows-lab/1\"")
        && json.contains("\"timers\":")
        && json.contains("\"qos\":")
}

#[cfg(test)]
mod tests {
    use super::*;

    fn empty_report() -> Report {
        Report {
            schema: "corex-windows-lab/1",
            os: OsInfo {
                major: 10,
                minor: 0,
                build: 26100,
                eco_qos_supported: true,
                hires_timer_supported: true,
            },
            timer_reps: 30,
            timers: vec![],
            qos_rounds: 1,
            qos_reps: 3,
            qos: vec![],
            notes: default_notes(),
        }
    }

    #[test]
    fn report_carries_the_schema() {
        let json = empty_report().to_pretty_json();
        assert!(schema_is_valid(&json), "{json}");
    }

    #[test]
    fn report_serializes_entries_and_errors() {
        let mut report = empty_report();
        report.timers.push(TimerEntry {
            method: "sleep".into(),
            requested_ms: 5,
            samples: 30,
            median_ms: 15.6,
            p95_ms: 16.1,
            jitter_ms: 0.4,
            cv_percent: 2.5,
            error_ms: 10.6,
            overslept_percent: 100.0,
        });
        report.qos.push(QosEntry {
            name: "eco-qos".into(),
            applied_ok: false,
            error: Some("SetThreadInformation: error 87".into()),
            throughput_mops: 0.0,
            relative_percent: 0.0,
            cv_percent: 1.2,
        });
        let json = report.to_pretty_json();
        assert!(json.contains("\"median_ms\": 15.6"));
        assert!(json.contains("error 87"));
        assert!(schema_is_valid(&json));
    }

    #[test]
    fn os_info_reports_a_version() {
        let os = os_info(true, true);
        // En Windows real debe haber versión; si RtlGetVersion fallara,
        // los ceros quedarían a la vista en la evidencia.
        assert!(os.major > 0, "no se pudo leer la versión del SO");
        assert!(os.eco_qos_supported);
    }

    #[test]
    fn default_notes_are_non_empty() {
        assert!(!default_notes().is_empty());
    }
}
