// AudioWave - reproduccion de audio y reconstruccion grafica de portadas
// Proyecto para Graficos por Computadora - Linux

#include "portada.h"

#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <SDL2/SDL_mixer.h>
#include <SDL2/SDL_ttf.h>

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#define ANCHO 1200
#define ALTO 800
#define MUESTRAS 1024

typedef enum {
    TX_TITULO = 0,
    TX_AYUDA,
    TX_NOMBRE,
    TX_AVISO,
    TX_LBL_ORIG,
    TX_LBL_REC,
    TX_SIN_ORIG,
    TX_SIN_REC,
    TX_LBL_ONDA,
    TX_TIEMPO,
    TX_ALGORITMO,
    TX_VOLUMEN,
    TX_BTN_MENOS,
    TX_BTN_MAS,
    TX_BTN_VISTA,
    TX_COUNT
} TextoSlot;

typedef struct {
    SDL_Texture *tex;
    int w;
    int h;
    char texto[256];
} TextoCache;

// Estado de la aplicacion

typedef struct {
    SDL_Window *ventana;
    SDL_Renderer *render;
    TTF_Font *fuente;
    TTF_Font *fuente_pequena;
    SDL_mutex *mutex;

    Mix_Music *musica;
    Portada portada;
    TextoCache textos[TX_COUNT];

    float muestras[MUESTRAS];
    unsigned int indice;
    int disponibles;

    char nombre[256];
    char aviso[256];
    char temporal[PATH_MAX];
    double duracion;
    double posicion_pausa;
    Uint64 inicio_ms;
    int pausada;
    int volumen;
    int mostrar_portada;
} Aplicacion;

// Captura la senal PCM que realmente se esta reproduciendo.
// SDL_mixer entrega aqui audio stereo de 16 bits, sin alterar la musica.

static void SDLCALL capturar_audio(void *usuario, Uint8 *stream, int longitud) {
    Aplicacion *app = usuario;
    const Sint16 *pcm = (const Sint16 *)stream;
    int fotogramas = longitud / (2 * (int)sizeof(Sint16));

    SDL_LockMutex(app->mutex);
    for (int i = 0; i < fotogramas; i += 8) {
        float izquierdo = pcm[2 * i] / 32768.0f;
        float derecho = pcm[2 * i + 1] / 32768.0f;
        app->muestras[app->indice] = (izquierdo + derecho) * 0.5f;
        app->indice = (app->indice + 1) % MUESTRAS;
        if (app->disponibles < MUESTRAS) app->disponibles++;
    }
    SDL_UnlockMutex(app->mutex);
}

static void reiniciar_muestras(Aplicacion *app) {
    SDL_LockMutex(app->mutex);
    memset(app->muestras, 0, sizeof(app->muestras));
    app->indice = 0;
    app->disponibles = 0;
    SDL_UnlockMutex(app->mutex);
}

// Extrae la portada incrustada con FFmpeg, sin ejecutar el nombre como shell.

static int extraer_portada(const char *audio, const char *imagen) {
    pid_t pid = fork();
    if (pid < 0) return 0;
    if (pid == 0) {
        FILE *descartar = fopen("/dev/null", "w");
        if (descartar) {
            dup2(fileno(descartar), STDOUT_FILENO);
            dup2(fileno(descartar), STDERR_FILENO);
            fclose(descartar);
        }
        execlp("ffmpeg", "ffmpeg", "-nostdin", "-hide_banner",
               "-loglevel", "error", "-y", "-i", audio, "-map", "0:v:0",
               "-frames:v", "1", "-an", imagen, (char *)NULL);
        _exit(127);
    }
    int estado = 0;
    if (waitpid(pid, &estado, 0) < 0) return 0;
    return WIFEXITED(estado) && WEXITSTATUS(estado) == 0 &&
           access(imagen, R_OK) == 0;
}

