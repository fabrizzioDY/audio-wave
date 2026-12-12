#include "portada.h"

#include <SDL2/SDL_image.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_CONTORNOS 200000
#define PIXELES (LADO_PORTADA * LADO_PORTADA)

static int dentro(int x, int y) {
  return x >= 0 && y >= 0 && x < LADO_PORTADA && y < LADO_PORTADA;
}

// Bresenham: rasteriza cada segmento sobre el lienzo de reconstruccion.
static void linea_bresenham(Uint32 *lienzo, Segmento segmento) {
  int x = segmento.x1, y = segmento.y1;
  int x2 = segmento.x2, y2 = segmento.y2;
  int dx = abs(x2 - x), dy = abs(y2 - y);
  int sx = x < x2 ? 1 : -1;
  int sy = y < y2 ? 1 : -1;
  int error = dx - dy;

  while (1) {
    if (dentro(x, y))
      lienzo[y * LADO_PORTADA + x] = segmento.color;
    if (x == x2 && y == y2)
      break;
    int doble = 2 * error;
    if (doble > -dy) {
      error -= dy;
      x += sx;
    }
    if (doble < dx) {
      error += dx;
      y += sy;
    }
  }
}

static Uint32 color_contorno(Uint32 pixel, SDL_PixelFormat *formato) {
  Uint8 r, g, b, a;
  SDL_GetRGBA(pixel, formato, &r, &g, &b, &a);
  // Aclarar el color original para que el trazo sea visible sobre fondo oscuro.
  r = (Uint8)(85 + (r * 170) / 255);
  g = (Uint8)(85 + (g * 170) / 255);
  b = (Uint8)(85 + (b * 170) / 255);
  return SDL_MapRGBA(formato, r, g, b, 255);
}

static void agregar_segmento(Portada *p, int x1, int y1, int x2, int y2,
                             Uint32 color) {
  if (p->cantidad >= MAX_CONTORNOS)
    return;
  p->contornos[p->cantidad++] =
      (Segmento){(short)x1, (short)y1, (short)x2, (short)y2, color};
}

void liberar_portada(Portada *p) {
  if (p->imagen)
    SDL_DestroyTexture(p->imagen);
  if (p->reconstruccion)
    SDL_DestroyTexture(p->reconstruccion);
  free(p->contornos);
  free(p->lienzo);
  memset(p, 0, sizeof(*p));
}

void reiniciar_reconstruccion(Portada *p) {
  if (!p->disponible)
    return;
  for (int i = 0; i < PIXELES; i++)
    p->lienzo[i] = p->fondo;
  p->mostrados = 0;
  SDL_UpdateTexture(p->reconstruccion, NULL, p->lienzo,
                    LADO_PORTADA * (int)sizeof(Uint32));
}

