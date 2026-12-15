# AudioWave para Windows

1. Usa MinGW con `g++` y soporte para C++11 y x86 de 32 bits (`i686` / `mingw32`). El archivo `libs/libbgi.a` es de 32 bits, incluso si Windows es de 64 bits. Un compilador exclusivamente de 64 bits no sirve. `compilar.bat` detecta automáticamente `g++` de 32 bits en el `PATH` o en rutas comunes (`C:\MinGW`, `D:\MinGW`, `C:\msys64\mingw32`, Code::Blocks).
2. Ejecuta `compilar.bat` y abre `AudioWave.exe`. No necesitas instalar las bibliotecas en MinGW ni descargarlas al compilar.
3. Pulsa **O**, haz clic en **Abrir** o arrastra un MP3, WAV o FLAC directamente sobre la ventana de `AudioWave` (o sobre `AudioWave.exe`).

## Portadas y letras sincronizadas (`.lrc`)

Las portadas incrustadas y metadatos (título/artista) en archivos **MP3 (ID3v2)** y **FLAC** se extraen automáticamente sin dependencias externas, generando una paleta dinámica adaptativa al álbum. Si el audio no tiene portada incrustada, también se admiten `cover.jpg`, `cover.png`, `folder.jpg`, `folder.png`, `front.jpg`, `front.png` y `cover.bmp` junto a la canción.

Para letras sincronizadas estilo GlassyFlow en la vista **Letras (L)**, coloca un archivo `<nombre_cancion>.lrc` junto al audio (o usa letras incrustadas `USLT`). De forma opcional, si `ffmpeg.exe` está junto a `AudioWave.exe` o en el `PATH`, se utiliza como respaldo para otros contenedores.

## Controles

| Acción | Control |
| --- | --- |
| Abrir canción | O, botón Abrir, barra superior o arrastrar archivo a la ventana |
| Reproducir o pausar | Espacio o botón circular central |
| Volver al inicio | R o botón `|<` |
| Retroceder / avanzar 5 s | Flechas izquierda/derecha o botones `<<` / `>>` |
| Vista Estudio / Comparar / Letras | Pestañas superiores, `V` (Comparar) o `L` (Letras GlassyFlow) |
| Ajustar volumen / Silenciar | `+`, `-`, flechas arriba/abajo, rueda del ratón, deslizador o `M` |
| Cambiar posición | Clic o arrastre sobre la barra de progreso (o clic en una línea `.lrc`) |
| Salir | Esc o cerrar la ventana |

## Primitivas de `../primitivas.md`

- `primitivas.cpp`: DDA dibuja la señal PCM real y su espejo vertical mediante la matriz homogénea 3×3 `RefX` (`reflectionX`); `pivotRotation` rota el vinilo; `fixedPointScaling` escala suavemente la portada al reproducir/pausar; Bresenham traza los contornos progresivos con pulso láser; Punto Medio (circunferencia y elipse) construye el disco, controles y halos; Scan Line rellena las 28 barras del espectro reactivo e íconos vectoriales.
- `portada.cpp`: reescalado por promedio de área / bilineal, extracción de paleta dinámica, suavizado gaussiano, Sobel por canal RGB, supresión de no máximos e histéresis con ocho vecinos.
- `interfaz.cpp`: compositor Glassy Music `1280×720` de 5 capas (fondo dinámico de 4 manchas reactivas al bajo, capa de contraste, paneles de vidrio esmerilado con desenfoque y bordes especulares, letras GlassyFlow con desenfoque dinámico y barra flotante).

## Dependencias incluidas en `libs/`

- [WinBGIm 6.0](https://github.com/tusharxsharma/GraphicsLibrary/tree/4712443f1b8b0ba5926fc265e59186f5c56b4237): `graphics.h`, `winbgim.h` y `libbgi.a`.
- [miniaudio 0.11.23](https://github.com/mackron/miniaudio/tree/f40cf03f80cdb7e741d43e53b7e706e8c1394bcf): reproducción y captura de muestras PCM.
- [stb_image](https://github.com/nothings/stb/tree/21866938dc8288aec83f31bb02e655a0d3847cd7): lectura de píxeles de imágenes JPEG, PNG y BMP.

Las licencias originales están en `libs/LICENSE.*`.

## Solución al bloqueo de Control de aplicaciones en Windows 11 (Evento 3077)

Si `compilar.bat` genera `AudioWave.exe` correctamente pero al ejecutarlo aparece *"Una directiva de Control de aplicaciones bloqueó este archivo"* (Visor de eventos `Microsoft-Windows-CodeIntegrity/Operational`, ID `3077`, Policy `{0283ac0f-fff1-49ae-ada1-8a933130cad6}`), se trata de **Control inteligente de aplicaciones (Smart App Control)** de Windows 11 bloqueando binarios `.exe` nuevos compilados localmente sin firma digital comercial:

1. Si descargaste MinGW en un `.zip`/`.7z` desde el navegador, instálalo desde un instalador oficial (por ejemplo MSYS2 `mingw32` o `winget`) o desbloquea el archivo descargado en *Propiedades → Desbloquear* antes de descomprimirlo para evitar que el compilador herede marca de descarga web.
2. Si *Control inteligente de aplicaciones* está en modo **Activado** en una PC usada para compilar programas C/C++ propios, ve a **Seguridad de Windows → Control de aplicaciones y navegador → Configuración de Control inteligente de aplicaciones** y desactívalo según la recomendación oficial de Microsoft para entornos de desarrollo local.

Usa `compilar.bat --rebuild` si deseas forzar una recompilación completa desde cero (por defecto `build\audio.o` y `build\portada.o` se reutilizan para recompilar en pocos segundos).
