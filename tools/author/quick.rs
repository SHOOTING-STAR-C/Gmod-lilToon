//! 一键转换只根据增强材质自己的绑定选版本，目录里闲置的 VCS 不参与推断。
use super::{build, collect, digest, Lexer, Result, Version, LEGACY_PIXEL_LIBRARY, LIBRARY, PIXEL_LIBRARY};
use std::{collections::BTreeMap, fs, io, path::{Path, PathBuf}};

fn version(abi: &str) -> Option<Version> {
    [Version::V115, Version::V116, Version::Latest]
        .into_iter().find(|v| v.abi() == abi)
}

fn describe(abi: &str) -> &'static str {
    if let Some(v) = version(abi) {
        v.label()
    } else if abi.as_bytes() == &LEGACY_PIXEL_LIBRARY[..12] {
        "旧版逐像素测试包（仅识别）"
    } else if abi.as_bytes() == &LIBRARY[..12] {
        "新版标准程序（仅识别）"
    } else if abi.as_bytes() == &PIXEL_LIBRARY[..12] {
        "新版逐像素程序（仅识别）"
    } else {
        "未知版本"
    }
}

fn hex(s: &str, n: usize) -> bool {
    s.len() == n && s.bytes().all(|b| b.is_ascii_hexdigit() && !b.is_ascii_uppercase())
}

fn pack_name(name: &str) -> Result<(&str, &str)> {
    let mut parts = name.split('_');
    if let (Some("glt"), Some(abi), Some(hash), Some("ps30"), None) =
        (parts.next(), parts.next(), parts.next(), parts.next(), parts.next())
    {
        if hex(abi, 12) && hex(hash, 16) {
            return Ok((abi, hash));
        }
    }
    Err("无法识别 VCS 名称，预期 glt_<ABI>_<摘要>_ps30".into())
}

pub fn binding(value: &str) -> Result<&str> {
    let mut parts = value.split('|');
    if let (Some(lift), Some("d1"), Some(wire), Some(name), None) =
        (parts.next(), parts.next(), parts.next(), parts.next(), parts.next())
    {
        if lift.parse::<f32>().is_ok_and(f32::is_finite) && hex(wire, 16)
            && &wire[4..8] != "0000" && (&wire[8..] == "ffff0000" || &wire[12..] != "0000")
        {
            return Ok(pack_name(name)?.0);
        }
    }
    Err("$lowlightlift 绑定损坏，请检查原始 VMT".into())
}

enum MaterialKind<'a> {
    Native,
    Source,
    Bound(&'a str),
}

fn classify(text: &str) -> Result<MaterialKind<'_>> {
    let mut lexer = Lexer { src: text.trim_start_matches('\u{feff}'), pos: 0 };
    if !lexer.next()?.is_some_and(|(s, _)| s.eq_ignore_ascii_case("Gmod-lilToon")) {
        return Ok(MaterialKind::Native);
    }
    if lexer.take()?.0 != "{" {
        return Err("增强材质缺少左花括号".into());
    }
    let mut kind = MaterialKind::Source;
    let mut seen = false;
    while let Some((key, value, _)) = lexer.parameter()? {
        if key.eq_ignore_ascii_case("lowlightlift") {
            if seen {
                return Err("$lowlightlift 重复".into());
            }
            seen = true;
            if value.contains('|') {
                kind = MaterialKind::Bound(binding(value)?);
            }
        }
    }
    Ok(kind)
}

pub fn is_pack(path: &Path) -> bool {
    path.extension().is_some_and(|s| s.eq_ignore_ascii_case("vcs"))
        && path.file_stem().is_some_and(|s| s.to_string_lossy().starts_with("glt_"))
}

fn inspect_pack(file: &Path) -> Result<()> {
    let name = file.file_stem().and_then(|s| s.to_str()).unwrap_or("");
    let (abi, hash) = pack_name(name)?;
    println!("{}    ABI {abi}    {}", describe(abi), file.display());
    if hash != format!("{:016x}", digest(&fs::read(file)?)) {
        return Err(format!("{} 内容摘要不符，请检查文件是否损坏或被改名", file.display()).into());
    }
    Ok(())
}

fn choose(default: Option<Version>) -> Result<Version> {
    println!("源材质没有 ABI。请选择这些材质要用的光照版本，已绑定的材质保留原版。");
    println!("  1  新版 latest      2  旧版 1.1.6      3  旧版 1.1.5      Q  取消");
    if let Some(v) = default {
        println!("按回车使用 {}", v.label());
    }
    loop {
        let mut input = String::new();
        if io::stdin().read_line(&mut input)? == 0 {
            return Err("未选择版本，未生成文件".into());
        }
        match input.trim() {
            "1" | "latest" => return Ok(Version::Latest),
            "2" | "1.1.6" => return Ok(Version::V116),
            "3" | "1.1.5" => return Ok(Version::V115),
            "" if default.is_some() => return Ok(default.unwrap()),
            "q" | "Q" => return Err("已取消，未生成文件".into()),
            _ => println!("请输入 1、2、3 或 Q"),
        }
    }
}

