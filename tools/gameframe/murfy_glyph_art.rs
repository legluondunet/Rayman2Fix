//! Opt-in PlayStation glyph artwork proof, not a production device selector.
//! Original procedural masks; no extracted game pixels are embedded.
use std::collections::HashSet;
use std::io::Write;
use std::sync::{Mutex, OnceLock};

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Glyph { Cross, Circle }

pub fn enabled() -> bool {
    static ENABLED: OnceLock<bool> = OnceLock::new();
    *ENABLED.get_or_init(|| matches!(std::env::var("RAYMAN2FIX_MURFY_GLYPH_PROBE").ok().as_deref(),Some("6"|"7")))
}

// Same process-lifetime bridge contract as the loading-pad reader.
// Only query when the diagnostic is enabled and a known glyph is bound.
#[cfg(windows)]
pub fn playstation_active()->bool {
    if !enabled(){return false;}
    use std::ffi::c_void;
    #[link(name="kernel32")]
    unsafe extern "system" {
        fn GetModuleHandleW(name:*const u16)->*mut c_void;
        fn GetProcAddress(module:*mut c_void,name:*const u8)->*mut c_void;
    }
    type Read=unsafe extern "C" fn()->u32;
    static READER:OnceLock<Read>=OnceLock::new();
    if let Some(read)=READER.get(){return unsafe{read()}==2;}
    unsafe {
        let name=[102u16,105,120,46,100,108,108,0];
        let module=GetModuleHandleW(name.as_ptr());
        if module.is_null(){return false;}
        let mut proc=GetProcAddress(module,b"Rayman2Fix_MurfyPromptDevice\0".as_ptr());
        if proc.is_null(){proc=GetProcAddress(module,b"_Rayman2Fix_MurfyPromptDevice\0".as_ptr());}
        if proc.is_null(){return false;}
        let read:Read=std::mem::transmute(proc);
        let _=READER.set(read);
        read()==2
    }
}
#[cfg(not(windows))]
pub fn playstation_active()->bool {false}

pub fn trace_upload(glyph:Glyph,playstation:bool) {
    use std::sync::atomic::{AtomicU32,Ordering};
    static COUNT:AtomicU32=AtomicU32::new(0);
    if COUNT.fetch_add(1,Ordering::Relaxed)>=96{return;}
    let Ok(cwd)=std::env::current_dir() else{return;};
    let Some(parent)=cwd.parent() else{return;};
    if let Ok(mut f)=std::fs::OpenOptions::new().append(true).open(parent.join("Rayman2Fix.log")) {
        let _=writeln!(f,"RUNTIME-GLIDE: MURFY-GLYPH-UPLOAD: glyph={glyph:?} playstation={playstation} diagnostic-only=1");
    }
}
// Exact decoded alpha-plane identities from the owner's page-6 calibration
// log (build 42406cbf, lines 499 and 501). The vertically flipped 16x16
// coverage previews show the circled B and A respectively. No source pixels
// embedded. Scope remains the explicitly opted-in diagnostic process only;
// production still needs draw/device scoping and additional validation.
// Do not use the unconfirmed 64x64 archive-derived candidates.
const CROSS_32:u64=0x8595f940f720e25b;
const CIRCLE_32:u64=0x4cff9c1ac71c3bbf;
fn identify(w:usize,h:usize,format:u32,hash:u64)->Option<Glyph> {
    match (w,h,format,hash) {
        (32,32,12,CROSS_32)=>Some(Glyph::Cross),
        (32,32,12,CIRCLE_32)=>Some(Glyph::Circle),
        _=>None,
    }
}
fn white_alpha_hash(rgba:&[u8])->Option<u64> {
    if rgba.len()!=32*32*4 {return None;}
    let mut h=0xcbf29ce484222325u64;
    for p in rgba.chunks_exact(4) {
        if p[3]!=0 && p[..3]!=[255,255,255] {return None;}
        h=(h^u64::from(p[3])).wrapping_mul(0x100000001b3);
    }
    Some(h)
}
fn log_once(hash:u64,format:u32,glyph:Option<Glyph>) {
    static SEEN:OnceLock<Mutex<HashSet<(u64,u32)>>>=OnceLock::new();
    let Ok(mut seen)=SEEN.get_or_init(||Mutex::new(HashSet::new())).lock() else {return;};
    if seen.contains(&(hash,format)) || (glyph.is_none() && seen.len()>=96) {return;}
    seen.insert((hash,format));
    let Ok(cwd)=std::env::current_dir() else {return;};
    let Some(parent)=cwd.parent() else {return;};
    if let Ok(mut f)=std::fs::OpenOptions::new().append(true).open(parent.join("Rayman2Fix.log")) {
        let _=writeln!(f,"RUNTIME-GLIDE: MURFY-GLYPH-ART: alpha_hash={hash:016x} size=32x32 format={format} matched={glyph:?} diagnostic-only=1");
    }
}
pub fn replacement(w:usize,h:usize,format:u32,rgba:&[u8])->Option<Glyph> {
    if !enabled() || (w,h)!=(32,32) || format!=12 {return None;}
    let hash=white_alpha_hash(rgba)?;
    let glyph=identify(w,h,format,hash);
    log_once(hash,format,glyph);
    glyph
}