static int buscar_portada_local(const char *audio, char *salida,
                                size_t capacidad) {
    const char *archivos[] = {
        "cover.jpg", "cover.png", "folder.jpg", "folder.png",
        "front.jpg", "front.png"};
    const char *barra = strrchr(audio, '/');
    size_t largo = barra ? (size_t)(barra - audio + 1) : 0;

    for (size_t i = 0; i < sizeof(archivos) / sizeof(archivos[0]); i++) {
        if (largo + strlen(archivos[i]) + 1 >= capacidad) continue;
        if (largo) memcpy(salida, audio, largo);
        strcpy(salida + largo, archivos[i]);
        if (access(salida, R_OK) == 0) return 1;
    }
    return 0;
}

// Fallback cuando SDL_mixer no puede informar la duracion.

static double consultar_duracion(const char *archivo) {
    int fd[2];
    if (pipe(fd) != 0) return -1;
    pid_t pid = fork();
    if (pid < 0) { close(fd[0]); close(fd[1]); return -1; }
    if (pid == 0) {
        close(fd[0]);
        dup2(fd[1], STDOUT_FILENO);
        close(fd[1]);
        execlp("ffprobe", "ffprobe", "-v", "error", "-show_entries",
               "format=duration", "-of", "default=noprint_wrappers=1:nokey=1",
               archivo, (char *)NULL);
        _exit(127);
    }
    close(fd[1]);
    char resultado[64] = {0};
    ssize_t leidos = read(fd[0], resultado, sizeof(resultado) - 1);
    close(fd[0]);
    waitpid(pid, NULL, 0);
    return leidos > 0 ? atof(resultado) : -1;
}

static double posicion_audio(Aplicacion *app) {
    if (!app->musica) return 0;
    if (app->pausada) return app->posicion_pausa;
    if (!Mix_PlayingMusic())
        return app->duracion > 0 ? app->duracion : 0;

    double posicion = Mix_GetMusicPosition(app->musica);
    if (posicion >= 0) return posicion;
    return (SDL_GetTicks64() - app->inicio_ms) / 1000.0;
}

static int cargar_cancion(Aplicacion *app, const char *ruta) {
    Mix_Music *nueva = Mix_LoadMUS(ruta);
    if (!nueva) {
        snprintf(app->aviso, sizeof(app->aviso),
                 "No se pudo abrir el audio: %.160s", Mix_GetError());
        fprintf(stderr, "%s\n", app->aviso);
        return 0;
    }

    Mix_HaltMusic();
    if (app->musica) Mix_FreeMusic(app->musica);
    app->musica = nueva;
    reiniciar_muestras(app);

    double duracion = Mix_MusicDuration(nueva);
    if (duracion <= 0) duracion = consultar_duracion(ruta);
    app->duracion = duracion;
    app->pausada = 0;
    app->posicion_pausa = 0;

    const char *nombre = strrchr(ruta, '/');
    nombre = nombre ? nombre + 1 : ruta;
    snprintf(app->nombre, sizeof(app->nombre), "%s", nombre);

    char archivo[PATH_MAX + 32] = {0};
    if (app->temporal[0]) {
        snprintf(archivo, sizeof(archivo), "%s/portada.png", app->temporal);
        unlink(archivo);
    }

    int encontrada = archivo[0] && extraer_portada(ruta, archivo);
    if (!encontrada)
        encontrada = buscar_portada_local(ruta, archivo, sizeof(archivo));

    int portada_ok = cargar_portada(&app->portada, app->render,
                                    encontrada ? archivo : NULL);

    if (Mix_PlayMusic(app->musica, 0) < 0) {
        snprintf(app->aviso, sizeof(app->aviso),
                 "No se pudo reproducir: %.160s", Mix_GetError());
        return 0;
    }

    app->inicio_ms = SDL_GetTicks64();
    snprintf(app->aviso, sizeof(app->aviso),
             portada_ok ? "Portada detectada. Reconstruyendo contornos."
                        : "No hay portada incrustada: prueba cover.jpg junto al audio.");
    return 1;
}

