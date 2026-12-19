// Tangent-space trial for island-free, tileable wood and rock textures.
// Reads 512x512 RGB8, emits the normal map or a lit sample for comparison.
use std::io::{self, Read, Write};

fn main() -> io::Result<()> {
    const N: usize = 512;
    let mut image = vec![0u8; N * N * 3];
    io::stdin().read_exact(&mut image)?;
    let lum = |x: usize, y: usize| {
        let i = (y % N * N + x % N) * 3;
        (image[i] as f32 + 2. * image[i + 1] as f32 + image[i + 2] as f32) / 1020.
    };
    let direction = match std::env::args().nth(1).as_deref() {
        Some("left") => -1.,
        Some("right") => 1.,
        _ => 0.,
    };
    let mut result = Vec::with_capacity(image.len());
    for y in 0..N {
        for x in 0..N {
            let dx = lum(x + N - 1, y) - lum(x + 1, y);
            let dy = lum(x, y + N - 1) - lum(x, y + 1);
            let length = (1. + dx * dx + dy * dy).sqrt();
            if direction == 0. {
                for c in [dx, dy, 1.] {
                    result.push((127.5 * (1. + c / length)).round() as u8);
                }
            } else {
                let light = ((1. + direction * dx - 0.5 * dy) / length).clamp(0.82, 1.18);
                let i = (y * N + x) * 3;
                for c in &image[i..i+3] {
                    result.push((*c as f32 * light).round() as u8);
                }
            }
        }
    }
    io::stdout().write_all(&result)
}
