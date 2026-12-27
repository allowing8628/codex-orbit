# Artwork and data credits

[MITNC-1.0](LICENSE) covers Orbit's original code, shaders, procedural galaxy and solar artwork, and the galaxy icon. The third-party inputs below retain their respective terms. They are not relicensed under MITNC. These notices also apply to the embedded resources and the rendered examples in the documentation. Please keep the notices with redistributed copies.

## Earth in daylight and clouds

**Earth Day Map** (`2k_earth_daymap.jpg`) and **Earth Clouds** (`8k_earth_clouds.jpg`) by [Solar System Scope / INOVE](https://www.solarsystemscope.com/textures/), based on NASA imagery. Licensed under [Creative Commons Attribution 4.0 International](https://creativecommons.org/licenses/by/4.0/).

Orbit resamples the maps to 2048 × 1024, packs the daytime channels with a separate night-light mask in `assets/terra.png` and converts cloud cover into a grayscale map in `assets/clouds.png`. The renderer animates, recolors and lights the maps. The adapted Solar System Scope material remains available under CC BY 4.0, including for commercial reuse under that license.

## Earth at night

**Black Marble 2016** (`BlackMarble_2016_01deg.jpg`), [NASA Earth Observatory, Earth at Night](https://science.nasa.gov/earth/earth-observatory/earth-at-night/maps/). Image by Joshua Stevens using Suomi NPP VIIRS data from Miguel Román, NASA Goddard Space Flight Center. [Project credits](https://science.nasa.gov/earth/earth-observatory/night-light-maps-open-up-new-applications-90008/).

Orbit extracts relative light intensity from the red and blue channels and stores it in the alpha channel of `assets/terra.png`. City lights are tinted and blended into the night side at runtime.

## Moon

**CGI Moon Kit**, 2025 color map (`lroc_color_2k.jpg`), [NASA's Scientific Visualization Studio](https://science.nasa.gov/svs/cgi-moon-kit/). Visualization by Ernie Wright (USRA), science by Noah Petro (NASA/GSFC), using LRO LROC (Arizona State University) and LOLA data.

Orbit converts the color map to luminance and packs estimated gradients and local contrast into `assets/luna.png`. The simulated relief is a shading effect. It is unsuitable for terrain measurements.

## Usage

See [NASA's Images and Media Guidelines](https://www.nasa.gov/nasa-brand-center/images-and-media/) for reuse of NASA material. No endorsement by NASA, Solar System Scope, OpenAI or any other organization is implied.
