/* shimeji.c - mascota de fondo para i3/X11 con SDL3
 * gcc shimeji.c -o shimeji $(pkg-config --cflags --libs sdl3 sdl3-image x11 xext)
 * ./shimeji carpeta|sprite.png [frases.txt]
 * carpeta: quieto.webm (obligatorio), camina.webm, habla.webm. Requiere ffmpeg.
 */
#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>
#include <X11/Xlib.h>
#include <X11/extensions/shape.h>
#include <stdio.h>
#include <string.h>

#define ALTO_SPRITE 180
#define ANCHO 260
#define ALTO_GLOBO 70
#define ALTO (ALTO_GLOBO + ALTO_SPRITE + 4)
#define COLS 30
#define CUERPO (ALTO_GLOBO - 10) /* alto del globo sin piquito */
#define RADIO 12
#define MAX_LINEAS (CUERPO / 12)
#define MAX_FRASES 256
#define FPS 15
#define MAX_CUADROS 300

enum { QUIETO, CAMINA, HABLA, NANIM };
typedef struct { SDL_Surface *s[MAX_CUADROS]; SDL_Texture *t[MAX_CUADROS]; int n; } Anim;
static Anim anim[NANIM];

static char frases[MAX_FRASES][128] = {
    "Otra vez tu? Ponte a trabajar.",
    "Te pillaron holgazaneando, eh?",
    "La proxima pideme que vigile la puerta, tonto.",
    "Ese bug no se va a arreglar solo.",
    "Yo aqui limpiando y tu mirando memes.",
    "Bebiste agua hoy? No es que me importe.",
    "Segfault? Que sorpresa. Ninguna.",
    "Cierra unas pestanas, por favor.",
};
static int nfrases = 8;

static int ignora_error(Display *d, XErrorEvent *e) { (void)d; (void)e; return 0; }

static void cargar_frases(const char *ruta) {
    FILE *f = fopen(ruta, "r");
    if (!f) { perror(ruta); return; }
    int n = 0;
    while (n < MAX_FRASES && fgets(frases[n], sizeof frases[n], f)) {
        frases[n][strcspn(frases[n], "\r\n")] = 0;
        if (frases[n][0]) n++;
    }
    fclose(f);
    if (n) nfrases = n;
}

/* ffmpeg saca cuadros RGBA de ANCHO x ALTO_SPRITE. El decodificador libvpx conserva el alfa */
static void cargar_webm(Anim *a, const char *ruta) {
    static const char *dec[] = {"-c:v libvpx-vp9", "-c:v libvpx", ""};
    if (strchr(ruta, '\'')) return;
    for (int i = 0; i < 3 && !a->n; i++) {
        char cmd[2048];
        snprintf(cmd, sizeof cmd,
                 "ffmpeg -v quiet -nostdin %s -i '%s' -vf 'fps=%d,"
                 "scale=%d:%d:force_original_aspect_ratio=decrease,format=rgba,"
                 "pad=%d:%d:(ow-iw)/2:oh-ih:color=black@0' -f rawvideo -pix_fmt rgba -",
                 dec[i], ruta, FPS, ANCHO, ALTO_SPRITE, ANCHO, ALTO_SPRITE);
        FILE *f = popen(cmd, "r");
        if (!f) return;
        while (a->n < MAX_CUADROS) {
            SDL_Surface *s = SDL_CreateSurface(ANCHO, ALTO_SPRITE, SDL_PIXELFORMAT_RGBA32);
            if (fread(s->pixels, 1, (size_t)s->pitch * s->h, f) != (size_t)s->pitch * s->h) {
                SDL_DestroySurface(s);
                break;
            }
            a->s[a->n++] = s;
        }
        pclose(f);
    }
}

/* visible = al menos 5 de 9 puntos sin ventanas encima */
static bool se_ve(Display *d, Window yo, int x, int y, int w, int h) {
    Window r, p, *hijos = NULL;
    unsigned int n = 0;
    bool tapado[9] = {false}, encima = false;
    if (!XQueryTree(d, DefaultRootWindow(d), &r, &p, &hijos, &n)) return false;
    for (unsigned int i = 0; i < n; i++) {
        if (hijos[i] == yo) { encima = true; continue; }
        XWindowAttributes a;
        if (!encima || !XGetWindowAttributes(d, hijos[i], &a)) continue;
        if (a.map_state != IsViewable || a.class == InputOnly) continue;
        for (int k = 0; k < 9; k++) {
            int px = x + w * (k % 3 * 2 + 1) / 6;
            int py = y + h * (k / 3 * 2 + 1) / 6;
            if (px >= a.x && px < a.x + a.width && py >= a.y && py < a.y + a.height)
                tapado[k] = true;
        }
    }
    if (hijos) XFree(hijos);
    int libres = 0;
    for (int k = 0; k < 9; k++) libres += !tapado[k];
    return libres >= 5;
}

