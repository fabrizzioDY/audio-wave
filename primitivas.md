```cpp
// DDA: dibuja una línea entre dos puntos mediante incrementos y redondeo. (SesionI.pdf, p. 10)
#include <graphics.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>

void dda(int x1, int y1, int x2, int y2, int color) {
    int dx = x2 - x1, dy = y2 - y1;
    int pasos = std::max(std::abs(dx), std::abs(dy));
    if (pasos == 0) {
        putpixel(x1, y1, color);
        return;
    }
    double xInc = double(dx) / pasos;
    double yInc = double(dy) / pasos;
    double x = x1, y = y1;
    for (int k = 0; k <= pasos; k++) {
        putpixel(std::lround(x), std::lround(y), color);
        x += xInc;
        y += yInc;
    }
}
```

```cpp
// Bresenham: dibuja líneas en los 8 octantes usando aritmética entera. (SesionI.pdf, pp. 16-20)
#include <graphics.h>
#include <cstdlib>

void bresenham(int x1, int y1, int x2, int y2, int color) {
    int dx = std::abs(x2 - x1), dy = std::abs(y2 - y1);
    int sx = x1 < x2 ? 1 : -1;
    int sy = y1 < y2 ? 1 : -1;
    int x = x1, y = y1;
    putpixel(x, y, color);

    if (dx >= dy) {
        int p = 2 * dy - dx;
        int c1 = 2 * dy, c2 = 2 * dy - 2 * dx;
        for (int k = 0; k < dx; k++) {
            x += sx;
            if (p < 0) p += c1;
            else { y += sy; p += c2; }
            putpixel(x, y, color);
        }
    } else {
        int p = 2 * dx - dy;
        int c1 = 2 * dx, c2 = 2 * dx - 2 * dy;
        for (int k = 0; k < dy; k++) {
            y += sy;
            if (p < 0) p += c1;
            else { x += sx; p += c2; }
            putpixel(x, y, color);
        }
    }
}
```

```cpp
// Circunferencia trigonométrica: dibuja un círculo usando seno y coseno. (SesionII.pdf, p. 4)
#include <graphics.h>
#include <cmath>
#include <algorithm>

void circunferenciaTrig(int cx, int cy, int r, int color) {
    if (r < 0) return;
    const double PI = std::acos(-1.0);
    int pasos = std::max(1, int(std::ceil(2 * PI * r)));
    for (int i = 0; i < pasos; i++) {
        double theta = 2 * PI * i / pasos;
        putpixel(cx + std::lround(r * std::cos(theta)),
                 cy + std::lround(r * std::sin(theta)), color);
    }
}
```

```cpp
// Circunferencia por punto medio: dibuja un círculo aprovechando la simetría de 8 octantes. (SesionII.pdf, pp. 5-8)
#include <graphics.h>

void pintar8(int cx, int cy, int x, int y, int color) {
    putpixel(cx + x, cy + y, color);
    putpixel(cx - x, cy + y, color);
    putpixel(cx + x, cy - y, color);
    putpixel(cx - x, cy - y, color);
    putpixel(cx + y, cy + x, color);
    putpixel(cx - y, cy + x, color);
    putpixel(cx + y, cy - x, color);
    putpixel(cx - y, cy - x, color);
}

void circunferenciaPuntoMedio(int cx, int cy, int r, int color) {
    if (r < 0) return;
    int x = 0, y = r, p = 1 - r;
    while (x <= y) {
        pintar8(cx, cy, x, y, color);
        x++;
        if (p < 0) p += 2 * x + 1;
        else {
            y--;
            p += 2 * x + 1 - 2 * y;
        }
    }
}
```

