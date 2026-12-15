# AudioWave para Windows

1. Usa MinGW con `g++` y soporte para C++11 y x86 de 32 bits (`i686` / `mingw32`). El archivo `libs/libbgi.a` es de 32 bits, incluso si Windows es de 64 bits. Un compilador exclusivamente de 64 bits no sirve. `compilar.bat` detecta automáticamente `g++` de 32 bits en el `PATH` o en rutas comunes (`C:\MinGW`, `D:\MinGW`, `C:\msys64\mingw32`, Code::Blocks).
2. Ejecuta `compilar.bat` y abre `AudioWave.exe`. No necesitas instalar las bibliotecas en MinGW ni descargarlas al compilar.
3. Pulsa **O**, haz clic en **Abrir** o arrastra un MP3, WAV o FLAC directamente sobre la ventana de `AudioWave` (o sobre `AudioWave.exe`).

## Portadas

Las portadas incrustadas en archivos **MP3 (ID3v2)** y **FLAC** se extraen automáticamente sin dependencias externas. Si el audio no tiene portada incrustada (o usa otro contenedor), también se admiten `cover.jpg`, `cover.png`, `folder.jpg`, `folder.png`, `front.jpg`, `front.png` y `cover.bmp` junto a la canción.

De forma opcional, si `ffmpeg.exe` está junto a `AudioWave.exe` o en el `PATH`, se utiliza como respaldo para otros formatos. El audio y la onda funcionan sin imagen.

## Controles

| Acción | Control |
| --- | --- |
| Abrir canción | O, botón Abrir o arrastrar archivo a la ventana |
| Reproducir o pausar | Espacio o botón circular |
| Volver al inicio | R |
| Comparar la portada con sus contornos | V o botón Ver portada |
| Ajustar volumen | +, -, flechas arriba/abajo, rueda del ratón o deslizador |
| Cambiar posición | Clic sobre la barra de progreso |
| Salir | Esc o cerrar la ventana |

## Primitivas de `../primitivas.md`

- `primitivas.cpp`: DDA une las muestras reales de audio. Las matrices 3×3 componen el escalamiento y la traslación de la onda. Bresenham dibuja los marcos y los segmentos de la portada. El punto medio genera las circunferencias de los controles y Scan Line rellena los botones y las barras.
- `portada.cpp`: suavizado gaussiano, Sobel por canal, supresión de no máximos e histéresis con ocho vecinos. Los contornos se simplifican en segmentos y se dibujan según avanza la canción.

## Dependencias incluidas en `libs/`

- [WinBGIm 6.0](https://github.com/tusharxsharma/GraphicsLibrary/tree/4712443f1b8b0ba5926fc265e59186f5c56b4237): `graphics.h`, `winbgim.h` y `libbgi.a`.
- [miniaudio 0.11.23](https://github.com/mackron/miniaudio/tree/f40cf03f80cdb7e741d43e53b7e706e8c1394bcf): reproducción y captura de muestras PCM.
- [stb_image](https://github.com/nothings/stb/tree/21866938dc8288aec83f31bb02e655a0d3847cd7): lectura de píxeles de imágenes JPEG, PNG y BMP.

Las licencias originales están en `libs/LICENSE.*`.
