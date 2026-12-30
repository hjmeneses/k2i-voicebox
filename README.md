# K2I Voice Box

*[English below](#english)*

Fuente para OBS Studio con la **caja de voz de un auto parlante de los 80**: tres columnas de LEDs que suben y bajan con tu voz, sobre un panel de acrílico ahumado con scanlines y curvatura CRT, e indicadores **NORMAL / AUTO / PURSUIT**.

Escucha directamente una fuente de audio (tu micrófono): no hace falta ningún otro plugin.

![Caja de voz en modo demo: tres columnas de LEDs rojos y el indicador AUTO encendido](images/voicebox.png)

- **Fuente de audio:** el micrófono que mueve los LEDs.
- **Piso de ruido** (dB): lo que suene por debajo deja los LEDs apagados.
- **Sensibilidad:** qué tanto suben los LEDs con tu voz.
- **Caída** (ms): cuánto tardan en bajar después de un sonido, como un vúmetro. Suben rápido siempre.
- **Simular voz (modo demo):** habla sola, sin micrófono, con su propia velocidad.
- **Modo activo** y **mostrar indicadores**. Con atajos de teclado (Ajustes → Atajos, bajo el nombre de la fuente) cambias entre NORMAL, AUTO, PURSUIT y ningún modo en vivo. Cada botón lleva su nombre escrito.
- **Color de los LEDs** (rojo KITT por defecto, ámbar para KARR), **escala**, **brillo**, **scanlines**, **curvatura CRT** y **opacidad del panel** (0 deja solo los LEDs, sobre transparente).

También existe como shader para obs-shaderfilter en [Schnusky Retro TV](https://github.com/hjmeneses/schnusky-retro-tv), si no quieres instalar un plugin.

**Estado:** versión 0.1.3, compilada para OBS 33. Probada en Windows y en Ubuntu 26.04 (WSL); el paquete de macOS sale del mismo código pero no se ha probado.

## Descarga e instalación

Descarga el último [release](https://github.com/hjmeneses/k2i-voicebox/releases/latest) (compilado para OBS 33):

- **Windows:** con OBS cerrado, descomprime el `.zip` en `C:\ProgramData\obs-studio\plugins`.
- **Ubuntu:** `sudo apt install ./k2i-voicebox-<versión>-x86_64-linux-gnu.deb`.
- **macOS:** instala el `.pkg`.

En una escena: **+ → Caja de voz K2I**. Desmarca **Simular voz** y elige tu micrófono.

## Compilar

Requiere CMake 3.28+ y Visual Studio 2022 con C++.

```powershell
cmake --preset windows-x64
cmake --build --preset windows-x64
cmake --install build_x64 --config RelWithDebInfo --prefix release
```

## macOS y Linux

El plugin se compila en CI para macOS y Ubuntu con cada cambio. Además, su efecto de GPU (`data/effects/voicebox.effect`) se revisó sin abrir OBS con la misma traducción a GLSL que hace OBS en macOS y Linux, compilando el resultado con glslang (el compilador de referencia de OpenGL), y con el compilador de Direct3D: compila en los dos. También se probó en OBS 33 real. El efecto carga sin errores en OpenGL y en Direct3D en Windows, y en OpenGL con Mesa en Ubuntu 26.04 (WSL). En ese Ubuntu el plugin se instaló con el `.deb` de la release, OBS lo cargó y en las capturas se ven las barras y las luces. Falta probarlo en una Mac; si algo se ve distinto ahí, abre un issue.

En Linux, el `.deb` instala en `/usr`, donde busca plugins el OBS del PPA de Ubuntu (`ppa:obsproject/obs-studio`). El `.deb` de OBS que se publica en GitHub instala en `/usr/local` y no busca en `/usr`. Con ese OBS, enlaza `/usr/lib/x86_64-linux-gnu/obs-modules/plugins/k2i-voicebox.so` en `/usr/local/lib/x86_64-linux-gnu/obs-modules/plugins/` y `/usr/share/obs/obs-modules/plugins/k2i-voicebox` en `/usr/local/share/obs/obs-modules/plugins/`.

> **Nota:** hasta la versión 0.1.2, el `.deb` usa la carpeta anterior de OBS: en esas rutas, cambia `obs-modules/plugins` por `obs-plugins`. Las versiones siguientes usan la carpeta nueva y piden OBS 33 o más nuevo.

## Transparencia y uso de IA

Siguiendo las [directrices de recursos de OBS](https://obsproject.com/forum/resources/) y la [política de IA de OBS Studio](https://github.com/obsproject/obs-studio/blob/master/CONTRIBUTING.md#aimachine-learning-policy):

- **Asistencia de IA:** Este plugin se desarrolló con apoyo de asistentes de programación de IA para la implementación en C, el shader GPU, el CI multiplataforma y la documentación, bajo dirección, revisión y pruebas del autor.
- **Verificación y pruebas:** Compilado en CI para Windows, macOS y Ubuntu, y probado en vivo en OBS Studio 33 en Windows y en Ubuntu 26.04 (WSL) (el paquete de macOS sale del mismo código sin pruebas en hardware).

---

## English

An OBS Studio source with the **voice box of an 80s talking car**: three LED columns that rise and fall with your voice, on a smoked acrylic panel with scanlines and CRT curvature, and **NORMAL / AUTO / PURSUIT** indicators.

It listens to an audio source (your microphone) directly: no other plugin needed.

![Voice box in demo mode: three columns of red LEDs and the AUTO indicator lit](images/voicebox.png)

- **Audio source:** the microphone that drives the LEDs.
- **Noise floor** (dB): anything quieter leaves the LEDs off.
- **Sensitivity:** how high the LEDs climb with your voice.
- **Fall time** (ms): how long they take to come down after a sound, like a VU meter. They always rise fast.
- **Simulate voice (demo mode):** talks on its own, without a microphone, at its own speed.
- **Active mode** and **show indicators**. With hotkeys (Settings → Hotkeys, under the source's name) you switch between NORMAL, AUTO, PURSUIT and no mode live. Each button has its name written on it.
- **LED color** (KITT red by default, amber for KARR), **scale**, **glow**, **scanlines**, **CRT curvature** and **panel opacity** (0 leaves only the LEDs, over transparency).

It also exists as a shader for obs-shaderfilter in [Schnusky Retro TV](https://github.com/hjmeneses/schnusky-retro-tv), if you would rather not install a plugin.

**Status:** version 0.1.3, built for OBS 33. Tested on Windows and on Ubuntu 26.04 (WSL); the macOS package is built from the same code but untested.

### Download and install

Download the latest [release](https://github.com/hjmeneses/k2i-voicebox/releases/latest) (built for OBS 33):

- **Windows:** with OBS closed, unzip the `.zip` into `C:\ProgramData\obs-studio\plugins`.
- **Ubuntu:** `sudo apt install ./k2i-voicebox-<version>-x86_64-linux-gnu.deb`.
- **macOS:** install the `.pkg`.

In a scene: **+ → K2I Voice Box**. Untick **Simulate voice** and pick your microphone.

### Build

Requires CMake 3.28+ and Visual Studio 2022 with C++.

```powershell
cmake --preset windows-x64
cmake --build --preset windows-x64
cmake --install build_x64 --config RelWithDebInfo --prefix release
```

### macOS and Linux

The plugin is built in CI for macOS and Ubuntu on every change. Its GPU effect (`data/effects/voicebox.effect`) was also checked without opening OBS, using the same GLSL translation OBS performs on macOS and Linux and compiling the result with glslang (the OpenGL reference compiler), as well as with the Direct3D compiler: it compiles on both. It was also tried in real OBS 33. The effect loads without errors on OpenGL and Direct3D on Windows, and on OpenGL with Mesa on Ubuntu 26.04 (WSL). On that Ubuntu the plugin was installed from the release `.deb`, OBS loaded it, and the bars and lights show in the captures. It still needs a try on a Mac; if something looks different there, please open an issue.

On Linux, the `.deb` installs to `/usr`, where the OBS from the Ubuntu PPA (`ppa:obsproject/obs-studio`) looks for plugins. The OBS `.deb` published on GitHub installs to `/usr/local` and does not look in `/usr`. With that OBS, link `/usr/lib/x86_64-linux-gnu/obs-modules/plugins/k2i-voicebox.so` into `/usr/local/lib/x86_64-linux-gnu/obs-modules/plugins/` and `/usr/share/obs/obs-modules/plugins/k2i-voicebox` into `/usr/local/share/obs/obs-modules/plugins/`.

> **Note:** up to version 0.1.2, the `.deb` uses the previous OBS folder: in those paths, replace `obs-modules/plugins` with `obs-plugins`. Later versions use the new folder and require OBS 33 or newer.

### Development Transparency & AI Disclosure

In compliance with the [OBS Project Resource Guidelines](https://obsproject.com/forum/resources/) and the [OBS AI/Machine Learning Policy](https://github.com/obsproject/obs-studio/blob/master/CONTRIBUTING.md#aimachine-learning-policy):

- **AI Assistance:** This plugin was developed with the assistance of AI coding tools for C implementation, the GPU shader, cross-platform CI, and documentation, under the author's direction, review, and testing.
- **Verification & Testing:** Built in CI for Windows, macOS, and Ubuntu, and tested live in OBS Studio 33 on Windows and on Ubuntu 26.04 (WSL) (the macOS package is built from the same code and untested on hardware).

## License

GPL-2.0, like the OBS plugin template it is based on.