```cpp
// Elipse por punto medio: dibuja una elipse en dos regiones con simetría de 4 cuadrantes. (SesionII.pdf, pp. 9-14)
#include <graphics.h>

void pintar4(int cx, int cy, int x, int y, int color) {
    putpixel(cx + x, cy + y, color);
    putpixel(cx - x, cy + y, color);
    putpixel(cx + x, cy - y, color);
    putpixel(cx - x, cy - y, color);
}

void elipsePuntoMedio(int cx, int cy, int rx, int ry, int color) {
    if (rx < 0 || ry < 0) return;
    if (rx == 0 || ry == 0) {
        setcolor(color);
        line(cx - rx, cy - ry, cx + rx, cy + ry);
        return;
    }
    double rx2 = double(rx) * rx, ry2 = double(ry) * ry;
    int x = 0, y = ry;
    double dx = 0, dy = 2 * rx2 * y;
    double p1 = ry2 - rx2 * ry + 0.25 * rx2;

    // Región 1: avanzar en X.
    while (dx < dy) {
        pintar4(cx, cy, x, y, color);
        x++;
        dx += 2 * ry2;
        if (p1 < 0) p1 += dx + ry2;
        else {
            y--;
            dy -= 2 * rx2;
            p1 += dx - dy + ry2;
        }
    }

    // Región 2: avanzar en Y.
    double p2 = ry2 * (x + 0.5) * (x + 0.5)
              + rx2 * (y - 1.0) * (y - 1.0) - rx2 * ry2;
    while (y >= 0) {
        pintar4(cx, cy, x, y, color);
        y--;
        dy -= 2 * rx2;
        if (p2 > 0) p2 += rx2 - dy;
        else {
            x++;
            dx += 2 * ry2;
            p2 += dx - dy + rx2;
        }
    }
}
```

```cpp
// Regla de paridad: determina si un punto está dentro de un polígono contando cruces. (SesionIII.pdf, p. 5; punto fuera del borde)
bool dentroParidad(const int x[], const int y[], int n, double px, double py) {
    bool dentro = false;
    for (int i = 0; i < n; i++) {
        int j = (i + 1) % n;
        if ((y[i] > py) != (y[j] > py)) {
            double corte = x[i] + (py - y[i]) * (x[j] - x[i]) / (y[j] - y[i]);
            if (px < corte) dentro = !dentro;
        }
    }
    return dentro;
}
```

```cpp
// Número de vueltas: determina si un punto está dentro según los giros del contorno. (SesionIII.pdf, p. 5; punto fuera del borde)
int numeroVueltas(const int x[], const int y[], int n, double px, double py) {
    int vueltas = 0;
    for (int i = 0; i < n; i++) {
        int j = (i + 1) % n;
        double cruz = (x[j] - x[i]) * (py - y[i]) - (y[j] - y[i]) * (px - x[i]);
        if (y[i] <= py && y[j] > py && cruz > 0) vueltas++;
        if (y[i] > py && y[j] <= py && cruz < 0) vueltas--;
    }
    return vueltas; // Distinto de cero: interior.
}
```

```cpp
// Scan Line: rellena un polígono entre pares de intersecciones horizontales. (RellenoPoligono.docx; 1 <= n <= MAX)
#include <graphics.h>
#include <conio.h>
#include <stdio.h>

#define MAX 100

/* Función para rellenar un polígono mediante Scan Line */
void rellenarPoligono(int x[], int y[], int n, int color)
{
    int ymin = y[0];
    int ymax = y[0];
    int i, j;

    /* Encontrar Y mínimo y máximo */
    for (i = 1; i < n; i++)
    {
        if (y[i] < ymin)
            ymin = y[i];

        if (y[i] > ymax)
            ymax = y[i];
    }

    /* Recorrer cada línea horizontal */
    for (int scanY = ymin; scanY <= ymax; scanY++)
    {
        int intersecciones[MAX];
        int cantidad = 0;

        /* Buscar intersecciones de la línea de barrido
           con cada arista */
        for (i = 0; i < n; i++)
        {
            j = (i + 1) % n;

            if ((y[i] <= scanY && y[j] > scanY) ||
                (y[j] <= scanY && y[i] > scanY))
            {
                int xInterseccion;

                xInterseccion =
                    x[i] +
                    (scanY - y[i]) *
                    (x[j] - x[i]) /
                    (y[j] - y[i]);

                intersecciones[cantidad] = xInterseccion;
                cantidad++;
            }
        }

        /* Ordenar las intersecciones */
        for (i = 0; i < cantidad - 1; i++)
        {
            for (j = i + 1; j < cantidad; j++)
            {
                if (intersecciones[i] > intersecciones[j])
                {
                    int aux = intersecciones[i];
                    intersecciones[i] = intersecciones[j];
                    intersecciones[j] = aux;
                }
            }
        }

        /* Rellenar entre pares de intersecciones */
        for (i = 0; i < cantidad - 1; i += 2)
        {
            setcolor(color);

            line(intersecciones[i],
                 scanY,
                 intersecciones[i + 1],
                 scanY);
        }
    }
}
```

