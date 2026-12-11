//! Exact-match tutorial artwork candidate; broad observation remains opt-in.
//! Original procedural masks; no extracted game pixels are embedded.
use std::collections::HashSet;
use std::io::Write;
use std::sync::{Mutex, OnceLock};

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Glyph { Cross, Circle, LeftSource, LeftTriggerXbox, LeftTriggerPs, DpadUp, DpadDown }

// Match the native C++ mode policy: absent variable = normal candidate;
// invalid or explicit 0 = off. Only 6/7 activate the research observers.
fn session_mode(value:Option<&str>)->u32 {
    match value {
        None=>8,
        Some("1")=>1,Some("2")=>2,Some("3")=>3,Some("4")=>4,
        Some("5")=>5,Some("6")=>6,Some("7")=>7,
        _=>0,
    }
}
fn mode()->u32 {
    static MODE:OnceLock<u32>=OnceLock::new();
    *MODE.get_or_init(||match std::env::var("RAYMAN2FIX_MURFY_GLYPH_PROBE") {
        Ok(v)=>session_mode(Some(&v)),
        Err(std::env::VarError::NotPresent)=>session_mode(None),
        Err(_)=>0,
    })
}
pub fn enabled()->bool {matches!(mode(),6|7|8)}
fn logging()->bool {
    static LOG:OnceLock<bool>=OnceLock::new();
    *LOG.get_or_init(||std::env::var("RAYMAN2FIX_GLIDE_PROBE").ok().as_deref()==Some("1"))
}
pub fn draw_diagnostics()->bool {mode()==7 && logging()}

// Same process-lifetime bridge contract as the loading-pad reader.
// Only query when the diagnostic is enabled and a known glyph is bound.
#[cfg(windows)]
pub fn active_device()->u32 {
    if !enabled(){return 0;}
    use std::ffi::c_void;
    #[link(name="kernel32")]
    unsafe extern "system" {
        fn GetModuleHandleW(name:*const u16)->*mut c_void;
        fn GetProcAddress(module:*mut c_void,name:*const u8)->*mut c_void;
    }
    type Read=unsafe extern "C" fn()->u32;
    static READER:OnceLock<Read>=OnceLock::new();
    if let Some(read)=READER.get(){return unsafe{read()};}
    unsafe {
        let name=[102u16,105,120,46,100,108,108,0];
        let module=GetModuleHandleW(name.as_ptr());
        if module.is_null(){return 0;}
        let mut proc=GetProcAddress(module,b"Rayman2Fix_MurfyPromptDevice\0".as_ptr());
        if proc.is_null(){proc=GetProcAddress(module,b"_Rayman2Fix_MurfyPromptDevice\0".as_ptr());}
        if proc.is_null(){return 0;}
        let read:Read=std::mem::transmute(proc);
        let _=READER.set(read);
        read()
    }
}
#[cfg(not(windows))]
pub fn active_device()->u32 {0}

pub fn real_tutorial_mode()->bool {matches!(mode(),7|8)}
fn selected_art(source:Glyph,device:u32,tutorial:bool)->Option<Glyph> {
    match (source,device,tutorial) {
        (Glyph::Cross|Glyph::Circle,2,_)=>Some(source),
        (Glyph::LeftSource,1,true)=>Some(Glyph::LeftTriggerXbox),
        (Glyph::LeftSource,2,true)=>Some(Glyph::LeftTriggerPs),
        _=>None,
    }
}
pub fn art_for_device(source:Glyph,device:u32)->Option<Glyph> {
    selected_art(source,device,real_tutorial_mode())
}
pub fn trace_upload(glyph:Glyph,device:u32,art:Option<Glyph>) {
    if !logging(){return;}
    use std::sync::atomic::{AtomicU32,Ordering};
    static COUNT:AtomicU32=AtomicU32::new(0);
    if COUNT.fetch_add(1,Ordering::Relaxed)>=96{return;}
    let Ok(cwd)=std::env::current_dir() else{return;};
    let Some(parent)=cwd.parent() else{return;};
    if let Ok(mut f)=std::fs::OpenOptions::new().append(true).open(parent.join("Rayman2Fix.log")) {
        let _=writeln!(f,"RUNTIME-GLIDE: MURFY-GLYPH-UPLOAD: glyph={glyph:?} device={device} selected={art:?} diagnostic-only={}",u32::from(mode()!=8));
    }
}