static void reiniciar_cancion(Aplicacion *app) {
    if (!app->musica) return;
    Mix_HaltMusic();
    reiniciar_muestras(app);
    reiniciar_reconstruccion(&app->portada);
    if (Mix_PlayMusic(app->musica, 0) == 0) {
        app->pausada = 0;
        app->posicion_pausa = 0;
        app->inicio_ms = SDL_GetTicks64();
    }
}

static void alternar_pausa(Aplicacion *app) {
    if (!app->musica) return;
    if (app->pausada) {
        Mix_ResumeMusic();
        app->inicio_ms = SDL_GetTicks64() -
            (Uint64)(app->posicion_pausa * 1000.0);
        app->pausada = 0;
    } else if (Mix_PlayingMusic()) {
        app->posicion_pausa = posicion_audio(app);
        Mix_PauseMusic();
        app->pausada = 1;
    }
}

// Selector nativo de Linux Mint mediante Zenity (ademas de arrastrar archivos).

static int seleccionar_archivo(char *ruta, size_t capacidad) {
    FILE *proceso = popen(
        "zenity --file-selection --title='AudioWave: elegir cancion' "
        "--file-filter='Audio | *.mp3 *.wav *.ogg *.flac *.opus *.m4a' "
        "2>/dev/null", "r");
    if (!proceso) return 0;
    int ok = fgets(ruta, (int)capacidad, proceso) != NULL;
    pclose(proceso);
    if (!ok) return 0;
    ruta[strcspn(ruta, "\r\n")] = 0;
    return ruta[0] != 0;
}

// Interfaz SDL2

static SDL_Color color(Uint8 r, Uint8 g, Uint8 b) {
    return (SDL_Color){r, g, b, 255};
}

static void rectangulo(SDL_Renderer *r, SDL_Rect zona, SDL_Color c) {
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    SDL_RenderFillRect(r, &zona);
}

static void texto_cache(Aplicacion *app, TextoSlot slot, TTF_Font *fuente,
                        const char *cadena, int x, int y, SDL_Color c) {
    if (!fuente || !cadena || !cadena[0]) return;
    TextoCache *cache = &app->textos[slot];
    if (!cache->tex || strncmp(cache->texto, cadena, sizeof(cache->texto)) != 0) {
        if (cache->tex) {
            SDL_DestroyTexture(cache->tex);
            cache->tex = NULL;
        }
        SDL_Surface *superficie = TTF_RenderUTF8_Blended(fuente, cadena, c);
        if (!superficie) return;
        cache->tex = SDL_CreateTextureFromSurface(app->render, superficie);
        cache->w = superficie->w;
        cache->h = superficie->h;
        SDL_FreeSurface(superficie);
        if (!cache->tex) return;
        snprintf(cache->texto, sizeof(cache->texto), "%s", cadena);
    }
    SDL_Rect destino = {x, y, cache->w, cache->h};
    SDL_RenderCopy(app->render, cache->tex, NULL, &destino);
}

static void liberar_textos_cache(Aplicacion *app) {
    for (int i = 0; i < TX_COUNT; i++) {
        if (app->textos[i].tex) {
            SDL_DestroyTexture(app->textos[i].tex);
            app->textos[i].tex = NULL;
        }
    }
}

static TTF_Font *abrir_fuente(int puntos) {
    const char *rutas[] = {
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/liberation2/LiberationSans-Regular.ttf",
        "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf"};
    for (size_t i = 0; i < sizeof(rutas) / sizeof(rutas[0]); i++) {
        TTF_Font *f = TTF_OpenFont(rutas[i], puntos);
        if (f) return f;
    }
    return NULL;
}