/* rectangulo redondeado + piquito triangular */
static bool en_globo(int x, int y) {
    if (y < CUERPO) {
        int dx = x < RADIO ? RADIO - x : x >= ANCHO - RADIO ? x - (ANCHO - RADIO - 1) : 0;
        int dy = y < RADIO ? RADIO - y : y >= CUERPO - RADIO ? y - (CUERPO - RADIO - 1) : 0;
        return dx * dx + dy * dy <= RADIO * RADIO;
    }
    int mitad = CUERPO + 8 - y;
    return mitad > 0 && SDL_abs(x - ANCHO / 2) <= mitad;
}

/* recorta la ventana: silueta del sprite + globo. No necesita compositor */
static void recortar(Display *d, Window win, SDL_Surface *s, bool espejo, bool globo) {
    static unsigned char bits[(ANCHO + 7) / 8 * ALTO];
    int paso = (ANCHO + 7) / 8;
    memset(bits, 0, sizeof bits);
    int ox = (ANCHO - s->w) / 2;
    for (int y = 0; y < ALTO; y++)
        for (int x = 0; x < ANCHO; x++) {
            bool on = globo && en_globo(x, y);
            int sx = x - ox, sy = y - ALTO_GLOBO;
            if (!on && sx >= 0 && sx < s->w && sy >= 0 && sy < s->h) {
                if (espejo) sx = s->w - 1 - sx;
                const Uint8 *px = (const Uint8 *)s->pixels + sy * s->pitch + sx * 4;
                on = px[3] > 127;
            }
            if (on) bits[y * paso + x / 8] |= 1 << (x % 8);
        }
    Pixmap m = XCreateBitmapFromData(d, win, (char *)bits, ANCHO, ALTO);
    XShapeCombineMask(d, win, ShapeBounding, 0, 0, m, ShapeSet);
    XFreePixmap(d, m);
    XFlush(d);
}