// Read-only calibration for actual decoded textures, independent of the
// existing exact-match replacement guard. Native glyphs may be resized
// before upload. A coarse alpha coverage map is for local identification,
// never a replacement criterion; do not broaden the whitelist from it.
fn alpha_sample(w:usize,h:usize,rgba:&[u8])->Option<(u64,String)> {
    if w!=h || !matches!(w,16|32|64|128) || rgba.len()!=w*h*4 {return None;}
    let mut hash=0xcbf29ce484222325u64;
    let (mut transparent,mut visible,mut white)=(0usize,0usize,0usize);
    for p in rgba.chunks_exact(4) {
        hash=(hash^u64::from(p[3])).wrapping_mul(0x100000001b3);
        if p[3]<16 {transparent+=1;}
        if p[3]>=16 {
            visible+=1;
            if p[..3].iter().all(|&v|v>=240) {white+=1;}
        }
    }
    if transparent==0 || visible==0 || white*100<visible*90 {return None;}
    let cell=w/16;
    let n=cell*cell*255;
    let mut mask=String::with_capacity(256);
    for y in 0..16 {for x in 0..16 {
        let mut a=0usize;
        for dy in 0..cell {for dx in 0..cell {
            a+=usize::from(rgba[((y*cell+dy)*w+x*cell+dx)*4+3]);
        }}
        let digit=(a*15+n/2)/n;
        mask.push(b"0123456789abcdef"[digit] as char);
    }}
    Some((hash,mask))
}
pub fn observe(w:usize,h:usize,format:u32,rgba:&[u8]) {
    if !enabled() {return;}
    let Some((hash,mask))=alpha_sample(w,h,rgba) else {return;};
    let candidate=identify(w,h,format,hash);
    let white_guard=if candidate.is_some() {white_alpha_hash(rgba)==Some(hash)} else {false};
    static SEEN:OnceLock<Mutex<HashSet<(usize,u32,u64)>>>=OnceLock::new();
    let Ok(mut seen)=SEEN.get_or_init(||Mutex::new(HashSet::new())).lock() else {return;};
    if seen.contains(&(w,format,hash)) ||
        seen.iter().filter(|(size,_,_)|*size==w).count()>=192 {return;}
    seen.insert((w,format,hash));
    let Ok(cwd)=std::env::current_dir() else {return;};
    let Some(parent)=cwd.parent() else {return;};
    if let Ok(mut f)=std::fs::OpenOptions::new().append(true).open(parent.join("Rayman2Fix.log")) {
        let _=writeln!(f,"RUNTIME-GLIDE: MURFY-GLYPH-CALIBRATION: size={w}x{h} format={format} alpha_hash={hash:016x} mask16={mask} candidate={candidate:?} exact_white_guard={white_guard} read-only=1");
    }
}