int cargar_portada(Portada *p, SDL_Renderer *render, const char *ruta) {
  liberar_portada(p);
  if (!ruta || !*ruta)
    return 0;

  SDL_Surface *original = IMG_Load(ruta);
  if (!original)
    return 0;

  SDL_Surface *redimensionada = SDL_CreateRGBSurfaceWithFormat(
      0, LADO_PORTADA, LADO_PORTADA, 32, SDL_PIXELFORMAT_RGBA32);
  if (!redimensionada) {
    SDL_FreeSurface(original);
    return 0;
  }

  if (SDL_BlitScaled(original, NULL, redimensionada, NULL) != 0) {
    SDL_FreeSurface(original);
    SDL_FreeSurface(redimensionada);
    return 0;
  }
  SDL_FreeSurface(original);
  p->imagen = SDL_CreateTextureFromSurface(render, redimensionada);
  p->reconstruccion =
      SDL_CreateTexture(render, SDL_PIXELFORMAT_RGBA32,
                        SDL_TEXTUREACCESS_STREAMING, LADO_PORTADA, LADO_PORTADA);
  p->contornos = calloc(MAX_CONTORNOS, sizeof(Segmento));
  p->lienzo = malloc(PIXELES * sizeof(Uint32));
  unsigned char *gris = malloc(PIXELES);
  unsigned char *suave = malloc(PIXELES);
  signed short *gx_buf = calloc(PIXELES, sizeof(signed short));
  signed short *gy_buf = calloc(PIXELES, sizeof(signed short));
  unsigned short *magnitud = calloc(PIXELES, sizeof(unsigned short));
  unsigned short *nms = calloc(PIXELES, sizeof(unsigned short));
  unsigned char *borde = calloc(PIXELES, 1);
  int *cola = malloc(PIXELES * sizeof(int));

  if (!p->imagen || !p->reconstruccion || !p->contornos || !p->lienzo ||
      !gris || !suave || !gx_buf || !gy_buf || !magnitud || !nms || !borde ||
      !cola) {
    free(gris);
    free(suave);
    free(gx_buf);
    free(gy_buf);
    free(magnitud);
    free(nms);
    free(borde);
    free(cola);
    SDL_FreeSurface(redimensionada);
    liberar_portada(p);
    return 0;
  }

  Uint32 *pixeles = (Uint32 *)redimensionada->pixels;
  int paso = redimensionada->pitch / (int)sizeof(Uint32);
  SDL_PixelFormat *formato = redimensionada->format;
  p->fondo = SDL_MapRGBA(formato, 18, 26, 39, 255);

  for (int y = 0; y < LADO_PORTADA; y++) {
    for (int x = 0; x < LADO_PORTADA; x++) {
      Uint8 r, g, b, a;
      SDL_GetRGBA(pixeles[y * paso + x], formato, &r, &g, &b, &a);
      gris[y * LADO_PORTADA + x] =
          (unsigned char)((77 * r + 150 * g + 29 * b) >> 8);
    }
  }

  // Suavizado Gaussiano 3x3 para reducir aliasing de reescalado antes de Sobel.
  memcpy(suave, gris, PIXELES);
  for (int y = 1; y < LADO_PORTADA - 1; y++) {
    for (int x = 1; x < LADO_PORTADA - 1; x++) {
      int i = y * LADO_PORTADA + x;
      int v = gris[i - LADO_PORTADA - 1] + 2 * gris[i - LADO_PORTADA] +
              gris[i - LADO_PORTADA + 1] + 2 * gris[i - 1] + 4 * gris[i] +
              2 * gris[i + 1] + gris[i + LADO_PORTADA - 1] +
              2 * gris[i + LADO_PORTADA] + gris[i + LADO_PORTADA + 1];
      suave[i] = (unsigned char)(v >> 4);
    }
  }

  // Gradientes de Sobel.
  for (int y = 1; y < LADO_PORTADA - 1; y++) {
    for (int x = 1; x < LADO_PORTADA - 1; x++) {
      int i = y * LADO_PORTADA + x;
      int gx = -suave[i - LADO_PORTADA - 1] + suave[i - LADO_PORTADA + 1] -
               2 * suave[i - 1] + 2 * suave[i + 1] -
               suave[i + LADO_PORTADA - 1] + suave[i + LADO_PORTADA + 1];
      int gy = -suave[i - LADO_PORTADA - 1] - 2 * suave[i - LADO_PORTADA] -
               suave[i - LADO_PORTADA + 1] + suave[i + LADO_PORTADA - 1] +
               2 * suave[i + LADO_PORTADA] + suave[i + LADO_PORTADA + 1];
      gx_buf[i] = (signed short)gx;
      gy_buf[i] = (signed short)gy;
      magnitud[i] = (unsigned short)(abs(gx) + abs(gy));
    }
  }

  // Supresion de no-maximos (NMS) para adelgazar contornos a 1 pixel.
  int hist[2048] = {0};
  int total_nms = 0;
  for (int y = 2; y < LADO_PORTADA - 2; y++) {
    for (int x = 2; x < LADO_PORTADA - 2; x++) {
      int i = y * LADO_PORTADA + x;
      unsigned short m = magnitud[i];
      if (m == 0)
        continue;
      int gx = gx_buf[i];
      int gy = gy_buf[i];
      int ax = abs(gx);
      int ay = abs(gy);
      unsigned short n1, n2;

      if (ay * 5 <= ax * 2) {
        n1 = magnitud[i - 1];
        n2 = magnitud[i + 1];
      } else if (ax * 5 <= ay * 2) {
        n1 = magnitud[i - LADO_PORTADA];
        n2 = magnitud[i + LADO_PORTADA];
      } else if ((gx > 0 && gy > 0) || (gx < 0 && gy < 0)) {
        n1 = magnitud[i - LADO_PORTADA - 1];
        n2 = magnitud[i + LADO_PORTADA + 1];
      } else {
        n1 = magnitud[i - LADO_PORTADA + 1];
        n2 = magnitud[i + LADO_PORTADA - 1];
      }

      if (m >= n1 && m >= n2) {
        nms[i] = m;
        int bin = m < 2048 ? m : 2047;
        hist[bin]++;
        total_nms++;
      }
    }
  }

  // Umbral por percentil sobre maximos locales + histeresis estilo Canny.
  int umbral_alto = 90;
  if (total_nms > 0) {
    int objetivo_bin = (total_nms * 68) / 100;
    int acum = 0;
    for (int b = 0; b < 2048; b++) {
      acum += hist[b];
      if (acum >= objetivo_bin) {
        umbral_alto = b;
        break;
      }
    }
  }
  if (umbral_alto < 45)
    umbral_alto = 45;
  if (umbral_alto > 200)
    umbral_alto = 200;
  int umbral_bajo = (umbral_alto * 40) / 100;
  if (umbral_bajo < 22)
    umbral_bajo = 22;

  int cabeza = 0, fin = 0;
  for (int y = 2; y < LADO_PORTADA - 2; y++) {
    for (int x = 2; x < LADO_PORTADA - 2; x++) {
      int i = y * LADO_PORTADA + x;
      if (nms[i] >= umbral_alto) {
        borde[i] = 1;
        cola[fin++] = i;
      }
    }
  }

  while (cabeza < fin) {
    int i = cola[cabeza++];
    int x = i % LADO_PORTADA;
    int y = i / LADO_PORTADA;
    for (int dy = -1; dy <= 1; dy++) {
      int ny = y + dy;
      if (ny < 2 || ny >= LADO_PORTADA - 2)
        continue;
      for (int dx = -1; dx <= 1; dx++) {
        int nx = x + dx;
        if (nx < 2 || nx >= LADO_PORTADA - 2)
          continue;
        int ni = ny * LADO_PORTADA + nx;
        if (!borde[ni] && nms[ni] >= umbral_bajo) {
          borde[ni] = 1;
          cola[fin++] = ni;
        }
      }
    }
  }

  // Orden izquierdo -> derecho: fusionar tramos verticales contiguos del mismo
  // color para reducir segmentos y acelerar Bresenham.
  for (int x = 1; x < LADO_PORTADA - 2; x++) {
    int y = 1;
    while (y < LADO_PORTADA - 2) {
      int i = y * LADO_PORTADA + x;
      if (!borde[i]) {
        y++;
        continue;
      }
      Uint32 color = color_contorno(pixeles[y * paso + x], formato);
      int y_fin = y;
      while (y_fin + 1 < LADO_PORTADA - 2 &&
             borde[(y_fin + 1) * LADO_PORTADA + x] &&
             color_contorno(pixeles[(y_fin + 1) * paso + x], formato) == color) {
        y_fin++;
      }
      agregar_segmento(p, x, y, x, y_fin, color);
      y = y_fin + 1;
    }
  }

  free(gris);
  free(suave);
  free(gx_buf);
  free(gy_buf);
  free(magnitud);
  free(nms);
  free(borde);
  free(cola);
  SDL_FreeSurface(redimensionada);
  p->disponible = 1;
  reiniciar_reconstruccion(p);
  return 1;
}

