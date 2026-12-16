# Super Momos Crushers - port Nintendo DS (R36S)

Incluye: pantalla de inicio, seleccion de personaje (Amogus, Toy Chica, CTM, La Grasa, Smurf Cat),
3 escenarios abiertos (Bosque, Colina, Playa) y peleas J1 vs CPU con 3 dificultades (Facil, Normal, Dificil; 3 vidas, KO al salir de la arena).

## Controles
- D-pad: mover / elegir | A: atacar (jab, tilts, aereos) | X: smash | Y: saltar | L/R: escudo
- B: especial neutral | Arriba+B / Lado+B / Abajo+B: los otros tres especiales
- START: pausa (SELECT en pausa: volver a seleccion) | B en menus: volver
- Los menus tambien aceptan la pantalla tactil (en la R36S usa el D-pad y A).

## Compilar (GitHub, desde el movil)
1. Sube este contenido a un repositorio nuevo (carpeta `source`, `data`, `build.sh`, `.github/workflows/build.yml`).
2. Pestana Actions > "Compilar NDS" > Run workflow (o se lanza solo al subir).
3. Cuando termine, descarga el artefacto `MomosDS-nds` y copia `MomosDS.nds` a la carpeta de NDS de la R36S
   (se juega con DraStic o melonDS).

Si falla la compilacion, copia el final del log del paso "Compilar con devkitARM + libnds".

## Estructura
- `source/main.c`: toda la logica (menus, fisica, golpes, especiales, IA).
- `source/anims.h`, `source/assets.h`: tablas de animacion y recursos generados.
- `data/`: sprites (4bpp 64x64), fondos (8bpp 256x192), musica y sonidos (PCM 8-bit 11 kHz).
