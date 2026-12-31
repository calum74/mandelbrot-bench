//! A C interface to fracst-core, for shim.cpp.

use fracst_core::{FloatExp, Frame, Progress, Renderer, Settings, View};
use std::ffi::{CStr, c_char};

pub struct State {
    view: View,
    settings: Settings,
    renderer: Renderer,
}

fn create(re: &str, im: &str, radius: &str, width: u32, height: u32, iterations: u64) -> Option<State> {
    // Its zoom is relative to a height of 4, and the radius is to the nearest edge
    let radius = FloatExp::parse(radius)?;
    let vertical = radius * FloatExp::from(height as f64 / width.min(height) as f64);
    let zoom = FloatExp::from(2.0) / vertical;
    // Parse using enough precision for the zoom
    let limbs = View::limbs_for(zoom, height.max(4096));
    let mut view = View {
        re: fracst_core::Fixed::parse(re, limbs)?,
        im: fracst_core::Fixed::parse(im, limbs)?,
        zoom,
        maxiter: iterations,
        imag_down: false,
    };
    // It samples the middle of each pixel, but the other libraries use the corner
    view.translate_pixels(-0.5, 0.5, height);
    // The iterations are fixed by default
    let settings = Settings { width, height, reuse_reference: false, ..Settings::default() };
    Some(State { view, settings, renderer: Renderer::new() })
}

/// # Safety
/// The strings must be valid. Returns null on failure.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn fracst_create(
    re: *const c_char,
    im: *const c_char,
    radius: *const c_char,
    width: u32,
    height: u32,
    iterations: u64,
) -> *mut State {
    let text = |p| unsafe { CStr::from_ptr(p) }.to_str().unwrap_or("");
    match create(text(re), text(im), text(radius), width, height, iterations) {
        Some(state) => Box::into_raw(Box::new(state)),
        None => std::ptr::null_mut(),
    }
}

/// # Safety
/// `out` must have space for every pixel. Returns whether it succeeded.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn fracst_render(state: *mut State, out: *mut f32) -> bool {
    let state = unsafe { &mut *state };
    // This includes the table, which `reuse_reference` doesn't control
    state.renderer.clear_cache();
    let frame: Option<Frame> = state.renderer.render(&state.view, &state.settings, &Progress::default());
    let Some(frame) = frame else { return false };
    let out = unsafe { std::slice::from_raw_parts_mut(out, frame.n.len()) };
    for (i, value) in out.iter_mut().enumerate() {
        *value = frame.mu(i).unwrap_or(0.0) as f32;
    }
    true
}

/// # Safety
/// `state` is from fracst_create.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn fracst_destroy(state: *mut State) {
    drop(unsafe { Box::from_raw(state) });
}
