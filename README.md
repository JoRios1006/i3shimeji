# Barra XMB y Shimeji para i3/X11

Dos utilidades ligeras escritas en C con **SDL3** y **X11** diseñadas para integrarse en el gestor de ventanas **i3** sin necesidad de un compositor externo (como Picom):

1. **`barra`**: Una barra de estado inferior inspirada en la interfaz *XrossMediaBar (XMB)* con ondas animadas que cambian de color según el mes, partículas flotantes, control de espacios de trabajo de i3 con efectos de sonido sintetizados, reloj e indicadores vectoriales interactivos (volumen, brillo, Wi-Fi, batería y CPU).
2. **`shimeji`**: Una mascota de escritorio que se sitúa en el fondo (detrás de las ventanas activas) utilizando la extensión `XShape` para recortar su silueta. Reacciona cuando cierras o mueves ventanas que la tapaban, pasea por encima de la barra y muestra globos de diálogo.

## Requisitos y dependencias

Necesitarás un compilador de C (`gcc` o `clang`), `pkg-config` y las cabeceras de desarrollo de **SDL3**, **X11** y **Xext**, además de algunas herramientas en tiempo de ejecución:

- **Bibliotecas de desarrollo:**
  - `sdl3`
  - `sdl3-ttf` (para `barra`)
  - `sdl3-image` (para `shimeji`)
  - `x11` y `xext` (X11 Shape Extension)
- **Dependencias en tiempo de ejecución:**
  - `i3` (para el socket IPC de `barra`)
  - `fontconfig` (`fc-match`) y la fuente *Open Sans* (opcional si pasas la ruta de otra fuente `.ttf` a `barra`)
  - `wpctl` (PipeWire/WirePlumber, para mostrar, silenciar y controlar el volumen desde `barra`)
  - `brightnessctl` (para leer y ajustar el brillo de la pantalla desde `barra`)
  - `nmcli` (NetworkManager, para escanear redes Wi-Fi, ver señal y conectarse desde `barra`)
  - `ffmpeg` (necesario únicamente si usas animaciones `.webm` con canal alfa en `shimeji`)

### Instalación de dependencias en distros comunes

**Fedora:**

```bash
sudo dnf install gcc pkgconf-pkg-config SDL3-devel SDL3_ttf-devel SDL3_image-devel libX11-devel libXext-devel open-sans-fonts brightnessctl NetworkManager wireplumber ffmpeg
```

**Arch Linux:**

```bash
sudo pacman -S gcc pkgconf sdl3 sdl3_ttf sdl3_image libx11 libxext ttf-opensans brightnessctl networkmanager wireplumber ffmpeg
```

**Debian / Ubuntu (versiones con SDL3 en repositorios):**

```bash
sudo apt install build-essential pkg-config libsdl3-dev libsdl3-ttf-dev libsdl3-image-dev libx11-dev libxext-dev fonts-open-sans brightnessctl network-manager wireplumber ffmpeg
```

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

## Uso y ejemplos

### 1. `barra`

Si tienes instalada la fuente *Open Sans* (por ejemplo, con el paquete `open-sans-fonts`), puedes ejecutarla directamente sin argumentos:

```bash
./barra
```

También puedes indicarle la ruta a cualquier otra tipografía TrueType (`.ttf`):

```bash
./barra /usr/share/fonts/TTF/DejaVuSans.ttf
```

**Controles e indicadores interactivos:**

- **Espacios de trabajo (izquierda):**
  - **Clic izquierdo** sobre el nombre de un espacio de trabajo: cambia a dicho workspace.
- **Volumen (icono de altavoz):**
  - **Clic izquierdo:** silencia o reactiva el audio (`mute` toggle).
  - **Rueda del ratón (arriba/abajo):** sube o baja el volumen del sistema un 5%.
- **Brillo (icono de sol):**
  - **Rueda del ratón (arriba/abajo):** sube o baja el brillo de la pantalla un 5% mediante `brightnessctl`.
- **Wi-Fi (icono de ondas):**
  - **Clic izquierdo:** escanea y despliega las redes disponibles directamente sobre la barra.
  - **Rueda del ratón (arriba/abajo):** desplaza horizontalmente la lista de redes cuando el panel está abierto.
  - **Clic izquierdo sobre una red:** se conecta automáticamente si ya es conocida o abierta; si requiere contraseña nueva, captura el teclado para escribirla en la propia barra (`Enter` para conectar, `Esc` para cancelar).
  - **Clic derecho** (o cualquier botón distinto al izquierdo): cierra el panel de redes.
- **Batería:**
  - Muestra el porcentaje junto a una batería de 5 segmentos que se anima cuando el cargador (`AC`) está conectado y se ilumina en rojo al bajar del 20%.

### 2. `shimeji`

Acepta dos modos de funcionamiento para los gráficos y un archivo opcional con frases personalizadas:

```bash
./shimeji <sprite.png | carpeta_animaciones> [frases.txt]
```

#### Modo A: Imagen estática (`.png`)

Ideal para una imagen con fondo transparente (canal alfa). Si tiene que caminar, dará pequeños saltos:

```bash
./shimeji ~/imagenes/mascota.png
```

#### Modo B: Carpeta de animaciones (`.webm`)

Permite animaciones fluidas con transparencia (VP8/VP9 con canal alfa) decodificadas al vuelo mediante `ffmpeg`. Crea una carpeta (por ejemplo, `~/mascota/`) con los siguientes archivos:

- `quieto.webm` *(obligatorio)*: animación en reposo.
- `camina.webm` *(opcional)*: animación al desplazarse (se voltea horizontalmente según la dirección).
- `habla.webm` *(opcional)*: animación mientras tiene el globo de texto abierto.

```bash
./shimeji ~/mascota/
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
./shimeji ~/mascota/ ~/mascota/frases.txt
```

**Controles:**

- **Clic izquierdo** sobre la mascota: fuerza que diga una nueva frase.
- **Clic derecho** sobre la mascota: cierra el programa.

## Ejemplo de integración en i3

Para iniciar ambos programas automáticamente con tu sesión de **i3**, añade las siguientes líneas a tu archivo de configuración (`~/.config/i3/config`) y asegúrate de desactivar `bar { ... }` si usabas `i3bar`:

```i3config
# Iniciar la barra estilo XMB en la parte inferior
exec_always --no-startup-id killall -q barra; ~/.local/bin/barra

# Iniciar la mascota de escritorio por encima de la barra
exec_always --no-startup-id killall -q shimeji; ~/.local/bin/shimeji ~/.config/i3/mascota ~/.config/i3/frases.txt
```

Recarga la configuración de i3 (`$mod+Shift+r`) para aplicar los cambios.