```cpp
// Scan Line con AET: rellena un polígono actualizando las aristas activas de forma incremental. (SesionIII.pdf, p. 8)
#include <graphics.h>
#include <algorithm>
#include <cmath>
#include <vector>

void scanLineAET(const int x[], const int y[], int n, int color) {
    if (n < 3) return;
    struct Arista { int ymin, ymax; double x, invM; };
    std::vector<Arista> aristas, activas;
    for (int i = 0; i < n; i++) {
        int a = i, b = (i + 1) % n;
        if (y[a] == y[b]) continue;
        if (y[a] > y[b]) std::swap(a, b);
        aristas.push_back({y[a], y[b], double(x[a]),
                          double(x[b] - x[a]) / (y[b] - y[a])});
    }
    if (aristas.empty()) return;
    std::sort(aristas.begin(), aristas.end(), [](const Arista& a, const Arista& b) {
        return a.ymin < b.ymin;
    });
    int ymax = *std::max_element(y, y + n);
    size_t siguiente = 0;
    setcolor(color);
    for (int fila = aristas.front().ymin; fila < ymax; fila++) {
        activas.erase(std::remove_if(activas.begin(), activas.end(), [fila](const Arista& a) {
            return a.ymax <= fila;
        }), activas.end());
        while (siguiente < aristas.size() && aristas[siguiente].ymin == fila)
            activas.push_back(aristas[siguiente++]);
        std::sort(activas.begin(), activas.end(), [](const Arista& a, const Arista& b) {
            return a.x < b.x;
        });
        for (size_t i = 0; i + 1 < activas.size(); i += 2) {
            int izq = std::ceil(activas[i].x), der = std::floor(activas[i + 1].x);
            if (izq <= der) line(izq, fila, der, fila);
        }
        for (auto& a : activas) a.x += a.invM;
    }
}
```

```cpp
// Relleno por semilla (floodFill en el Word): pinta hasta el color del borde; su lógica es Boundary Fill de 4 vecinos.
#include <graphics.h>
#include <stdio.h>
#include <conio.h>

void floodFill(int x, int y, int colorRelleno, int colorBorde)
{
    int colorActual;

    colorActual = getpixel(x, y);

    // Si el píxel no pertenece al borde ni está rellenado
    if (colorActual != colorBorde &&
        colorActual != colorRelleno)
    {
        putpixel(x, y, colorRelleno);

        // Arriba
        floodFill(x, y - 1, colorRelleno, colorBorde);

        // Abajo
        floodFill(x, y + 1, colorRelleno, colorBorde);

        // Izquierda
        floodFill(x - 1, y, colorRelleno, colorBorde);

        // Derecha
        floodFill(x + 1, y, colorRelleno, colorBorde);
    }
}
```

```cpp
// Flood Fill 4: reemplaza el color original de una región explorando 4 vecinos. (SemillaConectividad3.docx)
#include <graphics.h>
#include <stdio.h>
#include <conio.h>

void floodFill4(int x, int y, int colorNuevo, int colorOriginal)
{
    int colorActual;

    // Obtener el color del píxel actual
    colorActual = getpixel(x, y);

    // Verificar si pertenece a la región que queremos rellenar
    if (colorActual == colorOriginal &&
        colorActual != colorNuevo)
    {
        // Cambiar el color del píxel
        putpixel(x, y, colorNuevo);

        // Conectividad 4
        // Arriba
        floodFill4(x, y - 1, colorNuevo, colorOriginal);

        // Abajo
        floodFill4(x, y + 1, colorNuevo, colorOriginal);

        // Izquierda
        floodFill4(x - 1, y, colorNuevo, colorOriginal);

        // Derecha
        floodFill4(x + 1, y, colorNuevo, colorOriginal);
    }
}
```

