// WinBGIm 6.0 (Windows). Compilar este archivo .c con g++.
#include <graphics.h>
#include <math.h>
#include <stdlib.h>

typedef struct {
  int x, y;
} Punto;

typedef struct {
  int color, grosor, estilo;
  unsigned short patron;
} AtributosLinea;

typedef struct {
  double m[3][3];
} Matriz3;

typedef struct {
  double x, y, z;
} Punto3D;

enum {
  ANCHO_VENTANA = 640,
  ALTO_VENTANA = 480,
  ONDA_IZQUIERDA = 30,
  ONDA_DERECHA = 610,
  ONDA_BASE_Y = 460,
  ONDA_CENTRO_Y = 370,
  ONDA_ORIGEN_X = 35,
  ONDA_FIN_X = 605,
  ONDA_PASO_X = 4
};

static int limite_x, limite_y;

// Compatible con C++: reemplaza los literales compuestos de C99.
static Punto crear_punto(int x, int y) {
  Punto p = {x, y};
  return p;
}

static int redondear(double n) {
  return (int)(n >= 0 ? n + 0.5 : n - 0.5);
}

// Transformaciones 2D

static Matriz3 identidad(void) {
  Matriz3 m = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
  return m;
}

static Matriz3 traslacion(double tx, double ty) {
  Matriz3 m = identidad();
  m.m[0][2] = tx;
  m.m[1][2] = ty;
  return m;
}

static Matriz3 escalamiento(double sx, double sy) {
  Matriz3 m = identidad();
  m.m[0][0] = sx;
  m.m[1][1] = sy;
  return m;
}

static Matriz3 rotacion(double grados) {
  Matriz3 m = identidad();
  double a = grados * 3.14159265358979323846 / 180.0;

  m.m[0][0] = cos(a);
  m.m[0][1] = -sin(a);
  m.m[1][0] = sin(a);
  m.m[1][1] = cos(a);

  return m;
}

static Matriz3 multiplicar(Matriz3 a, Matriz3 b) {
  Matriz3 r = {{{0}}};

  for (int i = 0; i < 3; i++)
    for (int j = 0; j < 3; j++)
      for (int k = 0; k < 3; k++)
        r.m[i][j] += a.m[i][k] * b.m[k][j];

  return r;
}

static Punto transformar(Punto p, const Matriz3 *m) {
  Punto r = {
      redondear(m->m[0][0] * p.x + m->m[0][1] * p.y + m->m[0][2]),
      redondear(m->m[1][0] * p.x + m->m[1][1] * p.y + m->m[1][2])};

  return r;
}

static Matriz3 alrededor_de(double x, double y, Matriz3 operacion) {
  return multiplicar(traslacion(x, y),
                     multiplicar(operacion, traslacion(-x, -y)));
}

// Cubos 3D

static const Punto3D vertices[8] = {
    {-32, -32, -32}, {32, -32, -32},
    {32, 32, -32},   {-32, 32, -32},
    {-32, -32, 32},  {32, -32, 32},
    {32, 32, 32},    {-32, 32, 32}};

static const int aristas[12][2] = {
    {0, 1}, {1, 2}, {2, 3}, {3, 0},
    {4, 5}, {5, 6}, {6, 7}, {7, 4},
    {0, 4}, {1, 5}, {2, 6}, {3, 7}};

// Rotacion sobre X

static Punto3D rotar_x(Punto3D p, double angulo) {
  double c = cos(angulo);
  double s = sin(angulo);

  Punto3D r = {
      p.x,
      p.y * c - p.z * s,
      p.y * s + p.z * c};

  return r;
}

// Rotacion sobre Y

static Punto3D rotar_y(Punto3D p, double angulo) {
  double c = cos(angulo);
  double s = sin(angulo);

  Punto3D r = {
      p.x * c + p.z * s,
      p.y,
      -p.x * s + p.z * c};

  return r;
}

// Dibujo del cubo

static void dibujar_cubo(int cx, int cy, double grados, char eje,
                         int color) {
  double angulo = grados * 3.14159265358979323846 / 180.0;

  int x[8], y[8];

  for (int i = 0; i < 8; i++) {
    Punto3D p = vertices[i];

    if (eje == 'X')
      p = rotar_x(p, angulo);
    else
      p = rotar_y(p, angulo);

    x[i] = cx + redondear(p.x + p.z * 0.5);
    y[i] = cy + redondear(p.y - p.z * 0.5);
  }

  setcolor(color);

  for (int i = 0; i < 12; i++) {
    int a = aristas[i][0];
    int b = aristas[i][1];

    line(x[a], y[a], x[b], y[b]);
  }
}