static void dibujar_onda(Aplicacion *app) {
    float onda[MUESTRAS] = {0};
    unsigned int indice;
    SDL_LockMutex(app->mutex);
    memcpy(onda, app->muestras, sizeof(onda));
    indice = app->indice;
    SDL_UnlockMutex(app->mutex);

    SDL_Rect panel = {60, 570, 1080, 140};
    rectangulo(app->render, panel, color(19, 29, 46));
    texto_cache(app, TX_LBL_ONDA, app->fuente_pequena,
                "SEÑAL DE AUDIO EN TIEMPO REAL",
                78, 580, color(147, 210, 226));

    SDL_SetRenderDrawColor(app->render, 48, 76, 91, 255);
    SDL_RenderDrawLine(app->render, 78, 646, 1122, 646);
    SDL_SetRenderDrawColor(app->render, 75, 225, 170, 255);
    SDL_Point puntos[MUESTRAS];
    for (int i = 0; i < MUESTRAS; i++) {
        puntos[i].x = 78 + i * 1044 / (MUESTRAS - 1);
        puntos[i].y = 646 - (int)(onda[(indice + i) % MUESTRAS] * 52.0f);
    }
    SDL_RenderDrawLines(app->render, puntos, MUESTRAS);
}

static void ajustar_volumen(Aplicacion *app, int nuevo_volumen) {
    if (nuevo_volumen < 0) nuevo_volumen = 0;
    if (nuevo_volumen > MIX_MAX_VOLUME) nuevo_volumen = MIX_MAX_VOLUME;
    app->volumen = nuevo_volumen;
    Mix_VolumeMusic(app->volumen);
}

static void dibujar_volumen(Aplicacion *app) {
    SDL_Renderer *r = app->render;
    int porcentaje = (app->volumen * 100 + MIX_MAX_VOLUME / 2) / MIX_MAX_VOLUME;
    char etiqueta[24];
    snprintf(etiqueta, sizeof(etiqueta), "VOL %3d%%", porcentaje);
    texto_cache(app, TX_VOLUMEN, app->fuente_pequena, etiqueta,
                868, 37, color(183, 193, 209));

    SDL_Rect btn_menos = {965, 34, 24, 24};
    SDL_Rect btn_mas = {1115, 34, 24, 24};
    rectangulo(r, btn_menos, color(21, 31, 48));
    rectangulo(r, btn_mas, color(21, 31, 48));
    texto_cache(app, TX_BTN_MENOS, app->fuente_pequena, "-",
                973, 36, color(225, 232, 240));
    texto_cache(app, TX_BTN_MAS, app->fuente_pequena, "+",
                1121, 36, color(225, 232, 240));

    rectangulo(r, (SDL_Rect){997, 42, 110, 8}, color(48, 65, 82));
    int ancho = (110 * app->volumen) / MIX_MAX_VOLUME;
    if (ancho > 0)
        rectangulo(r, (SDL_Rect){997, 42, ancho, 8}, color(75, 225, 170));
}

