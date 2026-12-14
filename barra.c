/* barra.c - barra estilo XMB para i3
 * gcc barra.c -o barra $(pkg-config --cflags --libs sdl3 sdl3-ttf x11) -lm
 * ./barra [fuente.ttf]
 */
#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define H 44
#define SEG 96
#define NP 40

static SDL_Renderer *ren;
static TTF_Font *fuente;
static struct { char nombre[64]; bool foco, urge; SDL_FRect r; } ws[20];
static int nws, sock = -1, vol = -1, bat = -1;

/* IPC de i3: "i3-ipc" + largo + tipo + datos */
static char *i3(Uint32 tipo, const char *msg) {
    char cab[14] = "i3-ipc";
    Uint32 n = strlen(msg);
    memcpy(cab + 6, &n, 4);
    memcpy(cab + 10, &tipo, 4);
    if (write(sock, cab, 14) != 14 || write(sock, msg, n) != (ssize_t)n) return NULL;
    if (recv(sock, cab, 14, MSG_WAITALL) != 14) return NULL;
    memcpy(&n, cab + 6, 4);
    char *r = calloc(n + 1, 1);
    if (n && recv(sock, r, n, MSG_WAITALL) != (ssize_t)n) { free(r); return NULL; }
    return r;
}
static bool conectar(void) {
    struct sockaddr_un a = {.sun_family = AF_UNIX};
    FILE *f = popen("i3 --get-socketpath", "r");
    if (!f) return false;
    if (fgets(a.sun_path, sizeof a.sun_path, f)) a.sun_path[strcspn(a.sun_path, "\n")] = 0;
    pclose(f);
    sock = socket(AF_UNIX, SOCK_STREAM, 0);
    return connect(sock, (struct sockaddr *)&a, sizeof a) == 0;
}
static void leer_ws(void) {
    char *j = i3(1, "");
    if (!j) return;
    nws = 0;
    for (char *p = strstr(j, "\"name\":\""); p && nws < 20; nws++) {
        p += 8;
        char *sig = strstr(p, "\"name\":\"");
        if (sig) sig[0] = 0;
        snprintf(ws[nws].nombre, 64, "%.*s", (int)strcspn(p, "\""), p);
        ws[nws].foco = strstr(p, "\"focused\":true") != NULL;
        ws[nws].urge = strstr(p, "\"urgent\":true") != NULL;
        if (sig) sig[0] = '"';
        p = sig;
    }
    free(j);
}

static float cpu(void) {
    static unsigned long long at, ai;
    unsigned long long v[8] = {0}, t = 0;
    FILE *f = fopen("/proc/stat", "r");
    if (!f) return 0;
    if (fscanf(f, "cpu %llu %llu %llu %llu %llu %llu %llu %llu",
               v, v+1, v+2, v+3, v+4, v+5, v+6, v+7) < 4) v[0] = 0;
    fclose(f);
    for (int i = 0; i < 8; i++) t += v[i];
    unsigned long long idle = v[3] + v[4];
    float u = t > at ? 1.0f - (float)(idle - ai) / (t - at) : 0;
    at = t; ai = idle;
    return u;
}
static void estado(void) {
    float v;
    FILE *f = popen("wpctl get-volume @DEFAULT_AUDIO_SINK@ 2>/dev/null", "r");
    if (f) {
        if (fscanf(f, "Volume: %f", &v) == 1) vol = (int)(v * 100 + .5f);
        pclose(f);
    }
    bat = -1;
    for (int i = 0; i < 2 && bat < 0; i++) {
        char r[64];
        snprintf(r, sizeof r, "/sys/class/power_supply/BAT%d/capacity", i);
        if ((f = fopen(r, "r"))) {
            if (fscanf(f, "%d", &bat) != 1) bat = -1;
            fclose(f);
        }
    }
}

