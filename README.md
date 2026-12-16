[README.md](https://github.com/user-attachments/files/36451729/README.md)
# ULTIMA HORDA

Videojuego 2D de supervivencia infinita contra zombis, escrito en C++ con **SFML 3**.
El jugador avanza por un mundo procedural dividido en *chunks*, sobrevive a hordas
cada vez más grandes y acumula puntos. El progreso se guarda automáticamente.

## Requisitos

- Linux (el juego resuelve sus recursos desde la ruta del ejecutable).
- Compilador con C++20 (`g++`).
- SFML 3 instalada (probado con **SFML 3.1**), con los módulos
  `sfml-graphics`, `sfml-window`, `sfml-system` y `sfml-audio`.
- `pkg-config`.

En algunas distribuciones SFML 3 aún no está empaquetada; en ese caso hay que
compilarla desde el código fuente. Comprueba que
`pkg-config --modversion sfml-graphics` devuelve una versión 3.x.

## Compilación y ejecución

```bash
make
./ultima_horda
```

También puedes usar `make run`. Para limpiar el binario: `make clean`.

El ejecutable debe permanecer en la carpeta del proyecto (junto a `assets/`),
porque los recursos y las partidas se buscan en la ruta del ejecutable.

## Controles

| Acción | Tecla / ratón |
|---|---|
| Moverse en cualquier dirección | `WASD` o flechas |
| Apuntar | Ratón |
| Disparar | Clic izquierdo (mantener para fuego automático) |
| Recargar manualmente | `R` |
| Pausa | `Esc` |
| Resolución nativa / siguiente común | `F10` |
| Pantalla completa | `F11` |
| Menús | Ratón, o flechas + `Enter` / `Espacio` |

El ratón solo se usa para apuntar; el jugador se mueve con el teclado y dispara
con el clic izquierdo.

El arma se recarga automáticamente al vaciar el cargador de 25 balas; la recarga
tarda 3 segundos. La munición de reserva es infinita. El jugador no puede correr.

## Cómo se juega

- El jugador tiene 100 de vida y se mueve a velocidad 100.
- La cámara sigue al jugador por un mundo infinito generado por *chunks*.
  Solo se mantienen cargados los chunks visibles.
- Las hordas aparecen desde distintas direcciones y pueden llegar a tener hasta
  50 zombis simultáneos. Cada horda superada da paso a otra más numerosa.
- Los zombis que están dentro de la vista emiten ocasionalmente su sonido de
  caminar, con volumen según su distancia al jugador y un máximo de tres a la
  vez. Las mordidas usan el efecto `bite.wav`.
- Los botiquines curan 50 puntos. Si la vida supera 100, el exceso se muestra
  como sobrecuración y puede acumularse hasta un máximo de 200.
- La ametralladora aparece en el mapa con un 20 % de probabilidad por chunk
  (puede coincidir con un botiquín, pero no superponerse). Al recogerla otorga
  10 segundos de disparo infinito, sin recargar, con el mismo intervalo entre
  disparos que la AK-47 (0,10 s) y 10 de daño por disparo. Al terminar se vuelve
  a la AK-47 con la munición que tuvieras; si estaba recargando, queda
  totalmente cargada. Recoger otra reinicia el contador a 10 segundos.
- Al morir se borra la partida. La mejor puntuación se conserva.

### Enemigos

| Enemigo | Vida | Velocidad | Daño | Puntos |
|---|---:|---:|---|---:|
| Zombi normal | 100 | 50 | 10 cada 1 s | 10 |
| Zombi velocista | 50 | 150 | 5 × 3 mordidas cada 2 s | 20 |
| Zombi tanque | 200 | 25 | 50 cada 3 s | 50 |

## Guardado

- `save.dat`: partida actual (puntuación, horda, posición, vida, munición,
  botiquines y ametralladoras recogidas, y tiempo restante de ametralladora).
  Se actualiza automáticamente, al pausar y al salir.
- `config.cfg`: volumen de música, volumen de efectos, brillo, resolución y
  mejor puntuación.

En el menú, **CONTINUAR** reanuda la última partida guardada. Al continuar se
reinicia la horda en la que estabas. Si no hay partida guardada, la opción
aparece desactivada.

## Ajustes

El panel de ajustes solo permite cambiar:

- Volumen de la música de fondo.
- Volumen de los efectos de sonido.
- Brillo de la imagen.

Se pueden modificar con el ratón (arrastrando los deslizadores) o con las
flechas izquierda/derecha. Si existe un `config.cfg` antiguo con una sola
clave `volume`, ese valor se usa como punto de partida para ambos volúmenes.

## Recursos

- Música: **Kevin MacLeod — Controlled Chaos** (`assets/controlled_chaos.mp3`).
- Fuente: **Press Start 2P** (`assets/fonts/PressStart2P-Regular.ttf`), licencia
  OFL incluida en `assets/fonts/OFL.txt`.
- Sprites de zombis: recortados y adaptados a partir de la referencia visual
  `zombies.png` proporcionada para el proyecto. Los tres tipos de enemigo usan
  variantes de color y escala del mismo set de animaciones.
- Árboles: `assets/sprites/trees/tree_dry.png`, sprite de árbol seco en pixel
  art extraído y limpiado a partir de la imagen de referencia
  `depositphotos_108621388-stock-illustration-pixel-art-trees-for-four`. Todos
  los árboles del mapa usan ese modelo con variaciones de escala y espejo.
- Suelo: `assets/sprites/terrain/ground_dirt.png`, textura repetible de tierra
  en pixel art obtenida de la zona de tierra (sin césped) de la imagen
  `pixel-art-terrain-free-vector.png`, con la paleta oscurecida para ambientar
  el juego. Se usa tanto en el mapa como en el fondo del menú.
- El jugador, las barricadas, los botiquines, la ametralladora y los efectos se
  dibujan de forma procedural en tiempo de ejecución.
- Efectos de sonido: `assets/sfx/`. El sonido de zombi `zombie.wav` es un
  fragmento de 3 s de «Zombie groan» de indieground (Freesound #235796), CC0,
  tomado del vídeo de ProFX indicado y convertido a WAV mono. El ataque usa
  `bite.wav`.

## Estructura del proyecto

```
.
├── Makefile
├── README.md
├── assets/
│   ├── controlled_chaos.mp3
│   ├── fonts/
│   ├── sfx/
│   └── sprites/zombie/
└── src/
    ├── game.hpp      # constantes, estructuras y clase Game
    ├── main.cpp      # punto de entrada y creación de la ventana
    ├── core.cpp      # inicialización, menús, guardado, assets y audio
    ├── update.cpp    # lógica de juego, IA, hordas y chunks
    └── render.cpp    # mundo, HUD, menús y efectos visuales
```

## Notas técnicas

- Renderizado interno a resolución virtual fija de 960×540 y escalado con
  *letterbox* a la ventana, para que el juego se vea igual en cualquier tamaño.
- El mundo se genera de forma determinista a partir de una semilla; los chunks
  que salen de la zona visible se descargan y se regeneran si vuelven a verse.
- Modo de prueba interno: `./ultima_horda --autotest` ejecuta una partida
  automática y termina imprimiendo un resumen. No está pensado para el jugador.
