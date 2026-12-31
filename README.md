# Tenchu para Dreamcast

*[English](README.en.md)*

Port de Tenchu a Dreamcast: el código original del juego de PS1 funcionando en la consola, con las diez misiones, Rikimaru y Ayame, el
entrenamiento, las películas, los finales y el editor de misiones, en seis idiomas.

**Este repositorio no trae nada del juego:** ni el disco, ni imágenes o sonidos sacados de él, ni la carátula, ni sus textos o traducciones.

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
| Palanca | correr hacia donde apunta |
| L (mantenida) | bloquear los golpes que vienen de frente |
| R (mantenida) | fijar al enemigo más cercano; si no hay ninguno, mirar alrededor |
| R + palanca + A | esquivar hacia ese lado |
| R + A | esquivar hacia atrás |
| R + palanca abajo + A | saltar hacia atrás |
| X | atacar; repetido, encadena golpes |
| A | saltar; contra una pared, rebotar |
| A, y A en el aire con la palanca adelante | segundo salto, con voltereta |
| B | agacharse |
| Y | usar el objeto elegido, también el gancho; los que se lanzan se apuntan manteniéndolo |
| Cruceta arriba | centrar la cámara |
| Cruceta abajo (mantenida) | mapa |
| Cruceta izquierda / derecha | cambiar de objeto |
| Start | pausa; ahí, Y + Start abandona la misión |

Con un enemigo fijado, el personaje lo mira siempre y se mueve a su alrededor, y retroceder también bloquea.

Combinaciones:

| Movimiento | Botones |
|---|---|
| Rodar | B mantenido, y dos toques de una dirección |
| Voltereta | abajo, arriba, A (con la cruceta) |
| Estocada | arriba, soltar, arriba + X |
| Ataque en picada | X en el aire |
| Esquivar sin R | dos toques de la palanca hacia el mismo lado |

En los menús, A acepta y B vuelve. Start salta las escenas, las películas y la explicación de la misión.

## Trucos

- **Invencibilidad**: L + R + Start la enciende y la apaga. Los golpes empujan pero no quitan vida; caer al vacío sigue matando.
- Funcionan los códigos secretos del juego original, menos el menú de sus autores.

## Opciones

- **Control**: ANALÓGICO, o TANQUE, como en la PS1: izquierda y derecha giran, arriba corre y abajo retrocede.
- **Cámara**: NORMAL, o SEGUIMIENTO, que se pone sola detrás del personaje.
- **Cámara vertical**: INVERTIDA o NORMAL.
- **Idioma de los textos**: español, inglés, japonés, francés, italiano o portugués.
- **Idioma de las voces**: japonés, inglés, francés o italiano, en cualquier combinación con los textos.
- **Dificultad, sonido, volumen, música y récords**: las del juego original.
- **Vibración**: con el Jump Pack.
- **Memory card**: guarda y carga la partida en la VMU. Con el autoguardado, que empieza encendido, se guarda al terminar cada misión.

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

EDITOR, en el título, es el de la edición japonesa del juego: trae 16 misiones para jugar, y permite crear, probar y guardar las propias.
Start abre las órdenes (misión, terreno, personajes, patrullas, probar, guardar, salir).

| Mando | Terreno | Personajes | Patrullas |
|---|---|---|---|
| A | poner | poner | elegir; dar un paso, o esperar |
| B | borrar | quitar | un paso atrás |
| X | girar | | |
| Y (mantenida) | ver en 3D | ver en 3D | ver en 3D |
| L / R | otra pieza | otra clase de personaje | ir a otro personaje |
| Start | órdenes | órdenes | terminar la ronda, u órdenes |

Donde se borra el suelo queda un vacío que no se pisa; para que alguien caiga está la pieza FOSO. En la lista de EDITAR MISIÓN, Y borra la
elegida, después de preguntar.

También se puede usar con teclado y mouse:

| Mando | Teclado | Mouse |
|---|---|---|
| Palanca | flechas | mover |
| A | Enter o espacio | botón izquierdo |
| B | Retroceso o Supr | botón derecho |
| X | R | |
| Y | V | |
| L / R | Q / E, o Re Pág / Av Pág | rueda |
| Start | Esc | botón del medio o lateral |

### Compartir una misión

- **Por VMU**: cada misión es un archivo aparte, de 4 o 5 bloques. Se copia con el menú de archivos de la consola, o se conecta esa VMU.
- **Por códigos QR**: en la pantalla que muestra la misión antes de jugarla, Y la convierte en códigos. Se leen con el teléfono, que abre
  [la página del port](https://bowie182.github.io/tenchudreamcast/), junta los códigos y da el archivo para la tarjeta SD. La misión no se
  manda a ningún servidor.
- **Por tarjeta SD**: el archivo va en la carpeta `TENCHU` de una tarjeta FAT16 o FAT32, en un **lector conectado al puerto serie**. La SD del
  GDEMU no sirve: el juego no puede leerla. Hace falta también una VMU.

## Compilar

Lo que hay en este repositorio **no alcanza** para armar la imagen. Hace falta además:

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
