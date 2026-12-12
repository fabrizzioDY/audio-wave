#include "portada.h"

#include <SDL2/SDL_image.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_CONTORNOS 200000
#define PIXELES (LADO_PORTADA * LADO_PORTADA)

typedef struct {
  short x;
  short y;
} Punto2D;

typedef struct {
  int inicio;
  int largo;
} Cadena;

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

// Mantiene el tono y saturacion originales asegurando visibilidad sobre fondo oscuro.
static Uint32 color_contorno(Uint32 pixel, SDL_PixelFormat *formato) {
  Uint8 r, g, b, a;
  SDL_GetRGBA(pixel, formato, &r, &g, &b, &a);
  int max_c = r > g ? (r > b ? r : b) : (g > b ? g : b);
  if (max_c == 0)
    return SDL_MapRGBA(formato, 145, 175, 200, 255);

  if (max_c < 145) {
    int nr = (r * 145) / max_c;
    int ng = (g * 145) / max_c;
    int nb = (b * 145) / max_c;
    r = (Uint8)(nr > 255 ? 255 : nr);
    g = (Uint8)(ng > 255 ? 255 : ng);
    b = (Uint8)(nb > 255 ? 255 : nb);
  } else {
    r = (Uint8)(r + (255 - r) / 8);
    g = (Uint8)(g + (255 - g) / 8);
    b = (Uint8)(b + (255 - b) / 8);
  }
  return SDL_MapRGBA(formato, r, g, b, 255);
}

static void agregar_segmento(Portada *p, int x1, int y1, int x2, int y2,
                             Uint32 color) {
  if (p->cantidad >= MAX_CONTORNOS)
    return;
  p->contornos[p->cantidad++] =
      (Segmento){(short)x1, (short)y1, (short)x2, (short)y2, color};
}

// Reescalado manteniendo relacion de aspecto (letterbox) con promedio de area
// al reducir y bilineal al ampliar, evitando deformacion y aliasing.
static SDL_Surface *escalar_portada(SDL_Surface *original) {
  SDL_Surface *src =
      SDL_ConvertSurfaceFormat(original, SDL_PIXELFORMAT_RGBA32, 0);
  if (!src)
    return NULL;

  SDL_Surface *dst = SDL_CreateRGBSurfaceWithFormat(
      0, LADO_PORTADA, LADO_PORTADA, 32, SDL_PIXELFORMAT_RGBA32);
  if (!dst) {
    SDL_FreeSurface(src);
    return NULL;
  }

  Uint32 fondo = SDL_MapRGBA(dst->format, 18, 26, 39, 255);
  SDL_FillRect(dst, NULL, fondo);

  int sw = src->w, sh = src->h;
  if (sw <= 0 || sh <= 0) {
    SDL_FreeSurface(src);
    return dst;
  }

  int dw, dh;
  if (sw >= sh) {
    dw = LADO_PORTADA;
    dh = (int)lround((double)sh * LADO_PORTADA / sw);
  } else {
    dh = LADO_PORTADA;
    dw = (int)lround((double)sw * LADO_PORTADA / sh);
  }
  if (dw < 1)
    dw = 1;
  if (dh < 1)
    dh = 1;
  int off_x = (LADO_PORTADA - dw) / 2;
  int off_y = (LADO_PORTADA - dh) / 2;

  Uint32 *spix = (Uint32 *)src->pixels;
  int spaso = src->pitch / (int)sizeof(Uint32);
  Uint32 *dpix = (Uint32 *)dst->pixels;
  int dpaso = dst->pitch / (int)sizeof(Uint32);

  for (int dy = 0; dy < dh; dy++) {
    double sy0_d = (double)dy * sh / dh;
    double sy1_d = (double)(dy + 1) * sh / dh;
    for (int dx = 0; dx < dw; dx++) {
      double sx0_d = (double)dx * sw / dw;
      double sx1_d = (double)(dx + 1) * sw / dw;

      Uint8 r_out, g_out, b_out;
      if (sw >= dw && sh >= dh) {
        int sx0 = (int)floor(sx0_d);
        int sy0 = (int)floor(sy0_d);
        int sx1 = (int)ceil(sx1_d) - 1;
        int sy1 = (int)ceil(sy1_d) - 1;
        if (sx1 < sx0)
          sx1 = sx0;
        if (sy1 < sy0)
          sy1 = sy0;
        if (sx1 >= sw)
          sx1 = sw - 1;
        if (sy1 >= sh)
          sy1 = sh - 1;

        unsigned long sr = 0, sg = 0, sb = 0, cnt = 0;
        for (int sy = sy0; sy <= sy1; sy++) {
          for (int sx = sx0; sx <= sx1; sx++) {
            Uint8 r, g, b, a;
            SDL_GetRGBA(spix[sy * spaso + sx], src->format, &r, &g, &b, &a);
            sr += r;
            sg += g;
            sb += b;
            cnt++;
          }
        }
        r_out = (Uint8)(sr / cnt);
        g_out = (Uint8)(sg / cnt);
        b_out = (Uint8)(sb / cnt);
      } else {
        double fx = (dx + 0.5) * sw / dw - 0.5;
        double fy = (dy + 0.5) * sh / dh - 0.5;
        if (fx < 0)
          fx = 0;
        if (fy < 0)
          fy = 0;
        int x0 = (int)fx, y0 = (int)fy;
        int x1 = x0 + 1 < sw ? x0 + 1 : x0;
        int y1 = y0 + 1 < sh ? y0 + 1 : y0;
        double wx = fx - x0, wy = fy - y0;

        Uint8 r00, g00, b00, a00, r10, g10, b10, a10;
        Uint8 r01, g01, b01, a01, r11, g11, b11, a11;
        SDL_GetRGBA(spix[y0 * spaso + x0], src->format, &r00, &g00, &b00, &a00);
        SDL_GetRGBA(spix[y0 * spaso + x1], src->format, &r10, &g10, &b10, &a10);
        SDL_GetRGBA(spix[y1 * spaso + x0], src->format, &r01, &g01, &b01, &a01);
        SDL_GetRGBA(spix[y1 * spaso + x1], src->format, &r11, &g11, &b11, &a11);

        r_out = (Uint8)((1 - wx) * (1 - wy) * r00 + wx * (1 - wy) * r10 +
                        (1 - wx) * wy * r01 + wx * wy * r11);
        g_out = (Uint8)((1 - wx) * (1 - wy) * g00 + wx * (1 - wy) * g10 +
                        (1 - wx) * wy * g01 + wx * wy * g11);
        b_out = (Uint8)((1 - wx) * (1 - wy) * b00 + wx * (1 - wy) * b10 +
                        (1 - wx) * wy * b01 + wx * wy * b11);
      }

      dpix[(dy + off_y) * dpaso + (dx + off_x)] =
          SDL_MapRGBA(dst->format, r_out, g_out, b_out, 255);
    }
  }

  SDL_FreeSurface(src);
  return dst;
}

