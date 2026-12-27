use resvg::{tiny_skia, usvg};
use std::io::{self, Read, Write};

// One diagram per process. No file names, URLs or shell commands from Markdown.
fn main() -> Result<(), Box<dyn std::error::Error>> {
    let mut source = String::new();
    io::stdin().take(32769).read_to_string(&mut source)?;
    if source.len() > 32768 || source.trim().is_empty() {
        return Err("invalid diagram size".into());
    }
    // Match the RichEdit diagram panel, including gaps around SVG labels.
    let mut style = mermaid_rs_renderer::RenderOptions::modern();
    let (red, green, blue) = if std::env::args().nth(1).as_deref() == Some("--dark") {
        style.theme = mermaid_rs_renderer::Theme::dark();
        (32, 46, 64)
    } else {
        (237, 245, 255)
    };
    style.theme.background = format!("#{red:02x}{green:02x}{blue:02x}");
    style.theme.edge_label_background = style.theme.background.clone();
    let svg = mermaid_rs_renderer::render_strict(&source, style)?;
    let mut options = usvg::Options::default();
    options.image_href_resolver.resolve_string = Box::new(|_, _| None);
    options.image_href_resolver.resolve_data = Box::new(|_, _, _| None);
    options.fontdb_mut().load_system_fonts();
    options.fontdb_mut().set_sans_serif_family("Segoe UI");
    let tree = usvg::Tree::from_str(&svg, &options)?;
    let size = tree.size();
    let scale = 2f32.min(1440.0 / size.width()).min(2048.0 / size.height());
    let mut image = tiny_skia::Pixmap::new(
        (size.width() * scale).ceil() as u32,
        (size.height() * scale).ceil() as u32,
    )
    .ok_or("invalid diagram dimensions")?;
    image.fill(tiny_skia::Color::from_rgba8(red, green, blue, 255));
    resvg::render(
        &tree,
        tiny_skia::Transform::from_scale(scale, scale),
        &mut image.as_mut(),
    );
    io::stdout().write_all(&image.encode_png()?)?;
    Ok(())
}