// Relleno

// Pila explicita: conserva el Boundary Fill de cuatro vecinos sin recursion.
// Un pixel se marca al apilarlo, por lo que nunca se apila dos veces.
static Punto pila_relleno[ANCHO_VENTANA * ALTO_VENTANA];

static int pixel_rellenable(int x, int y, int colorRelleno, int colorBorde) {
  if (x < 0 || x > limite_x || y < 0 || y > limite_y)
    return 0;

  int colorActual = getpixel(x, y);
  return colorActual != colorBorde && colorActual != colorRelleno;
}

void boundaryFill(int x, int y, int colorRelleno, int colorBorde) {
  if (!pixel_rellenable(x, y, colorRelleno, colorBorde))
    return;

  int cantidad = 0;
  putpixel(x, y, colorRelleno);
  pila_relleno[cantidad++] = crear_punto(x, y);

  const int dx[] = {0, 0, -1, 1};
  const int dy[] = {-1, 1, 0, 0};

  while (cantidad > 0) {
    Punto p = pila_relleno[--cantidad];

    for (int i = 0; i < 4; i++) {
      int nx = p.x + dx[i];
      int ny = p.y + dy[i];

      if (pixel_rellenable(nx, ny, colorRelleno, colorBorde)) {
        putpixel(nx, ny, colorRelleno);
        pila_relleno[cantidad++] = crear_punto(nx, ny);
      }
    }
  }
}

// Lineas

static int debe_pintar_paso(const AtributosLinea *a, int paso) {
  switch (a->estilo) {
  case DOTTED_LINE:
    return paso % 4 == 0;

  case CENTER_LINE:
    return paso % 16 < 8 || (paso % 16 >= 12 && paso % 16 < 14);

  case DASHED_LINE:
    return paso % 12 < 7;

  case USERBIT_LINE:
    return (a->patron & (1U << (paso % 16))) != 0;

  default:
    return 1;
  }
}

static void pintar_pixel_con_grosor(int x, int y, const AtributosLinea *a) {
  int grosor = a->grosor > 0 ? a->grosor : 1;
  int inicio = -(grosor / 2);

  for (int dy = inicio; dy < inicio + grosor; dy++)
    for (int dx = inicio; dx < inicio + grosor; dx++) {
      int px = x + dx;
      int py = y + dy;

      if (px >= 0 && px <= limite_x && py >= 0 && py <= limite_y)
        putpixel(px, py, a->color);
    }
}

static void dibujar_linea_bresenham(int x1, int y1, int x2, int y2,
                                    const AtributosLinea *a, const Matriz3 *m) {
  if (m) {
    Punto p1 = transformar(crear_punto(x1, y1), m);
    Punto p2 = transformar(crear_punto(x2, y2), m);

    x1 = p1.x;
    y1 = p1.y;
    x2 = p2.x;
    y2 = p2.y;
  }

  int dx = abs(x2 - x1);
  int dy = abs(y2 - y1);
  int sx = x1 < x2 ? 1 : -1;
  int sy = y1 < y2 ? 1 : -1;
  int error = dx - dy;
  int paso = 0;

  while (1) {
    if (debe_pintar_paso(a, paso))
      pintar_pixel_con_grosor(x1, y1, a);

    if (x1 == x2 && y1 == y2)
      break;

    int e = 2 * error;

    if (e > -dy) {
      error -= dy;
      x1 += sx;
    }

    if (e < dx) {
      error += dx;
      y1 += sy;
    }

    paso++;
  }
}

static void dibujar_polilinea(const Punto puntos[], int cantidad,
                              const AtributosLinea *a, const Matriz3 *m) {
  for (int i = 1; i < cantidad; i++)
    dibujar_linea_bresenham(puntos[i - 1].x, puntos[i - 1].y, puntos[i].x,
                            puntos[i].y, a, m);
}

