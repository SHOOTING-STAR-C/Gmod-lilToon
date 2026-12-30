//! Standalone author-side compiler. The build embeds only public SM3 templates.
//! Keep the shared C++ row evaluator as the sole source of material semantics.
mod packed;
use std::{
    collections::{BTreeMap, HashMap, HashSet},
    env,
    ffi::{c_char, CString},
    fs,
    path::{Component, Path, PathBuf},
    process, str,
};

type Result<T> = std::result::Result<T, Box<dyn std::error::Error>>;
const PAIR_ABI: &str = env!("LIL_PAIR_ABI");
const PIXEL_LIBRARY: &[u8] = include_bytes!(env!("LIL_PIXEL_TEMPLATES"));
const LIBRARY: &[u8] = include_bytes!(env!("LIL_TEMPLATES"));
const LEGACY_LIBRARY: &[u8] = include_bytes!(env!("LIL_LEGACY_TEMPLATES"));
const LEGACY_PIXEL_LIBRARY: &[u8] = include_bytes!(env!("LIL_LEGACY_PIXEL_TEMPLATES"));
const LEGACY_PAIR_ABI: &str = env!("LIL_LEGACY_PAIR_ABI");

#[derive(Clone, Copy, PartialEq)]
enum Version {
    V115,
    V116,
    Latest,
}
impl Version {
    fn abi(self) -> &'static str {
        match self {
            Self::V115 => str::from_utf8(&LEGACY_LIBRARY[..12]).expect("旧版 ABI 格式错误"),
            Self::V116 => LEGACY_PAIR_ABI,
            Self::Latest => PAIR_ABI,
        }
    }
}
#[repr(C)]
#[derive(Clone, Copy)]
struct Pass {
    program: i32,
    rows: [[u8; 16]; 148],
}
extern "C" {
    fn evaluate(entries: *const *const c_char, count: i32, out: *mut Pass, legacy: i32) -> i32;
}

struct Template {
    code: &'static [u8],
    patches: Vec<(usize, usize)>,
}
fn templates(source: &'static [u8]) -> Vec<Template> {
    let mut data = &source[12..];
    fn word(data: &mut &[u8]) -> usize {
        let v = u32::from_le_bytes(data[..4].try_into().unwrap());
        *data = &data[4..];
        v as usize
    }
    let mut library = Vec::new();
    for _ in 0..word(&mut data) {
        let size = word(&mut data);
        let patches = (0..word(&mut data))
            .map(|_| (word(&mut data), word(&mut data)))
            .collect();
        let (code, rest) = data.split_at(size);
        data = rest;
        library.push(Template { code, patches });
    }
    assert!(data.is_empty() && library[0].patches.is_empty());
    library
}
struct Pack {
    version: Version,
    library: Vec<Template>,
    pixel: Option<Vec<Template>>,
    slots: HashMap<(Vec<u8>, Vec<u8>), usize>,
}
impl Pack {
    fn new(version: Version) -> Self {
        let library = templates(if version == Version::Latest { LIBRARY } else { LEGACY_LIBRARY });
        let pixel = match version {
            Version::V115 => None,
            Version::V116 => Some(templates(LEGACY_PIXEL_LIBRARY)),
            Version::Latest => Some(templates(PIXEL_LIBRARY)),
        };
        let slots = HashMap::new();
        Self { version, library, pixel, slots }
    }
    fn stride(&self) -> usize {
        if self.pixel.is_some() { 2 } else { 1 }
    }
    fn assign(&mut self, pass: &Pass) -> Result<String> {
        let logical = pass.program as usize;
        let bind = |library: &[Template]| -> Result<Vec<u8>> {
            let template = library.get(logical).ok_or("unknown surface program")?;
            let mut code = template.code.to_vec();
            for &(row, offset) in &template.patches {
                code[offset..offset + 16].copy_from_slice(&pass.rows[row]);
            }
            Ok(code)
        };
        let pixel = self.pixel.as_deref().map(&bind).transpose()?.unwrap_or_default();
        let pair = (bind(&self.library)?, pixel);
        // 1.1.5 每个通道只占一个槽。双程序包从奇数槽开始，紧跟对应的逐像素程序。
        let stride = self.stride();
        let next = self.slots.len() * stride + 1;
        let slot = *self.slots.entry(pair).or_insert(next);
        if slot + stride > 65535 {
            return Err("too many combos, split this collection".into());
        }
        Ok(format!("{logical:04x}{slot:04x}"))
    }
    fn encode(self) -> Result<Vec<u8>> {
        let mut programs = vec![Vec::new(); self.slots.len() * self.stride() + 1];
        programs[0] = self.library[0].code.to_vec();
        for ((standard, pixel), id) in self.slots {
            programs[id] = standard;
            if self.pixel.is_some() {
                programs[id + 1] = pixel;
            }
        }
        let mut out = vec![0; 48];
        let mut block = Vec::new();
        fn push(out: &mut Vec<u8>, v: usize) {
            out.extend((v as u32).to_le_bytes())
        }
        fn flush(out: &mut Vec<u8>, block: &mut Vec<u8>) {
            push(out, 0x80000000 | block.len());
            out.append(block);
        }
        for (i, program) in programs.iter().enumerate() {
            let size = 8 + program.len();
            if size >= 131072 {
                return Err("VCS record too large".into());
            }
            if block.len() + size >= 131072 {
                flush(&mut out, &mut block)
            }
            push(&mut block, i);
            push(&mut block, program.len());
            block.extend(program);
            if out.len() > 64 * 1024 * 1024 {
                return Err("pack exceeds 64 MiB, split collection".into());
            }
        }
        flush(&mut out, &mut block);
        push(&mut out, 0xffffffff);
        if out.len() > 64 * 1024 * 1024 {
            return Err("pack exceeds 64 MiB, split collection".into());
        }
        let n = programs.len();
        let header = [
            6,
            n,
            n,
            0,
            0,
            2,
            crc32(&out[48..]) as usize,
            0,
            48,
            0xffffffff,
            out.len(),
            0,
        ];
        for (chunk, v) in out[..48].chunks_exact_mut(4).zip(header) {
            chunk.copy_from_slice(&(v as u32).to_le_bytes());
        }
        Ok(out)
    }
}
fn crc32(data: &[u8]) -> u32 {
    let mut c = !0u32;
    for &v in data {
        c ^= v as u32;
        for _ in 0..8 {
            c = (c >> 1) ^ (0xedb88320 & 0u32.wrapping_sub(c & 1));
        }
    }
    !c
}
fn digest(data: &[u8]) -> u64 {
    data.iter().fold(14695981039346656037u64, |h, &v| {
        (h ^ (v as u64)).wrapping_mul(1099511628211)
    })
}