/* iconos vectoriales: distancia con signo, borde suave */
static float caja_d(float x, float y, float cx, float cy, float a, float b) {
    float dx = SDL_fabsf(x - cx) - a, dy = SDL_fabsf(y - cy) - b;
    float ex = SDL_max(dx, 0), ey = SDL_max(dy, 0);
    return SDL_sqrtf(ex * ex + ey * ey) + SDL_min(SDL_max(dx, dy), 0);
}
static float forma(int i, float x, float y) {
    if (i == 0) { /* altavoz */
        float cono = SDL_max(SDL_max(2 - x + 3, x - 11), SDL_fabsf(y - 11) - (x - 2));
        float r = SDL_sqrtf((x - 11) * (x - 11) + (y - 11) * (y - 11));
        float arco = SDL_max(SDL_fabsf(r - 6) - 1, 13 - x);
        return SDL_min(SDL_min(cono, arco), caja_d(x, y, 4.5f, 11, 2.5f, 3));
    }
    if (i == 1) /* bateria */
        return SDL_min(SDL_fabsf(caja_d(x, y, 10, 11, 8, 5)) - .8f, caja_d(x, y, 20, 11, 1, 2));
    if (i == 2) { /* chip */
        float d = SDL_fabsf(caja_d(x, y, 11, 11, 6, 6)) - .8f;
        for (int k = -1; k <= 1; k++) {
            d = SDL_min(d, caja_d(x, y, 11 + k * 4, 11, .7f, 10) > 0 || SDL_fabsf(y - 11) < 7
                               ? 9 : caja_d(x, y, 11 + k * 4, 11, .7f, 10));
            d = SDL_min(d, SDL_fabsf(x - 11) < 7 ? 9 : caja_d(x, y, 11, 11 + k * 4, 10, .7f));
        }
        return d;
    }
    /* 3: punto luminoso */
    float r = SDL_sqrtf((x - 11) * (x - 11) + (y - 11) * (y - 11)) / 11;
    float a = SDL_max(1 - r, 0);
    return .5f - a * a;
}
static SDL_Texture *icono(int i) {
    Uint8 px[22 * 22 * 4];
    for (int y = 0; y < 22; y++)
        for (int x = 0; x < 22; x++) {
            Uint8 *p = px + (y * 22 + x) * 4;
            p[0] = p[1] = p[2] = 255;
            p[3] = (Uint8)(SDL_clamp(.5f - forma(i, x + .5f, y + .5f), 0, 1) * 255);
        }
    SDL_Texture *t = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, 22, 22);
    SDL_UpdateTexture(t, NULL, px, 22 * 4);
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    return t;
}
static void pintar(SDL_Texture *t, float x, float y, float w, float h, Uint8 a) {
    SDL_FRect r = {x, y, w, h};
    SDL_SetTextureAlphaMod(t, a);
    SDL_RenderTexture(ren, t, NULL, &r);
}
/* texto blanco con sombra; devuelve el ancho */
static int texto(float x, const char *s, Uint8 a, bool dibujar) {
    int w = 0, h = 0;
    TTF_GetStringSize(fuente, s, 0, &w, &h);
    if (!dibujar) return w;
    SDL_Surface *sf = TTF_RenderText_Blended(fuente, s, 0, (SDL_Color){255, 255, 255, 255});
    if (!sf) return w;
    SDL_Texture *t = SDL_CreateTextureFromSurface(ren, sf);
    float y = (H - h) / 2;
    SDL_SetTextureColorMod(t, 0, 0, 0);
    pintar(t, x + 1, y + 1, w, h, a / 3);
    SDL_SetTextureColorMod(t, 255, 255, 255);
    pintar(t, x, y, w, h, a);
    SDL_DestroyTexture(t);
    SDL_DestroySurface(sf);
    return w;
}
/* franja entre dos curvas, alfa distinto arriba y abajo */
static void franja(const float *a, const float *b, float ancho, SDL_FColor ca, SDL_FColor cb) {
    SDL_Vertex v[SEG * 6];
    for (int i = 0; i < SEG; i++) {
        float x0 = ancho * i / SEG, x1 = ancho * (i + 1) / SEG;
        SDL_Vertex q[4] = {{{x0, a[i]}, ca, {0, 0}}, {{x1, a[i + 1]}, ca, {0, 0}},
                           {{x0, b[i]}, cb, {0, 0}}, {{x1, b[i + 1]}, cb, {0, 0}}};
        const int o[6] = {0, 1, 2, 1, 3, 2};
        for (int k = 0; k < 6; k++) v[i * 6 + k] = q[o[k]];
    }
    SDL_RenderGeometry(ren, NULL, v, SEG * 6, NULL, 0);
}
static void fondo(float ancho, float t, int mes) {
    static const Uint32 tono[12] = {0x8a8f99, 0xa08a2c, 0x5f9a3a, 0xc75d86, 0x2f7d46, 0x6d52a8,
                                    0x1f9a9c, 0x1f4fb0, 0x8c3d96, 0xb98a1e, 0x8a5a32, 0xb03038};
    Uint32 c = tono[mes];
    float r = (c >> 16) / 255.f, g = ((c >> 8) & 255) / 255.f, b = (c & 255) / 255.f;
    float a[SEG + 1], d[SEG + 1], e[SEG + 1];
    for (int i = 0; i <= SEG; i++) { a[i] = 0; d[i] = H; }
    franja(a, d, ancho, (SDL_FColor){r * .25f, g * .25f, b * .25f, 1}, (SDL_FColor){r, g, b, 1});
    for (int k = 0; k < 3; k++) {
        for (int i = 0; i <= SEG; i++) {
            float f = i * 6.28f / SEG;
            a[i] = 20 + k * 4 + SDL_sinf(f * (1 + k * .6f) + t * (.35f + k * .12f)) * 11;
            d[i] = a[i] + 9 + SDL_sinf(f * 2 - t * .3f + k) * 6;
            e[i] = a[i] - 1.5f;
        }
        franja(e, a, ancho, (SDL_FColor){1, 1, 1, 0}, (SDL_FColor){1, 1, 1, .28f});
        franja(a, d, ancho, (SDL_FColor){1, 1, 1, .18f}, (SDL_FColor){1, 1, 1, 0});
    }
}
static void clic(SDL_AudioStream *au) {
    static float m[2400]; /* 50 ms a 48 kHz */
    for (int i = 0; i < 2400; i++) {
        float t = i / 48000.f;
        m[i] = (SDL_sinf(t * 6.2832f * 2100) + .5f * SDL_sinf(t * 6.2832f * 3150))
               * SDL_expf(-t * 140) * .12f;
    }
    if (au) { SDL_ClearAudioStream(au); SDL_PutAudioStreamData(au, m, sizeof m); }
}