static void dibujar_rectangulo(int x1, int y1, int x2, int y2,
                               const AtributosLinea *a, const Matriz3 *m) {
  const Punto puntos[] = {
      {x1, y1}, {x2, y1}, {x2, y2}, {x1, y2}, {x1, y1}};

  dibujar_polilinea(puntos, 5, a, m);
}

// Circunferencia por punto medio

static void pintar_simetria_8(int cx, int cy, int x, int y,
                              const AtributosLinea *a) {
  const Punto puntos[] = {
      {cx + x, cy + y}, {cx - x, cy + y},
      {cx + x, cy - y}, {cx - x, cy - y},
      {cx + y, cy + x}, {cx - y, cy + x},
      {cx + y, cy - x}, {cx - y, cy - x}};

  for (int i = 0; i < 8; i++)
    pintar_pixel_con_grosor(puntos[i].x, puntos[i].y, a);
}

static void dibujar_circunferencia_punto_medio(
    int cx, int cy, int radio, const AtributosLinea *a,
    const Matriz3 *m, double escala) {

  if (m) {
    Punto centro = transformar(crear_punto(cx, cy), m);
    cx = centro.x;
    cy = centro.y;
    radio = redondear(radio * escala);
  }

  int x = 0;
  int y = radio;
  int decision = 1 - radio;
  int paso = 0;

  while (x <= y) {
    if (debe_pintar_paso(a, paso))
      pintar_simetria_8(cx, cy, x, y, a);

    if (decision < 0)
      decision += 2 * x + 3;
    else {
      decision += 2 * (x - y) + 5;
      y--;
    }

    x++;
    paso++;
  }
}

// Portada

static void dibujar_montana(Punto izquierda, Punto cima, Punto derecha,
                            const AtributosLinea *a, const Matriz3 *m) {
  const Punto puntos[] = {izquierda, cima, derecha, izquierda};

  dibujar_polilinea(puntos, 4, a, m);
}

static void dibujar_portada(const Matriz3 *escala, const Matriz3 *rayos,
                            double factor) {
  const AtributosLinea marco = {WHITE, 2, SOLID_LINE, 0xFFFF};
  const AtributosLinea sol = {YELLOW, 2, SOLID_LINE, 0xFFFF};
  const AtributosLinea rayosSol = {YELLOW, 1, SOLID_LINE, 0xFFFF};
  const AtributosLinea base = {LIGHTGRAY, 2, SOLID_LINE, 0xFFFF};
  const AtributosLinea montana1 = {CYAN, 2, SOLID_LINE, 0xFFFF};
  const AtributosLinea montana2 = {LIGHTBLUE, 2, SOLID_LINE, 0xFFFF};
  const AtributosLinea proceso = {LIGHTMAGENTA, 1, DOTTED_LINE, 0xAAAA};

  dibujar_rectangulo(200, 20, 440, 260, &marco, escala);

  dibujar_circunferencia_punto_medio(320, 105, 28, &sol, escala, factor);

  Punto semilla = transformar(crear_punto(320, 105), escala);
  boundaryFill(semilla.x, semilla.y, YELLOW, YELLOW);

  const Punto rayosSolPuntos[] = {
      {320, 70}, {320, 52}, {345, 80}, {358, 67},
      {355, 105}, {373, 105}, {345, 130}, {358, 143},
      {320, 140}, {320, 158}, {295, 130}, {282, 143},
      {285, 105}, {267, 105}, {295, 80}, {282, 67}};

  for (int i = 0; i < 16; i += 2)
    dibujar_linea_bresenham(rayosSolPuntos[i].x, rayosSolPuntos[i].y,
                            rayosSolPuntos[i + 1].x, rayosSolPuntos[i + 1].y,
                            &rayosSol, rayos);

  dibujar_linea_bresenham(202, 230, 438, 230, &base, escala);

  dibujar_montana(crear_punto(220, 230), crear_punto(305, 130), crear_punto(375, 230),
                  &montana1, escala);

  semilla = transformar(crear_punto(300, 196), escala);
  boundaryFill(semilla.x, semilla.y, CYAN, CYAN);

  dibujar_montana(crear_punto(315, 230), crear_punto(380, 155), crear_punto(430, 230),
                  &montana2, escala);

  semilla = transformar(crear_punto(375, 205), escala);
  boundaryFill(semilla.x, semilla.y, LIGHTBLUE, LIGHTBLUE);

  const Punto trazo[] = {{210, 40}, {320, 75}, {430, 40}};

  dibujar_polilinea(trazo, 3, &proceso, escala);
}