```cpp
// Flood Fill 8: reemplaza el color original explorando vecinos ortogonales y diagonales. (SemillaConectividad8.docx)
#include <graphics.h>
#include <stdio.h>
#include <conio.h>

void floodFill8(int x, int y, int colorNuevo, int colorOriginal)
{
    int colorActual;

    // Obtener el color del píxel actual
    colorActual = getpixel(x, y);

    // Verificar si pertenece a la región original
    if (colorActual == colorOriginal &&
        colorActual != colorNuevo)
    {
        // Cambiar el color del píxel
        putpixel(x, y, colorNuevo);

        // Conectividad 8

        // Arriba
        floodFill8(x, y - 1,
                   colorNuevo, colorOriginal);

        // Abajo
        floodFill8(x, y + 1,
                   colorNuevo, colorOriginal);

        // Izquierda
        floodFill8(x - 1, y,
                   colorNuevo, colorOriginal);

        // Derecha
        floodFill8(x + 1, y,
                   colorNuevo, colorOriginal);

        // Diagonal superior izquierda
        floodFill8(x - 1, y - 1,
                   colorNuevo, colorOriginal);

        // Diagonal superior derecha
        floodFill8(x + 1, y - 1,
                   colorNuevo, colorOriginal);

        // Diagonal inferior izquierda
        floodFill8(x - 1, y + 1,
                   colorNuevo, colorOriginal);

        // Diagonal inferior derecha
        floodFill8(x + 1, y + 1,
                   colorNuevo, colorOriginal);
    }
}
```

```cpp
// Boundary Fill 4: rellena una región hasta alcanzar un borde de color definido. (RellenoBoundaryFill.docx)
#include <graphics.h>
#include <stdio.h>
#include <conio.h>

void boundaryFill(int x, int y, int colorRelleno, int colorBorde)
{
    int colorActual;

    colorActual = getpixel(x, y);

    // Si el pixel no es borde ni está rellenado
    if (colorActual != colorBorde &&
        colorActual != colorRelleno)
    {
        // Pintar el pixel
        putpixel(x, y, colorRelleno);

        // Arriba
        boundaryFill(x, y - 1,
                     colorRelleno, colorBorde);

        // Abajo
        boundaryFill(x, y + 1,
                     colorRelleno, colorBorde);

        // Izquierda
        boundaryFill(x - 1, y,
                     colorRelleno, colorBorde);

        // Derecha
        boundaryFill(x + 1, y,
                     colorRelleno, colorBorde);
    }
}
```

```cpp
// Boundary Fill 8: rellena hasta el color del borde explorando los 8 vecinos. (SesionIII.pdf, p. 16)
#include <graphics.h>

void boundaryFill8(int x, int y, int colorRelleno, int colorBorde) {
    if (x < 0 || y < 0 || x > getmaxx() || y > getmaxy()) return;
    int colorActual = getpixel(x, y);
    if (colorActual == colorBorde || colorActual == colorRelleno) return;
    putpixel(x, y, colorRelleno);
    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++)
            if (dx != 0 || dy != 0)
                boundaryFill8(x + dx, y + dy, colorRelleno, colorBorde);
}
```

```cpp
// Flood Fill iterativo: rellena con 4 u 8 vecinos usando una pila explícita, sin recursión. (SesionIII.pdf, pp. 13-14, 24)
#include <graphics.h>
#include <stack>
#include <utility>

void floodFillIterativo(int x, int y, int colorNuevo, int colorOriginal, bool ocho = false) {
    if (colorNuevo == colorOriginal) return;
    std::stack<std::pair<int, int>> pila;
    auto visitar = [&](int a, int b) {
        if (a < 0 || b < 0 || a > getmaxx() || b > getmaxy()) return;
        if (getpixel(a, b) != colorOriginal) return;
        putpixel(a, b, colorNuevo);
        pila.push({a, b});
    };
    visitar(x, y);
    while (!pila.empty()) {
        auto p = pila.top();
        pila.pop();
        int a = p.first, b = p.second;
        visitar(a - 1, b);
        visitar(a + 1, b);
        visitar(a, b - 1);
        visitar(a, b + 1);
        if (ocho) {
            visitar(a - 1, b - 1);
            visitar(a + 1, b - 1);
            visitar(a - 1, b + 1);
            visitar(a + 1, b + 1);
        }
    }
}
```