int main(int argc, char **argv) {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "x11");
    if (!SDL_Init(SDL_INIT_VIDEO) || !TTF_Init() || !conectar()) return 1;
    char ruta[512] = "";
    if (argc > 1) snprintf(ruta, sizeof ruta, "%s", argv[1]);
    else {
        FILE *f = popen("fc-match -f '%{file}' 'Open Sans:light'", "r");
        if (f) { if (!fgets(ruta, sizeof ruta, f)) ruta[0] = 0; pclose(f); }
    }
    fuente = TTF_OpenFont(ruta, 17);
    if (!fuente) { SDL_Log("fuente: %s", SDL_GetError()); return 1; }
    SDL_Rect p;
    SDL_GetDisplayBounds(SDL_GetPrimaryDisplay(), &p);
    SDL_Window *w = SDL_CreateWindow("barra", p.w, H, SDL_WINDOW_HIDDEN | SDL_WINDOW_BORDERLESS);
    ren = SDL_CreateRenderer(w, NULL);
    if (!ren) return 1;
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);

    SDL_PropertiesID pr = SDL_GetWindowProperties(w);
    Display *d = SDL_GetPointerProperty(pr, SDL_PROP_WINDOW_X11_DISPLAY_POINTER, NULL);
    Window win = SDL_GetNumberProperty(pr, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0);
    Atom dock = XInternAtom(d, "_NET_WM_WINDOW_TYPE_DOCK", False);
    XChangeProperty(d, win, XInternAtom(d, "_NET_WM_WINDOW_TYPE", False), XA_ATOM, 32,
                    PropModeReplace, (unsigned char *)&dock, 1);
    long strut[12] = {0, 0, 0, H, 0, 0, 0, 0, 0, 0, p.x, p.x + p.w - 1};
    XChangeProperty(d, win, XInternAtom(d, "_NET_WM_STRUT_PARTIAL", False), XA_CARDINAL, 32,
                    PropModeReplace, (unsigned char *)strut, 12);
    SDL_SetWindowPosition(w, p.x, p.y + p.h - H);
    SDL_ShowWindow(w);

    SDL_AudioStream *au = NULL;
    if (SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        SDL_AudioSpec sp = {SDL_AUDIO_F32, 1, 48000};
        au = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &sp, NULL, NULL);
        if (au) SDL_ResumeAudioStreamDevice(au);
    }
    SDL_Texture *ic[4];
    for (int i = 0; i < 4; i++) ic[i] = icono(i);

    float uso = 0, sel = 0, selw = 0;
    char antes[64] = "";
    Uint64 t_ws = 0, t_cpu = 0, t_info = 0, previo = 0;
    for (bool vivo = true; vivo;) {
        Uint64 t = SDL_GetTicks();
        float dt = (t - previo) / 1000.f;
        previo = t;
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT) vivo = false;
            if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_LEFT) {
                SDL_FPoint m = {e.button.x, e.button.y};
                for (int i = 0; i < nws; i++)
                    if (SDL_PointInRectFloat(&m, &ws[i].r)) {
                        char c[96];
                        snprintf(c, sizeof c, "workspace \"%s\"", ws[i].nombre);
                        free(i3(0, c));
                        t_ws = 0;
                    }
            }
            if (e.type == SDL_EVENT_MOUSE_WHEEL) {
                free(i3(0, e.wheel.y > 0
                    ? "exec --no-startup-id wpctl set-volume -l 1 @DEFAULT_AUDIO_SINK@ 5%+"
                    : "exec --no-startup-id wpctl set-volume @DEFAULT_AUDIO_SINK@ 5%-"));
                clic(au);
                t_info = t + 100;
            }
        }
        if (t >= t_ws) { leer_ws(); t_ws = t + 100; }
        if (t >= t_cpu) { uso = cpu(); t_cpu = t + 1000; }
        if (t >= t_info) { estado(); t_info = t + 3000; }

        time_t ahora = time(NULL);
        struct tm *tm = localtime(&ahora);
        fondo(p.w, t / 1000.f, tm->tm_mon);
        for (int i = 0; i < NP; i++) { /* particulas */
            float x = SDL_fmodf(i * 397.f + t * .004f * (1 + i % 4), p.w);
            float y = (i * 29) % H + SDL_sinf(t * .0007f + i) * 5;
            float tam = 3 + i % 4;
            pintar(ic[3], x, y, tam, tam, (Uint8)(110 + 90 * SDL_sinf(t * .002f + i * 2)));
        }

        float x = 16, k = 1 - SDL_expf(-dt * 14); /* easing */
        for (int i = 0; i < nws; i++) {
            float an = texto(0, ws[i].nombre, 0, false) + 28;
            ws[i].r = (SDL_FRect){x, 0, an, H};
            if (ws[i].foco) {
                sel += (x - sel) * k;
                selw += (an - selw) * k;
                if (strcmp(antes, ws[i].nombre)) {
                    if (antes[0]) clic(au);
                    snprintf(antes, sizeof antes, "%s", ws[i].nombre);
                }
            }
            x += an;
        }
        pintar(ic[3], sel - 12, -8, selw + 24, H + 16, 150);
        for (int i = 0; i < nws; i++) {
            if (ws[i].urge) pintar(ic[3], ws[i].r.x, 0, ws[i].r.w, H,
                                   (Uint8)(150 + 100 * SDL_sinf(t * .008f)));
            texto(ws[i].r.x + 14, ws[i].nombre, ws[i].foco ? 255 : 140, true);
        }

        char s[16];
        float der = p.w - 16;
        strftime(s, sizeof s, "%H:%M", tm);
        der -= texto(0, s, 0, false);
        texto(der, s, 255, true);
        int val[3] = {vol, bat, (int)(uso * 100)};
        for (int i = 0; i < 3; i++) {
            if (val[i] < 0) continue;
            snprintf(s, sizeof s, "%d%%", val[i]);
            der -= texto(0, s, 0, false) + 24;
            texto(der, s, 220, true);
            der -= 28;
            pintar(ic[i], der, 11, 22, 22, 210);
        }
        SDL_RenderPresent(ren);
        SDL_Delay(33);
    }
    for (int i = 0; i < 4; i++) SDL_DestroyTexture(ic[i]);
    SDL_DestroyAudioStream(au);
    TTF_CloseFont(fuente);
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(w);
    TTF_Quit();
    SDL_Quit();
    return 0;
}
