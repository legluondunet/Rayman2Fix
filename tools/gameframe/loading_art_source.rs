//! Read-only identification of retail Rayman 2 loading illustrations.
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

struct Art { name: String, normal: Samples, flipped: Samples }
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
        out.push(Art { name, normal:samples(&rgb,W,H,3,false), flipped:samples(&rgb,W,H,3,true) });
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
pub fn identify(rgba: &[u8], w: u32, h: u32) -> String {
    if (w,h) != (1024,768) || rgba.len() != 1024*768*4 { return "status=invalid-frame".into(); }
    static ARCHIVE: OnceLock<Option<Vec<Art>>> = OnceLock::new();
    let Some(art) = ARCHIVE.get_or_init(read_archive).as_ref() else { return "status=archive-unavailable-or-unsupported".into(); };
    let frame = samples(rgba,w as usize,h as usize,4,false);
    let mut ranks = Vec::with_capacity(art.len()*2);
    for a in art {
        ranks.push((score(&frame,&a.normal),a.name.as_str(),"normal"));
        ranks.push((score(&frame,&a.flipped),a.name.as_str(),"flipped"));
    }
    ranks.sort_unstable_by_key(|v| v.0);
    let best = ranks[0];
    let next = ranks.get(1).map(|r|r.0).unwrap_or(u32::MAX);
    // Diagnostic only: a provisional match requires low error and a margin.
    let status = if best.0 <= 1200 && next.saturating_sub(best.0) >= 400 { "candidate" } else { "ambiguous" };
    format!("status={} name={} orientation={} score_x100={} runner_x100={} archive_images={}",status,best.1,best.2,best.0,next,art.len())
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
    #[test] fn trimmed_score_tolerates_bar_but_rejects_wrong_image() {
        let a=[[100,150,200];N];let mut b=a;
        for i in 0..N/6 {b[i]=[255,0,255];}
        assert_eq!(score(&a,&b),0);
        assert!(score(&a,&[[0,0,0];N])>1200);
    }
}
