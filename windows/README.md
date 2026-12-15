# AudioWave para Windows

1. Usa MinGW con `g++` en el `PATH` y soporte para C++11 y x86 de 32 bits. El archivo `libs/libbgi.a` es de 32 bits, incluso si Windows es de 64 bits. Un compilador exclusivamente de 64 bits no sirve.
2. Ejecuta `compilar.bat` y abre `AudioWave.exe`. No necesitas instalar las bibliotecas en MinGW ni descargarlas al compilar.
3. Pulsa **O** o haz clic en **Abrir** y elige un MP3, WAV o FLAC. También puedes arrastrar la canción al icono de `AudioWave.exe`.

## Portadas

Coloca `cover.jpg` o `cover.png` junto a la canción antes de abrirla. También se admiten `folder.jpg`, `folder.png`, `front.jpg`, `front.png` y `cover.bmp`.

Para dar prioridad a la imagen incrustada en la canción, coloca una copia de confianza de `ffmpeg.exe` junto a `AudioWave.exe`. Es opcional y no está incluida. Si no se consigue extraer la imagen, se busca la portada local. El audio y la onda funcionan sin imagen.

## Controles

| Acción | Control |
| --- | --- |
| Abrir canción | O o botón Abrir |
| Reproducir o pausar | Espacio o botón circular |
| Volver al inicio | R |
| Comparar la portada con sus contornos | V o botón Ver portada |
| Ajustar volumen | +, -, flechas arriba/abajo o deslizador |
| Cambiar posición | Clic sobre la barra de progreso |
| Salir | Esc |

## Primitivas de `../primitivas.md`

- `primitivas.cpp`: DDA une las muestras reales de audio. Las matrices 3×3 componen el escalamiento y la traslación de la onda. Bresenham dibuja los marcos y los segmentos de la portada. El punto medio genera las circunferencias de los controles y Scan Line rellena los botones y las barras.
- `portada.cpp`: suavizado gaussiano, Sobel por canal, supresión de no máximos e histéresis con ocho vecinos. Los contornos se simplifican en segmentos y se dibujan según avanza la canción.

## Dependencias incluidas en `libs/`

- [WinBGIm 6.0](https://github.com/tusharxsharma/GraphicsLibrary/tree/4712443f1b8b0ba5926fc265e59186f5c56b4237): `graphics.h`, `winbgim.h` y `libbgi.a`.
- [miniaudio 0.11.23](https://github.com/mackron/miniaudio/tree/f40cf03f80cdb7e741d43e53b7e706e8c1394bcf): reproducción y captura de muestras PCM.
- [stb_image](https://github.com/nothings/stb/tree/21866938dc8288aec83f31bb02e655a0d3847cd7): lectura de píxeles de imágenes JPEG, PNG y BMP.

Las licencias originales están en `libs/LICENSE.*`.
