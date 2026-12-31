//! A C interface to rust-fractal-core, for shim.cpp.

use config::Config;
use rug::{ops::Pow, Float};
use rust_fractal::renderer::FractalRenderer;
use std::ffi::{c_char, CStr};
use std::sync::{atomic::AtomicBool, Arc};

pub struct State {
    settings: Config,
    width: usize,
    height: usize,
    iterations: u32,
}

fn create(re: &str, im: &str, radius: &str, width: u32, height: u32, iterations: u32) -> Option<State> {
    let parse = |s: &str, bits| Some(Float::with_val(bits, Float::parse(s).ok()?));
    let bits = (-parse(radius, 64)?.log2().to_f64()).max(0.0) as u32 + 96;

    let pixel = parse(radius, bits)? * 2u32 / width.min(height);
    // The height of the image is 4/zoom, between the middles of the first and last rows
    let zoom = Float::with_val(64, 4u32 / Float::with_val(bits, &pixel * (height - 1)));
    // It needs to have an exponent
    let exponent = Float::with_val(64, zoom.log10_ref()).floor().to_f64() as i32;
    let mantissa = (zoom / Float::with_val(64, 10u32).pow(exponent)).to_f64();

    // Move its first pixel to the same point as ours. Its first row has the
    // smallest imaginary part.
    let shift_re = Float::with_val(bits, &pixel * width) / (2 * height);
    let re = parse(re, bits)? - shift_re;
    let im = parse(im, bits)? + pixel / 2u32;

    let mut settings = Config::new();
    let mut set = |key: &str, value: config::Value| settings.set(key, value).map(|_| ()).ok();
    set("image_width", (width as i64).into())?;
    set("image_height", (height as i64).into())?;
    set("real", re.to_string_radix(10, None).into())?;
    set("imag", im.to_string_radix(10, None).into())?;
    set("zoom", format!("{mantissa}E{exponent}").into())?;
    set("iterations", (iterations as i64).into())?;
    set("auto_adjust_iterations", false.into())?;
    set("show_output", false.into())?;
    // This doesn't write a file
    set("export", "gui".into())?;

    // The rest are the same as its default.toml
    set("approximation_order", 16i64.into())?;
    set("probe_sampling", 15i64.into())?;
    set("data_storage_interval", 100i64.into())?;
    set("valid_iteration_probe_multiplier", 0.01.into())?;
    set("coloring_type", "iteration".into())?;
    Some(State { settings, width: width as usize, height: height as usize, iterations })
}

/// # Safety
/// The strings must be valid. Returns null on failure.
#[no_mangle]
pub unsafe extern "C" fn rust_fractal_create(
    re: *const c_char,
    im: *const c_char,
    radius: *const c_char,
    width: u32,
    height: u32,
    iterations: u32,
) -> *mut State {
    // Start its threads
    rayon::current_num_threads();
    let text = |p| unsafe { CStr::from_ptr(p) }.to_str().unwrap_or("");
    match create(text(re), text(im), text(radius), width, height, iterations) {
        Some(state) => Box::into_raw(Box::new(state)),
        None => std::ptr::null_mut(),
    }
}

/// # Safety
/// `out` must have space for every pixel.
#[no_mangle]
pub unsafe extern "C" fn rust_fractal_render(state: *const State, out: *mut f32) {
    let state = unsafe { &*state };
    let mut renderer = FractalRenderer::new(state.settings.clone());
    renderer.render_frame(0, String::new(), Arc::new(AtomicBool::new(false)));

    let data = renderer.data_export.lock();
    let out = unsafe { std::slice::from_raw_parts_mut(out, state.width * state.height) };
    for (y, row) in out.chunks_exact_mut(state.width).enumerate() {
        let start = (state.height - 1 - y) * state.width;
        for (x, value) in row.iter_mut().enumerate() {
            let n = data.iterations[start + x];
            *value = if n >= state.iterations { 0.0 } else { n as f32 + data.smooth[start + x] };
        }
    }
}

/// # Safety
/// `state` is from rust_fractal_create.
#[no_mangle]
pub unsafe extern "C" fn rust_fractal_destroy(state: *mut State) {
    drop(unsafe { Box::from_raw(state) });
}
