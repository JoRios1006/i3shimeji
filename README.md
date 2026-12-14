# Barra XMB y Shimeji para i3/X11

Dos utilidades ligeras escritas en C con **SDL3** y **X11** diseñadas para integrarse en el gestor de ventanas **i3** sin necesidad de un compositor externo (como Picom):

1. **`barra`**: Una barra de estado inferior inspirada en la interfaz *XrossMediaBar (XMB)* con ondas animadas que cambian de color según el mes, partículas flotantes, control de espacios de trabajo de i3 con efectos de sonido sintetizados, reloj e indicadores vectoriales (volumen, batería y CPU).
2. **`shimeji`**: Una mascota de escritorio que se sitúa en el fondo (detrás de las ventanas activas) utilizando la extensión `XShape` para recortar su silueta. Reacciona cuando cierras o mueves ventanas que la tapaban, pasea por encima de la barra y muestra globos de diálogo.

---

## Requisitos y dependencias

Necesitarás un compilador de C (`gcc` o `clang`), `pkg-config` y las cabeceras de desarrollo de **SDL3**, **X11** y **Xext**, además de algunas herramientas en tiempo de ejecución:

* **Bibliotecas de desarrollo:**
  * `sdl3`
  * `sdl3-ttf` (para `barra`)
  * `sdl3-image` (para `shimeji`)
  * `x11` y `xext` (X11 Shape Extension)
* **Dependencias en tiempo de ejecución:**
  * `i3` (para el socket IPC de `barra`)
  * `fontconfig` (`fc-match`, opcional si pasas la ruta de una fuente `.ttf` a `barra`)
  * `wpctl` (PipeWire/WirePlumber, para mostrar y controlar el volumen desde `barra`)
  * `ffmpeg` (necesario únicamente si usas animaciones `.webm` con canal alfa en `shimeji`)

### Instalación de dependencias en distros comunes

**Arch Linux:**
```bash
sudo pacman -S gcc pkgconf sdl3 sdl3_ttf sdl3_image libx11 libxext ffmpeg wireplumber
```

**Debian / Ubuntu (versiones con SDL3 en repositorios):**
```bash
sudo apt install build-essential pkg-config libsdl3-dev libsdl3-ttf-dev libsdl3-image-dev libx11-dev libxext-dev ffmpeg wireplumber
```

---

## Compilación

Clona o descarga ambos archivos fuente (`barra.c` y `shimeji.c`) en el mismo directorio y compílalos con los siguientes comandos:

```bash
# Compilar la barra
gcc barra.c -o barra $(pkg-config --cflags --libs sdl3 sdl3-ttf x11) -lm

# Compilar el shimeji
gcc shimeji.c -o shimeji $(pkg-config --cflags --libs sdl3 sdl3-image x11 xext)
```

*(Opcional)* Puedes mover los binarios compilados a tu ruta local de ejecutables:
```bash
mkdir -p ~/.local/bin
mv barra shimeji ~/.local/bin/
```

---

## Uso y ejemplos

### 1. `barra`

Se ejecuta indicando opcionalmente la ruta a una tipografía TrueType (`.ttf`). Si no se especifica, intentará buscar *Open Sans Light* mediante `fc-match`.

```bash
./barra /usr/share/fonts/TTF/OpenSans-Light.ttf
```

**Controles:**
* **Clic izquierdo** sobre el nombre de un espacio de trabajo: cambia a dicho workspace.
* **Rueda del ratón** (arriba/abajo) en cualquier parte de la barra: sube o baja el volumen del sistema un 5%.

---

### 2. `shimeji`

Acepta dos modos de funcionamiento para los gráficos y un archivo opcional con frases personalizadas:

```bash
./shimeji <sprite.png | carpeta_animaciones> [frases.txt]
```

#### Modo A: Imagen estática (`.png`)
Ideal para una imagen con fondo transparente (canal alfa). Si tiene que caminar, dará pequeños saltos:
```bash
./shimeji ~/imagenes/mono.png
```

#### Modo B: Carpeta de animaciones (`.webm`)
Permite animaciones fluidas con transparencia (VP8/VP9 con canal alfa) decodificadas al vuelo mediante `ffmpeg`. Crea una carpeta (por ejemplo, `~/mono/`) con los siguientes archivos:
* `quieto.webm` *(obligatorio)*: animación en reposo.
* `camina.webm` *(opcional)*: animación al desplazarse (se voltea horizontalmente según la dirección).
* `habla.webm` *(opcional)*: animación mientras tiene el globo de texto abierto.

```bash
./shimeji ~/mono/
```

#### Personalizar frases (`frases.txt`)
Crea un archivo de texto plano con una frase por línea (máximo 256 frases, 127 caracteres por línea; se recomienda evitar tildes/caracteres multibyte debido a la fuente depurada integrada de SDL):

```text
Otra vez tu? Ponte a trabajar.
Ese bug no se va a arreglar solo.
Bebiste agua hoy?
Cierra unas pestanas, por favor.
```

Ejecútalo pasando el archivo como segundo argumento:
```bash
./shimeji ~/mono/ ~/mono/frases.txt
```

**Controles:**
* **Clic izquierdo** sobre la mascota: fuerza que diga una nueva frase.
* **Clic derecho** sobre la mascota: cierra el programa.

---

## Ejemplo de integración en i3

Para iniciar ambos programas automáticamente con tu sesión de **i3**, añade las siguientes líneas a tu archivo de configuración (`~/.config/i3/config`) y asegúrate de desactivar `bar { ... }` si usabas `i3bar`:

```i3config
# Iniciar la barra estilo XMB en la parte inferior
exec_always --no-startup-id killall -q barra; ~/.local/bin/barra /usr/share/fonts/TTF/DejaVuSans.ttf

# Iniciar la mascota de escritorio por encima de la barra
exec_always --no-startup-id killall -q shimeji; ~/.local/bin/shimeji ~/.config/i3/mono ~/.config/i3/frases.txt
```

Recarga la configuración de i3 (`$mod+Shift+r`) para aplicar los cambios.