```cpp
// Boundary Fill iterativo: rellena hasta el borde usando una pila explícita y 4 u 8 vecinos. (Adaptación de SesionIII.pdf, pp. 13-16, 24)
#include <graphics.h>
#include <stack>
#include <utility>

void boundaryFillIterativo(int x, int y, int colorRelleno, int colorBorde, bool ocho = false) {
    if (colorRelleno == colorBorde) return;
    std::stack<std::pair<int, int>> pila;
    auto visitar = [&](int a, int b) {
        if (a < 0 || b < 0 || a > getmaxx() || b > getmaxy()) return;
        int c = getpixel(a, b);
        if (c == colorBorde || c == colorRelleno) return;
        putpixel(a, b, colorRelleno);
        pila.push({a, b});
    };
    visitar(x, y);
    while (!pila.empty()) {
        auto p = pila.top();
        pila.pop();
        for (int dy = -1; dy <= 1; dy++) {
            for (int dx = -1; dx <= 1; dx++) {
                if (dx == 0 && dy == 0) continue;
                if (!ocho && dx != 0 && dy != 0) continue;
                visitar(p.first + dx, p.second + dy);
            }
        }
    }
}
```

```cpp
// Operaciones con vectores 2D: calcula diferencias, magnitudes, sumas y productos. (U2 - SesionI.pdf, pp. 4-5)
#include <cmath>

struct Vector2 { double x, y; };

// Vector desde P hasta Q.
Vector2 diferencia(Vector2 p, Vector2 q) {
    return {q.x - p.x, q.y - p.y};
}

// Magnitud del vector.
double magnitud(Vector2 v) {
    return std::sqrt(v.x * v.x + v.y * v.y);
}

// Suma dos vectores.
Vector2 suma(Vector2 u, Vector2 v) {
    return {u.x + v.x, u.y + v.y};
}

// Multiplica un vector por un escalar.
Vector2 productoEscalar(double k, Vector2 v) {
    return {k * v.x, k * v.y};
}

// Calcula el producto punto.
double productoPunto(Vector2 u, Vector2 v) {
    return u.x * v.x + u.y * v.y;
}
```

```cpp
// Operaciones con matrices 2x2: suma, escala, multiplica, transpone y transforma un punto. (U2 - SesionI.pdf, pp. 6-8)
// Suma de matrices.
void sumar2(const double A[2][2], const double B[2][2], double C[2][2]) {
    for (int i = 0; i < 2; i++)
        for (int j = 0; j < 2; j++) C[i][j] = A[i][j] + B[i][j];
}

// Producto por escalar.
void escalar2(const double A[2][2], double k, double C[2][2]) {
    for (int i = 0; i < 2; i++)
        for (int j = 0; j < 2; j++) C[i][j] = k * A[i][j];
}

// Producto matricial (C distinto de A y B).
void multiplicar2(const double A[2][2], const double B[2][2], double C[2][2]) {
    for (int i = 0; i < 2; i++)
        for (int j = 0; j < 2; j++) {
            C[i][j] = 0;
            for (int k = 0; k < 2; k++) C[i][j] += A[i][k] * B[k][j];
        }
}

// Transpuesta (C distinto de A).
void transponer2(const double A[2][2], double C[2][2]) {
    for (int i = 0; i < 2; i++)
        for (int j = 0; j < 2; j++) C[j][i] = A[i][j];
}

// Producto matriz por punto.
void matrizPorPunto2(const double A[2][2], double& x, double& y) {
    double xn = A[0][0] * x + A[0][1] * y;
    double yn = A[1][0] * x + A[1][1] * y;
    x = xn; y = yn;
}
```

```cpp
// Traslación 2D: desplaza un vértice por tx y ty. (U2 - SesionI.pdf, pp. 10-11)
void traslacion(double& x, double& y, double tx, double ty) {
    x += tx;
    y += ty;
}
```

```cpp
// Escalamiento 2D: modifica el tamaño respecto al origen. (U2 - SesionI.pdf, pp. 12-13)
void escalamiento(double& x, double& y, double sx, double sy) {
    x *= sx;
    y *= sy;
}
```

```cpp
// Rotación 2D: gira un vértice respecto al origen; ángulo en grados, coordenadas cartesianas. (U2 - SesionI.pdf, pp. 14-15)
#include <cmath>

void rotacion(double& x, double& y, double grados) {
    double t = grados * std::acos(-1.0) / 180.0;
    double xn = x * std::cos(t) - y * std::sin(t);
    double yn = x * std::sin(t) + y * std::cos(t);
    x = xn;
    y = yn;
}
```

```cpp
// Reflexión 2D: refleja un vértice respecto a un eje o al origen. (U2 - SesionI.pdf, p. 16)
// Reflexión respecto al eje X.
void reflexionX(double& x, double& y) { y = -y; }

// Reflexión respecto al eje Y.
void reflexionY(double& x, double& y) { x = -x; }

// Reflexión respecto al origen.
void reflexionOrigen(double& x, double& y) { x = -x; y = -y; }
```

