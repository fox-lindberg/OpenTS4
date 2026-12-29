//! Minimal C ABI bridge embedding `ruffle_core` + headless `ruffle_render_wgpu`
//! so OpenTS4 can execute real The Sims 4 Scaleform `.gfx` movies (rewritten to
//! standard `FWS` SWF by `src/gfx/gfx_swf_shim.cpp`) and alpha-composite the
//! rendered RGBA framebuffer over the Metal 3D viewport.

use std::any::Any;
use std::ffi::{CString, c_char, c_void};
use std::slice;
use std::sync::{Arc, Mutex, Once};

use ruffle_common::duration::FloatDuration;
use ruffle_core::backend::locale::DeterministicLocaleBackend;
use ruffle_core::backend::log::LogBackend;
use ruffle_core::context::UpdateContext;
use ruffle_core::events::{KeyCode, KeyDescriptor, LogicalKey, MouseButton, PlayerEvent};
use ruffle_core::external::{ExternalInterfaceProvider, Value};
use ruffle_core::limits::ExecutionLimit;
use ruffle_core::tag_utils::SwfMovie;
use ruffle_core::{Player, PlayerBuilder};
use ruffle_render_wgpu::backend::{
    WgpuRenderBackend, create_wgpu_instance, request_adapter_and_device,
};
use ruffle_render_wgpu::descriptors::Descriptors;
use ruffle_render_wgpu::target::TextureTarget;
use ruffle_render_wgpu::wgpu;

/// Callback invoked whenever AS3 executes `ExternalInterface.call(name, ...)`.
/// Return value kind tags: 0=Undefined, 1=Bool, 2=Number, 3=String, 4=Null, 5=Object (k=v;...), 6=Array.
pub type ExternalCallFn = Option<
    extern "C" fn(
        userdata: *mut c_void,
        name: *const c_char,
        args: *const c_char,
        out_buf: *mut c_char,
        out_cap: usize,
    ) -> u32,
>;

struct StderrLogBackend;
impl LogBackend for StderrLogBackend {
    fn avm_trace(&self, message: &str) {
        eprintln!("[Ruffle TRACE] {message}");
    }
    fn avm_warning(&self, message: &str) {
        eprintln!("[Ruffle WARN] {message}");
    }
}

// Minimal zero-dependency tracing subscriber so ruffle_core's uncaught AVM2
// exceptions (reported via tracing::error!) print straight to stderr.
struct StderrEventVisitor(String);
impl tracing::field::Visit for StderrEventVisitor {
    fn record_debug(&mut self, field: &tracing::field::Field, value: &dyn std::fmt::Debug) {
        if !self.0.is_empty() {
            self.0.push(' ');
        }
        if field.name() == "message" {
            self.0.push_str(&format!("{value:?}"));
        } else {
            self.0.push_str(&format!("{}={value:?}", field.name()));
        }
    }
}