// Record byte ranges instead of reserializing Valve KeyValues. This preserves
// comments, texture paths, proxies and the native fallback verbatim.
struct Lexer<'a> {
    src: &'a str,
    pos: usize,
}
impl<'a> Lexer<'a> {
    fn next(&mut self) -> Result<Option<(&'a str, std::ops::Range<usize>)>> {
        let bytes = self.src.as_bytes();
        while self.pos < bytes.len() {
            let start = self.pos;
            match bytes[start] {
                b if b.is_ascii_whitespace() => self.pos += 1,
                b'/' if bytes.get(start + 1) == Some(&b'/') => {
                    while self.pos < bytes.len() && bytes[self.pos] != b'\n' {
                        self.pos += 1
                    }
                }
                b'{' | b'}' => {
                    self.pos += 1;
                    return Ok(Some((&self.src[start..self.pos], start..self.pos)));
                }
                b'"' => {
                    self.pos += 1;
                    while self.pos < bytes.len() && bytes[self.pos] != b'"' {
                        self.pos += 1
                    }
                    if self.pos == bytes.len() {
                        return Err("unterminated VMT string".into());
                    }
                    let range = start + 1..self.pos;
                    self.pos += 1;
                    return Ok(Some((&self.src[range.clone()], range)));
                }
                _ => {
                    while self.pos < bytes.len()
                        && !bytes[self.pos].is_ascii_whitespace()
                        && !b"{}".contains(&bytes[self.pos])
                    {
                        self.pos += 1
                    }
                    return Ok(Some((&self.src[start..self.pos], start..self.pos)));
                }
            }
        }
        Ok(None)
    }
    fn take(&mut self) -> Result<(&'a str, std::ops::Range<usize>)> {
        self.next()?.ok_or_else(|| "unexpected end of VMT".into())
    }
}
fn relative(p: &Path) -> bool {
    p.components().next().is_some()
        && p.components().all(|c| matches!(c, Component::Normal(_)))
        && !p.to_string_lossy().contains(':')
}
struct Material {
    text: String,
    range: std::ops::Range<usize>,
    prefix: String,
    fallback: PathBuf,
    passes: usize,
}
fn compile(path: &Path, pack: &mut Pack) -> Result<Material> {
    let mut text = fs::read_to_string(path)?;
    let settings = path.with_extension("packed.json");
    if settings.try_exists()? {
        let json = fs::read_to_string(&settings)?;
        let lines = packed::pack(json.trim_start_matches('\u{feff}'))
            .map_err(|e| format!("{}: {e}", settings.display()))?;
        let mut header = Lexer {
            src: &text,
            pos: if text.starts_with('\u{feff}') { 3 } else { 0 },
        };
        header.take()?;
        if header.take()?.0 != "{" {
            return Err("expected material block".into());
        }
        let insert = header.pos;
        let mut generated = HashSet::new();
        let mut params = Lexer {
            src: &lines,
            pos: 0,
        };
        while let Some((key, _)) = params.next()? {
            generated.insert(key.to_ascii_lowercase());
            params.take()?;
        }
        let mut depth = 1;
        while depth > 0 {
            let (key, _) = header.take()?;
            if key == "}" {
                depth -= 1;
                continue;
            }
            if depth == 1 && generated.contains(&key.to_ascii_lowercase()) {
                return Err(format!("{key} appears in both VMT and {}", settings.display()).into());
            }
            if header.take()?.0 == "{" {
                depth += 1;
            }
        }
        text.insert_str(insert, &format!("\n{lines}\n"));
    }
    let mut lexer = Lexer {
        src: &text,
        pos: if text.starts_with('\u{feff}') { 3 } else { 0 },
    };
    if !lexer.take()?.0.eq_ignore_ascii_case("Gmod-lilToon") || lexer.take()?.0 != "{" {
        return Err("expected a Gmod-lilToon VMT".into());
    }
    let insert = lexer.pos;
    let mut range = insert..insert;
    let mut supplied_lift = false;
    let legacy = pack.version != Version::Latest;
    let mut lift = if legacy { 0.65f32 } else { 0.0f32 };
    let mut fields = Vec::new();
    let mut fallback = None;
    loop {
        let key = lexer.take()?.0;
        if key == "}" {
            break;
        }
        let (value, span) = lexer.take()?;
        if value == "{" && key.eq_ignore_ascii_case("Proxies") {
            let mut depth = 1;
            while depth != 0 {
                match lexer.take()?.0 {
                    "{" => depth += 1,
                    "}" => depth -= 1,
                    _ => (),
                }
            }
            continue;
        }
        if !key.starts_with('$') || value == "{" || value == "}" {
            return Err(format!("unsupported key {key}").into());
        }
        let key = key[1..].to_ascii_uppercase();
        if legacy && key == "ASUNLIT" && value.split('|').any(|s| s.starts_with("vertex=")) {
            return Err("旧版不支持 _VertexLightStrength，请移除该字段或选用 latest".into());
        }
        if key == "FALLBACKMATERIAL" {
            if fallback.is_some()
                || !relative(Path::new(value))
                || value.to_ascii_lowercase().ends_with(".vmt")
            {
                return Err("invalid fallback path".into());
            }
            fallback = Some(PathBuf::from(format!("{value}.vmt")));
        }
        if key == "LOWLIGHTLIFT" {
            if supplied_lift || value.contains('|') {
                return Err("duplicate or already compiled lowlightlift".into());
            }
            lift = value.parse()?;
            if !lift.is_finite() {
                return Err("invalid lowlightlift".into());
            }
            supplied_lift = true;
            range = span;
        }
        fields.push(CString::new(key)?);
        fields.push(CString::new(value)?);
    }
    if lexer.next()?.is_some() {
        return Err("unexpected trailing VMT tokens".into());
    }
    let fallback = fallback.ok_or("missing $fallbackmaterial")?;
    let ptr: Vec<_> = fields.iter().map(|s| s.as_ptr()).collect();
    let mut passes = [Pass {
        program: 0,
        rows: [[0; 16]; 148],
    }; 2];
    // SAFETY: fields owns all C strings until evaluate returns, and the C++
    // evaluator writes at most two repr(C) passes and retains no input pointers.
    let count = unsafe {
        evaluate(
            ptr.as_ptr(),
            (ptr.len() / 2).try_into()?,
            passes.as_mut_ptr(),
            i32::from(legacy),
        )
    };
    if !(1..=2).contains(&count) {
        return Err("material evaluation failed".into());
    }
    let main = pack.assign(&passes[count as usize - 1])?;
    let pre = if count == 2 {
        pack.assign(&passes[0])?
    } else {
        "ffff0000".to_string()
    };
    let prefix = format!("{lift}|d1|{main}{pre}|");
    Ok(Material {
        text,
        range,
        prefix,
        fallback,
        passes: count as usize,
    })
}
fn collect(dir: &Path, files: &mut Vec<PathBuf>) -> Result<()> {
    for entry in fs::read_dir(dir)? {
        let entry = entry?;
        let ty = entry.file_type()?;
        let p = entry.path();
        if ty.is_symlink() {
            return Err("symlinks not supported".into());
        }
        if ty.is_dir() {
            collect(&p, files)?
        } else if p.extension().is_some_and(|e| e.eq_ignore_ascii_case("vmt")) {
            files.push(p)
        }
    }
    Ok(())
}
fn run() -> Result<()> {
    let args: Vec<_> = env::args_os().skip(1).map(PathBuf::from).collect();
    if args.len() == 2 && (args[0] == Path::new("pack") || args[0] == Path::new("decode")) {
        return packed::command(&args[0], &args[1]);
    }
    if args.len() == 1 && (args[0] == Path::new("--help") || args[0] == Path::new("-h")) {
        println!("Gmod-lilToon 模型编译器，默认使用 latest");
        println!("liltoon-vcs [--shader-version 1.1.5|1.1.6|latest] <材质根目录> <相对目录> <新输出目录>");
        println!("1.1.5  旧版逐顶点补光 ABI {}", Version::V115.abi());
        println!("1.1.6  旧版双程序 ABI {LEGACY_PAIR_ABI}");
        println!("latest 新版双程序 ABI {PAIR_ABI}");
        println!("liltoon-vcs pack <配置.json> | decode <参数.vmt>");
        println!("输入含 $fallbackmaterial 的源 VMT。把输出的 VMT 和 VCS 一起放入模型插件，保留原模型、贴图和代理。");
        return Ok(());
    }
    let (version, args) = if args.first().is_some_and(|key| key == Path::new("--shader-version")) {
        let version = match args.get(1).and_then(|s| s.to_str()) {
            Some("1.1.5") => Version::V115,
            Some("1.1.6") => Version::V116,
            Some("latest") => Version::Latest,
            _ => return Err("着色器版本请选择 1.1.5、1.1.6 或 latest".into()),
        };
        (version, &args[2..])
    } else {
        (Version::Latest, &args[..])
    };
    if args.len() != 3 || !relative(&args[1]) {
        return Err(
            "用法 liltoon-vcs [--shader-version 1.1.5|1.1.6|latest] <材质根目录> <相对目录> <新输出目录>"
                .into(),
        );
    }
    let root = args[0].canonicalize()?;
    let dir = root.join(&args[1]);
    let out = &args[2];
    if out.exists() {
        return Err("output already exists; select a fresh directory".into());
    }
    if !dir.canonicalize()?.starts_with(&root) {
        return Err("input outside materials".into());
    }
    let mut files = Vec::new();
    collect(&dir, &mut files)?;
    files.sort();
    if files.is_empty() {
        return Err("no VMTs found".into());
    }
    let mut pack = Pack::new(version);
    let mut materials = Vec::new();
    let mut outputs = BTreeMap::new();
    let mut passes = 0;
    for file in files {
        if !file.canonicalize()?.starts_with(&root) {
            return Err("source outside materials".into());
        }
        let m = compile(&file, &mut pack).map_err(|e| format!("{}: {e}", file.display()))?;
        let native = root
            .join(&m.fallback)
            .canonicalize()
            .map_err(|e| format!("{}: {e}", m.fallback.display()))?;
        if !native.starts_with(&root) {
            return Err("fallback outside materials".into());
        }
        let bytes = fs::read(native)?;
        if bytes.is_empty()
            || String::from_utf8_lossy(&bytes)
                .to_ascii_lowercase()
                .contains("gmod-liltoon")
        {
            return Err(format!("expected native material at {}", m.fallback.display()).into());
        }
        outputs.insert(m.fallback.clone(), bytes);
        passes += m.passes;
        materials.push((file.strip_prefix(&root)?.to_path_buf(), m));
    }
    let count = materials.len();
    let programs = pack.slots.len() * pack.stride();
    let vcs = pack.encode()?;
    let name = format!(
        "glt_{}_{:016x}_ps30",
        version.abi(),
        digest(&vcs)
    );
    for (file, mut m) in materials {
        let mut value = m.prefix + &name;
        if m.range.is_empty() {
            value = format!("\n    \"$lowlightlift\" \"{value}\"")
        }
        m.text.replace_range(m.range, &value);
        if outputs.insert(file, m.text.into_bytes()).is_some() {
            return Err("fallback path conflict".into());
        }
    }
    if let Some(parent) = out.parent() {
        fs::create_dir_all(parent)?
    }
    fs::create_dir(out)?;
    let shader = out.join("shaders/fxc");
    fs::create_dir_all(&shader)?;
    fs::write(shader.join(format!("{name}.vcs")), &vcs)?;
    for (path, bytes) in outputs {
        let dst = out.join("materials").join(path);
        fs::create_dir_all(dst.parent().unwrap())?;
        fs::write(dst, bytes)?;
    }
    println!(
        "{count} 份材质，{passes} 个通道，{programs} 个专用程序和 1 个基础程序，{} 字节，{name}.vcs",
        vcs.len()
    );
    Ok(())
}
fn main() {
    if let Err(e) = run() {
        eprintln!("liltoon-vcs: {e}");
        process::exit(1)
    }
}
