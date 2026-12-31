# Notas técnicas

Cómo funciona el port. Para jugar, ver el [README](../README.md).

El código original del juego, de [tenchu-decomp](https://github.com/Fuuzetsu/tenchu-decomp), se compila sin cambios sobre KallistiOS y PsyZ, que
implementa el SDK de PS1.

## Los archivos

- `../tenchu-decomp` (o `TENCHU_DECOMP=`): `ACTION.C` (animaciones), `eval_spline_gte_.c`, `HUMAN.C` y `CONFLICT.C` (personajes, suelos, paredes y
  golpes), `MOTION.C` (movimiento), `PADCMD.C` (combinaciones de botones), `APPEAR.C` (creación y armas), `WORLD.C` (reparto de enemigos),
  `THINK.C` (su inteligencia), `CAMERA.C`, `MISC.C` (puertas y efectos), `ITEM.C`, `EFFECT.C`, `INFOVIEW.C` (vida, alerta y objetos), `SEMNG.C` y
  `AUDIO.C` (sonidos), `STAGE.C` (sucesos) y `CHRANIM.C` (escenas). Lo que no se usa se descarta al enlazar.
- `src/game.h`: va antes de cada uno de ellos. La memoria rápida de la PS1 pasa a ser memoria normal.
- `src/walk.c`: lo que ese código espera del resto del juego, los controles, el combate y la cámara.
- `src/motion.c`: animaciones (`.AMD`, que valida) y memoria. Usa las cabeceras del decomp y el resto las de PsyZ; `motion.h` y `walk.h` solo tienen
  tipos básicos, para separarlas.
- `src/draw.c`: las funciones de dibujo de la PS1. Apunta 30 veces por segundo lo que hay que dibujar, y `main.c` lo dibuja.
- `src/menu.c`: lo que necesitan las pantallas de `MENU.EXE` y las de objetos y resultados. En la PS1 un programa carga al otro; aquí `main()`
  vuelve a empezar, y las texturas del escenario se envían de nuevo.
- `src/trial.c`: el editor. Aquí está lo que en la PS1 era del hardware o de otro programa; `src/trial.txt` dice qué archivos del juego usa, y
  `src/trial_game.h` va antes de cada uno.
- `src/qr.c`: los códigos QR. `src/movie.c`: las películas.
- `src/mad.c`: modelos `.MAD` y texturas `.TPD`. `src/stage.c`: el escenario, con su niebla; divide los polígonos cercanos y los recorta.
- `src/main.c`: arranque, mandos, disco, sonido, VMU y tarjeta SD.
- `tools/extract.py`: saca del disco los archivos y los datos de `MAIN.EXE`. `tools/cover.py` hace la carátula del GDEMU.
- `tools/languages.py`, `tools/portuguese.py` y `tools/editor.py`: los textos. No se publican.
- `third_party/psyz`: copia de PsyZ (MIT); los cambios están en `ORIGEN.txt`.
- `build/`: datos extraídos del disco. No se publica.

## Controles y movimiento

- L y R (`dc_trigger.h`) cuentan al hundirse 40 de 255, y al volver otro tanto desde lo más hondo. Si un gatillo gastado se activa solo, subir
  `TRIGGER_MOVE`.
- En ANALÓGICO el personaje corre en proporción a la palanca, vista desde la cámara. Todo el desplazamiento va un 25 % más rápido que en la PS1
  (`FASTER`): a pie, 152 por paso en vez de 122. No baja de un tercio de la velocidad, porque las piernas se mueven siempre igual. La zona muerta es
  `WALK_DEAD_ZONE` y el tope `WALK_STICK_FULL`.
- En TANQUE (`WalkTank`) la palanca es la cruceta de la PS1. Con alguien fijado se mueve igual que en ANALÓGICO.
- Colgado, pegado a una pared y apuntando, la palanca es la cruceta de la PS1.
- Agachado va a casi el doble que en la PS1 (`CROUCHED`), más el 25 %, con el paso más largo (`Stride()`).
- Contra una pared (`AtWall()`) se quita de la palanca solo lo que va contra ella y se sigue a lo largo con el resto: el juego ponía la velocidad a 0 y
  dejaba al personaje clavado.
- El juego tiene cuatro esquives: se usa el más cercano, girado hacia donde apunta la palanca. Los de Ayame a los lados van a otra velocidad, para que
  lleguen tan lejos como los de Rikimaru.
- El segundo salto está en `JumpAgain()`: uno por cada vez en el aire.

De arriba abajo, manda lo primero que se cumple:

1. **L + R + Start**: invencible o no (`WalkInvincible`). Start solo: pausa. Y + Start abandona dentro de la pausa, con otra pulsación de Start.
2. **R + palanca abajo + A**: saltar hacia atrás. **R + A**: esquivar hacia atrás. Solo de pie.
3. **R + palanca + A**: esquivar hacia ahí, una vez por pulsación. De pie, corriendo o agachado (con B rueda).
4. **L**: bloquear. La palanca no mueve al personaje; los otros botones hacen lo de siempre.
5. **A**: saltar.
6. **R**: fijar al pulsarla y soltar al dejar de pulsarla, en el mismo paso.

## Combate con alguien fijado

Está en `MoveAround()`. El personaje mira siempre al enemigo, y la palanca lo lleva alrededor.

| | |
|---|---|
| velocidad | proporcional: 124 adelante, 102 a los lados y 95 atrás |
| a un lado | lo rodea sin cambiar de distancia; a menos de 20 grados del eje va recto |
| atrás | retrocede y bloquea |
| girar | hasta 700 de 4096 por paso (`SNAP`) |
| soltar la palanca | para en el mismo paso |
| distancia mínima | 850 (`NEAR`) |
| esquive | mira al enemigo al empezar y al terminar; X lo corta desde el paso 6 (`Cancel()`) |

- **Fijar** (`Lock()`): hasta 8000 unidades, 90 grados a cada lado y sin paredes en medio; prefiere al más cercano y centrado, y no elige civiles ni al
  perro. Se pierde por su muerte, a más de 10000, o tras un segundo sin verlo (`LOCK_BLIND`), tres si está cerca (`LOCK_NEAR_BLIND`).
- **Guardia** (`WALK_GUARD`): bloquea en las tres dificultades. No para los golpes de costado o de atrás, los de los perros ni los disparos.
- **Choques**: al tocar una pared o a alguien, `HUMAN.C` cambia la velocidad por la de correr de frente, y echaba al personaje contra el fijado.
  `__wrap_HumanActionControl()` lo deshace.
- **Golpes**: X golpea hacia el fijado. Los laterales de Ayame se encadenan uno o dos pasos más tarde que en la PS1, donde pulsando X muy rápido el
  primero se cortaba antes de golpear (`WalkTables()`).
- **Postura** (`__wrap_PlayMotion()`): de la cintura para arriba, la guardia con la que el juego retrocede (`MOT_CHASE_BACK`); para abajo, correr
  (`MOT_CHASE`), al revés hacia atrás, porque en la animación de retroceso los pies casi no se mueven y patinaban. La cadera gira hacia donde se
  camina. Se pasa de una postura a otra en 5 pasos. Es solo lo que se dibuja: los ángulos siguen siendo los del juego.
- **Cámara**: detrás del personaje, en la línea hacia el enemigo. Gira como mucho `MOST_TURN` (180 de 4096) por paso. Se inclina si el enemigo está más
  abajo; si está más arriba no, porque bajaría hasta el suelo.

## Imagen

- El juego avanza 30 veces por segundo, como en la PS1, y cada paso se dibuja una vez.
- Semitransparencia: en la PS1 solo se mezclan los puntos de la textura con el bit 15. `dc_gpu.c` mira los puntos de cada dibujo y, si hay de los dos,
  lo dibuja en dos partes.
- El agua se anima copiando dos texturas guardadas a la derecha de la VRAM. Las pantallas de objetos las pisan: `WalkRestart()` las vuelve a preparar
  (`SetupScrolls()`).
- El jugador se dibuja 880 unidades por delante de donde está (`MadNearer`), lo mismo que la PS1 atrasa el escenario, para que no se hunda en las
  paredes. Los enemigos, 60.
- Al salir del agua, nada del personaje se dibuja por debajo de ella ni de la orilla (`MadFloor`), la palanca no lo gira y nadie lo empuja.
- Los arbustos se dibujan por su profundidad, para que tapen a quien está dentro. No esconden de los enemigos, como en la PS1.
- Quien muere por el fuego o sobre la lava arde dos segundos y desaparece (`Burn()`), menos los jefes: las escenas los necesitan.
- El capitán del barco camina sobre un mapa de colisiones propio (`BALMER.ACM`), que el juego cambia por el del escenario solo mientras lo mueve.
- Las letras están en `font.bin`: Barlow, con el ancho de cada una. En japonés son las de la consola, que `main.c` copia al arrancar: están en el
  mismo bus que el disco, y leerlas mientras suena una voz podía esperar para siempre.
- La pantalla de la VMU (`WalkRadar()`) sale del mapa de colisiones: líneas en paredes y desniveles, rayado en lo que no se puede pasar, guiones en el
  agua. Cada punto son 400 unidades. No muestra enemigos.

## Sonido, películas y explicación de las misiones

- PsyZ pasa las voces del SPU a canales del AICA. La música y las voces se convierten a ADPCM (22050 Hz) y se leen del disco mientras suenan.
- La película del entrenamiento es muda en el disco: su voz está en `TRAINING.VAB`.
- La caligrafía de la explicación avanza a la velocidad de la voz elegida, con un valor por misión y voz (`WalkTables()`): las del disco son para 60
  cuadros por segundo, y aquí esa pantalla va a 30.
- En el disco cada idioma tiene una carpeta (`es`, `en`, `ja`, `fr`, `it`, `pt`), que va antes que la de las voces (`voice/`) y la raíz.

## Guardado

- La partida va en `TENCHU.SAV`, en la primera VMU. Un archivo dañado no se usa (`Recover()`).
- El Jump Pack y la VMU van por el mismo cable que el mando: antes de usar una VMU se para la vibración, y mientras tanto por ese cable solo va la VMU
  (`__wrap_maple_vbl_irq_hnd()`). Si no contesta en 8 segundos, el juego pregunta si probar otra vez (`Late()`).
- La tarjeta SD del puerto serie (`OpenCard()`) lleva las misiones en `TENCHU/TMxxxxxxx.VMS`, con los mismos bytes que en la VMU. Al guardar o borrar
  una misión se hace en los dos lados. Entre VMU y SD se ven 15.

## Editor

- Las misiones que llegan de afuera se revisan enteras antes de usarlas (`TrialCheck()`).
- El editor tiene sus propios personajes y armas, con los nombres de los del juego pero otras texturas: están en `trial/`, y `FileRead()` toma esos.
- Entre dos pantallas la imagen queda en negro mientras carga la siguiente (`TrialEndScreen()`, `TrialDisplay()`).
- Una A, B, X o Y sola con dos puntos detrás se dibuja como el botón (`DrawButton()`).
- QR (`Share()`): cada código es `SHARE_URL` y `parte/partes/suma/datos`, con el archivo de la VMU de a 5 bits (0-9 A-V). Va después del `#`, que no se
  manda al servidor. Lo abre `index.html`, que **tiene que seguir en la raíz**: si esa dirección cambia, los códigos anteriores dejan de abrirse.
- `tools/qr2sd.py codigos.txt <SD>/TENCHU` hace lo mismo en la PC, y `node tests/test_page.mjs <texto de un código>` compara los dos.

## Depuración

- Si el juego se cae o pasa 10 segundos sin mostrar nada nuevo, escribe el motivo sobre la imagen (`Tell()`).
- Con `-DDC_DEBUG_KEYS=1` en `dc_gpu.c`, L + R + cruceta arriba con A apaga el sonido, con X muestra los cuadros por segundo y la zona, y con Y las
  mediciones. Una zona es un cuadrado del mapa de 16000 de lado; hacen falta 5 segundos en cada una.
- `LAYOUT`, en `main.c`, fija el reparto de enemigos; con `CHARACTER` se empieza sin el título.
- `make check-atlas` prueba solo el reparto de texturas de PsyZ.

## Límites

- Los subtítulos de la explicación se reparten según lo largo de cada frase.
- Las sombras y la sangre del suelo se aproximan, porque la Dreamcast no resta colores.
- Se ven líneas finas entre losetas divididas de distinta forma.
- `MotionLoad()` acepta dos claves en el mismo instante, que `STAGE3.AMD`, `STAGE6.AMD` y `TRIAL9.AMD` tienen en su movimiento 365. Rechaza las que
  retroceden, tres en el mismo instante y dos al principio, porque `UpdateSplineControl()` dividiría por cero.