struct StderrSubscriber;
impl tracing::Subscriber for StderrSubscriber {
    fn enabled(&self, meta: &tracing::Metadata<'_>) -> bool {
        *meta.level() <= tracing::Level::WARN
    }
    fn new_span(&self, _attrs: &tracing::span::Attributes<'_>) -> tracing::span::Id {
        tracing::span::Id::from_u64(1)
    }
    fn record(&self, _span: &tracing::span::Id, _values: &tracing::span::Record<'_>) {}
    fn record_follows_from(&self, _span: &tracing::span::Id, _follows: &tracing::span::Id) {}
    fn event(&self, event: &tracing::Event<'_>) {
        let mut vis = StderrEventVisitor(String::new());
        event.record(&mut vis);
        let meta = event.metadata();
        if *meta.level() <= tracing::Level::ERROR {
            eprintln!("[Ruffle ERROR {}] {}", meta.target(), vis.0);
        } else if meta.target().starts_with("ruffle_core::avm") || meta.target().starts_with("avm") {
            eprintln!("[Ruffle WARN {}] {}", meta.target(), vis.0);
        }
    }
    fn enter(&self, _span: &tracing::span::Id) {}
    fn exit(&self, _span: &tracing::span::Id) {}
}

fn ensure_tracing_installed() {
    static INIT: Once = Once::new();
    INIT.call_once(|| {
        let _ = tracing::subscriber::set_global_default(StderrSubscriber);
    });
}

struct BridgeExternalProvider {
    cb: ExternalCallFn,
    userdata: usize, // Stored as usize so provider stays Send + Sync cleanly
}

impl ExternalInterfaceProvider for BridgeExternalProvider {
    fn call_method(&self, _context: &mut UpdateContext<'_>, name: &str, args: &[Value]) -> Value {
        let joined = args
            .iter()
            .map(|v| match v {
                Value::String(s) => s.clone(),
                Value::Number(n) => n.to_string(),
                Value::Bool(b) => b.to_string(),
                Value::Null => "null".to_string(),
                Value::Undefined => "".to_string(),
                other => format!("{other:?}"),
            })
            .collect::<Vec<_>>()
            .join("\t");
        if let Some(cb) = self.cb {
            if let (Ok(cn), Ok(ca)) = (CString::new(name), CString::new(joined.as_str())) {
                let mut out_buf = [0u8; 4096];
                let kind = cb(
                    self.userdata as *mut c_void,
                    cn.as_ptr(),
                    ca.as_ptr(),
                    out_buf.as_mut_ptr() as *mut c_char,
                    out_buf.len(),
                );
                let len = out_buf.iter().position(|&b| b == 0).unwrap_or(out_buf.len());
                let text = String::from_utf8_lossy(&out_buf[..len]).to_string();
                return match kind {
                    1 => Value::Bool(text == "true" || text == "1"),
                    2 => Value::Number(text.parse::<f64>().unwrap_or(0.0)),
                    3 => Value::String(text),
                    4 => Value::Null,
                    5 => {
                        let mut map = std::collections::BTreeMap::new();
                        for pair in text.split(';') {
                            if let Some((k, v)) = pair.split_once('=') {
                                let val = if v == "true" {
                                    Value::Bool(true)
                                } else if v == "false" {
                                    Value::Bool(false)
                                } else if let Ok(n) = v.parse::<f64>() {
                                    Value::Number(n)
                                } else {
                                    Value::String(v.to_string())
                                };
                                map.insert(k.to_string(), val);
                            }
                        }
                        Value::Object(map)
                    }
                    6 => {
                        if text.is_empty() {
                            Value::List(Vec::new())
                        } else {
                            let items = text
                                .split('\t')
                                .map(|s| Value::String(s.to_string()))
                                .collect();
                            Value::List(items)
                        }
                    }
                    _ => Value::Undefined,
                };
            }
        } else {
            println!("[Ruffle EI] {name}({joined})");
        }
        Value::Undefined
    }

