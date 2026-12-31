# Tenchu para Dreamcast

*[English](README.en.md)*

Port de Tenchu para Dreamcast: el código original del juego de PS1 funciona en la consola, con las diez misiones, el
entrenamiento, las películas, los finales y el editor de misiones, todo en seis idiomas.

**Este repositorio no trae nada del juego:** ni el disco, ni imágenes o sonidos extraídos de él, ni la carátula, ni sus textos o traducciones.

- [Características](#características)
- [Trucos](#trucos)
- [Misiones](#misiones)
- [Editor de misiones](#editor-de-misiones)
- [Compilar](#compilar)
- [Notas técnicas](docs/TECNICO.md)

## Características

- **Nuevo combate, inspirado en Tenchu 3**: con R se fija a un enemigo; el personaje siempre lo mira, se mueve a su alrededor, bloquea los
  golpes de frente y esquiva hacia cualquier lado.
- **Mapa en la VMU**: durante la partida, su pantalla muestra lo que hay alrededor del personaje.
- **Editor de misiones con códigos QR**: las misiones creadas en el editor se pueden [compartir por QR](#compartir-una-misión), leyéndolos con el
  teléfono.
- **Teclado y mouse en el editor**: el editor de misiones se puede usar con teclado y mouse, además del mando.
- **Control**: ANALÓGICO, o TANQUE, como en la PS1: izquierda y derecha giran, arriba corre y abajo retrocede.
- **Cámara**: NORMAL, o SEGUIMIENTO, que se coloca sola detrás del personaje.
- **Cámara vertical**: INVERTIDA o NORMAL.
- **Idioma de los textos**: español, inglés, japonés, francés, italiano o portugués.
- **Idioma de las voces**: japonés, inglés, francés o italiano, en cualquier combinación con los textos.
- **Dificultad, sonido, volumen, música y récords**: iguales que en el juego original.
- **Vibración**: con el Jump Pack.
- **Memory card**: guarda y carga la partida en la VMU. Con el autoguardado, que viene activado, se guarda al terminar cada misión.

## Trucos

Son los códigos del juego original, excepto la invencibilidad, que es de este port. Si hay un botón para mantener, se mantiene durante toda
la secuencia; las direcciones van con la CRUCETA.

| Dónde | Truco | Mantener | Secuencia |
|---|---|---|---|
| Selección de misión | Abrir todas las misiones | Y | L, R, ←, ↓, →, ↑ |
| Selección de misión | Abrir todas las distribuciones de enemigos | X | L, R, →, ↓, ←, ↑ |
| Selección de objetos | Llevar 30 objetos en vez de 15 | Y | L, R, ↑, →, ↓, ← |
| Selección de objetos | Sumar uno a cada objeto, hasta su tope | Y | L, R, ↑, ↓, →, ← |
| Selección de objetos | Desbloquear los objetos especiales, incluida la armadura | X | L, R, ←, ↓, →, ↑ |
| Selección de objetos | Otro aspecto de la armadura de Ayame; hay que tener la armadura | — | L, R, ↓, ↑, ←, → |
| Pausa | Recuperar toda la vida | — | L, R, →, ↓, ←, ↑ |
| Durante la partida | Activar o desactivar la invencibilidad; caer al vacío sigue matando | L + R | START |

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
y guardar misiones propias. Se editan el terreno, los personajes y sus patrullas.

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
