# AudioWave para Windows

1. Usa MinGW con `g++` y soporte para C++11 y x86 de 32 bits (`i686` / `mingw32`). El archivo `libs/libbgi.a` es de 32 bits, incluso si Windows es de 64 bits. Un compilador exclusivamente de 64 bits no sirve. `compilar.bat` detecta automáticamente `g++` de 32 bits en el `PATH` o en rutas comunes (`C:\MinGW`, `D:\MinGW`, `C:\msys64\mingw32`, Code::Blocks).
2. Ejecuta `compilar.bat` y abre `AudioWave.exe`. No necesitas instalar las bibliotecas en MinGW ni descargarlas al compilar.
3. Pulsa **O**, haz clic en **Abrir** o arrastra uno o varios archivos MP3, WAV o FLAC directamente sobre la ventana de `AudioWave` (o sobre `AudioWave.exe`).

## Portadas y lista automática

Las portadas incrustadas y metadatos (título/artista) en archivos **MP3 (ID3v2)** y **FLAC** se extraen automáticamente sin dependencias externas, generando una paleta dinámica adaptativa al álbum. Al abrir una canción, se detectan automáticamente las demás pistas MP3/WAV/FLAC de esa misma carpeta para navegar con los controles de anterior, siguiente, aleatorio y repetición.

Si el audio no tiene portada incrustada, también se admiten `cover.jpg`, `cover.png`, `folder.jpg`, `folder.png`, `front.jpg`, `front.png` y `cover.bmp` junto a la canción (o `ffmpeg.exe` opcional en la misma carpeta o en el `PATH`).

## Controles

| Acción | Control |
| --- | --- |
| Abrir canción | `O`, botón Abrir, barra superior o arrastrar archivo(s) a la ventana |
| Aleatorio | Botón 1 (flechas cruzadas) o tecla `S` |
| Retroceder canción / reiniciar | Botón 2 (`\|<`), tecla `P` o `Re Pág` |
| Reproducir o pausar | Botón 3 (circular central) o `Espacio` |
| Pasar canción | Botón 4 (`>\|`), tecla `N` o `Av Pág` |
| Repetir (ninguna / todas / canción) | Botón 5 (bucle / bucle con `1`) o tecla `R` |
| Retroceder / avanzar 5 s | Flechas izquierda / derecha |
| Ajustar volumen / Silenciar | `+`, `-`, flechas arriba/abajo, rueda del ratón, deslizador o `M` |
| Cambiar posición | Clic o arrastre sobre la barra de progreso |
| Salir | `Esc` o cerrar la ventana |

## Primitivas y temas del curso (`../primitivas.md`)

- **Primitivas de trazado y relleno (`primitivas.cpp`):** Algoritmo **DDA** para la onda de audio; **Algoritmo de Bresenham** para el trazado progresivo de contornos e íconos; **Circunferencia y Elipse por Punto Medio** para el disco giratorio, controles y puntero de trazado; **Relleno de polígonos (Scan Line)** para las barras reactivas e íconos.
- **Transformaciones 2D con matrices homogéneas 3×3:** Traslación, Escalamiento con punto fijo (`escalamientoPuntoFijo` en la portada), Rotación respecto a pivote (`rotacionPivote` en el vinilo) y Reflexión 2D (`RefX` en la onda reflejada).
- **Algoritmo del pintor y rendimiento (`interfaz.cpp`):** Capas ordenadas de fondo a primer plano con máscara de paneles de vidrio precalculada, caché de portada escalada y temporización de alta precisión (`1 ms`) para 60 FPS fluidos.

## Dependencias incluidas en `libs/` y recursos

- [WinBGIm 6.0](https://github.com/tusharxsharma/GraphicsLibrary/tree/4712443f1b8b0ba5926fc265e59186f5c56b4237): `graphics.h`, `winbgim.h` y `libbgi.a`.
- [miniaudio 0.11.23](https://github.com/mackron/miniaudio/tree/f40cf03f80cdb7e741d43e53b7e706e8c1394bcf): reproducción y captura de muestras.
- [stb_image](https://github.com/nothings/stb/tree/21866938dc8288aec83f31bb02e655a0d3847cd7): lectura de imágenes JPEG, PNG y BMP.
- `assets/audiowave.ico`, `assets/audiowave.manifest` y `recursos.rc`: ícono incrustado en el ejecutable y en la barra de título/tareas de Windows.

Las licencias originales están en `libs/LICENSE.*`.

## Solución al bloqueo de Control de aplicaciones en Windows 11 (Evento 3077)

Si `compilar.bat` genera `AudioWave.exe` correctamente pero al ejecutarlo aparece *"Una directiva de Control de aplicaciones bloqueó este archivo"* (Visor de eventos `Microsoft-Windows-CodeIntegrity/Operational`, ID `3077`, Policy `{0283ac0f-fff1-49ae-ada1-8a933130cad6}`), se trata de **Control inteligente de aplicaciones (Smart App Control)** de Windows 11 bloqueando binarios `.exe` nuevos compilados localmente sin firma digital comercial:

1. Si descargaste MinGW en un `.zip`/`.7z` desde el navegador, instálalo desde un instalador oficial (por ejemplo MSYS2 `mingw32` o `winget`) o desbloquea el archivo descargado en *Propiedades → Desbloquear* antes de descomprimirlo para evitar que el compilador herede marca de descarga web.
2. Si *Control inteligente de aplicaciones* está en modo **Activado** en una PC usada para compilar programas C/C++ propios, ve a **Seguridad de Windows → Control de aplicaciones y navegador → Configuración de Control inteligente de aplicaciones** y desactívalo según la recomendación oficial de Microsoft para entornos de desarrollo local.

Usa `compilar.bat --rebuild` para forzar una recompilación completa desde cero (por defecto `build\audio.o` y `build\portada.o` se reutilizan para recompilar en pocos segundos).
