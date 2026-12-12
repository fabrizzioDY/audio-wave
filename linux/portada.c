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
  SDL_PixelFormat *fmt = SDL_AllocFormat(SDL_PIXELFORMAT_RGBA32);
  if (!fmt)
    return;
  Uint32 fondo = SDL_MapRGBA(fmt, 18, 26, 39, 255);
  for (int i = 0; i < PIXELES; i++)
    p->lienzo[i] = fondo;
  SDL_FreeFormat(fmt);
  p->mostrados = 0;
  SDL_UpdateTexture(p->reconstruccion, NULL, p->lienzo,
                    LADO_PORTADA * sizeof(Uint32));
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
                        SDL_TEXTUREACCESS_STATIC, LADO_PORTADA, LADO_PORTADA);
  p->contornos = calloc(MAX_CONTORNOS, sizeof(Segmento));
  p->lienzo = malloc(PIXELES * sizeof(Uint32));
  unsigned char *gris = malloc(PIXELES);
  unsigned short *magnitud = calloc(PIXELES, sizeof(unsigned short));
  unsigned char *borde = calloc(PIXELES, 1);

  if (!p->imagen || !p->reconstruccion || !p->contornos || !p->lienzo ||
      !gris || !magnitud || !borde) {
    free(gris);
    free(magnitud);
    free(borde);
    SDL_FreeSurface(redimensionada);
    liberar_portada(p);
    return 0;
  }

  Uint32 *pixeles = (Uint32 *)redimensionada->pixels;
  int paso = redimensionada->pitch / (int)sizeof(Uint32);
  SDL_PixelFormat *formato = redimensionada->format;

  for (int y = 0; y < LADO_PORTADA; y++) {
    for (int x = 0; x < LADO_PORTADA; x++) {
      Uint8 r, g, b, a;
      SDL_GetRGBA(pixeles[y * paso + x], formato, &r, &g, &b, &a);
      gris[y * LADO_PORTADA + x] =
          (unsigned char)((77 * r + 150 * g + 29 * b) >> 8);
    }
  }

  // Gradientes de Sobel y umbral adaptativo para destacar contornos.
  unsigned long total = 0;
  int count = 0;
  for (int y = 1; y < LADO_PORTADA - 1; y++) {
    for (int x = 1; x < LADO_PORTADA - 1; x++) {
      int i = y * LADO_PORTADA + x;
      int gx = -gris[i - LADO_PORTADA - 1] + gris[i - LADO_PORTADA + 1] -
               2 * gris[i - 1] + 2 * gris[i + 1] - gris[i + LADO_PORTADA - 1] +
               gris[i + LADO_PORTADA + 1];
      int gy = -gris[i - LADO_PORTADA - 1] - 2 * gris[i - LADO_PORTADA] -
               gris[i - LADO_PORTADA + 1] + gris[i + LADO_PORTADA - 1] +
               2 * gris[i + LADO_PORTADA] + gris[i + LADO_PORTADA + 1];
      int m = abs(gx) + abs(gy);
      magnitud[i] = (unsigned short)m;
      total += (unsigned)m;
      count++;
    }
  }
  int umbral = count ? (int)(total * 2 / (unsigned long)count) : 170;
  if (umbral < 130)
    umbral = 130;
  if (umbral > 550)
    umbral = 550;

  for (int i = 0; i < PIXELES; i++)
    borde[i] = magnitud[i] >= umbral;

  // Orden izquierdo -> derecho: la portada se reconstruye con el avance.
  for (int x = 1; x < LADO_PORTADA - 2; x++) {
    for (int y = 1; y < LADO_PORTADA - 2; y++) {
      int i = y * LADO_PORTADA + x;
      if (!borde[i])
        continue;
      Uint32 color = color_contorno(pixeles[y * paso + x], formato);
      if (borde[i + 1])
        agregar_segmento(p, x, y, x + 1, y, color);
      if (borde[i + LADO_PORTADA])
        agregar_segmento(p, x, y, x, y + 1, color);
      if (!borde[i + 1] && !borde[i + LADO_PORTADA])
        agregar_segmento(p, x, y, x, y, color);
    }
  }

  free(gris);
  free(magnitud);
  free(borde);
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

  while (p->mostrados < objetivo)
    linea_bresenham(p->lienzo, p->contornos[p->mostrados++]);

  SDL_UpdateTexture(p->reconstruccion, NULL, p->lienzo,
                    LADO_PORTADA * sizeof(Uint32));
}
