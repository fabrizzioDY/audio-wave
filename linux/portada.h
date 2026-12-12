#ifndef PORTADA_H
#define PORTADA_H

#include <SDL2/SDL.h>

#define LADO_PORTADA 300

typedef struct {
  short x1;
  short y1;
  short x2;
  short y2;
  Uint32 color;
} Segmento;

typedef struct {
  SDL_Texture *imagen;
  SDL_Texture *reconstruccion;
  Segmento *contornos;
  Uint32 *lienzo;
  Uint32 fondo;
  int cantidad;
  int mostrados;
  int disponible;
} Portada;

int cargar_portada(Portada *p, SDL_Renderer *render, const char *ruta);
void reiniciar_reconstruccion(Portada *p);
void avanzar_reconstruccion(Portada *p, double avance);
void liberar_portada(Portada *p);

#endif
