//! Source-assisted RGB24 recovery for retail Rayman 2 loading illustrations.
//! No shipped artwork: read the user's local CNT, decode GF888 and compare
//! compact colour samples against the corrected native LFB upload.
use std::path::Path;
use std::sync::OnceLock;
const W: usize = 640;
const H: usize = 480;
const NX: usize = 16;
const NY: usize = 12;
const N: usize = NX * NY;
type Samples = [[u8; 3]; N];

struct Art { name: String, normal: Samples, flipped: Samples, rgb: Vec<u8> }
fn u32_at(b: &[u8], p: usize) -> Option<u32> {
    Some(u32::from_le_bytes(b.get(p..p.checked_add(4)?)?.try_into().ok()?))
}
fn decode_gf(b: &[u8]) -> Option<Vec<u8>> {
    if u32_at(b,0)? != 888 || u32_at(b,4)? != W as u32 ||
       u32_at(b,8)? != H as u32 || *b.get(12)? != 3 { return None; }
    let marker = *b.get(13)?;
    let pixels = W * H;
    let mut out = vec![0; pixels * 3];
    let mut p = 14;
    // GF channels are planar B,G,R, with marker,value,count runs.
    for channel in (0..3).rev() {
        let mut i = 0;
        while i < pixels {
            let code = *b.get(p)?; p += 1;
            let (value, count) = if code == marker {
                let v = *b.get(p)?;
                let n = usize::from(*b.get(p+1)?);
                p += 2;
                (v,n)
            } else { (code,1) };
            if count == 0 || count > pixels - i { return None; }
            for j in i..i+count { out[j*3+channel] = value; }
            i += count;
        }
    }
    if p != b.len() { return None; }
    Some(out)
}
fn samples(rgb: &[u8], w: usize, h: usize, stride: usize, flip: bool) -> Samples {
    let mut result = [[0;3];N];
    for gy in 0..NY {
        for gx in 0..NX {
            let mut sum = [0u32;3];
            // Nine nearby pixels average out quantization and modest scaler differences.
            for dy in [-2i32,0,2] {
                for dx in [-2i32,0,2] {
                    let x = (((2*gx+1)*w/(2*NX)) as i32 + dx).clamp(0,w as i32-1) as usize;
                    let y = (((2*gy+1)*h/(2*NY)) as i32 + dy).clamp(0,h as i32-1) as usize;
                    let y = if flip { h-1-y } else { y };
                    let pos = (y*w+x)*stride;
                    for c in 0..3 { sum[c] += u32::from(rgb[pos+c]); }
                }
            }
            for c in 0..3 { result[gy*NX+gx][c] = (sum[c]/9) as u8; }
        }
    }
    result
}
fn decode_cnt(b: &[u8]) -> Option<Vec<Art>> {
    // Strict retail vignette format only (flat archive, XOR names).
    if b.len() > 64*1024*1024 || u32_at(b,0)? != 0 { return None; }
    let n = u32_at(b,4)? as usize;
    if n == 0 || n > 128 || *b.get(8)? != 1 { return None; }
    let name_key = *b.get(10)?;
    let mut p = 12usize; // header + empty directory checksum
    let mut entries = Vec::new();
    for _ in 0..n {
        if u32_at(b,p)? != u32::MAX { return None; }
        let len = u32_at(b,p+4)? as usize;
        p += 8;
        if len < 4 || len > 128 { return None; }
        let raw: Vec<u8> = b.get(p..p+len)?.iter().map(|x| *x ^ name_key).collect();
        if !raw.iter().all(|c| c.is_ascii_alphanumeric() || matches!(*c,b'.'|b'_'|b'-')) { return None; }
        let name = String::from_utf8(raw).ok()?;
        p += len;
        let key: [u8;4] = b.get(p..p+4)?.try_into().ok()?;
        let offset = u32_at(b,p+8)? as usize;
        let size = u32_at(b,p+12)? as usize;
        p += 16;
        if size < 14 || size > 3*W*H*3+14 || offset.checked_add(size)? > b.len() { return None; }
        entries.push((name,key,offset,size));
    }
    let mut end = p;
    let mut out = Vec::new();
    for (name,key,offset,size) in entries {
        if offset < end || !name.to_ascii_lowercase().ends_with(".gf") { return None; }
        end = offset+size;
        let mut gf = b.get(offset..end)?.to_vec();
        // Only complete four-byte words are XOR encoded.
        for i in 0..(size/4*4) { gf[i] ^= key[i%4]; }
        let rgb = decode_gf(&gf)?;
        out.push(Art { name, normal:samples(&rgb,W,H,3,false), flipped:samples(&rgb,W,H,3,true), rgb });
    }
    Some(out)
}
fn read_archive() -> Option<Vec<Art>> {
    for name in ["data/vignette.cnt","Data/Vignette.cnt","Data/vignette.cnt","vignette.cnt"] {
        let path = Path::new(name);
        let Ok(meta) = path.metadata() else { continue };
        if !meta.is_file() || meta.len() > 64*1024*1024 { continue; }
        if let Ok(bytes) = std::fs::read(path) {
            if let Some(art) = decode_cnt(&bytes) { return Some(art); }
        }
    }
    None
}
fn score(a: &Samples, b: &Samples) -> u32 {
    let mut errors = [0u32;N];
    for i in 0..N {
        errors[i] = (0..3).map(|c| u32::from(a[i][c].abs_diff(b[i][c]))).sum();
    }
    errors.sort_unstable();
    // Discard the largest 20% of errors (e.g. the progress bar).
    let keep = N*4/5;
    errors[..keep].iter().sum::<u32>()*100/(3*keep as u32)
}
// The only allowed change is recovery of low colour bits lost in RGB565.
// Unknown scaling, a blank frame, uncertain image identity, a chroma/blend
// path or native overlay pixels must fall back to the original upload.
const FW: usize = 1024;
const FH: usize = 768;
#[derive(Clone,Copy,Debug,PartialEq,Eq)]
enum Scale { NearestOrigin, NearestCenter, LinearOrigin, LinearCenter, LinearEndpoints, LinearCenterFloor, LinearOriginFloor, RetailBilinearFloor }
const SCALES: [Scale;8] = [Scale::RetailBilinearFloor,Scale::NearestOrigin,Scale::NearestCenter,Scale::LinearOrigin,Scale::LinearCenter,Scale::LinearEndpoints,Scale::LinearCenterFloor,Scale::LinearOriginFloor];
#[derive(Clone,Copy,Debug,PartialEq,Eq)]
enum Quant { Shift, NormalizedFloor, NormalizedRound, RoundedShift }
const QUANTS: [Quant;4] = [Quant::Shift,Quant::NormalizedFloor,Quant::NormalizedRound,Quant::RoundedShift];
fn quantize(v:u8,c:usize,mode:Quant)->u8 {
    let shift=if c==1 {2} else {3};
    let max=255u32>>shift;
    let v=u32::from(v);
    match mode {
        Quant::Shift=> (v>>shift) as u8,
        Quant::NormalizedFloor=> (v*max/255) as u8,
        Quant::NormalizedRound=> ((v*max+127)/255) as u8,
        Quant::RoundedShift=> ((v+(1<<(shift-1)))>>shift).min(max) as u8,
    }
}
fn axis(p: usize, src: usize, dst: usize, mode: Scale) -> (usize,usize,u32) {
    let v = match mode {
        Scale::NearestOrigin => (p*src/dst)*256,
        Scale::NearestCenter => ((2*p+1)*src/(2*dst))*256,
        Scale::LinearOrigin | Scale::LinearOriginFloor => p*src*256/dst,
        Scale::LinearCenter | Scale::LinearCenterFloor => ((2*p+1)*src*128/dst).saturating_sub(128),
        Scale::LinearEndpoints => p*(src-1)*256/(dst-1),
        Scale::RetailBilinearFloor => unreachable!("retail uses exact rational weights"),
    }.min((src-1)*256);
    let lo = v/256;
    (lo,(lo+1).min(src-1),(v%256) as u32)
}
fn source_pixel(rgb:&[u8],x:usize,y:usize,flip:bool,mode:Scale)->[u8;3] {
    // Retail calibration (three GF images, 1505/1505 nonblack samples):
    // source coordinates x*(W-1)/FW, y*(H-1)/FH, floor only once.
    // In particular, the divisor is the output dimension, NOT dimension-1.
    // Exact integer weights avoid fixed-point truncation between axes.
    if mode==Scale::RetailBilinearFloor {
        let xx=x*(W-1); let yy=y*(H-1);
        let x0=xx/FW; let x1=(x0+1).min(W-1);
        let mut y0=yy/FH; let mut y1=(y0+1).min(H-1);
        let fx=(xx%FW) as u32; let fy=(yy%FH) as u32;
        let dx=FW as u32; let dy=FH as u32;
        if flip { y0=H-1-y0; y1=H-1-y1; }
        let mut out=[0;3];
        for c in 0..3 {
            let v=|xx,yy| u32::from(rgb[(yy*W+xx)*3+c]);
            let top=v(x0,y0)*(dx-fx)+v(x1,y0)*fx;
            let bot=v(x0,y1)*(dx-fx)+v(x1,y1)*fx;
            out[c]=((top*(dy-fy)+bot*fy)/(dx*dy)) as u8;
        }
        return out;
    }
    let (x0,x1,fx)=axis(x,W,FW,mode);
    let (mut y0,mut y1,fy)=axis(y,H,FH,mode);
    if flip { y0=H-1-y0; y1=H-1-y1; }
    let mut out=[0;3];
    for c in 0..3 {
        let v=|xx,yy| u32::from(rgb[(yy*W+xx)*3+c]);
        let top=v(x0,y0)*(256-fx)+v(x1,y0)*fx;
        let bot=v(x0,y1)*(256-fx)+v(x1,y1)*fx;
        let bias=if matches!(mode,Scale::LinearCenterFloor|Scale::LinearOriginFloor) {0} else {32768};
        out[c]=((top*(256-fy)+bot*fy+bias)/65536) as u8;
    }
    out
}
fn same565(a:&[u8],b:&[u8],quant:Quant)->bool {
    (0..3).all(|c|quantize(a[c],c,Quant::Shift)==quantize(b[c],c,quant))
}
fn safe_recover(a:&[u8],b:&[u8],quant:Quant)->bool {
    same565(a,b,quant) && (0..3).all(|c|a[c].abs_diff(b[c])<=if c==1 {7} else {12})
}
fn informative(a:&[u8],b:&[u8])->bool {
    a[..3].iter().chain(b[..3].iter()).any(|&v|v>24)
}
fn agreements(frame:&[u8],rgb:&[u8],flip:bool,mode:Scale)->([u32;4],u32) {
    let mut seen=0u32;
    let mut hits=[0u32;4];
    for gy in 0..36 {
        for gx in 0..48 {
            let x=(2*gx+1)*FW/96;
            let y=(2*gy+1)*FH/72;
            let p=&frame[(y*FW+x)*4..][..4];
            let q=source_pixel(rgb,x,y,flip,mode);
            if p[3]!=255 || !informative(p,&q) {continue;}
            seen+=1;
            for (i,quant) in QUANTS.iter().enumerate() {if safe_recover(p,&q,*quant) {hits[i]+=1;}}
        }
    }
    // A black frame or a tiny logo is not sufficient proof of identity.
    (hits.map(|n|if seen>=64 {n*1000/seen} else {0}),seen)
}
struct Scaled { index:usize,flip:bool,mode:Scale,rgb:Vec<u8> }
thread_local! {
    static SCALED: std::cell::RefCell<Option<Scaled>> = const { std::cell::RefCell::new(None) };
}
// Only opaque authenticated pixels may be replaced by filtered artwork.
// Preserve all other RGBA values through the old linear composition.
fn background_pixel(p:&[u8],q:&[u8],quant:Quant)->bool {
    p[3]==255 && safe_recover(p,q,quant)
}
// Filtering needs the decisions from the original RGBA pixels before
// colour recovery. Record them in the recovery pass, only when requested.
#[derive(Default)]
struct OverlayMask {
    background: Vec<bool>,
    nonopaque: usize,
}
fn recover_pixels(frame:&[u8],src:&[u8],quant:Quant, mut mask:Option<&mut OverlayMask>)
    ->(Option<Vec<u8>>,usize,usize) {
    if let Some(m)=mask.as_deref_mut() {
        m.background.clear();
        m.nonopaque=0;
    }
    if frame.len()/4 != src.len()/3 || frame.len()%4!=0 || src.len()%3!=0 {
        return (None,0,0);
    }
    if let Some(m)=mask.as_deref_mut() {m.background.reserve(frame.len()/4);}
    let mut out=frame.to_vec();
    let (mut matched,mut changed)=(0,0);
    for ((p,q),dst) in frame.chunks_exact(4).zip(src.chunks_exact(3)).zip(out.chunks_exact_mut(4)) {
        let background=background_pixel(p,q,quant);
        if let Some(m)=mask.as_deref_mut() {
            m.background.push(background);
            m.nonopaque+=(p[3]!=255) as usize;
        }
        if !background {continue;}
        matched+=1;
        if p[..3]!=q[..3] { dst[..3].copy_from_slice(q); changed+=1; }
    }
    // Unmatched pixels, including native progress-bar pixels, remain exact.
    // Refuse the entire result if the reconstruction disagrees broadly.
    if matched*100 < (frame.len()/4)*85 || changed==0 {return (None,matched,0);}
    (Some(out),matched,changed)
}
// Optional output-resolution resampling of the authenticated original art.
// One cached background; the native frame remains authoritative for every
// unmatched pixel and its complete bilinear sampling footprint.
#[derive(Clone,Copy,Debug,PartialEq,Eq)]
enum ImageFilter { Original, Bicubic, Lanczos3 }
fn parse_filter(value:&str)->ImageFilter {
    match value {
        "Bicubic"=>ImageFilter::Bicubic,
        "Lanczos3"=>ImageFilter::Lanczos3,
        _=>ImageFilter::Original,
    }
}
fn image_filter()->ImageFilter {
    static FILTER:OnceLock<ImageFilter>=OnceLock::new();
    *FILTER.get_or_init(||parse_filter(&std::env::var("RAYMAN2FIX_LOADING_IMAGE_FILTER").unwrap_or_default()))
}
// Restrict the experimental path to normal 4:3 (or wider) output and
// upward scaling. Bound memory and CPU cost; unsupported modes fall back.
fn output_size(ow:u32,oh:u32)->Option<(usize,usize)> {
    let (w,h)=(usize::try_from(ow).ok()?,usize::try_from(oh).ok()?);
    if w>8192 || h>4096 || h<FH || w.checked_mul(3)?<h.checked_mul(4)? {return None;}
    let dw=h*4/3;
    if dw<FW || dw>4096 || dw.checked_mul(h)?>8_388_608{return None;}
    Some((dw,h))
}
fn kernel(filter:ImageFilter,x:f32)->f32 {
    let x=x.abs();
    match filter {
        ImageFilter::Bicubic=> {
            if x<1.0 {1.5*x*x*x-2.5*x*x+1.0}
            else if x<2.0 {-0.5*x*x*x+2.5*x*x-4.0*x+2.0}
            else {0.0}
        }
        ImageFilter::Lanczos3=> {
            if x<1e-6 {1.0} else if x<3.0 {
                let p=std::f32::consts::PI*x;
                p.sin()*(p/3.0).sin()/(p*p/3.0)
            } else {0.0}
        }
        _=>0.0,
    }
}
fn taps(src:usize,dst:usize,filter:ImageFilter)->Vec<[(usize,f32);6]> {
    (0..dst).map(|p|{
        // Match native pixel-center geometry when composing the original
        // overlay at output size, including the retail endpoint convention.
        let pos=((p as f32+0.5)*src as f32/dst as f32-0.5).clamp(0.0,(src-1) as f32);
        let base=pos.floor() as isize;
        let mut a=[(0,0.0);6];
        let mut sum=0.0;
        for (i,t) in a.iter_mut().enumerate() {
            let at=base+i as isize-2;
            let v=kernel(filter,pos-at as f32);
            *t=(at.clamp(0,src as isize-1) as usize,v);
            sum+=v;
        }
        if sum.abs()>1e-6 {for t in &mut a {t.1/=sum;}}
        a
    }).collect()
}
fn resample(rgb:&[u8],flip:bool,dw:usize,dh:usize,filter:ImageFilter)->Vec<u8> {
    let xs=taps(W,dw,filter);
    let ys=taps(H,dh,filter);
    let mut horizontal=vec![[0.0f32;3];dw*H];
    for y in 0..H {
        let sy=if flip{H-1-y}else{y};
        for (x,ts) in xs.iter().enumerate() {
            let dst=&mut horizontal[y*dw+x];
            for &(sx,weight) in ts {
                let p=&rgb[(sy*W+sx)*3..][..3];
                for c in 0..3{dst[c]+=f32::from(p[c])*weight;}
            }
        }
    }
    let mut out=vec![255u8;dw*dh*4];
    for (y,ts) in ys.iter().enumerate() {
        for x in 0..dw {
            let mut v=[0.0f32;3];
            for &(sy,weight) in ts {
                let p=horizontal[sy*dw+x];
                for c in 0..3{v[c]+=p[c]*weight;}
            }
            let at=(y*dw+x)*4;
            for c in 0..3 {out[at+c]=v[c].round().clamp(0.0,255.0) as u8;}
        }
    }
    out
}
struct Filtered {index:usize,flip:bool,w:usize,h:usize,filter:ImageFilter,rgba:Vec<u8>}
thread_local! {
    static FILTERED:std::cell::RefCell<Option<Filtered>>=const{std::cell::RefCell::new(None)};
}
fn linear_taps(src:usize,dst:usize)->Vec<(usize,usize,f32)> {
    (0..dst).map(|p|{
        let v=((p as f32+0.5)*src as f32/dst as f32-0.5).clamp(0.0,(src-1) as f32);
        let a=v.floor() as usize;
        (a,(a+1).min(src-1),v-a as f32)
    }).collect()
}
// Copy the old linear native composition wherever even one of the four
// input pixels is not an authenticated background pixel. In particular,
// never run a negative-lobe filter over progress bar or unknown graphics.
fn retain_native_overlay(out:&mut [u8],native:&[u8],mask:&[bool],sw:usize,sh:usize,dw:usize,dh:usize)->usize {
    // Every bilinear footprint touches two rows, possibly the same one
    // at the lower edge. Both must be entirely background to skip a row.
    let clean:Vec<_>=mask.chunks_exact(sw).map(|row|row.iter().all(|&v|v)).collect();
    let xs=linear_taps(sw,dw); let ys=linear_taps(sh,dh);
    let mut count=0;
    for (y,&(y0,y1,fy)) in ys.iter().enumerate() {
        if clean[y0] && clean[y1] {continue;}
        for (x,&(x0,x1,fx)) in xs.iter().enumerate() {
            let ids=[y0*sw+x0,y0*sw+x1,y1*sw+x0,y1*sw+x1];
            if ids.iter().all(|&i|mask[i]) {continue;}
            let weights=[(1.0-fx)*(1.0-fy),fx*(1.0-fy),(1.0-fx)*fy,fx*fy];
            let dst=&mut out[(y*dw+x)*4..][..4];
            for c in 0..4 {
                dst[c]=(0..4).map(|k|f32::from(native[ids[k]*4+c])*weights[k])
                    .sum::<f32>().round().clamp(0.0,255.0) as u8;
            }
            count+=1;
        }
    }
    count
}

