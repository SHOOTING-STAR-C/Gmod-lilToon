use super::{Lexer, Result};
use std::{collections::BTreeMap, fs, path::Path};

const TABLE: &str = include_str!("../../src/native/material/packed_fields.inc");

struct Group<'a> {
    carrier: String,
    scalar: &'a str,
    default: &'a str,
    fields: Vec<Vec<&'a str>>,
}
fn groups() -> Vec<Group<'static>> {
    let mut groups = Vec::new();
    for line in TABLE.lines().map(str::trim) {
        if let Some(args) = line
            .strip_prefix("P0_GROUP(")
            .and_then(|s| s.strip_suffix(')'))
        {
            let a: Vec<_> = args.split(',').map(str::trim).collect();
            groups.push(Group {
                carrier: format!("${}", a[1].to_lowercase()),
                scalar: a[2],
                default: a[3],
                fields: vec![],
            });
        } else if let Some(args) = line
            .strip_prefix("P0_FIELD(")
            .and_then(|s| s.strip_suffix(')'))
        {
            groups
                .last_mut()
                .unwrap()
                .fields
                .push(args.split(',').map(str::trim).collect());
        }
    }
    groups
}

// The author format is a flat object of ASCII property names and numeric scalars or arrays.
struct Json<'a>(&'a str);
impl<'a> Json<'a> {
    fn eat(&mut self, c: char) -> bool {
        self.0 = self.0.trim_start_matches([' ', '\t', '\r', '\n']);
        if let Some(rest) = self.0.strip_prefix(c) {
            self.0 = rest;
            true
        } else {
            false
        }
    }
    fn require(&mut self, c: char) -> Result<()> {
        if self.eat(c) {
            Ok(())
        } else {
            Err(format!("expected {c}").into())
        }
    }
    fn key(&mut self) -> Result<&'a str> {
        self.require('"')?;
        let (key, rest) = self.0.split_once('"').ok_or("unterminated key")?;
        self.0 = rest;
        self.require(':')?;
        Ok(key)
    }
    fn number(&mut self) -> Result<String> {
        self.0 = self.0.trim_start_matches([' ', '\t', '\r', '\n']);
        let end = self
            .0
            .find(|c: char| !("0123456789eE+-.".contains(c)))
            .unwrap_or(self.0.len());
        let (raw, rest) = self.0.split_at(end);
        self.0 = rest;
        let whole = raw
            .trim_start_matches('-')
            .split(['.', 'e', 'E'])
            .next()
            .unwrap();
        if whole.is_empty()
            || !whole.bytes().all(|b| b.is_ascii_digit())
            || (whole.len() > 1 && whole.starts_with('0'))
            || raw
                .split_once('.')
                .is_some_and(|(_, s)| !s.as_bytes().first().is_some_and(u8::is_ascii_digit))
        {
            return Err(format!("invalid JSON number {raw}").into());
        }
        let x: f64 = raw.parse()?;
        if !bounded(x, 'f') {
            return Err(format!("invalid f component {raw}").into());
        }
        // Python's json.loads turns "-0" into integer 0 but "-0.0" into float -0.0.
        if x == 0.0 && !raw.bytes().any(|b| matches!(b, b'.' | b'e' | b'E')) {
            return Ok("0".into());
        }
        Ok(format_number(x))
    }
}
// Match Python's format(float(x), ".9g") so both packers emit the same carrier text.
fn format_number(x: f64) -> String {
    if x == 0.0 {
        return if x.is_sign_negative() { "-0".into() } else { "0".into() };
    }
    let sci = format!("{:.8e}", x);
    let (mantissa, exponent) = sci.split_once('e').unwrap();
    let exp: i32 = exponent.parse().unwrap();
    if exp < -4 || exp >= 9 {
        let mantissa = mantissa.trim_end_matches('0').trim_end_matches('.');
        format!(
            "{}e{}{:02}",
            mantissa,
            if exp < 0 { '-' } else { '+' },
            exp.abs()
        )
    } else {
        let decimals = (8 - exp).max(0) as usize;
        let mut fixed = format!("{:.*}", decimals, x);
        if fixed.contains('.') {
            while fixed.ends_with('0') {
                fixed.pop();
            }
            if fixed.ends_with('.') {
                fixed.pop();
            }
        }
        fixed
    }
}
// Same finite float32 bounds as tools/lib/packed.py scalar().
fn bounded(x: f64, kind: char) -> bool {
    if !(-3.40282346e38..=3.40282346e38).contains(&x)
        || (x != 0.0 && x.abs() < 1.40129846e-45)
    {
        return false;
    }
    match kind {
        'f' => true,
        'n' => x >= 0.,
        'p' => x > 0.,
        'u' => (0.0..=1.).contains(&x),
        's' => (-1.0..=1.).contains(&x),
        'm' => [0., 1., 14., 15.].contains(&x),
        _ => {
            x.fract() == 0.
                && x >= 0.
                && x <= match kind {
                    'b' => 1.,
                    't' => 2.,
                    'o' => 4.,
                    'z' => 8.,
                    'l' => 10.,
                    'r' => 255.,
                    _ => -1.,
                }
        }
    }
}
fn numeric(raw: &str, kind: char) -> Result<()> {
    let x: f64 = raw.parse()?;
    let mantissa = raw.split(['e', 'E']).next().unwrap();
    let underflow = x == 0.0 && mantissa.bytes().any(|b| (b'1'..=b'9').contains(&b));
    if bounded(x, kind) && !underflow {
        Ok(())
    } else {
        Err(format!("invalid {kind} component {raw}").into())
    }
}
type Values = BTreeMap<String, (bool, Vec<String>)>;
fn limits(v: &Values) -> Result<()> {
    let value = |key: &str| {
        v.get(key)
            .and_then(|(_, xs)| xs.first()?.parse::<f64>().ok())
    };
    if matches!((value("_LightMinLimit"),value("_LightMaxLimit")), (Some(a),Some(b)) if a>b) {
        return Err("inverted light limits".into());
    }
    for key in [
        "_DstBlend",
        "_DstBlendAlpha",
        "_PreDstBlend",
        "_PreDstBlendAlpha",
    ] {
        if value(key) == Some(9.) {
            return Err(format!("invalid destination blend in {key}").into());
        }
    }
    Ok(())
}
pub(super) fn pack(text: &str) -> Result<String> {
    let mut j = Json(text);
    let mut values = Values::new();
    j.require('{')?;
    if !j.eat('}') {
        loop {
            let key = j.key()?;
            let array = j.eat('[');
            let mut xs = vec![j.number()?];
            if array {
                while j.eat(',') {
                    xs.push(j.number()?)
                }
                j.require(']')?;
            }
            if values.insert(key.into(), (array, xs)).is_some() {
                return Err(format!("duplicate {key}").into());
            }
            if j.eat('}') {
                break;
            }
            j.require(',')?;
        }
    }
    if !j.0.trim().is_empty() {
        return Err("trailing JSON".into());
    }
    limits(&values)?;
    let mut lines = vec![];
    for g in groups() {
        let base = values.remove(g.scalar);
        let mut tags = vec![];
        for f in g.fields {
            let keys: Vec<_> = f[1].split('+').collect();
            if !keys.iter().any(|k| values.contains_key(*k)) {
                continue;
            }
            let mut parts = vec![];
            for (i, key) in keys.iter().enumerate() {
                let (array, xs) = values
                    .remove(*key)
                    .unwrap_or_else(|| (false, vec![f[3 + i].trim_end_matches('f').into()]));
                let vector = keys.len() == 1 && f[2].len() > 1;
                if array != vector || xs.len() != if vector { f[2].len() } else { 1 } {
                    return Err(format!("wrong dimensions for {key}").into());
                }
                parts.extend(xs);
            }
            for (x, k) in parts.iter().zip(f[2].chars()) {
                numeric(x, k)?
            }
            tags.push(format!("{}={}", f[0], parts.join(",")));
        }
        if tags.is_empty() && base.is_none() {
            continue;
        }
        let mut s = match base {
            Some((false, v)) => v[0].clone(),
            None => g.default.into(),
            _ => return Err(format!("expected scalar {}", g.scalar).into()),
        };
        if !tags.is_empty() {
            s.push_str("|v2|");
            s.push_str(&tags.join("|"))
        }
        if s.len() > 511 {
            return Err(format!("{} exceeds 511 bytes", g.carrier).into());
        }
        lines.push(format!("\x22{}\x22 \x22{s}\x22", g.carrier));
    }
    if let Some(key) = values.keys().next() {
        return Err(format!("unknown property {key}").into());
    }
    Ok(lines.join("\n"))
}
fn decode(text: &str) -> Result<String> {
    let mut lexer = Lexer { src: text, pos: 0 };
    let groups = groups();
    let mut values = Values::new();
    while let Some((key, _)) = lexer.next()? {
        let g = groups
            .iter()
            .find(|g| g.carrier.eq_ignore_ascii_case(key))
            .ok_or_else(|| format!("unknown carrier {key}"))?;
        let raw = lexer.take()?.0;
        if raw.len() > 511 {
            return Err("carrier exceeds 511 bytes".into());
        }
        let mut pieces = raw.split('|');
        let base = pieces.next().unwrap();
        let canon = |x: &str, k| -> Result<String> {
            if x.starts_with('+') {
                return Err("invalid numeric prefix".into());
            }
            numeric(x, k)?;
            Ok(format_number(x.parse()?))
        };
        if values
            .insert(g.scalar.into(), (false, vec![canon(base, 'f')?]))
            .is_some()
        {
            return Err(format!("duplicate {key}").into());
        }
        if let Some(version) = pieces.next() {
            if !(version == "v2" || version == "v1" && g.scalar == "_OutlineZBias")
                || pieces.clone().next().is_none()
            {
                return Err("invalid extension".into());
            }
        }
        for pair in pieces {
            let (tag, raw) = pair.split_once('=').ok_or("expected tag=value")?;
            let f = g
                .fields
                .iter()
                .find(|f| f[0] == tag)
                .ok_or_else(|| format!("unknown {key} field {tag}"))?;
            let parts: Vec<_> = raw.split(',').collect();
            if parts.len() != f[2].len() {
                return Err(format!("wrong component count for {tag}").into());
            }
            let mut xs = vec![];
            for (x, k) in parts.iter().zip(f[2].chars()) {
                xs.push(canon(x, k)?)
            }
            let keys: Vec<_> = f[1].split('+').collect();
            for (i, key) in keys.iter().enumerate() {
                let v = if keys.len() == 1 {
                    xs.clone()
                } else {
                    vec![xs[i].clone()]
                };
                if values.insert((*key).into(), (v.len() > 1, v)).is_some() {
                    return Err(format!("duplicate field {tag} in {key}").into());
                }
            }
        }
    }
    limits(&values)?;
    let fields: Vec<_> = values
        .into_iter()
        .map(|(key, (array, xs))| {
            let s = xs.join(", ");
            format!(
                "  \x22{key}\x22: {}",
                if array { format!("[{s}]") } else { s }
            )
        })
        .collect();
    Ok(format!("{{\n{}\n}}", fields.join(",\n")))
}
pub fn command(mode: &Path, path: &Path) -> Result<()> {
    let text = fs::read_to_string(path)?;
    let text = text.trim_start_matches('\u{feff}');
    let result = if mode == Path::new("pack") {
        pack(text)
    } else {
        decode(text)
    };
    let output = result.map_err(|e| format!("{}: {e}", path.display()))?;
    if !output.is_empty() {
        println!("{output}");
    }
    Ok(())
}