void avanzar_reconstruccion(Portada *p, double avance) {
  if (!p->disponible)
    return;
  if (avance < 0)
    avance = 0;
  if (avance > 1)
    avance = 1;
  int objetivo = (int)(p->cantidad * avance);
  if (objetivo < p->mostrados)
    reiniciar_reconstruccion(p);
  if (objetivo == p->mostrados)
    return;

  int min_x = LADO_PORTADA, min_y = LADO_PORTADA;
  int max_x = -1, max_y = -1;

  while (p->mostrados < objetivo) {
    Segmento seg = p->contornos[p->mostrados++];
    linea_bresenham(p->lienzo, seg);
    int sx1 = seg.x1 < seg.x2 ? seg.x1 : seg.x2;
    int sx2 = seg.x1 > seg.x2 ? seg.x1 : seg.x2;
    int sy1 = seg.y1 < seg.y2 ? seg.y1 : seg.y2;
    int sy2 = seg.y1 > seg.y2 ? seg.y1 : seg.y2;
    if (sx1 < min_x)
      min_x = sx1;
    if (sx2 > max_x)
      max_x = sx2;
    if (sy1 < min_y)
      min_y = sy1;
    if (sy2 > max_y)
      max_y = sy2;
  }

  if (max_x >= min_x && max_y >= min_y) {
    if (min_x < 0)
      min_x = 0;
    if (min_y < 0)
      min_y = 0;
    if (max_x >= LADO_PORTADA)
      max_x = LADO_PORTADA - 1;
    if (max_y >= LADO_PORTADA)
      max_y = LADO_PORTADA - 1;
    SDL_Rect dirty = {min_x, min_y, max_x - min_x + 1, max_y - min_y + 1};
    SDL_UpdateTexture(p->reconstruccion, &dirty,
                      p->lienzo + dirty.y * LADO_PORTADA + dirty.x,
                      LADO_PORTADA * (int)sizeof(Uint32));
  }
}