// Original white circular badge with transparent symbol cutout,
// antialiased by subpixel coverage. Symmetric under vertical flip.
fn covered(glyph:Glyph,x:f64,y:f64)->bool {
    let r2=x*x+y*y;
    if r2>0.88*0.88 {return false;}
    let cut=match glyph {
        Glyph::Cross => {
            let a=x.abs();let b=y.abs();
            (a-b).abs()<0.145 && a.max(b)<0.48
        }
        Glyph::Circle => r2>=0.29*0.29 && r2<=0.52*0.52,
    };
    !cut
}
pub fn render(glyph:Glyph,w:usize,h:usize)->Vec<u8> {
    // Caller validates the complete square mip chain, 32 down to 1 (tests also cover 64).
    let mut pixels=Vec::with_capacity(w*h*4);
    for y in 0..h {for x in 0..w {
        let mut count=0u32;
        for sy in 0..8 {for sx in 0..8 {
            let px=2.0*(x as f64+(sx as f64+0.5)/8.0)/w as f64-1.0;
            let py=2.0*(y as f64+(sy as f64+0.5)/8.0)/h as f64-1.0;
            if covered(glyph,px,py) {count+=1;}
        }}
        pixels.extend_from_slice(&[255,255,255,((count*255+32)/64) as u8]);
    }}
    pixels
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test] fn bounded_calibration_accepts_sizes_and_rejects_non_glyphs() {
        for size in [16,32,64,128] {
            let p=render(Glyph::Cross,size,size);
            let (hash,mask)=alpha_sample(size,size,&p).unwrap();
            assert_ne!(hash,0);
            assert_eq!(mask.len(),256);
            assert!(mask.bytes().all(|c|c.is_ascii_hexdigit()));
            assert_eq!(&mask[..1],"0");
            assert!(mask.contains('f'));
        }
        assert!(alpha_sample(64,64,&vec![255;64*64*4]).is_none());
        assert!(alpha_sample(64,64,&vec![0;64*64*4]).is_none());
        assert!(alpha_sample(64,32,&vec![255;64*32*4]).is_none());
        assert!(alpha_sample(64,64,&[0;4]).is_none());
        let mut p=render(Glyph::Cross,32,32);
        for c in p.chunks_exact_mut(4) {c[0]=0;}
        assert!(alpha_sample(32,32,&p).is_none());
    }
    #[test] fn exact_identities_are_distinct() {
        assert_eq!(identify(32,32,12,CROSS_32),Some(Glyph::Cross));
        assert_eq!(identify(32,32,12,CIRCLE_32),Some(Glyph::Circle));
        assert_eq!(identify(64,64,12,CROSS_32),None);
        assert_eq!(identify(32,64,12,CROSS_32),None);
        assert_eq!(identify(32,32,13,CIRCLE_32),None);
        assert_eq!(identify(32,32,12,0),None);
        assert_eq!(identify(32,32,12,0x45bce4ddaae6f475),None); // L
        assert_eq!(identify(32,32,12,0xfbf8b1652eaa5ba0),None); // stick
        assert_eq!(identify(32,32,12,0xeca7977ed205a42f),None); // obsolete archive hash
    }
    #[test] fn masks_white_symmetric_and_distinct() {
        for size in [64,32,16,8,4,2,1] {
            for glyph in [Glyph::Cross,Glyph::Circle] {
                let p=render(glyph,size,size);
                assert_eq!(p.len(),size*size*4);
                assert!(p.chunks_exact(4).all(|c|c[..3]==[255,255,255]));
                for y in 0..size {for x in 0..size {
                    assert_eq!(p[(y*size+x)*4+3],p[((size-1-y)*size+x)*4+3]);
                }}
            }
        }
        let a=render(Glyph::Cross,64,64);let b=render(Glyph::Circle,64,64);
        assert_ne!(a,b);
        assert_eq!(a[3],0);assert_eq!(b[3],0);
        assert_eq!(a[(32*64+32)*4+3],0);
        assert_eq!(b[(32*64+32)*4+3],255);
        let sample=render(Glyph::Cross,32,32);
        assert!(identify(32,32,12,white_alpha_hash(&sample).unwrap()).is_none());
        assert!(white_alpha_hash(&a).is_none());
        assert!(white_alpha_hash(&[0;4]).is_none());
        let mut c=sample;c[(16*32+24)*4]=0;
        assert!(white_alpha_hash(&c).is_none());
    }
}