pub fn restore(rgba:&[u8],w:u32,h:u32,allow:bool,ow:u32,oh:u32)->(Option<Vec<u8>>,String,(u32,u32),Option<bool>) {
    if (w,h)!=(FW as u32,FH as u32) || rgba.len()!=FW*FH*4 {
        return (None,"status=invalid-frame".into(),(w,h),None);
    }
    static ARCHIVE: OnceLock<Option<Vec<Art>>> = OnceLock::new();
    let Some(art)=ARCHIVE.get_or_init(read_archive).as_ref() else {
        return (None,"status=archive-unavailable-or-unsupported".into(),(w,h),None);
    };
    let frame=samples(rgba,FW,FH,4,false);
    let mut coarse=Vec::with_capacity(art.len()*2);
    for (i,a) in art.iter().enumerate() {
        coarse.push((score(&frame,&a.normal),i,false));
        coarse.push((score(&frame,&a.flipped),i,true));
    }
    coarse.sort_unstable_by_key(|r|r.0);
    // Keep the coarse classifier for diagnostics, then validate the six
    // best distinct image/orientation candidates with exact RGB565 samples.
    // Ambiguous coarse scores alone never authorize changing pixels.
    let first=coarse[0];
    let runner=coarse.get(1).map(|r|r.0).unwrap_or(u32::MAX);
    let mut dense=Vec::new();
    for &(err,i,flip) in coarse.iter().take(6) {
        if err>1200 {continue;}
        let mut best=(0,0,Scale::NearestOrigin,Quant::Shift);
        for mode in SCALES {
            let (rates,seen)=agreements(rgba,&art[i].rgb,flip,mode);
            for (j,rate) in rates.into_iter().enumerate() {
                if rate>best.0 {best=(rate,seen,mode,QUANTS[j]);}
            }
        }
        dense.push((best.0,i,flip,best.2,best.1,best.3));
    }
    dense.sort_unstable_by_key(|r|std::cmp::Reverse(r.0));
    let coarse_status=if first.0<=1200 && runner.saturating_sub(first.0)>=400 {"candidate"} else {"ambiguous"};
    let base=format!("status={} name={} orientation={} score_x100={} runner_x100={} archive_images={}",coarse_status,art[first.1].name,if first.2{"flipped"}else{"normal"},first.0,runner,art.len());
    let Some(&(rate,i,flip,mode,seen,quant))=dense.first() else {
        return (None,format!("{base} restore=native reason=no-dense-candidate"),(w,h),None);
    };
    let second=dense.get(1).map(|r|r.0).unwrap_or(0);
    let detail=format!("{base} dense_name={} dense_flip={} scaler={:?} quant={:?} exact_permille={} runner_permille={} informative_samples={}",art[i].name,flip,mode,quant,rate,second,seen);
    if !allow || rate<900 || rate.saturating_sub(second)<100 {
        // Bounded calibration evidence: a small number of coordinate/RGB
        // pairs, not a framebuffer dump. Only emitted by existing Log=1 probe.
        let mut pairs=Vec::new();
        for gy in 0..12 {for gx in 0..16 {
            let x=(2*gx+1)*FW/32; let y=(2*gy+1)*FH/24;
            let p=&rgba[(y*FW+x)*4..][..4];
            let q=source_pixel(&art[i].rgb,x,y,flip,mode);
            if p[3]==255 && informative(p,&q) && !safe_recover(p,&q,quant) && pairs.len()<16 {
                pairs.push(format!("{x},{y}:{:02x}{:02x}{:02x}/{:02x}{:02x}{:02x}",p[0],p[1],p[2],q[0],q[1],q[2]));
            }
        }}
        return (None,format!("{detail} restore=native reason=guard samples={}",pairs.join(";")),(w,h),None);
    }
    let filter=image_filter();
    let size=output_size(ow,oh);
    let mut overlay=(filter!=ImageFilter::Original && mode==Scale::RetailBilinearFloor && size.is_some())
        .then(OverlayMask::default);
    let (out,matched,changed)=SCALED.with(|cell| {
        let mut cache=cell.borrow_mut();
        if !cache.as_ref().is_some_and(|c|c.index==i && c.flip==flip && c.mode==mode) {
            let mut rgb=Vec::with_capacity(FW*FH*3);
            for y in 0..FH {for x in 0..FW {rgb.extend(source_pixel(&art[i].rgb,x,y,flip,mode));}}
            *cache=Some(Scaled{index:i,flip,mode,rgb});
        }
        recover_pixels(rgba,&cache.as_ref().unwrap().rgb,quant,overlay.as_mut())
    });
    let startup_logo=out.as_ref().map(|_|art[i].name.eq_ignore_ascii_case("UbiSoft.gf"));
    let route=if out.is_some() {"rgb24"} else {"native"};
    let report=format!("{detail} restore={route} matched_pixels={matched} changed_pixels={changed}");
    let fallback=if filter==ImageFilter::Original {"disabled"}
    else if mode!=Scale::RetailBilinearFloor {"unverified-scaler"}
    else if out.is_none() {"recovery-guard"}
    else if size.is_none() {"unsupported-output"}
    else {
        let native=out.as_ref().unwrap();
        let (dw,dh)=size.unwrap();
        if let Some(OverlayMask{background:mask,nonopaque})=overlay {
            // Keep the existing whole-frame recovery threshold and verify
            // that the compositing mask agrees with that exact count.
            if mask.len()==FW*FH && mask.iter().filter(|&&v|v).count()==matched {
                let mut filtered=FILTERED.with(|cell| {
                    let mut cache=cell.borrow_mut();
                    if !cache.as_ref().is_some_and(|c|c.index==i && c.flip==flip && c.w==dw && c.h==dh && c.filter==filter) {
                        *cache=Some(Filtered{index:i,flip,w:dw,h:dh,filter,rgba:resample(&art[i].rgb,flip,dw,dh,filter)});
                    }
                    cache.as_ref().unwrap().rgba.clone()
                });
                let count=retain_native_overlay(&mut filtered,native,&mask,FW,FH,dw,dh);
                return (Some(filtered),format!("{report} filter={filter:?} target={dw}x{dh} native_overlay_pixels={count} native_nonopaque={nonopaque}"),(dw as u32,dh as u32),startup_logo);
            }
        }
        "mask-guard"
    };
    (out,format!("{report} filter=Original requested={filter:?} filter_reason={fallback} output={ow}x{oh}"),(w,h),startup_logo)
}
// Diagnostic-only calibration. Eight small, disjoint, high-information
// patches preserve every subpixel phase of the 5:8 scale. Only the probe
// calls this, and only on the first observation of each candidate name.
pub fn calibration_patches(rgba:&[u8],w:u32,h:u32)->Vec<String> {
    if (w,h)!=(FW as u32,FH as u32) || rgba.len()!=FW*FH*4 {return Vec::new();}
    let mut ranked=Vec::new();
    for gy in 0..12 {for gx in 0..16 {
        let x=gx*64+25;let y=gy*64+25;
        let mut lo=[255u8;3];let mut hi=[0u8;3];let mut opaque=true;
        for dy in 0..8 {for dx in 0..8 {
            let p=&rgba[((y+dy)*FW+x+dx)*4..][..4];
            opaque &= p[3]==255;
            for c in 0..3 {lo[c]=lo[c].min(p[c]);hi[c]=hi[c].max(p[c]);}
        }}
        let range=(0..3).map(|c|u32::from(hi[c]-lo[c])).sum::<u32>();
        if opaque && range>12 {ranked.push((range,x,y));}
    }}
    ranked.sort_unstable_by_key(|r|std::cmp::Reverse(r.0));
    // Four highly textured and four moderately textured patches.
    let mut chosen:Vec<_>=ranked.iter().take(4).copied().collect();
    let middle=ranked.len()/2;
    chosen.extend(ranked.iter().skip(middle.max(4)).take(4).copied());
    chosen.into_iter().map(|(_,x,y)| {
        use std::fmt::Write;
        let mut hex=String::with_capacity(256);
        for dy in 0..8 {for dx in 0..8 {
            let p=&rgba[((y+dy)*FW+x+dx)*4..][..4];
            let word=(u16::from(p[0]>>3)<<11)|(u16::from(p[1]>>2)<<5)|u16::from(p[2]>>3);
            let _=write!(hex,"{word:04x}");
        }}
        format!("x={x} y={y} w=8 h=8 words565={hex}")
    }).collect()
}
#[derive(Clone,Copy,Debug,PartialEq,Eq)]
pub struct Delta {pub x0:usize,pub y0:usize,pub x1:usize,pub y1:usize,pub pixels:usize}
pub fn frame_delta(a:&[u8],b:&[u8],w:usize,h:usize)->Option<Delta> {
    if w==0 || h==0 || w.checked_mul(h)?.checked_mul(4)?!=a.len() || a.len()!=b.len(){return None;}
    let mut d=Delta{x0:w,y0:h,x1:0,y1:0,pixels:0};
    // Progress typically changes a narrow strip. Compare the rest of the
    // image a row at a time instead of checking every RGBA pixel in Rust.
    for (y,(row_a,row_b)) in a.chunks_exact(w*4).zip(b.chunks_exact(w*4)).enumerate() {
        if row_a==row_b {continue;}
        d.y0=d.y0.min(y);
        d.y1=y+1;
        for (x,(p,q)) in row_a.chunks_exact(4).zip(row_b.chunks_exact(4)).enumerate() {
            if p==q {continue;}
            d.x0=d.x0.min(x);d.x1=d.x1.max(x+1);d.pixels+=1;
        }
    }
    (d.pixels>0).then_some(d)
}
impl Delta {
    pub fn union(self,other:Self)->Self {
        Self{x0:self.x0.min(other.x0),y0:self.y0.min(other.y0),x1:self.x1.max(other.x1),y1:self.y1.max(other.y1),pixels:self.pixels.saturating_add(other.pixels)}
    }
}
#[cfg(test)]
mod tests {
    use super::*;
    fn gf() -> Vec<u8> {
        let mut b = Vec::new();
        for v in [888u32,640,480] { b.extend(v.to_le_bytes()); }
        b.extend([3,255]);
        for v in [12u8,100,230] {
            let mut left = W*H;
            while left != 0 { let n = left.min(254); b.extend([255,v,n as u8]); left -= n; }
        }
        b
    }
    #[test] fn planar_gf_and_strict_bounds() {
        let b=gf();
        let rgb=decode_gf(&b).unwrap();
        assert_eq!(&rgb[..3], &[230,100,12]);
        assert_eq!(&rgb[rgb.len()-3..], &[230,100,12]);
        assert!(decode_gf(&b[..b.len()-1]).is_none());
        let mut bad=b;bad[16]=0;
        assert!(decode_gf(&bad).is_none());
    }
    #[test] fn flat_cnt_xor_roundtrip() {
        let gf=gf(); let mut b=Vec::new();
        b.extend(0u32.to_le_bytes());b.extend(1u32.to_le_bytes());b.extend([1,1,77,0]);
        b.extend(u32::MAX.to_le_bytes());b.extend(7u32.to_le_bytes());
        b.extend(b"test.gf".iter().map(|x|*x^77));
        let key=[1u8,2,3,4];b.extend(key);b.extend(0u32.to_le_bytes());
        let off=b.len()+8;b.extend((off as u32).to_le_bytes());b.extend((gf.len() as u32).to_le_bytes());
        b.extend(gf.iter().enumerate().map(|(i,x)|if i<gf.len()/4*4 {*x^key[i%4]} else {*x}));
        let a=decode_cnt(&b).unwrap();assert_eq!(a[0].name,"test.gf");
        assert_eq!(a[0].normal[0],[230,100,12]);
        assert!(decode_cnt(&b[..b.len()-1]).is_none());
    }
    #[test] fn exact_recovery_preserves_native_overlay_and_alpha() {
        let mut frame=vec![0u8;100*4];
        let mut src=vec![0u8;100*3];
        for i in 0..100 {
            frame[i*4..i*4+4].copy_from_slice(&[80,100,160,255]);
            src[i*3..i*3+3].copy_from_slice(&[85,103,166]);
        }
        frame[0..4].copy_from_slice(&[255,0,0,255]); // progress bar
        frame[4..8].copy_from_slice(&[80,100,160,0]); // unwritten
        let mut mask=OverlayMask::default();
        let (out,matched,changed)=recover_pixels(&frame,&src,Quant::Shift,Some(&mut mask));
        assert_eq!(mask.nonopaque,1);
        assert_eq!(mask.background.len(),100);
        assert_eq!(&mask.background[..2],&[false,false]);
        assert!(mask.background[2..].iter().all(|&v|v));
        assert_eq!(recover_pixels(&frame,&src,Quant::Shift,None),(out.clone(),matched,changed));
        let out=out.unwrap();
        assert_eq!((matched,changed),(98,98));
        assert_eq!(&out[..8],&frame[..8]);
        assert_eq!(&out[8..12],&[85,103,166,255]);
        for i in 0..20 {frame[i*4..i*4+4].copy_from_slice(&[255,0,0,255]);}
        assert!(recover_pixels(&frame,&src,Quant::Shift,None).0.is_none());
    }
    #[test] fn native_delta_exclusive_bounds_and_union() {
        let a=vec![0;8*6*4];let mut b=a.clone();
        b[(2*8+3)*4]=1;b[(4*8+6)*4+2]=7;
        let d=frame_delta(&a,&b,8,6).unwrap();
        assert_eq!(d,Delta{x0:3,y0:2,x1:7,y1:5,pixels:2});
        assert_eq!(frame_delta(&a,&a,8,6),None);
        assert_eq!(frame_delta(&a,&b,0,6),None);
        assert_eq!(d.union(Delta{x0:1,y0:3,x1:2,y1:6,pixels:1}),Delta{x0:1,y0:2,x1:7,y1:6,pixels:3});
    }
    #[test] fn calibration_is_bounded_and_ignores_blank_frames() {
        let mut rgba=vec![0;FW*FH*4];
        for p in rgba.chunks_exact_mut(4){p[3]=255;}
        assert!(calibration_patches(&rgba,FW as u32,FH as u32).is_empty());
        for (i,p) in rgba.chunks_exact_mut(4).enumerate(){p[0]=(i%256) as u8;p[1]=((i/FW)%256) as u8;}
        let patches=calibration_patches(&rgba,FW as u32,FH as u32);
        assert!(!patches.is_empty() && patches.len()<=8);
        for p in patches {assert_eq!(p.split("words565=").nth(1).unwrap().len(),256);}
    }
    #[test] fn alternate_quantization_models() {
        assert_eq!(quantize(128,0,Quant::NormalizedFloor),15);
        assert_eq!(quantize(128,0,Quant::Shift),16);
        assert_eq!(quantize(128,1,Quant::NormalizedRound),32);
        assert!(safe_recover(&[123,125,123,255],&[128,128,128],Quant::NormalizedFloor));
        assert!(!safe_recover(&[255,0,0,255],&[128,128,128],Quant::NormalizedFloor));
        let src=vec![128;100*3];
        let frame=[123,125,123,255].repeat(100);
        assert!(recover_pixels(&frame,&src,Quant::Shift,None).0.is_none());
        assert_eq!(recover_pixels(&frame,&src,Quant::NormalizedFloor,None).2,100);
    }
    #[test] fn filter_bounds_and_constant_color() {
        assert_eq!(parse_filter("Bicubic"),ImageFilter::Bicubic);
        assert_eq!(parse_filter("Lanczos3"),ImageFilter::Lanczos3);
        assert_eq!(parse_filter("invalid"),ImageFilter::Original);
        assert_eq!(output_size(1920,1080),Some((1440,1080)));
        assert_eq!(output_size(3840,2160),Some((2880,2160)));
        assert_eq!(output_size(1024,768),Some((1024,768)));
        assert_eq!(output_size(900,900),None);
        assert_eq!(output_size(7680,4320),None);
        let rgb=[17u8,100,231].repeat(W*H);
        for filter in [ImageFilter::Bicubic,ImageFilter::Lanczos3] {
            let a=resample(&rgb,true,19,17,filter);
            assert!(a.chunks_exact(4).all(|p|p==[17,100,231,255]));
            for ts in taps(640,1440,filter) {
                assert!((ts.iter().map(|t|t.1).sum::<f32>()-1.0).abs()<0.00001);
                assert!(ts.iter().all(|t|t.0<640));
            }
        }
    }
    #[test] fn transparent_and_partial_alpha_pixels_keep_native_rgba() {
        let q=[64u8,128,192];
        assert!(background_pixel(&[64,128,192,255],&q,Quant::Shift));
        assert!(!background_pixel(&[64,128,192,0],&q,Quant::Shift));
        assert!(!background_pixel(&[64,128,192,127],&q,Quant::Shift));
        assert!(!background_pixel(&[255,128,192,255],&q,Quant::Shift));
        let src=[64,128,192,0,64,128,192,255,64,128,192,127,64,128,192,255];
        let mask=src.chunks_exact(4).map(|p|background_pixel(p,&q,Quant::Shift)).collect::<Vec<_>>();
        let mut out=[99u8,99,99,255].repeat(16);
        assert_eq!(retain_native_overlay(&mut out,&src,&mask,2,2,4,4),12);
        assert_eq!(&out[..4],&[64,128,192,0]);
        assert_eq!(&out[4..8],&[64,128,192,64]);
        assert_eq!(&out[48..52],&[64,128,192,127]);
        assert_eq!(&out[60..64],&[99,99,99,255]);
    }
    #[test] fn overlay_uses_original_linear_footprint() {
        let mut out=[99u8,99,99,255].repeat(16);
        let mut src=[0u8,0,0,255].repeat(4);
        src[0]=200;
        let mask=[false,true,true,true];
        let count=retain_native_overlay(&mut out,&src,&mask,2,2,4,4);
        assert_eq!(count,9);
        assert_eq!(&out[..4],&[200,0,0,255]);
        assert_eq!(&out[(1*4+1)*4..][..4],&[113,0,0,255]);
        assert_eq!(&out[(3*4+3)*4..][..4],&[99,99,99,255]);
    }
    #[test] fn overlay_rows_preserve_all_bilinear_footprints() {
        // Every combination of background/overlay on a 3x3 image,
        // including both border rows and a fractional upscale.
        let src=[100u8,120,160,127].repeat(9);
        let xs=linear_taps(3,5);
        let ys=linear_taps(3,7);
        for bits in 0..512 {
            let mask:Vec<bool>=(0..9).map(|i| bits & (1<<i)!=0).collect();
            let mut out=[9u8,10,11,255].repeat(35);
            let mut expected=out.clone();
            let mut count=0;
            for (y,&(y0,y1,_)) in ys.iter().enumerate() {
                for (x,&(x0,x1,_)) in xs.iter().enumerate() {
                    if !(mask[y0*3+x0] && mask[y0*3+x1] && mask[y1*3+x0] && mask[y1*3+x1]) {
                        expected[(y*5+x)*4..][..4].copy_from_slice(&src[..4]);
                        count+=1;
                    }
                }
            }
            assert_eq!(retain_native_overlay(&mut out,&src,&mask,3,3,5,7),count);
            assert_eq!(out,expected);
        }
    }
    #[test] fn retail_bilinear_exact_weights_and_floor() {
        let mut rgb=vec![0;W*H*3];
        let values=[[0,255,7],[64,128,31],[128,64,63],[255,0,127]];
        for (i,(x,y)) in [(0,0),(1,0),(0,1),(1,1)].into_iter().enumerate() {
            rgb[(y*W+x)*3..(y*W+x)*3+3].copy_from_slice(&values[i]);
            let fy=H-1-y;
            rgb[(fy*W+x)*3..(fy*W+x)*3+3].copy_from_slice(&values[i]);
        }
        assert_eq!(source_pixel(&rgb,1,1,false,Scale::RetailBilinearFloor),[144,81,72]);
        assert_eq!(source_pixel(&rgb,1,1,true,Scale::RetailBilinearFloor),[144,81,72]);
        assert!(same565(&[148,81,74],&[144,81,72],Quant::Shift));
        assert_eq!(source_pixel(&rgb,0,0,false,Scale::RetailBilinearFloor),values[0]);
        rgb[((H-1)*W+W-1)*3..((H-1)*W+W-1)*3+3].copy_from_slice(&[255,255,255]);
        // Last output pixel does not sample the exact final source endpoint.
        assert_eq!(source_pixel(&rgb,FW-1,FH-1,false,Scale::RetailBilinearFloor),[36,36,36]);
    }
    #[test] fn exact_scaler_and_blank_guard() {
        let mut rgb=vec![0;W*H*3];
        for y in 0..H {for x in 0..W {
            let p=(y*W+x)*3;
            rgb[p]=(x%256) as u8;rgb[p+1]=(y%256) as u8;rgb[p+2]=128;
        }}
        let mut frame=Vec::new();
        for y in 0..FH {for x in 0..FW {
            let p=source_pixel(&rgb,x,y,true,Scale::LinearCenter);
            frame.extend([p[0]&248,p[1]&252,p[2]&248,255]);
        }}
        assert_eq!(agreements(&frame,&rgb,true,Scale::LinearCenter).0[0],1000);
        assert!(agreements(&frame,&rgb,false,Scale::LinearCenter).0[0]<900);
        let black=vec![0;W*H*3];
        let mut blank=vec![0;FW*FH*4];for p in blank.chunks_exact_mut(4){p[3]=255;}
        assert_eq!(agreements(&blank,&black,false,Scale::NearestOrigin),([0;4],0));
    }
    #[test] fn trimmed_score_tolerates_bar_but_rejects_wrong_image() {
        let a=[[100,150,200];N];let mut b=a;
        for i in 0..N/6 {b[i]=[255,0,255];}
        assert_eq!(score(&a,&b),0);
        assert!(score(&a,&[[0,0,0];N])>1200);
    }
}
