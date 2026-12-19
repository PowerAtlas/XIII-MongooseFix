//! Allocation-free decisions only. The D3D thread owns all resources and clocks.
#![cfg_attr(target_arch = "x86", no_std)]

const MIB: u64 = 1 << 20;

// Return a maximum grace period for the inactive generated cache. Fail closed on
// missing memory information. The memory sample describes free space *after*
// the scene is loaded, so do not subtract the resident set a second time.
#[unsafe(no_mangle)]
pub extern "C" fn mongoose_grace_ms(resident: u64, free: u64, largest: u64) -> u32 {
    if resident == 0
        || resident > 384 * MIB
        || largest > free
        || free < 768 * MIB
        || largest < 128 * MIB
    {
        return 0;
    }
    if resident > 192 * MIB || free < 1024 * MIB {
        6000
    } else {
        10000
    }
}

// The 95th percentile can miss a single long frame. Used by both the online
// benchmark and the offline log reader. The thresholds are for a 60 Hz target.
#[unsafe(no_mangle)]
pub extern "C" fn mongoose_hitch_class(peak_ms: f64) -> u32 {
    if peak_ms >= 100.0 {
        2
    } else if peak_ms >= 50.0 {
        1
    } else {
        0
    }
}

// Waitable timers take relative intervals in 100 ns units. Leave the last
// 300 us for clock jitter. Keep old systems on the millisecond fallback.
#[unsafe(no_mangle)]
pub extern "C" fn mongoose_timer_delay(remaining_us: u32) -> u32 {
    if remaining_us < 500 || remaining_us > 1_000_000 {
        return 0;
    }
    (remaining_us - 300) * 10
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn memory_pressure() {
        for (used, free, largest) in [
            (0, 900, 144),
            (385, 900, 144),
            (200, 767, 200),
            (100, 1100, 127),
            (120, 0, 0),
            (120, 1000, 1200),
        ] {
            assert_eq!(mongoose_grace_ms(used * MIB, free * MIB, largest * MIB), 0);
        }
    }
    #[test]
    fn grace_limits() {
        assert_eq!(mongoose_grace_ms(384 * MIB, 768 * MIB, 128 * MIB), 6000);
        assert_eq!(mongoose_grace_ms(192 * MIB, 1024 * MIB, 160 * MIB), 10000);
        assert_eq!(mongoose_grace_ms(193 * MIB, 1024 * MIB, 160 * MIB), 6000);
    }
    #[test]
    fn pacing() {
        for (us, delay) in [
            (0, 0),
            (499, 0),
            (500, 2000),
            (4167, 38670),
            (16667, 163670),
            (u32::MAX, 0),
        ] {
            assert_eq!(mongoose_timer_delay(us), delay);
        }
    }
    #[test]
    fn peaks() {
        for (v, c) in [(16.7, 0), (49.99, 0), (50., 1), (99.99, 1), (100., 2)] {
            assert_eq!(mongoose_hitch_class(v), c);
        }
    }
}
