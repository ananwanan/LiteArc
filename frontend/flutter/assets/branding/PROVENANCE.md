# Application icon

`ananarchiver.png` is the original 1254 × 1254 RGBA LiteArc application artwork,
generated with the built-in `image_gen` tool, `transparent_background: true`,
and no reference images. Its blue archive container and amber zipper contain
no text or third-party branding. Platform exports resize the artwork and preserve
transparency; builds consume committed assets without image generation tools.

Current Flutter assets:

- `assets/branding/ananarchiver.png`: application and About image.
- `windows/runner/resources/app_icon.ico`: native Windows executable icon.
- `macos/Runner/Assets.xcassets/AppIcon.appiconset/`: macOS app icons.
- `assets/icons/`: original SVG UI icons and their `LICENSE.txt`.

Paths above are relative to `frontend/flutter`, except the PNG beside this file.
The historical Qt resource paths and Android exports live only in the baseline.

## Exact generation prompt

This historical prompt retains the product name used when the icon was created.

```text
Use case: logo-brand
Asset type: original AnAnArchiver application icon for Windows, Linux and macOS.
Primary request: create a distinctive, production-ready compact archive-container icon, a single blue archive box with an unmistakable simple warm amber vertical zipper/closure.
Scene/backdrop: actual transparent background, no backdrop, no tile, no floor or cast shadow outside the icon.
Subject: one compact rounded rectangular archive box/container, with a broad front face and just a small top/side facet giving restrained depth. A simple large amber zipper clasp and closure on the front, readable when reduced to 16 or 32 pixels. Prioritize a memorable strong silhouette and bold simple forms; very few details.
Style/medium: polished modern geometric app icon, mostly flat with subtle dimensional facet shading, clean edges, restrained and professional.
Composition/framing: square 1:1 canvas, centered subject occupying about 82 percent of the canvas, balanced empty transparent margin, no cropped edges.
Color palette: saturated understated blue front face, darker navy side facet, warm amber/gold closure, minimal colors and strong contrast.
Constraints: no text, no letters, no watermark; no extra objects, no clutter; entirely original design, do not resemble or copy any existing archive-app brand or icon.
Avoid: stacked books, rainbow colors, photorealistic cardboard texture, heavy gradients, glass, gloss, excessive reflections, tiny details, decorative badges, background color, checkerboard drawn into the image.
```