// Producer tag is queried ONLY on the game/API thread. It must travel
// with its triangle, never be polled on the asynchronous GL thread.
#[cfg(windows)]
pub fn native_glyph_draw()->bool {
    if !draw_diagnostics(){return false;}
    use std::ffi::c_void;
    #[link(name="kernel32")]
    unsafe extern "system" {
        fn GetModuleHandleW(name:*const u16)->*mut c_void;
        fn GetProcAddress(module:*mut c_void,name:*const u8)->*mut c_void;
    }
    type Read=unsafe extern "C" fn()->u32;
    static READER:OnceLock<Read>=OnceLock::new();
    if let Some(read)=READER.get(){return unsafe{read()}==1;}
    unsafe {
        let name=[102u16,105,120,46,100,108,108,0];
        let module=GetModuleHandleW(name.as_ptr());
        if module.is_null(){return false;}
        let mut proc=GetProcAddress(module,b"Rayman2Fix_MurfyGlyphDraw\0".as_ptr());
        if proc.is_null(){proc=GetProcAddress(module,b"_Rayman2Fix_MurfyGlyphDraw\0".as_ptr());}
        if proc.is_null(){return false;}
        let read:Read=std::mem::transmute(proc);
        let _=READER.set(read);
        read()==1
    }
}
#[cfg(not(windows))]
pub fn native_glyph_draw()->bool {false}