/* texto con salto de linea (cuenta bytes: mejor sin acentos) */
static void escribir(SDL_Renderer *ren, const char *t) {
    char lineas[MAX_LINEAS][COLS + 1];
    int total = 0;
    while (*t && total < MAX_LINEAS) {
        int n = (int)strlen(t);
        if (n > COLS) {
            n = COLS;
            while (n > 0 && t[n] != ' ') n--;
            if (!n) n = COLS;
        }
        memcpy(lineas[total], t, n);
        lineas[total++][n] = 0;
        t += n;
        while (*t == ' ') t++;
    }
    /* cada linea ocupa 12 px pero la letra mide 8 */
    float y = (CUERPO - (total * 12 - 4)) / 2.0f;
    for (int i = 0; i < total; i++, y += 12)
        SDL_RenderDebugText(ren, (ANCHO - (int)strlen(lineas[i]) * 8) / 2.0f, y, lineas[i]);
}

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "uso: %s sprite.png [frases.txt]\n", argv[0]); return 1; }
    if (argc > 2) cargar_frases(argv[2]);

    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "x11");
    if (!SDL_Init(SDL_INIT_VIDEO)) { SDL_Log("%s", SDL_GetError()); return 1; }

    SDL_PathInfo info;
    if (SDL_GetPathInfo(argv[1], &info) && info.type == SDL_PATHTYPE_DIRECTORY) {
        const char *nombres[NANIM] = {"quieto", "camina", "habla"};
        for (int i = 0; i < NANIM; i++) {
            char ruta[1024];
            snprintf(ruta, sizeof ruta, "%s/%s.webm", argv[1], nombres[i]);
            if (SDL_GetPathInfo(ruta, NULL)) cargar_webm(&anim[i], ruta);
        }
    } else {
        SDL_Surface *orig = IMG_Load(argv[1]);
        if (!orig) { SDL_Log("%s", SDL_GetError()); return 1; }
        int sw = orig->w * ALTO_SPRITE / orig->h, sh = ALTO_SPRITE;
        if (sw > ANCHO) { sh = sh * ANCHO / sw; sw = ANCHO; }
        SDL_Surface *esc = SDL_ScaleSurface(orig, sw, sh, SDL_SCALEMODE_LINEAR);
        SDL_Surface *spr = SDL_ConvertSurface(esc, SDL_PIXELFORMAT_RGBA32);
        SDL_DestroySurface(orig);
        SDL_DestroySurface(esc);
        anim[QUIETO].s[0] = spr;
        anim[QUIETO].n = 1;
    }
    if (!anim[QUIETO].n) { SDL_Log("no pude cargar quieto.webm / imagen"); return 1; }

    SDL_Window *w = SDL_CreateWindow("shimeji", ANCHO, ALTO,
                                     SDL_WINDOW_HIDDEN | SDL_WINDOW_BORDERLESS);
    SDL_Renderer *ren = w ? SDL_CreateRenderer(w, NULL) : NULL;
    if (!ren) { SDL_Log("%s", SDL_GetError()); return 1; }
    for (int i = 0; i < NANIM; i++)
        for (int k = 0; k < anim[i].n; k++)
            anim[i].t[k] = SDL_CreateTextureFromSurface(ren, anim[i].s[k]);

    SDL_PropertiesID pr = SDL_GetWindowProperties(w);
    Display *d = SDL_GetPointerProperty(pr, SDL_PROP_WINDOW_X11_DISPLAY_POINTER, NULL);
    Window win = (Window)SDL_GetNumberProperty(pr, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0);
    if (!d || !win) { SDL_Log("necesito X11"); return 1; }
    XSetErrorHandler(ignora_error);

    /* override-redirect: i3 no la gestiona, podemos dejarla al fondo */
    XSetWindowAttributes at = {.override_redirect = True};
    XChangeWindowAttributes(d, win, CWOverrideRedirect, &at);

    SDL_Rect area;
    SDL_GetDisplayBounds(SDL_GetPrimaryDisplay(), &area);
    float x = area.x + area.w - ANCHO - 40;
    int y = area.y + area.h - ALTO - 44 + 4; /* pies sobre barra.c (44 px) */

    recortar(d, win, anim[QUIETO].s[0], false, false);
    SDL_ShowWindow(w);
    XMoveWindow(d, win, (int)x, y);
    XLowerWindow(d, win);

    bool vivo = true, visto = false, globo = false, espejo = false;
    bool forma_globo = false, forma_espejo = false;
    SDL_Surface *forma = anim[QUIETO].s[0];
    int dir = 0, frase = 0;
    Uint64 fin_globo = 0, cambio = 0, revisar = 0;

    while (vivo) {
        Uint64 t = SDL_GetTicks();
        bool hablar = false;
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT) vivo = false;
            if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
                if (e.button.button == SDL_BUTTON_RIGHT) vivo = false;
                else hablar = true;
            }
        }
        if (t >= revisar) {
            revisar = t + 500;
            XLowerWindow(d, win);
            bool ahora = se_ve(d, win, (int)x, y, ANCHO, ALTO);
            if (ahora && !visto) hablar = true;
            visto = ahora;
        }
        if (hablar) {
            frase = (frase + 1 + SDL_rand(nfrases > 1 ? nfrases - 1 : 1)) % nfrases;
            globo = true;
            fin_globo = t + 5000;
        }
        if (t > fin_globo) globo = false;

        if (t > cambio) { /* pasear o quedarse quieta */
            dir = SDL_rand(3) - 1;
            cambio = t + 2000 + SDL_rand(5000);
        }
        if (dir && !globo && visto) {
            x += dir * 1.0f;
            espejo = dir > 0;
            if (x < area.x) { x = area.x; dir = 1; }
            if (x > area.x + area.w - ANCHO) { x = area.x + area.w - ANCHO; dir = -1; }
            XMoveWindow(d, win, (int)x, y);
        }
        int cual = globo ? HABLA : dir ? CAMINA : QUIETO;
        if (!anim[cual].n) cual = QUIETO;
        int k = (int)(t * FPS / 1000 % anim[cual].n);
        SDL_Surface *spr = anim[cual].s[k];
        if (globo != forma_globo || espejo != forma_espejo || spr != forma) {
            recortar(d, win, spr, espejo, globo);
            forma_globo = globo;
            forma_espejo = espejo;
            forma = spr;
        }

        SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
        SDL_RenderClear(ren);
        float salto = dir && !globo && !anim[CAMINA].n && (t / 200) % 2 ? 2 : 0;
        SDL_FRect dst = {(ANCHO - spr->w) / 2, ALTO_GLOBO + salto, spr->w, spr->h};
        SDL_RenderTextureRotated(ren, anim[cual].t[k], NULL, &dst, 0, NULL,
                                 espejo ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
        if (globo) {
            SDL_FRect g = {0, 0, ANCHO, ALTO_GLOBO}; /* la mascara da la forma */
            SDL_SetRenderDrawColor(ren, 77, 107, 254, 255);
            SDL_RenderFillRect(ren, &g);
            SDL_SetRenderDrawColor(ren, 255, 255, 255, 255);
            escribir(ren, frases[frase]);
        }
        SDL_RenderPresent(ren);
        SDL_Delay(visto ? 1000 / FPS / 2 : 250); /* oculta = casi sin CPU */
    }

    for (int i = 0; i < NANIM; i++)
        for (int k = 0; k < anim[i].n; k++) {
            SDL_DestroyTexture(anim[i].t[k]);
            SDL_DestroySurface(anim[i].s[k]);
        }
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(w);
    SDL_Quit();
    return 0;
}