```cpp
// Corte (Shear): inclina una figura horizontal o verticalmente. (U2 - SesionI.pdf, p. 17)
// Corte horizontal.
void corteX(double& x, double& y, double shx) {
    x += shx * y;
}

// Corte vertical.
void corteY(double& x, double& y, double shy) {
    y += shy * x;
}
```

```cpp
// Coordenadas homogéneas y transformaciones compuestas: construye y aplica matrices 3x3. (U2 - SesionII.pdf, pp. 4-11, 17)
#include <array>
#include <cmath>
#include <stdexcept>

using Matriz3 = std::array<std::array<double, 3>, 3>;
using PuntoH = std::array<double, 3>;

// Convierte un punto cartesiano a coordenadas homogéneas.
PuntoH aHomogeneas(double x, double y) {
    return {x, y, 1};
}

// Recupera las coordenadas cartesianas (w distinto de cero).
void aCartesianas(const PuntoH& p, double& x, double& y) {
    if (p[2] == 0) throw std::invalid_argument("w no puede ser cero");
    x = p[0] / p[2];
    y = p[1] / p[2];
}

// Matriz de traslación.
Matriz3 T(double tx, double ty) {
    return {{{1, 0, tx}, {0, 1, ty}, {0, 0, 1}}};
}

// Matriz de escalamiento.
Matriz3 S(double sx, double sy) {
    return {{{sx, 0, 0}, {0, sy, 0}, {0, 0, 1}}};
}

// Matriz de rotación (ángulo en grados).
Matriz3 R(double grados) {
    double t = grados * std::acos(-1.0) / 180.0;
    double c = std::cos(t), s = std::sin(t);
    return {{{c, -s, 0}, {s, c, 0}, {0, 0, 1}}};
}

// Matriz de reflexión respecto al eje X.
Matriz3 RefX() {
    return {{{1, 0, 0}, {0, -1, 0}, {0, 0, 1}}};
}

// Multiplica dos matrices para componer transformaciones.
Matriz3 multiplicar3(const Matriz3& A, const Matriz3& B) {
    Matriz3 C{};
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            for (int k = 0; k < 3; k++) C[i][j] += A[i][k] * B[k][j];
    return C;
}

// Aplica una matriz homogénea a un punto columna.
PuntoH aplicar3(const Matriz3& M, const PuntoH& p) {
    PuntoH q{};
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) q[i] += M[i][j] * p[j];
    return q;
}

// Compone M2 * M1: primero M1, después M2.
Matriz3 componer(const Matriz3& M1, const Matriz3& M2) {
    return multiplicar3(M2, M1);
}

// Aplica una transformación afín a todos los vértices.
void transformarVertices(const Matriz3& M, double x[], double y[], int n) {
    for (int i = 0; i < n; i++) {
        PuntoH p = aplicar3(M, aHomogeneas(x[i], y[i]));
        aCartesianas(p, x[i], y[i]);
    }
}
```

```cpp
// Rotación respecto a un pivote: gira alrededor de (xp, yp) usando la composición de matrices del bloque anterior. (U2 - SesionII.pdf, pp. 12-13)
Matriz3 rotacionPivote(double xp, double yp, double grados) {
    return multiplicar3(T(xp, yp), multiplicar3(R(grados), T(-xp, -yp)));
}
```

```cpp
// Escalamiento respecto a un punto fijo: cambia tamaño sin mover el punto (xf, yf). (U2 - SesionII.pdf, pp. 14-15; usa el bloque de matrices 3x3)
Matriz3 escalamientoPuntoFijo(double xf, double yf, double sx, double sy) {
    return multiplicar3(T(xf, yf), multiplicar3(S(sx, sy), T(-xf, -yf)));
}
```

```cpp
// Reflexión sobre una recta: refleja respecto a y = m*x + b mediante matrices 3x3. (U2 - SesionII.pdf, p. 16; usa el bloque de matrices)
Matriz3 reflexionRecta(double m, double b) {
    double grados = std::atan(m) * 180.0 / std::acos(-1.0);
    return multiplicar3(T(0, b),
           multiplicar3(R(grados),
           multiplicar3(RefX(),
           multiplicar3(R(-grados), T(0, -b)))));
}
```