static int comparar_cadenas_desc(const void *a, const void *b) {
  const Cadena *ca = (const Cadena *)a;
  const Cadena *cb = (const Cadena *)b;
  return cb->largo - ca->largo;
}

static int diferencia_color(Uint32 c1, Uint32 c2, SDL_PixelFormat *fmt) {
  Uint8 r1, g1, b1, a1, r2, g2, b2, a2;
  SDL_GetRGBA(c1, fmt, &r1, &g1, &b1, &a1);
  SDL_GetRGBA(c2, fmt, &r2, &g2, &b2, &a2);
  return abs((int)r1 - r2) + abs((int)g1 - g2) + abs((int)b1 - b2);
}

static double distancia_punto_segmento(Punto2D p, Punto2D a, Punto2D b) {
  double dx = b.x - a.x;
  double dy = b.y - a.y;
  double len2 = dx * dx + dy * dy;
  if (len2 == 0.0)
    return hypot(p.x - a.x, p.y - a.y);
  double t = ((p.x - a.x) * dx + (p.y - a.y) * dy) / len2;
  if (t < 0.0)
    t = 0.0;
  if (t > 1.0)
    t = 1.0;
  double px = a.x + t * dx;
  double py = a.y + t * dy;
  return hypot(p.x - px, p.y - py);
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

  SDL_Surface *redimensionada = escalar_portada(original);
  SDL_FreeSurface(original);
  if (!redimensionada)
    return 0;

  p->imagen = SDL_CreateTextureFromSurface(render, redimensionada);
  p->reconstruccion =
      SDL_CreateTexture(render, SDL_PIXELFORMAT_RGBA32,
                        SDL_TEXTUREACCESS_STREAMING, LADO_PORTADA, LADO_PORTADA);
  p->contornos = calloc(MAX_CONTORNOS, sizeof(Segmento));
  p->lienzo = malloc(PIXELES * sizeof(Uint32));

  unsigned char *cr = malloc(PIXELES);
  unsigned char *cg = malloc(PIXELES);
  unsigned char *cb = malloc(PIXELES);
  unsigned char *sr = malloc(PIXELES);
  unsigned char *sg = malloc(PIXELES);
  unsigned char *sb = malloc(PIXELES);
  signed short *gx_buf = calloc(PIXELES, sizeof(signed short));
  signed short *gy_buf = calloc(PIXELES, sizeof(signed short));
  unsigned short *magnitud = calloc(PIXELES, sizeof(unsigned short));
  unsigned short *nms = calloc(PIXELES, sizeof(unsigned short));
  unsigned char *borde = calloc(PIXELES, 1);
  unsigned char *visitado = calloc(PIXELES, 1);
  int *cola = malloc(PIXELES * sizeof(int));
  Punto2D *pts_cadena = malloc(PIXELES * sizeof(Punto2D));
  Cadena *cadenas = malloc(PIXELES * sizeof(Cadena));

  if (!p->imagen || !p->reconstruccion || !p->contornos || !p->lienzo ||
      !cr || !cg || !cb || !sr || !sg || !sb || !gx_buf || !gy_buf ||
      !magnitud || !nms || !borde || !visitado || !cola || !pts_cadena ||
      !cadenas) {
    free(cr);
    free(cg);
    free(cb);
    free(sr);
    free(sg);
    free(sb);
    free(gx_buf);
    free(gy_buf);
    free(magnitud);
    free(nms);
    free(borde);
    free(visitado);
    free(cola);
    free(pts_cadena);
    free(cadenas);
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
      int i = y * LADO_PORTADA + x;
      cr[i] = r;
      cg[i] = g;
      cb[i] = b;
    }
  }

  // Suavizado Gaussiano 3x3 por canal RGB.
  memcpy(sr, cr, PIXELES);
  memcpy(sg, cg, PIXELES);
  memcpy(sb, cb, PIXELES);
  for (int y = 1; y < LADO_PORTADA - 1; y++) {
    for (int x = 1; x < LADO_PORTADA - 1; x++) {
      int i = y * LADO_PORTADA + x;
      sr[i] = (unsigned char)((cr[i - LADO_PORTADA - 1] + 2 * cr[i - LADO_PORTADA] +
                               cr[i - LADO_PORTADA + 1] + 2 * cr[i - 1] + 4 * cr[i] +
                               2 * cr[i + 1] + cr[i + LADO_PORTADA - 1] +
                               2 * cr[i + LADO_PORTADA] + cr[i + LADO_PORTADA + 1]) >> 4);
      sg[i] = (unsigned char)((cg[i - LADO_PORTADA - 1] + 2 * cg[i - LADO_PORTADA] +
                               cg[i - LADO_PORTADA + 1] + 2 * cg[i - 1] + 4 * cg[i] +
                               2 * cg[i + 1] + cg[i + LADO_PORTADA - 1] +
                               2 * cg[i + LADO_PORTADA] + cg[i + LADO_PORTADA + 1]) >> 4);
      sb[i] = (unsigned char)((cb[i - LADO_PORTADA - 1] + 2 * cb[i - LADO_PORTADA] +
                               cb[i - LADO_PORTADA + 1] + 2 * cb[i - 1] + 4 * cb[i] +
                               2 * cb[i + 1] + cb[i + LADO_PORTADA - 1] +
                               2 * cb[i + LADO_PORTADA] + cb[i + LADO_PORTADA + 1]) >> 4);
    }
  }

  // Gradientes de Sobel multicanal: conserva bordes de color con luminancia similar.
  for (int y = 1; y < LADO_PORTADA - 1; y++) {
    for (int x = 1; x < LADO_PORTADA - 1; x++) {
      int i = y * LADO_PORTADA + x;
      int gxr = -sr[i - LADO_PORTADA - 1] + sr[i - LADO_PORTADA + 1] -
                2 * sr[i - 1] + 2 * sr[i + 1] -
                sr[i + LADO_PORTADA - 1] + sr[i + LADO_PORTADA + 1];
      int gyr = -sr[i - LADO_PORTADA - 1] - 2 * sr[i - LADO_PORTADA] -
                sr[i - LADO_PORTADA + 1] + sr[i + LADO_PORTADA - 1] +
                2 * sr[i + LADO_PORTADA] + sr[i + LADO_PORTADA + 1];
      int mr = abs(gxr) + abs(gyr);

      int gxg = -sg[i - LADO_PORTADA - 1] + sg[i - LADO_PORTADA + 1] -
                2 * sg[i - 1] + 2 * sg[i + 1] -
                sg[i + LADO_PORTADA - 1] + sg[i + LADO_PORTADA + 1];
      int gyg = -sg[i - LADO_PORTADA - 1] - 2 * sg[i - LADO_PORTADA] -
                sg[i - LADO_PORTADA + 1] + sg[i + LADO_PORTADA - 1] +
                2 * sg[i + LADO_PORTADA] + sg[i + LADO_PORTADA + 1];
      int mg = abs(gxg) + abs(gyg);

      int gxb = -sb[i - LADO_PORTADA - 1] + sb[i - LADO_PORTADA + 1] -
                2 * sb[i - 1] + 2 * sb[i + 1] -
                sb[i + LADO_PORTADA - 1] + sb[i + LADO_PORTADA + 1];
      int gyb = -sb[i - LADO_PORTADA - 1] - 2 * sb[i - LADO_PORTADA] -
                sb[i - LADO_PORTADA + 1] + sb[i + LADO_PORTADA - 1] +
                2 * sb[i + LADO_PORTADA] + sb[i + LADO_PORTADA + 1];
      int mb = abs(gxb) + abs(gyb);

      int gx = gxr, gy = gyr, m = mr;
      if (mg > m) {
        m = mg;
        gx = gxg;
        gy = gyg;
      }
      if (mb > m) {
        m = mb;
        gx = gxb;
        gy = gyb;
      }
      gx_buf[i] = (signed short)gx;
      gy_buf[i] = (signed short)gy;
      magnitud[i] = (unsigned short)m;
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

  // Trazado de cadenas conectadas de bordes (contornos principales primero).
  const int dx8[8] = {1, 1, 0, -1, -1, -1, 0, 1};
  const int dy8[8] = {0, 1, 1, 1, 0, -1, -1, -1};
  int total_pts = 0;
  int total_cadenas = 0;

  for (int y = 2; y < LADO_PORTADA - 2; y++) {
    for (int x = 2; x < LADO_PORTADA - 2; x++) {
      int i = y * LADO_PORTADA + x;
      if (!borde[i] || visitado[i])
        continue;

      int inicio_cad = total_pts;
      int cx = x, cy = y;
      while (1) {
        int ci = cy * LADO_PORTADA + cx;
        visitado[ci] = 1;
        pts_cadena[total_pts++] = (Punto2D){(short)cx, (short)cy};

        int sig_x = -1, sig_y = -1;
        for (int k = 0; k < 8; k++) {
          int nx = cx + dx8[k];
          int ny = cy + dy8[k];
          if (nx < 2 || ny < 2 || nx >= LADO_PORTADA - 2 || ny >= LADO_PORTADA - 2)
            continue;
          int ni = ny * LADO_PORTADA + nx;
          if (borde[ni] && !visitado[ni]) {
            sig_x = nx;
            sig_y = ny;
            break;
          }
        }
        if (sig_x < 0)
          break;
        cx = sig_x;
        cy = sig_y;
      }

      cadenas[total_cadenas++] = (Cadena){inicio_cad, total_pts - inicio_cad};
    }
  }

  qsort(cadenas, (size_t)total_cadenas, sizeof(Cadena), comparar_cadenas_desc);

  // Simplificacion de cada cadena en segmentos rectos para Bresenham.
  for (int c = 0; c < total_cadenas; c++) {
    int ini = cadenas[c].inicio;
    int largo = cadenas[c].largo;
    int idx = 0;
    while (idx < largo) {
      Punto2D p_ini = pts_cadena[ini + idx];
      Uint32 col_ini =
          color_contorno(pixeles[p_ini.y * paso + p_ini.x], formato);
      int fin_seg = idx;
      while (fin_seg + 1 < largo) {
        Punto2D p_cand = pts_cadena[ini + fin_seg + 1];
        Uint32 col_cand =
            color_contorno(pixeles[p_cand.y * paso + p_cand.x], formato);
        if (diferencia_color(col_ini, col_cand, formato) > 55)
          break;
        int colineal = 1;
        for (int k = idx + 1; k <= fin_seg; k++) {
          if (distancia_punto_segmento(pts_cadena[ini + k], p_ini, p_cand) >
              1.0) {
            colineal = 0;
            break;
          }
        }
        if (!colineal)
          break;
        fin_seg++;
      }
      Punto2D p_fin = pts_cadena[ini + fin_seg];
      agregar_segmento(p, p_ini.x, p_ini.y, p_fin.x, p_fin.y, col_ini);
      idx = fin_seg + 1;
    }
  }

  free(cr);
  free(cg);
  free(cb);
  free(sr);
  free(sg);
  free(sb);
  free(gx_buf);
  free(gy_buf);
  free(magnitud);
  free(nms);
  free(borde);
  free(visitado);
  free(cola);
  free(pts_cadena);
  free(cadenas);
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