// A fallback observation, not proof of glyph identity. Use normalized
// screen dimensions and reject large or degenerate triangles before
// querying the controller bridge. Never enable this during normal play.
fn small_screen_triangle(points:[[f32;2];3],width:f32,height:f32)->bool {
    if !width.is_finite() || !height.is_finite() || width<=0.0 || height<=0.0 ||
        points.iter().flatten().any(|v|!v.is_finite()) {return false;}
    let [a,b,c]=points;
    let x0=a[0].min(b[0]).min(c[0]);let x1=a[0].max(b[0]).max(c[0]);
    let y0=a[1].min(b[1]).min(c[1]);let y1=a[1].max(b[1]).max(c[1]);
    let w=(x1-x0)/width;let h=(y1-y0)/height;
    x0>=0.0 && y0>=0.0 && x1<=width && y1<=height &&
        (0.004..=0.10).contains(&w) && (0.004..=0.14).contains(&h)
}
pub fn screen_candidate(points:[[f32;2];3],width:f32,height:f32)->bool {
    draw_diagnostics() && small_screen_triangle(points,width,height) &&
        matches!(active_device(),1|2)
}
fn fnv_bytes(bytes:&[u8])->u64 {
    bytes.iter().fold(0xcbf29ce484222325u64,|h,&v|(h^u64::from(v)).wrapping_mul(0x100000001b3))
}
// Small, bounded observation of actual glyph draws, including colored and
// white textures. No alpha/colour threshold may establish a replacement.
pub fn claim_draw(w:usize,h:usize,format:u32,raw:&[u8],constant:u32,rgb:[u8;3],native:bool)->bool {
    if !draw_diagnostics() || w!=h || !matches!(w,16|32|64) ||
       !matches!(format,2|8|9|10|11|12|13) {return false;}
    // Deduplicate colour coarsely; log exact sample colour below. Ignore
    // changing alpha in the key. Raw texture identity must still match.
    let color=(u32::from(rgb[0]>>5)<<6)|(u32::from(rgb[1]>>5)<<3)|u32::from(rgb[2]>>5);
    let constant=(constant&0x00e0e0e0)>>5;
    // Separate budgets: ambiguous small draws must never exhaust the
    // budget reserved for source-tagged native glyphs.
    type Seen=Mutex<HashSet<(usize,u32,u64,u32,u32)>>;
    static NATIVE:OnceLock<Seen>=OnceLock::new();
    static CANDIDATE:OnceLock<Seen>=OnceLock::new();
    let bucket=if native {&NATIVE} else {&CANDIDATE};
    let Ok(mut seen)=bucket.get_or_init(||Mutex::new(HashSet::new())).lock() else{return false;};
    if seen.len()>=256{return false;}
    seen.insert((w,format,fnv_bytes(raw),constant,color))
}
fn draw_mask(w:usize,h:usize,rgba:&[u8])->Option<(u64,u64,String)> {
    if w!=h || !matches!(w,16|32|64) || rgba.len()!=w*h*4{return None;}
    let cell=w/16;
    let n=cell*cell*255;
    let mut alpha=0xcbf29ce484222325u64;
    let mut mask=String::with_capacity(256);
    for p in rgba.chunks_exact(4){alpha=(alpha^u64::from(p[3])).wrapping_mul(0x100000001b3);}
    for y in 0..16 {for x in 0..16 {
        let mut sum=0usize;
        for dy in 0..cell {for dx in 0..cell {
            sum+=usize::from(rgba[((y*cell+dy)*w+x*cell+dx)*4+3]);
        }}
        mask.push(b"0123456789abcdef"[(sum*15+n/2)/n] as char);
    }}
    Some((fnv_bytes(rgba),alpha,mask))
}
pub fn trace_native_draw(w:usize,h:usize,format:u32,rgba:&[u8],constant:u32,rgb:[u8;3],xy:[f32;2],cc:[u32;5],native:bool) {
    let Some((full,alpha,mask))=draw_mask(w,h,rgba) else{return;};
    let Ok(cwd)=std::env::current_dir() else{return;};
    let Some(parent)=cwd.parent() else{return;};
    if let Ok(mut f)=std::fs::OpenOptions::new().append(true).open(parent.join("Rayman2Fix.log")) {
        let scope=if native {"native-tag"} else {"screen-candidate"};
        let _=writeln!(f,"RUNTIME-GLIDE: MURFY-NATIVE-DRAW: scope={scope} size={w}x{h} format={format} rgba_hash={full:016x} alpha_hash={alpha:016x} constant={constant:08x} rgb={:02x}{:02x}{:02x} xy={:.1},{:.1} cc={cc:?} mask16={mask} read-only=1",rgb[0],rgb[1],rgb[2],xy[0],xy[1]);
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
        (32,32,12,0x45bce4ddaae6f475)=>Some(Glyph::LeftSource),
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
    if !logging() || !matches!(mode(),6|7){return;}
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
// Additional read-only calibration: earlier white-only observation could
// miss the colored arrows entirely. Record full RGBA identities as well
// as alpha thumbnails, without authorizing any new replacement.
fn colored_sample(w:usize,h:usize,format:u32,rgba:&[u8])->Option<(u64,u64,String)> {
    if w!=h || !matches!(w,16|32) || !matches!(format,11|12|13) || rgba.len()!=w*h*4{return None;}
    let mut full=0xcbf29ce484222325u64;
    let mut alpha=full;
    let (mut transparent,mut visible,mut green)=(0usize,0usize,0usize);
    for p in rgba.chunks_exact(4) {
        for &v in p {full=(full^u64::from(v)).wrapping_mul(0x100000001b3);}
        alpha=(alpha^u64::from(p[3])).wrapping_mul(0x100000001b3);
        if p[3]<16 {transparent+=1;}
        else {
            visible+=1;
            if p[1]>=96 && p[1].saturating_sub(p[0])>=24 &&
               p[1].saturating_sub(p[2])>=16 {green+=1;}
        }
    }
    if transparent==0 || visible==0 || green*2<visible{return None;}
    let cell=w/16;
    let n=cell*cell*255;
    let mut mask=String::with_capacity(256);
    for y in 0..16 {for x in 0..16 {
        let mut a=0usize;
        for dy in 0..cell {for dx in 0..cell {
            a+=usize::from(rgba[((y*cell+dy)*w+x*cell+dx)*4+3]);
        }}
        mask.push(b"0123456789abcdef"[(a*15+n/2)/n] as char);
    }}
    Some((full,alpha,mask))
}
fn observe_colored(w:usize,h:usize,format:u32,rgba:&[u8]) {
    let Some((full,alpha,mask))=colored_sample(w,h,format,rgba) else {return;};
    static SEEN:OnceLock<Mutex<HashSet<(usize,u32,u64)>>>=OnceLock::new();
    let Ok(mut seen)=SEEN.get_or_init(||Mutex::new(HashSet::new())).lock() else {return;};
    if seen.len()>=128 || !seen.insert((w,format,full)){return;}
    let Ok(cwd)=std::env::current_dir() else {return;};
    let Some(parent)=cwd.parent() else {return;};
    if let Ok(mut f)=std::fs::OpenOptions::new().append(true).open(parent.join("Rayman2Fix.log")) {
        let _=writeln!(f,"RUNTIME-GLIDE: MURFY-DPAD-CALIBRATION: size={w}x{h} format={format} rgba_hash={full:016x} alpha_hash={alpha:016x} mask16={mask} read-only=1");
    }
}
pub fn observe(w:usize,h:usize,format:u32,rgba:&[u8]) {
    if !logging() || !matches!(mode(),6|7) {return;}
    if draw_diagnostics(){observe_colored(w,h,format,rgba);}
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
// Original two-letter mask; positive texture y is displayed at the top.
fn trigger_covered(glyph:Glyph,x:f64,y:f64)->bool {
    let qx=(x.abs()-0.72).max(0.0);
    let qy=(y.abs()-0.43).max(0.0);
    if qx*qx+qy*qy>0.15*0.15{return false;}
    const L:[u8;7]=[16,16,16,16,16,16,31];
    const T:[u8;7]=[31,4,4,4,4,4,4];
    const TWO:[u8;7]=[31,1,1,31,16,16,31];
    let col=((x+0.66)/0.12).floor() as i32;
    let row=((0.42-y)/0.12).floor() as i32;
    if !(0..7).contains(&row) || !(0..11).contains(&col) || col==5{return true;}
    let (pattern,bit)=if col<5{(L,4-col)}else{
        (if glyph==Glyph::LeftTriggerXbox{T}else{TWO},10-col)
    };
    (pattern[row as usize] & (1u8<<bit))==0
}
fn covered(glyph:Glyph,x:f64,y:f64)->bool {
    if matches!(glyph,Glyph::LeftTriggerXbox|Glyph::LeftTriggerPs) {
        return trigger_covered(glyph,x,y);
    }
    if glyph==Glyph::LeftSource{return false;}
    let r2=x*x+y*y;
    if r2>0.88*0.88 {return false;}
    let cut=match glyph {
        Glyph::Cross => {
            let a=x.abs();let b=y.abs();
            (a-b).abs()<0.145 && a.max(b)<0.48
        }
        Glyph::Circle => r2>=0.29*0.29 && r2<=0.52*0.52,
        _=>false,
    };
    !cut
}
// Prepared artwork only: no original arrow is mapped to these variants yet.
// Outline, translucent inactive arms, opaque selected arm, cutout triangle.
fn dpad_coverage(glyph:Glyph,x:f64,y:f64)->u8 {
    let outer=(x.abs()<=0.32 && y.abs()<=0.9)||(y.abs()<=0.32 && x.abs()<=0.9);
    if !outer{return 0;}
    let inner=(x.abs()<=0.24 && y.abs()<=0.82)||(y.abs()<=0.24 && x.abs()<=0.82);
    let forward=if glyph==Glyph::DpadUp{y}else{-y};
    if forward>0.34 && x.abs()<=0.24 && forward<=0.82 {
        let triangle=forward>=0.48 && forward<=0.72 && x.abs()<(0.72-forward)*0.82;
        return if triangle{0}else{255};
    }
    if inner{72}else{255}
}
pub fn render(glyph:Glyph,w:usize,h:usize)->Vec<u8> {
    // Caller validates the complete square mip chain, 32 down to 1 (tests also cover 64).
    let mut pixels=Vec::with_capacity(w*h*4);
    for y in 0..h {for x in 0..w {
        let mut count=0u32;
        for sy in 0..8 {for sx in 0..8 {
            let px=2.0*(x as f64+(sx as f64+0.5)/8.0)/w as f64-1.0;
            let py=2.0*(y as f64+(sy as f64+0.5)/8.0)/h as f64-1.0;
            count+=if matches!(glyph,Glyph::DpadUp|Glyph::DpadDown) {u32::from(dpad_coverage(glyph,px,py))} else if covered(glyph,px,py){255}else{0};
        }}
        pixels.extend_from_slice(&[255,255,255,((count+32)/64) as u8]);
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
    #[test] fn prepared_dpad_art_and_color_observer() {
        let up=render(Glyph::DpadUp,32,32);
        let down=render(Glyph::DpadDown,32,32);
        assert_ne!(up,down);
        for y in 0..32 {for x in 0..32 {
            assert_eq!(up[(y*32+x)*4+3],down[((31-y)*32+x)*4+3]);
        }}
        assert_eq!(up[3],0);
        assert!(up.chunks_exact(4).all(|p|p[..3]==[255,255,255]));
        assert!(identify(32,32,12,white_alpha_hash(&up).unwrap()).is_none());
        assert!(selected_art(Glyph::DpadUp,2,true).is_none());
        let mut green=up.clone();
        for p in green.chunks_exact_mut(4){p[0]=48;p[1]=192;p[2]=80;}
        let (full,alpha,mask)=colored_sample(32,32,12,&green).unwrap();
        assert_ne!(full,alpha);
        assert_eq!(mask.len(),256);
        assert!(colored_sample(32,32,12,&up).is_none());
        assert!(colored_sample(32,32,10,&green).is_none());
        assert!(colored_sample(32,16,12,&green).is_none());
        assert!(colored_sample(32,32,12,&[0;4]).is_none());
    }
    #[test] fn default_and_explicit_session_modes() {
        assert_eq!(session_mode(None),8);
        for n in 1..=7 {assert_eq!(session_mode(Some(&n.to_string())),n);}
        for invalid in ["","0","8","07"," 7","7 ","x"] {
            assert_eq!(session_mode(Some(invalid)),0);
        }
    }
    #[test] fn small_draw_geometry_is_bounded() {
        let q=[[300.0,400.0],[332.0,400.0],[332.0,442.0]];
        assert!(small_screen_triangle(q,1024.0,768.0));
        assert!(!small_screen_triangle([[0.0,0.0],[1024.0,0.0],[0.0,768.0]],1024.0,768.0));
        assert!(!small_screen_triangle([[300.0,400.0];3],1024.0,768.0));
        assert!(!small_screen_triangle([[-1.0,400.0],q[1],q[2]],1024.0,768.0));
        assert!(!small_screen_triangle([[f32::NAN,0.0],q[1],q[2]],1024.0,768.0));
        assert!(!small_screen_triangle(q,0.0,768.0));
    }
    #[test] fn native_draw_masks_are_color_independent_and_exact() {
        let a=render(Glyph::Cross,32,32);
        let mut b=a.clone();
        for p in b.chunks_exact_mut(4){p[0]=48;p[1]=192;p[2]=80;}
        let (full_a,alpha_a,mask_a)=draw_mask(32,32,&a).unwrap();
        let (full_b,alpha_b,mask_b)=draw_mask(32,32,&b).unwrap();
        assert_ne!(full_a,full_b);
        assert_eq!(alpha_a,alpha_b);
        assert_eq!(mask_a,mask_b);
        assert_eq!(mask_a.len(),256);
        assert!(draw_mask(32,16,&a).is_none());
        assert!(draw_mask(8,8,&[0;256]).is_none());
        assert!(draw_mask(32,32,&[0;4]).is_none());
        assert_eq!(fnv_bytes(b""),0xcbf29ce484222325);
    }
    #[test] fn exact_identities_are_distinct() {
        assert_eq!(identify(32,32,12,CROSS_32),Some(Glyph::Cross));
        assert_eq!(identify(32,32,12,CIRCLE_32),Some(Glyph::Circle));
        assert_eq!(identify(64,64,12,CROSS_32),None);
        assert_eq!(identify(32,64,12,CROSS_32),None);
        assert_eq!(identify(32,32,13,CIRCLE_32),None);
        assert_eq!(identify(32,32,12,0),None);
        assert_eq!(identify(32,32,12,0x45bce4ddaae6f475),Some(Glyph::LeftSource));
        assert_eq!(identify(32,32,12,0xfbf8b1652eaa5ba0),None); // stick
        assert_eq!(identify(32,32,12,0xeca7977ed205a42f),None); // obsolete archive hash
    }
    #[test] fn trigger_family_selection_and_art() {
        for device in [0,1,2,3] {
            assert_eq!(selected_art(Glyph::LeftSource,device,false),None);
        }
        assert_eq!(selected_art(Glyph::LeftSource,0,true),None);
        assert_eq!(selected_art(Glyph::LeftSource,3,true),None);
        assert_eq!(selected_art(Glyph::LeftSource,1,true),Some(Glyph::LeftTriggerXbox));
        assert_eq!(selected_art(Glyph::LeftSource,2,true),Some(Glyph::LeftTriggerPs));
        assert_eq!(selected_art(Glyph::Cross,1,true),None);
        assert_eq!(selected_art(Glyph::Cross,2,true),Some(Glyph::Cross));
        for size in [32,16,8,4,2,1] {
            let a=render(Glyph::LeftTriggerXbox,size,size);
            let b=render(Glyph::LeftTriggerPs,size,size);
            assert_eq!(a.len(),size*size*4);assert_eq!(b.len(),a.len());
            assert!(a.chunks_exact(4).all(|c|c[..3]==[255,255,255]));
            assert!(b.chunks_exact(4).all(|c|c[..3]==[255,255,255]));
            if size==32 {assert_ne!(a,b);assert_eq!(a[3],0);assert_eq!(b[3],0);}
        }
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
