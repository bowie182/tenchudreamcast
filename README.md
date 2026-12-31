# Tenchu para Dreamcast

*[English](README.en.md)*

Port de Tenchu para Dreamcast: el código original del juego de PS1 funciona en la consola, con las diez misiones, Rikimaru y Ayame, el
entrenamiento, las películas, los finales y el editor de misiones, todo en seis idiomas.

**Este repositorio no trae nada del juego:** ni el disco, ni imágenes o sonidos extraídos de él, ni la carátula, ni sus textos o traducciones.

- [Controles](#controles)
- [Trucos](#trucos)
- [Opciones](#opciones)
- [Misiones](#misiones)
- [Editor de misiones](#editor-de-misiones)
- [Compilar](#compilar)
- [Notas técnicas](docs/TECNICO.md)

## Controles

| Dreamcast | Función |
|---|---|
| PALANCA | Correr hacia donde apunta |
| L (mantenida) | Bloquear los golpes que vienen de frente |
| R (mantenida) | Fijar al enemigo más cercano; si no hay ninguno, mirar alrededor |
| R + PALANCA + A | Esquivar hacia ese lado |
| R + A | Esquivar hacia atrás |
| R + PALANCA ABAJO + A | Saltar hacia atrás |
| X | Atacar; al repetirlo se encadenan golpes |
| A | Saltar; contra una pared, rebotar en ella |
| A, y otra vez A en el aire con la PALANCA ADELANTE | Dar un segundo salto, con voltereta |
| B | Agacharse |
| Y | Usar el objeto elegido, incluido el gancho; los que se lanzan se apuntan manteniendo el botón |
| CRUCETA ARRIBA | Centrar la cámara |
| CRUCETA ABAJO (mantenida) | Ver el mapa |
| CRUCETA IZQUIERDA / DERECHA | Cambiar de objeto |
| START | Pausar; durante la pausa, Y + START abandona la misión |

Con un enemigo fijado, el personaje siempre lo mira y se mueve a su alrededor; al retroceder también bloquea.

Combinaciones:

| Movimiento | Botones |
|---|---|
| Rodar | B mantenido y dos toques en una dirección |
| Voltereta | ABAJO, ARRIBA, A (con la CRUCETA) |
| Estocada | ARRIBA, soltar, ARRIBA + X |
| Ataque en picada | X en el aire |
| Esquivar sin R | Dos toques de la PALANCA hacia el mismo lado |

En los menús, A acepta y B vuelve. START salta las escenas, las películas y la explicación de la misión.

## Trucos

- **Invencibilidad**: L + R + START la activa y la desactiva. Los golpes empujan, pero no quitan vida; caer al vacío sigue matando.
- Funcionan los códigos secretos del juego original, excepto el menú de sus autores.

## Opciones

- **Control**: ANALÓGICO, o TANQUE, como en la PS1: izquierda y derecha giran, arriba corre y abajo retrocede.
- **Cámara**: NORMAL, o SEGUIMIENTO, que se coloca sola detrás del personaje.
- **Cámara vertical**: INVERTIDA o NORMAL.
- **Idioma de los textos**: español, inglés, japonés, francés, italiano o portugués.
- **Idioma de las voces**: japonés, inglés, francés o italiano, en cualquier combinación con los textos.
- **Dificultad, sonido, volumen, música y récords**: iguales que en el juego original.
- **Vibración**: con el Jump Pack.
- **Memory card**: guarda y carga la partida en la VMU. Con el autoguardado, que viene activado, se guarda al terminar cada misión.

Durante la partida, la pantalla de la VMU muestra un mapa de lo que hay alrededor del personaje.

## Misiones

1. Castiga al mercader malvado
2. Entrega el mensaje secreto
3. Rescata al ninja cautivo
4. Supera el puesto de control
5. Ejecuta al ministro corrupto
6. Infíltrate en la secta Manji
7. Acaba con los piratas extranjeros
8. Cura a la princesa
9. Recupera el castillo
10. Libera a la princesa

## Editor de misiones

La opción EDITOR de la pantalla de título abre el editor de la edición japonesa del juego. Trae 16 misiones para jugar y permite crear, probar
y guardar misiones propias. START abre las órdenes (misión, terreno, personajes, patrullas, probar, guardar, salir).

| Mando | Terreno | Personajes | Patrullas |
|---|---|---|---|
| A | Poner | Poner | Elegir; dar un paso o esperar |
| B | Borrar | Quitar | Volver un paso atrás |
| X | Girar | | |
| Y (mantenida) | Ver en 3D | Ver en 3D | Ver en 3D |
| L / R | Otra pieza | Otra clase de personaje | Ir a otro personaje |
| START | Órdenes | Órdenes | Terminar la ronda u órdenes |

Donde se borra el suelo queda un vacío que no se puede pisar; para que alguien caiga, usá la pieza FOSO. En la lista de EDITAR MISIÓN, Y borra la
elegida, después de pedir confirmación.

El editor también se puede usar con teclado y mouse:

| Mando | Teclado | Mouse |
|---|---|---|
| PALANCA | FLECHAS | MOVER |
| A | ENTER O ESPACIO | BOTÓN IZQUIERDO |
| B | RETROCESO O SUPR | BOTÓN DERECHO |
| X | R | |
| Y | V | |
| L / R | Q / E, O RE PÁG / AV PÁG | RUEDA |
| START | ESC | BOTÓN DEL MEDIO O LATERAL |

### Compartir una misión

- **Por VMU**: cada misión es un archivo aparte, de 4 o 5 bloques. Se puede copiar con el menú de archivos de la consola o conectar esa VMU.
- **Por códigos QR**: en la pantalla que muestra la misión antes de jugarla, Y la convierte en códigos. Se leen con el teléfono, que abre
  [la página del port](https://bowie182.github.io/tenchudreamcast/), junta los códigos y da el archivo para la tarjeta SD. La misión no se
  manda a ningún servidor.
- **Por tarjeta SD**: el archivo va en la carpeta `TENCHU` de una tarjeta FAT16 o FAT32, en un **lector conectado al puerto serie**. La SD del
  GDEMU no sirve: el juego no puede leerla. También hace falta una VMU.

## Compilar

Lo que hay en este repositorio **no alcanza** para armar la imagen. También hacen falta:

- el disco original japonés del juego (SLPS-01901), en una imagen propia;
- los archivos con los textos y la carátula, que no se publican: `tools/languages.py`, `tools/portuguese.py`, `tools/editor.py` y
  `disc/0GDTEX.PVR`;
- [KallistiOS](https://github.com/KallistiOS/KallistiOS), `ffmpeg` y Pillow;
- [tenchu-decomp](https://github.com/Fuuzetsu/tenchu-decomp), en la carpeta de al lado o en `TENCHU_DECOMP=`.

```
make DISC="/ruta/ninja (track 1).bin"      # build/tenchu.cdi
make check CC32="/ruta/a/gcc -m32"         # pruebas en la PC
make check CC32=... MODEL=AYAME            # las mismas, con Ayame
make test DISC=...                         # capturas de Flycast en build/shots
```

## Créditos

Tenchu es de sus dueños; este port no tiene relación con ellos. Está hecho sobre
[tenchu-decomp](https://github.com/Fuuzetsu/tenchu-decomp), [KallistiOS](https://github.com/KallistiOS/KallistiOS) y PsyZ (licencia MIT, en
`third_party/psyz`).