pub fn scan(files: Vec<PathBuf>, inspect: bool, interactive: bool) -> Result<BTreeMap<Version, Vec<PathBuf>>> {
    let mut groups = BTreeMap::<Version, Vec<PathBuf>>::new();
    let mut sources = Vec::new();
    let (mut bound, mut native, mut packs) = (0, 0, 0);
    for file in files {
        if is_pack(&file) && inspect {
            inspect_pack(&file)?;
            packs += 1;
            continue;
        }
        let bytes = fs::read(&file)?;
        let text = String::from_utf8_lossy(&bytes);
        let kind = classify(&text).map_err(|e| format!("{}  {e}", file.display()))?;
        match kind {
            MaterialKind::Native => native += 1,
            MaterialKind::Source => {
                if inspect {
                    println!("未绑定 ABI    {}", file.display());
                }
                sources.push(file);
            }
            MaterialKind::Bound(abi) => {
                bound += 1;
                if inspect {
                    println!("{}    ABI {abi}    {}", describe(abi), file.display());
                } else {
                    let v = version(abi).ok_or_else(|| format!(
                        "{}  {}，ABI {abi}，无法安全重编，请保留原包或使用匹配的作者工具",
                        file.display(), describe(abi)))?;
                    groups.entry(v).or_default().push(file);
                }
            }
        }
    }
    println!("已绑定 {bound} 份，未绑定 {} 份，跳过普通材质 {native} 份", sources.len());
    if bound + sources.len() + packs == 0 {
        return Err("没有找到 Gmod-lilToon 增强材质或模型着色器包，请检查选择的目录".into());
    }
    if inspect {
        return Ok(groups);
    }
    for (v, files) in &groups {
        println!("保留 {} 版，ABI {}，共 {} 份", v.label(), v.abi(), files.len());
    }
    if !sources.is_empty() {
        let v = if interactive {
            choose(match groups.len() {
                0 => Some(Version::Latest),
                1 => groups.keys().next().copied(),
                _ => None,
            })?
        } else {
            return Err("存在未绑定 ABI 的源材质，请用 --quick 选择版本，或指定源材质的编译版本".into());
        };
        let files = groups.entry(v).or_default();
        files.extend(sources);
        files.sort();
    }
    Ok(groups)
}

pub fn run(input: &Path, inspect: bool) -> Result<()> {
    let input = input.canonicalize().map_err(|e| format!("无法打开 {}，{e}", input.display()))?;
    if input.is_file() && input.extension().is_some_and(|e| e.eq_ignore_ascii_case("vcs")) {
        return inspect_pack(&input);
    }
    let addon = input.is_dir() && input.join("materials").is_dir();
    let dir = if addon {
        input.join("materials").canonicalize()?
    } else {
        input.clone()
    };
    let root = dir.ancestors().find(|p| p.file_name().is_some_and(|s| s.eq_ignore_ascii_case("materials")));
    if !inspect && dir.is_dir() && root.is_none() {
        return Err("找不到 materials，请选择包含 materials 的模型目录或其中的材质目录".into());
    }
    let mut files = Vec::new();
    if dir.is_dir() {
        collect(&dir, &mut files, inspect)?;
        if inspect && addon && input.join("shaders/fxc").is_dir() {
            collect(&input.join("shaders/fxc"), &mut files, true)?;
        }
        files.sort();
    } else if dir.extension().is_some_and(|e| e.eq_ignore_ascii_case("vmt")) {
        files.push(dir.clone());
    } else {
        return Err("请选择模型目录、materials、材质子目录、VMT 或 VCS 文件".into());
    }
    if inspect {
        scan(files, true, false)?;
        return Ok(());
    }
    let root = root.ok_or("该 VMT 不在 materials 里，请将它放回模型材质目录再转换")?;
    let groups = scan(files, false, true)?;
    let parent = root.parent().ok_or("无法确定输出位置")?;
    let mut out = parent.join("lilToon_输出");
    let mut n = 1;
    while out.try_exists()? {
        n += 1;
        out = parent.join(format!("lilToon_输出_{n}"));
    }
    build(root, groups, &out, true)?;
    let path = out.to_string_lossy();
    println!("\n转换完成，原文件未修改。\n输出目录  {}", path.trim_start_matches(r"\\?\"));
    println!("将输出中的 materials 和 shaders 合并到发布用的模型插件，保留原贴图和模型。");
    Ok(())
}