static void dibujar_interfaz(Aplicacion *app, double progreso, double posicion) {
    SDL_Renderer *r = app->render;
    rectangulo(r, (SDL_Rect){0, 0, ANCHO, ALTO}, color(10, 16, 29));
    rectangulo(r, (SDL_Rect){0, 0, ANCHO, 6}, color(62, 218, 170));

    texto_cache(app, TX_TITULO, app->fuente, "AudioWave",
                60, 30, color(94, 236, 195));

    SDL_Rect btn_vista = {680, 34, 165, 24};
    rectangulo(r, btn_vista,
               app->mostrar_portada ? color(30, 48, 72) : color(21, 31, 48));
    texto_cache(app, TX_BTN_VISTA, app->fuente_pequena,
                app->mostrar_portada ? "Ocultar portada" : "Ver portada",
                app->mostrar_portada ? 696 : 714, 36, color(225, 232, 240));

    dibujar_volumen(app);
    texto_cache(app, TX_AYUDA, app->fuente_pequena,
                "O abrir  |  Arrastra audio  |  ESPACIO pausa  |  R repetir  |  V portada  |  ↑/↓ volumen  |  ESC salir",
                60, 80, color(183, 193, 209));

    char nombre[85];
    snprintf(nombre, sizeof(nombre), "%.76s", app->musica ? app->nombre :
             "Elige una cancion para comenzar");
    texto_cache(app, TX_NOMBRE, app->fuente_pequena, nombre,
                60, 108, color(225, 232, 240));
    texto_cache(app, TX_AVISO, app->fuente_pequena, app->aviso,
                60, 133, color(122, 174, 194));

    if (app->mostrar_portada) {
        rectangulo(r, (SDL_Rect){60, 164, 510, 385}, color(21, 31, 48));
        rectangulo(r, (SDL_Rect){630, 164, 510, 385}, color(21, 31, 48));
        texto_cache(app, TX_LBL_ORIG, app->fuente_pequena, "PORTADA ORIGINAL",
                    80, 177, color(228, 233, 238));
        texto_cache(app, TX_LBL_REC, app->fuente_pequena,
                    "CONTORNOS RECONSTRUIDOS",
                    650, 177, color(228, 233, 238));

        SDL_Rect original = {165, 217, LADO_PORTADA, LADO_PORTADA};
        SDL_Rect reconstruida = {735, 217, LADO_PORTADA, LADO_PORTADA};
        rectangulo(r, original, color(18, 26, 39));
        rectangulo(r, reconstruida, color(18, 26, 39));
        if (app->portada.imagen)
            SDL_RenderCopy(r, app->portada.imagen, NULL, &original);
        if (app->portada.reconstruccion)
            SDL_RenderCopy(r, app->portada.reconstruccion, NULL, &reconstruida);
        if (!app->portada.disponible) {
            texto_cache(app, TX_SIN_ORIG, app->fuente_pequena,
                        "Sin portada disponible",
                        222, 354, color(131, 145, 166));
            texto_cache(app, TX_SIN_REC, app->fuente_pequena, "Sin contornos",
                        819, 354, color(131, 145, 166));
        }
    } else {
        rectangulo(r, (SDL_Rect){345, 164, 510, 385}, color(21, 31, 48));
        texto_cache(app, TX_LBL_REC, app->fuente_pequena,
                    "CONTORNOS RECONSTRUIDOS",
                    365, 177, color(228, 233, 238));

        SDL_Rect reconstruida = {450, 217, LADO_PORTADA, LADO_PORTADA};
        rectangulo(r, reconstruida, color(18, 26, 39));
        if (app->portada.reconstruccion)
            SDL_RenderCopy(r, app->portada.reconstruccion, NULL, &reconstruida);
        if (!app->portada.disponible) {
            texto_cache(app, TX_SIN_REC, app->fuente_pequena, "Sin contornos",
                        534, 354, color(131, 145, 166));
        }
    }

    dibujar_onda(app);

    rectangulo(r, (SDL_Rect){60, 744, 1080, 8}, color(48, 65, 82));
    int ancho = (int)(1080.0 * progreso);
    rectangulo(r, (SDL_Rect){60, 744, ancho, 8}, color(75, 225, 170));

    char tiempo[90];
    int s = (int)posicion;
    int total = app->duracion > 0 ? (int)app->duracion : 0;
    snprintf(tiempo, sizeof(tiempo), "%02d:%02d / %02d:%02d",
             s / 60, s % 60, total / 60, total % 60);
    texto_cache(app, TX_TIEMPO, app->fuente_pequena, tiempo,
                60, 766, color(185, 202, 220));
    texto_cache(app, TX_ALGORITMO, app->fuente_pequena,
                "Contornos: Sobel + Bresenham",
                780, 766, color(122, 174, 194));
    SDL_RenderPresent(r);
}

