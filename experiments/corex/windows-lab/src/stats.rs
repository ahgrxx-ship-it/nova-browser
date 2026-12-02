//! Estadísticas de medición. Todo lo que reporta el lab pasa por aquí para
//! que los percentiles y el jitter se calculen igual en todos los
//! experimentos (y se puedan testear sin tocar Win32).

/// Mediana de una muestra. Si está vacía devuelve 0.0.
pub fn median(values: &[f64]) -> f64 {
    if values.is_empty() {
        return 0.0;
    }
    let mut sorted = values.to_vec();
    sorted.sort_by(|a, b| a.partial_cmp(b).expect("NaN en la muestra"));
    let n = sorted.len();
    if n % 2 == 1 {
        sorted[n / 2]
    } else {
        (sorted[n / 2 - 1] + sorted[n / 2]) / 2.0
    }
}

/// Percentil por interpolación lineal sobre la muestra ordenada.
pub fn percentile(values: &[f64], p: f64) -> f64 {
    if values.is_empty() {
        return 0.0;
    }
    let mut sorted = values.to_vec();
    sorted.sort_by(|a, b| a.partial_cmp(b).expect("NaN en la muestra"));
    let rank = p.clamp(0.0, 1.0) * (sorted.len() - 1) as f64;
    let low = rank.floor() as usize;
    let high = rank.ceil() as usize;
    if low == high {
        sorted[low]
    } else {
        let weight = rank - low as f64;
        sorted[low] * (1.0 - weight) + sorted[high] * weight
    }
}

pub fn mean(values: &[f64]) -> f64 {
    if values.is_empty() {
        return 0.0;
    }
    values.iter().sum::<f64>() / values.len() as f64
}

/// Desviación estándar muestral (n-1). Con menos de 2 muestras, 0.0.
pub fn stddev(values: &[f64]) -> f64 {
    let n = values.len();
    if n < 2 {
        return 0.0;
    }
    let m = mean(values);
    let variance = values.iter().map(|&v| (v - m) * (v - m)).sum::<f64>() / (n - 1) as f64;
    variance.sqrt()
}

/// Coeficiente de variación en porcentaje (0 si la media es 0).
pub fn cv_percent(values: &[f64]) -> f64 {
    let m = mean(values);
    if m == 0.0 {
        return 0.0;
    }
    stddev(values) / m * 100.0
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn median_odd_and_even() {
        assert_eq!(median(&[3.0, 1.0, 2.0]), 2.0);
        assert_eq!(median(&[4.0, 1.0, 2.0, 3.0]), 2.5);
        assert_eq!(median(&[]), 0.0);
    }

    #[test]
    fn percentile_interpolates() {
        let values = [10.0, 20.0, 30.0, 40.0];
        assert_eq!(percentile(&values, 0.0), 10.0);
        assert_eq!(percentile(&values, 1.0), 40.0);
        assert_eq!(percentile(&values, 0.5), 25.0);
        assert_eq!(percentile(&[7.0], 0.9), 7.0);
    }

    #[test]
    fn stddev_is_sample_not_population() {
        // [2,4,4,4,5,5,7,9] -> media 5, varianza poblacional 4, muestral 32/7.
        let values = [2.0, 4.0, 4.0, 4.0, 5.0, 5.0, 7.0, 9.0];
        let s = stddev(&values);
        assert!((s - (32.0_f64 / 7.0).sqrt()).abs() < 1e-9, "{s}");
        assert_eq!(stddev(&[1.0]), 0.0);
    }

    #[test]
    fn cv_is_zero_for_constant_values() {
        assert_eq!(cv_percent(&[5.0, 5.0, 5.0]), 0.0);
        assert_eq!(cv_percent(&[]), 0.0);
        assert!(cv_percent(&[1.0, 3.0]) > 0.0);
    }
}
