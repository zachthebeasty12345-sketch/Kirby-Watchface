# Background Image Asset

This watchface requires a single background image that replicates the Kirby's Dream Land Game Boy scene.

## Required File

**background.png**
- **Size:** 144x168 pixels (Pebble Classic screen dimensions)
- **Format:** 1-bit PNG (black and white only)
- **Content:** Kirby's Dream Land castle scene with UI elements

## Image Requirements

The background should replicate the attached Game Boy screenshot:

### Top Section (Game Scene)
- Castle/building architecture with decorative elements
- Kirby character on the left side
- Game world background with patterns
- Clouds and environmental details

### Bottom Section (UI Bar)
- Score display on the left: "0132300" or similar
- Health/power meter bars
- Lives counter area on the right (this will be replaced by time)

## Important Notes

1. **Leave space in bottom right corner** - The time will be displayed where the lives counter ("×06") appears
2. **Maintain Game Boy aesthetic** - Use dithering patterns typical of Game Boy graphics
3. **Black and white only** - No grayscale, just pure 1-bit black and white
4. **Exact dimensions** - Must be 144x168 pixels to fit Pebble Classic screen

## Creating the Image

You can create this image by:
1. Taking a screenshot from Kirby's Dream Land
2. Converting it to 144x168 pixels (scaling/cropping as needed)
3. Converting to 1-bit black and white PNG
4. Using dithering to preserve details

## Conversion Tools

```bash
# Using ImageMagick
convert input.png -resize 144x168! -monochrome background.png

# Or with dithering for better quality
convert input.png -resize 144x168! -dither FloydSteinberg -monochrome background.png
```

Place the finished **background.png** file in this directory before building.