// Onda

static int calcular_y_onda(int x) {
  double t = x - ONDA_ORIGEN_X;

  return redondear(ONDA_CENTRO_Y + 38.0 * sin(t * 0.055) * cos(t * 0.018) +
                   12.0 * sin(t * 0.140));
}

static void dibujar_onda(double desplazamiento) {
  const AtributosLinea marco = {LIGHTGRAY, 1, SOLID_LINE, 0xFFFF};
  const AtributosLinea eje = {DARKGRAY, 1, DOTTED_LINE, 0xAAAA};
  const AtributosLinea pulso = {YELLOW, 1, DOTTED_LINE, 0xAAAA};
  const AtributosLinea curva = {LIGHTGREEN, 2, SOLID_LINE, 0xFFFF};
  const AtributosLinea cierre = {LIGHTGREEN, 1, SOLID_LINE, 0xFFFF};

  Matriz3 movimiento = traslacion(0, desplazamiento);

  dibujar_rectangulo(ONDA_IZQUIERDA, 280, ONDA_DERECHA, ONDA_BASE_Y,
                     &marco, NULL);

  Punto primero = {ONDA_ORIGEN_X, calcular_y_onda(ONDA_ORIGEN_X)};
  Punto anterior = primero;

  for (int x = ONDA_ORIGEN_X + ONDA_PASO_X; x <= ONDA_FIN_X; x += ONDA_PASO_X) {
    Punto actual = {x, calcular_y_onda(x)};

    dibujar_linea_bresenham(anterior.x, anterior.y, actual.x, actual.y,
                            &curva, &movimiento);

    anterior = actual;
  }

  Punto inicio = transformar(primero, &movimiento);
  Punto fin = transformar(anterior, &movimiento);

  const Punto contorno[] = {
      fin,
      {ONDA_DERECHA, fin.y},
      {ONDA_DERECHA, ONDA_BASE_Y},
      {ONDA_IZQUIERDA, ONDA_BASE_Y},
      {ONDA_IZQUIERDA, inicio.y},
      inicio};

  dibujar_polilinea(contorno, 6, &cierre, NULL);
  boundaryFill(320, 450, GREEN, LIGHTGREEN);

  dibujar_linea_bresenham(32, ONDA_CENTRO_Y, 608, ONDA_CENTRO_Y,
                          &eje, NULL);

  dibujar_circunferencia_punto_medio(65, ONDA_CENTRO_Y, 18, &pulso, NULL, 1);
  dibujar_circunferencia_punto_medio(575, ONDA_CENTRO_Y, 18, &pulso, NULL, 1);
}

// Programa principal

int main(void) {
  // El ultimo parametro permite cerrar el programa desde la ventana.
  // El penultimo activa el doble buffer de WinBGIm.
  initwindow(ANCHO_VENTANA, ALTO_VENTANA, "Transformaciones 2D y 3D",
             0, 0, true, true);
  setbkcolor(BLACK);

  limite_x = getmaxx();
  limite_y = getmaxy();

  double tiempo = 0;

  while (1) {
    if (kbhit()) {
      getch();
      break;
    }

    double escala = 1.0 + 0.15 * sin(tiempo * 0.03);
    double angulo = tiempo * 0.8;
    double desplazamiento = 18 * sin(tiempo * 0.045);

    Matriz3 mEscala = alrededor_de(320, 140, escalamiento(escala, escala));
    Matriz3 mRotacion = alrededor_de(320, 105, rotacion(angulo));
    Matriz3 mRayos = multiplicar(mEscala, mRotacion);

    cleardevice();

    // Cubo izquierdo: rotacion Y
    dibujar_cubo(115, 140, angulo, 'Y', LIGHTCYAN);

    // Portada original
    dibujar_portada(&mEscala, &mRayos, escala);

    // Cubo derecho: rotacion X
    dibujar_cubo(525, 140, angulo, 'X', LIGHTGREEN);

    // Onda original
    dibujar_onda(desplazamiento);

    // Presentar el fotograma completo para evitar parpadeos.
    swapbuffers();

    tiempo++;

    delay(30);
  }

  closegraph();
  return 0;
}
