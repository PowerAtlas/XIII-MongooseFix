// Build-time material preparation. rustc -O beach.rs -o beach
// beach sky|tile|water SIDE < square.rgb > seamless.rgb (8-bit RGB).
use std::io::{self, Read, Write};
use std::f32::consts::TAU;

fn smooth(x: f32) -> f32 {
    let a = x.clamp(0., 1.);
    a*a*(3.-2.*a)
}

fn wrap(p: &mut [u8], n: usize, vertical: bool) {
    for row in 0..n {
        for j in 0..n/8 {
            let at = |i| if vertical { 3*(i*n+row) } else { 3*(row*n+i) };
            let (a,b) = (at(j),at(n-1-j));
            let w = 0.5*(1.-smooth(8.*j as f32/n as f32));
            for c in 0..3 {
                let x = p[a+c] as f32;
                let y = p[b+c] as f32;
                p[a+c] = (x+w*(y-x)).round() as u8;
                p[b+c] = (y+w*(x-y)).round() as u8;
            }
        }
    }
}

fn prepare(p: &mut [u8], n: usize, mode: &str) {
    // At the dome pole, all longitudes must converge. Keep the horizon independent.
    if mode == "sky" {
        for (i,pixel) in p.chunks_exact_mut(3).enumerate() {
            let w = smooth(3.5*(i/n) as f32/n as f32);
            for (v,base) in pixel.iter_mut().zip([135.,181.,217.]) {
                *v = (base + (*v as f32-base)*w).round() as u8;
            }
        }
    }
    // Periodic directional ripples. The game's oscillators provide motion.
    if mode == "water" {
        for (i,pixel) in p.chunks_exact_mut(3).enumerate() {
            let u = (i%n) as f32*TAU/(n-1) as f32;
            let v = (i/n) as f32*TAU/(n-1) as f32;
            let slope = (3.*u+41.*v+1.6*(5.*u+7.*v).sin()).cos()
                + 0.65*(8.*u-71.*v+2.*(2.*u-9.*v).sin()).cos();
            let light = 5.*slope+18.*smooth((slope-1.42)*5.);
            for c in pixel { *c = (*c as f32+light).round() as u8; }
        }
    }
    wrap(p,n,false);
    if mode != "sky" { wrap(p,n,true); }
}

fn main() -> io::Result<()> {
    let args: Vec<_> = std::env::args().collect();
    let n = args.get(2).and_then(|s| s.parse::<usize>().ok()).unwrap_or(0);
    if args.len()!=3 || !(16..=4096).contains(&n) || !matches!(args[1].as_str(),"sky"|"water"|"tile") {
        return Err(io::Error::new(io::ErrorKind::InvalidInput,"expected sky|tile|water SIDE (16..4096)"));
    }
    let mut p = vec![0; n*n*3];
    let mut input = io::stdin().lock();
    input.read_exact(&mut p)?;
    if input.read(&mut [0])? != 0 { return Err(io::ErrorKind::InvalidData.into()); }
    prepare(&mut p,n,&args[1]);
    io::stdout().write_all(&p)
}

#[test]
fn seams() {
    for mode in ["sky","water","tile"] {
        let mut p: Vec<u8> = (0..64*64*3).map(|i| (i%251) as u8).collect();
        prepare(&mut p,64,mode);
        for i in 0..64 {
            let rgb = |x:usize,y:usize| &p[3*(64*y+x)..3*(64*y+x)+3];
            assert_eq!(rgb(0,i),rgb(63,i));
            if mode=="sky" { assert_eq!(rgb(i,0),[135,181,217]); }
            else { assert_eq!(rgb(i,0),rgb(i,63)); }
        }
    }
}