    fn on_callback_available(&self, _name: &str) {}
    fn get_id(&self) -> Option<String> {
        Some("opents4".to_string())
    }
}

pub struct OpenTs4RuffleHost {
    descriptors: Arc<Descriptors>,
    width: u32,
    height: u32,
    ext_cb: ExternalCallFn,
    ext_userdata: usize,
    player: Option<Arc<Mutex<Player>>>,
}

#[unsafe(no_mangle)]
pub extern "C" fn opents4_ruffle_create(
    width: u32,
    height: u32,
    ext_cb: ExternalCallFn,
    ext_userdata: *mut c_void,
) -> *mut OpenTs4RuffleHost {
    ensure_tracing_installed();
    let w = width.max(1);
    let h = height.max(1);
    let instance = create_wgpu_instance(
        wgpu::Backends::all(),
        wgpu::BackendOptions::default(),
        None,
    );
    let Ok((adapter, device, queue)) = futures::executor::block_on(request_adapter_and_device(
        wgpu::Backends::all(),
        &instance,
        None,
        wgpu::PowerPreference::HighPerformance,
    )) else {
        eprintln!("[opents4_ruffle] Failed to acquire headless wgpu device");
        return std::ptr::null_mut();
    };
    let descriptors = Arc::new(Descriptors::new(instance, adapter, device, queue));
    let host = Box::new(OpenTs4RuffleHost {
        descriptors,
        width: w,
        height: h,
        ext_cb,
        ext_userdata: ext_userdata as usize,
        player: None,
    });
    Box::into_raw(host)
}

#[unsafe(no_mangle)]
pub extern "C" fn opents4_ruffle_load_swf(
    host_ptr: *mut OpenTs4RuffleHost,
    swf_bytes: *const u8,
    swf_len: usize,
) -> bool {
    if host_ptr.is_null() || swf_bytes.is_null() || swf_len < 8 {
        return false;
    }
    let host = unsafe { &mut *host_ptr };
    let data = unsafe { slice::from_raw_parts(swf_bytes, swf_len) };
    let Ok(movie) = SwfMovie::from_data(data, "file:///UI.package/movie.swf".to_string(), None, None)
    else {
        eprintln!("[opents4_ruffle] SwfMovie::from_data failed ({swf_len} bytes)");
        return false;
    };
    let Ok(target) = TextureTarget::new(&host.descriptors.device, (host.width, host.height)) else {
        eprintln!("[opents4_ruffle] TextureTarget::new failed");
        return false;
    };
    let Ok(renderer) = WgpuRenderBackend::new(host.descriptors.clone(), target) else {
        eprintln!("[opents4_ruffle] WgpuRenderBackend::new failed");
        return false;
    };
    let player = PlayerBuilder::new()
        .with_renderer(renderer)
        .with_locale(DeterministicLocaleBackend::default())
        .with_log(StderrLogBackend)
        .with_external_interface(Box::new(BridgeExternalProvider {
            cb: host.ext_cb,
            userdata: host.ext_userdata,
        }))
        .with_movie(movie)
        .with_viewport_dimensions(host.width, host.height, 1.0)
        .with_letterbox(ruffle_core::config::Letterbox::Off)
        .build();
    // Transparent stage background (alpha = 0) so Metal 3D world shows through.
    {
        let mut p = player.lock().unwrap();
        p.set_background_color(Some(ruffle_core::Color::from_rgba(0x0000_0000)));
        p.set_is_playing(true);
        let _ = p.preload(&mut ExecutionLimit::none());
    }
    host.player = Some(player);
    true
}

#[unsafe(no_mangle)]
pub extern "C" fn opents4_ruffle_tick(host_ptr: *mut OpenTs4RuffleHost, dt_ms: f64) {
    if host_ptr.is_null() {
        return;
    }
    let host = unsafe { &mut *host_ptr };
    if let Some(player) = &host.player {
        let mut p = player.lock().unwrap();
        p.set_background_color(Some(ruffle_core::Color::from_rgba(0x0000_0000)));
        p.tick(FloatDuration::from_millis(dt_ms));
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn opents4_ruffle_render_rgba(
    host_ptr: *mut OpenTs4RuffleHost,
    out_rgba: *mut u8,
    out_len: usize,
) -> bool {
    if host_ptr.is_null() || out_rgba.is_null() {
        return false;
    }
    let host = unsafe { &mut *host_ptr };
    let needed = (host.width as usize) * (host.height as usize) * 4;
    if out_len < needed {
        return false;
    }
    let Some(player) = &host.player else {
        return false;
    };
    let mut p = player.lock().unwrap();
    p.render();
    let Some(renderer) =
        <dyn Any>::downcast_mut::<WgpuRenderBackend<TextureTarget>>(p.renderer_mut())
    else {
        return false;
    };
    let Some(img) = renderer.capture_frame() else {
        return false;
    };
    let raw = img.as_raw();
    if raw.len() != needed {
        return false;
    }
    let dst = unsafe { slice::from_raw_parts_mut(out_rgba, needed) };
    dst.copy_from_slice(raw);
    true
}

#[unsafe(no_mangle)]
pub extern "C" fn opents4_ruffle_send_mouse(
    host_ptr: *mut OpenTs4RuffleHost,
    kind: u32, // 0=move, 1=down, 2=up
    x: f64,
    y: f64,
    button: u32,
) {
    if host_ptr.is_null() {
        return;
    }
    let host = unsafe { &mut *host_ptr };
    let Some(player) = &host.player else {
        return;
    };
    let btn = match button {
        2 => MouseButton::Right,
        3 => MouseButton::Middle,
        _ => MouseButton::Left,
    };
    let ev = match kind {
        0 => PlayerEvent::MouseMove { x, y },
        1 => PlayerEvent::MouseDown {
            x,
            y,
            button: btn,
            index: None,
        },
        _ => PlayerEvent::MouseUp { x, y, button: btn },
    };
    let _ = player.lock().unwrap().handle_event(ev);
}

#[unsafe(no_mangle)]
pub extern "C" fn opents4_ruffle_send_key(
    host_ptr: *mut OpenTs4RuffleHost,
    kind: u32, // 0=down, 1=up
    key_code: u32,
) {
    if host_ptr.is_null() {
        return;
    }
    let host = unsafe { &mut *host_ptr };
    let Some(player) = &host.player else {
        return;
    };
    let logical_key = match key_code {
        13 => LogicalKey::Named(ruffle_core::events::NamedKey::Enter),
        27 => LogicalKey::Named(ruffle_core::events::NamedKey::Escape),
        9 => LogicalKey::Named(ruffle_core::events::NamedKey::Tab),
        8 => LogicalKey::Named(ruffle_core::events::NamedKey::Backspace),
        32 => LogicalKey::Character(' '),
        c if (33..=126).contains(&c) => {
            LogicalKey::Character(char::from_u32(c).unwrap_or('\0'))
        }
        _ => LogicalKey::Unknown,
    };
    let kd = KeyDescriptor {
        physical_key: ruffle_core::events::PhysicalKey::Unknown,
        logical_key,
        key_location: ruffle_core::events::KeyLocation::Standard,
    };
    let _ = KeyCode::UNKNOWN;
    let ev = if kind == 0 {
        PlayerEvent::KeyDown { key: kd }
    } else {
        PlayerEvent::KeyUp { key: kd }
    };
    let _ = player.lock().unwrap().handle_event(ev);
}

#[unsafe(no_mangle)]
pub extern "C" fn opents4_ruffle_send_ui_message(
    host_ptr: *mut OpenTs4RuffleHost,
    msg_name: *const c_char,
    kv_pairs: *const c_char,
) -> bool {
    if host_ptr.is_null() || msg_name.is_null() {
        return false;
    }
    let host = unsafe { &mut *host_ptr };
    let Some(player) = &host.player else {
        return false;
    };
    let name = unsafe { std::ffi::CStr::from_ptr(msg_name) }
        .to_string_lossy()
        .to_string();
    let kv = if kv_pairs.is_null() {
        String::new()
    } else {
        unsafe { std::ffi::CStr::from_ptr(kv_pairs) }
            .to_string_lossy()
            .to_string()
    };
    let mut map = std::collections::BTreeMap::new();
    for pair in kv.split(';') {
        if let Some((k, v)) = pair.split_once('=') {
            let val = if v == "true" {
                Value::Bool(true)
            } else if v == "false" {
                Value::Bool(false)
            } else if let Ok(n) = v.parse::<f64>() {
                Value::Number(n)
            } else {
                Value::String(v.to_string())
            };
            map.insert(k.to_string(), val);
        }
    }
    let mut p = player.lock().unwrap();
    let _ = p.call_internal_interface(
        "OpenTS4.SendUIMessage",
        [Value::String(name), Value::Object(map)],
    );
    true
}

// Tiny zero-dependency JSON parser converting nested Objects/Arrays/primitives
// into `ruffle_core::external::Value` for structured UI messages (e.g. HandleListSaveSlots).
fn parse_json_value(bytes: &[u8], pos: &mut usize) -> Option<Value> {
    while *pos < bytes.len() && bytes[*pos].is_ascii_whitespace() {
        *pos += 1;
    }
    let &b = bytes.get(*pos)?;
    match b {
        b'{' => {
            *pos += 1;
            let mut map = std::collections::BTreeMap::new();
            loop {
                while *pos < bytes.len() && bytes[*pos].is_ascii_whitespace() { *pos += 1; }
                if bytes.get(*pos) == Some(&b'}') { *pos += 1; return Some(Value::Object(map)); }
                let Value::String(key) = parse_json_string(bytes, pos)? else { return None; };
                while *pos < bytes.len() && bytes[*pos].is_ascii_whitespace() { *pos += 1; }
                if bytes.get(*pos) != Some(&b':') { return None; }
                *pos += 1;
                let val = parse_json_value(bytes, pos)?;
                map.insert(key, val);
                while *pos < bytes.len() && bytes[*pos].is_ascii_whitespace() { *pos += 1; }
                if bytes.get(*pos) == Some(&b',') { *pos += 1; }
            }
        }
        b'[' => {
            *pos += 1;
            let mut list = Vec::new();
            loop {
                while *pos < bytes.len() && bytes[*pos].is_ascii_whitespace() { *pos += 1; }
                if bytes.get(*pos) == Some(&b']') { *pos += 1; return Some(Value::List(list)); }
                list.push(parse_json_value(bytes, pos)?);
                while *pos < bytes.len() && bytes[*pos].is_ascii_whitespace() { *pos += 1; }
                if bytes.get(*pos) == Some(&b',') { *pos += 1; }
            }
        }
        b'"' => parse_json_string(bytes, pos),
        b't' if bytes[*pos..].starts_with(b"true") => { *pos += 4; Some(Value::Bool(true)) }
        b'f' if bytes[*pos..].starts_with(b"false") => { *pos += 5; Some(Value::Bool(false)) }
        b'n' if bytes[*pos..].starts_with(b"null") => { *pos += 4; Some(Value::Null) }
        b'-' | b'0'..=b'9' => {
            let start = *pos;
            while *pos < bytes.len() && matches!(bytes[*pos], b'-' | b'+' | b'.' | b'e' | b'E' | b'0'..=b'9') {
                *pos += 1;
            }
            let s = std::str::from_utf8(&bytes[start..*pos]).ok()?;
            Some(Value::Number(s.parse::<f64>().ok()?))
        }
        _ => None,
    }
}

fn parse_json_string(bytes: &[u8], pos: &mut usize) -> Option<Value> {
    if bytes.get(*pos) != Some(&b'"') { return None; }
    *pos += 1;
    let mut out = String::new();
    while *pos < bytes.len() {
        let b = bytes[*pos];
        *pos += 1;
        if b == b'"' { return Some(Value::String(out)); }
        if b == b'\\' && *pos < bytes.len() {
            let esc = bytes[*pos];
            *pos += 1;
            match esc {
                b'"' => out.push('"'),
                b'\\' => out.push('\\'),
                b'n' => out.push('\n'),
                b't' => out.push('\t'),
                other => out.push(other as char),
            }
        } else {
            out.push(b as char);
        }
    }
    None
}

#[unsafe(no_mangle)]
pub extern "C" fn opents4_ruffle_send_ui_message_json(
    host_ptr: *mut OpenTs4RuffleHost,
    msg_name: *const c_char,
    json_payload: *const c_char,
) -> bool {
    if host_ptr.is_null() || msg_name.is_null() || json_payload.is_null() {
        return false;
    }
    let host = unsafe { &mut *host_ptr };
    let Some(player) = &host.player else {
        return false;
    };
    let name = unsafe { std::ffi::CStr::from_ptr(msg_name) }.to_string_lossy().to_string();
    let json = unsafe { std::ffi::CStr::from_ptr(json_payload) }.to_string_lossy();
    let mut pos = 0usize;
    let Some(val) = parse_json_value(json.as_bytes(), &mut pos) else {
        return false;
    };
    let mut p = player.lock().unwrap();
    let res = p.call_internal_interface("OpenTS4.SendUIMessage", [Value::String(name), val]);
    matches!(res, Value::Bool(true))
}

#[unsafe(no_mangle)]
pub extern "C" fn opents4_ruffle_destroy(host_ptr: *mut OpenTs4RuffleHost) {
    if !host_ptr.is_null() {
        unsafe {
            drop(Box::from_raw(host_ptr));
        }
    }
}