static void procesar_tecla(Aplicacion *app, SDL_Keycode tecla, int repetida) {
    if (!repetida) {
        if (tecla == SDLK_SPACE) alternar_pausa(app);
        if (tecla == SDLK_r) reiniciar_cancion(app);
        if (tecla == SDLK_v) app->mostrar_portada = !app->mostrar_portada;
        if (tecla == SDLK_o) {
            char ruta[PATH_MAX] = {0};
            if (seleccionar_archivo(ruta, sizeof(ruta))) cargar_cancion(app, ruta);
        }
    }
    if (tecla == SDLK_UP || tecla == SDLK_PLUS ||
        tecla == SDLK_KP_PLUS || tecla == SDLK_EQUALS) {
        ajustar_volumen(app, app->volumen + 8);
    } else if (tecla == SDLK_DOWN || tecla == SDLK_MINUS ||
               tecla == SDLK_KP_MINUS) {
        ajustar_volumen(app, app->volumen - 8);
    }
}

int main(int argc, char *argv[]) {
    Aplicacion app = {0};
    int sdl_ok = 0, ttf_ok = 0, mixer_ok = 0;
    int salida = 1;

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) != 0) {
        fprintf(stderr, "Error SDL: %s\n", SDL_GetError());
        return 1;
    }
    sdl_ok = 1;
    IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);
    if (TTF_Init() == 0) ttf_ok = 1;

    if (Mix_OpenAudio(44100, AUDIO_S16SYS, 2, 1024) < 0) {
        fprintf(stderr, "Error SDL_mixer: %s\n", Mix_GetError());
        goto terminar;
    }
    mixer_ok = 1;
    Mix_Init(MIX_INIT_MP3 | MIX_INIT_OGG | MIX_INIT_FLAC);
    app.mutex = SDL_CreateMutex();
    if (!app.mutex) goto terminar;

    app.ventana = SDL_CreateWindow("AudioWave - Visualizacion y Reconstruccion",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, ANCHO, ALTO,
        SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE);
    if (!app.ventana) goto terminar;

    app.render = SDL_CreateRenderer(app.ventana, -1,
                                   SDL_RENDERER_ACCELERATED |
                                   SDL_RENDERER_PRESENTVSYNC);
    if (!app.render)
        app.render = SDL_CreateRenderer(app.ventana, -1, SDL_RENDERER_SOFTWARE);
    if (!app.render) goto terminar;
    SDL_RenderSetLogicalSize(app.render, ANCHO, ALTO);
    SDL_SetRenderDrawBlendMode(app.render, SDL_BLENDMODE_BLEND);

    app.fuente = abrir_fuente(30);
    app.fuente_pequena = abrir_fuente(16);
    snprintf(app.aviso, sizeof(app.aviso),
             "Arrastra una cancion o presiona O para seleccionarla.");
    app.volumen = MIX_MAX_VOLUME;

    // Directorio temporal para la portada incrustada.
    snprintf(app.temporal, sizeof(app.temporal), "/tmp/audiowave-XXXXXX");
    if (!mkdtemp(app.temporal)) app.temporal[0] = 0;

    Mix_SetPostMix(capturar_audio, &app);
    if (argc > 1) cargar_cancion(&app, argv[1]);
    salida = 0;

    int continuar = 1;
    int arrastrando_volumen = 0;
    while (continuar) {
        SDL_Event evento;
        while (SDL_PollEvent(&evento)) {
            if (evento.type == SDL_QUIT) continuar = 0;
            if (evento.type == SDL_KEYDOWN) {
                if (evento.key.keysym.sym == SDLK_ESCAPE && !evento.key.repeat)
                    continuar = 0;
                else
                    procesar_tecla(&app, evento.key.keysym.sym,
                                   evento.key.repeat);
            }
            if (evento.type == SDL_DROPFILE) {
                cargar_cancion(&app, evento.drop.file);
                SDL_free(evento.drop.file);
            }
            if (evento.type == SDL_MOUSEWHEEL && evento.wheel.y != 0) {
                ajustar_volumen(&app, app.volumen + evento.wheel.y * 8);
            }
            if (evento.type == SDL_MOUSEBUTTONUP) {
                arrastrando_volumen = 0;
            }
            if (evento.type == SDL_MOUSEMOTION && arrastrando_volumen) {
                float mx, my;
                SDL_RenderWindowToLogical(app.render, evento.motion.x,
                                          evento.motion.y, &mx, &my);
                ajustar_volumen(&app,
                    (int)lround(((double)mx - 997.0) / 110.0 * MIX_MAX_VOLUME));
            }
            if (evento.type == SDL_MOUSEBUTTONDOWN) {
                float mx, my;
                // Convertir coordenadas de ventana a coordenadas logicas.
                SDL_RenderWindowToLogical(app.render, evento.button.x,
                                          evento.button.y, &mx, &my);
                if (my >= 34 && my <= 58 && mx >= 680 && mx <= 845) {
                    app.mostrar_portada = !app.mostrar_portada;
                } else if (my >= 34 && my <= 58 && mx >= 965 && mx <= 989) {
                    ajustar_volumen(&app, app.volumen - 8);
                } else if (my >= 34 && my <= 58 && mx >= 1115 && mx <= 1139) {
                    ajustar_volumen(&app, app.volumen + 8);
                } else if (my >= 34 && my <= 58 && mx >= 997 && mx <= 1107) {
                    arrastrando_volumen = 1;
                    ajustar_volumen(&app,
                        (int)lround(((double)mx - 997.0) / 110.0 * MIX_MAX_VOLUME));
                } else if (app.musica && app.duracion > 0 &&
                           my >= 740 && my <= 757 && mx >= 60 && mx <= 1140) {
                    double destino = ((double)mx - 60) / 1080 * app.duracion;
                    if (Mix_SetMusicPosition(destino) == 0) {
                        app.inicio_ms = SDL_GetTicks64() - (Uint64)(destino * 1000);
                        if (app.pausada) app.posicion_pausa = destino;
                        reiniciar_reconstruccion(&app.portada);
                    }
                }
            }
        }

        Uint64 frame_inicio = SDL_GetTicks64();
        double posicion = posicion_audio(&app);
        double progreso = app.duracion > 0 ? posicion / app.duracion :
                          (app.musica ? posicion / 180.0 : 0.0);
        if (progreso < 0) progreso = 0;
        if (progreso > 1) progreso = 1;
        avanzar_reconstruccion(&app.portada, progreso);
        dibujar_interfaz(&app, progreso, posicion);
        Uint64 duracion_frame = SDL_GetTicks64() - frame_inicio;
        if (duracion_frame < 16)
            SDL_Delay((Uint32)(16 - duracion_frame));
    }

terminar:
    if (mixer_ok) {
        Mix_HaltMusic();
        Mix_SetPostMix(NULL, NULL);
    }
    if (app.musica) Mix_FreeMusic(app.musica);
    liberar_portada(&app.portada);
    liberar_textos_cache(&app);
    if (app.temporal[0]) {
        char imagen[PATH_MAX];
        snprintf(imagen, sizeof(imagen), "%s/portada.png", app.temporal);
        unlink(imagen);
        rmdir(app.temporal);
    }
    if (app.fuente) TTF_CloseFont(app.fuente);
    if (app.fuente_pequena) TTF_CloseFont(app.fuente_pequena);
    if (app.render) SDL_DestroyRenderer(app.render);
    if (app.ventana) SDL_DestroyWindow(app.ventana);
    if (app.mutex) SDL_DestroyMutex(app.mutex);
    if (mixer_ok) { Mix_CloseAudio(); Mix_Quit(); }
    if (ttf_ok) TTF_Quit();
    IMG_Quit();
    if (sdl_ok) SDL_Quit();
    return salida;
}
