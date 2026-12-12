# Cambios de BM-DOS

*[Read in English](CHANGELOG.md)*

Todos los cambios de cada versión del fork (github.com/shaeon/baremetaldos),
de la más reciente a la más antigua. Cada versión nueva añade aquí su entrada.

Leyenda: **Nuevo**, **Cambiado**, **Corregido**. La numeración es la del fork
(fichero `BMDOS_VERSION`), no la de BM-DOS original de
[@mmoroca](https://github.com/mmoroca), que va por fechas.

## Sin publicar

- **Corregido**: los mandos USB que Circle no conoce (los típicos de SNES por
  USB y cualquier mando HID genérico). Sus botones salían cambiados o no hacían
  nada, y una cruceta que llega como hat no hacía nada. Ahora los botones se
  leen en el orden HID (1 a 6 como A, B, X, Y, LB y RB; Select y Start según el
  número de botones) y el hat es la cruceta. El registro dice si cada mando es
  `known` (conocido) o `generic HID`. Tomado de la .105 de @mmoroca.
- **Cambiado**: con el joystick de 2 ejes, los botones 3 y 4 disparan también
  el 1 y el 2, así que dispara cualquier botón frontal. Con 4 ejes, los hombros
  y gatillos que no son botón de DOS ya no hacen clic con el ratón emulado.
- **Corregido**: el README ponía la CM5 con la Pi 4, pero usa el kernel de la
  Pi 5.

## 0.80 (9 de diciembre de 2026)

Primera versión publicada del fork. Parte de BM-DOS 2026-11-10.78 de
@mmoroca e incluye sus arreglos hasta la .104.

### Instalación y actualizaciones

- **Nuevo**: una sola descarga, `BM-DOS-0.80-sd.zip`. Se descomprime y su
  contenido se copia a una tarjeta FAT32, y arranca en la Pi 3, la Pi 4/400/CM4
  y la Pi 5/500/CM5. No hace falta compilar nada.
- **Nuevo**: actualizador desde la propia placa (SETUP, Sistema,
  Actualización). Busca la última release de GitHub, la descarga por HTTPS y la
  instala. Conserva `boot.conf`, `dosbox/dosbox.conf`, `cmdline.txt`,
  `config.txt` y `wpa_supplicant.conf`, y nunca toca `dos/` ni
  `dosbox/saves/`. Como esta es la primera versión, se podrá usar por primera
  vez cuando salga la 0.81.
- **Nuevo**: GitHub Actions compila los tres kernels y prepara la tarjeta en
  cada cambio. Al crear una etiqueta `v*` deja la release en borrador.

### SETUP (menú de configuración)

- **Nuevo**: pantalla de configuración al estilo de una BIOS. Se abre con
  **SUPR** o **F2** durante el arranque, o con **Win+F12** en cualquier momento.
- **Nuevo**: páginas Sistema, Vídeo, Máquina (máquina, memoria, CPU y
  velocidad), Sonido (salida, volúmenes, tarjetas, MIDI y pruebas de sonido),
  Unidades (carpetas de C:/E:, imágenes de A:/D: que se cambian en marcha y
  explorador de la tarjeta), Entrada (teclado, ratón y mandos), Rendimiento y
  Arranque.
- **Nuevo**: elección de la red WiFi desde el menú, con las redes visibles, la
  contraseña y el país.
- **Nuevo**: guardar, descartar o volver a los valores de fábrica. Al salir se
  puede guardar y seguir, o guardar y reiniciar la placa.

### Arranque

- **Nuevo**: pantalla de arranque de PC, con logotipo tipo BIOS y el tiempo de
  arranque. Cada paso queda cronometrado en `SD:/bmdos-arranque.txt`.
- **Nuevo**: registro de la sesión en `SD:/bmdos.log` (`log_file` en
  `boot.conf`). El de la sesión anterior se guarda como `.bak`.
- **Cambiado**: arranca a la frecuencia máxima desde el principio (salvo en modo
  ahorro), y la espera es más corta.

### Red

- **Nuevo**: Ethernet o WiFi (activada por defecto), con DHCP. La hora de DOS
  se toma de la red (NTP).
- **Nuevo**: módem y null-modem por TCP en COM1/COM2, e IPX sobre UDP
  (`IPXNET`) para juegos en red, activado en `dosbox.conf`.
- **Nuevo**: servidor web de la tarjeta (`web_server = on` en `boot.conf`,
  con contraseña opcional). Permite subir, descargar, renombrar, mover y borrar
  ficheros, y muestra el espacio libre. Tiene caja fija con el progreso de la
  subida, se ve bien en el móvil y no deja tocar lo que un programa de DOS tiene
  abierto.
- **Nuevo**: lo que se sube por la web aparece en DOS sin hacer `RESCAN`.

### Sonido y MIDI

- **Nuevo**: MT-32 (Munt) y General MIDI (FluidSynth), calculados en el núcleo
  1. La SoundFont se lee rápido, y si hay un error de lectura se vuelve a
  intentar. Si no hay memoria para ella, se rechaza.
- **Cambiado**: por defecto vienen activados Gravis Ultrasound, General MIDI y
  un MPU-401 inteligente.
- **Cambiado**: la mezcla final se hace en coma flotante, con limitador suave y
  filtro de continua. Los picos de la mezcla de DOSBox se redondean en lugar de
  cortarse.
- **Corregido**: la variable `BLASTER` anuncia el MPU (`P330`), así que los
  juegos con Allegro encuentran el MIDI.
- **Nuevo**: el panel muestra los cortes de audio (`gap`), la saturación
  (`clip`) y el aviso `LENTO: menos ciclos, Ctrl+F11` cuando la máquina emulada
  no llega a su velocidad.

### Vídeo

- **Nuevo**: la imagen se presenta en el núcleo 2, con triple búfer y vsync
  (`video_core` y `vsync` en `boot.conf`).
- **Cambiado**: escalado nítido por defecto (`scaler = sharp | smooth`).
- **Corregido**: Pi 5. La imagen salía rota porque el firmware daba un búfer de
  24 bits. `config.txt` pide ahora 32 bits para la Pi 5.

### Teclado y mandos

- **Corregido**: el Bloqueo de Mayúsculas y el Bloqueo Numérico funcionan, no
  solo encienden el LED.
- **Corregido**: al escribir rápido salían letras repetidas ("aas" en vez de
  "as"). También se arreglan el Mayúsculas izquierdo en el menú y la tecla Ç.
  Las teclas se procesan ya fuera de la interrupción USB.
- **Nuevo**: los mandos USB funcionan como joysticks de PC de verdad, hasta
  dos. Se pueden configurar en `boot.conf` y en el menú: tipo, botones 1 a 4, y
  Start y Select (Enter y Esc por defecto).

### DOS

- **Nuevo**: Ctrl+Alt+Supr funciona como en un PC. La BIOS pregunta y se
  reinicia DOS, no la placa.
- **Corregido**: C: muestra el espacio libre real de la tarjeta, con un máximo
  de 2 GB para que no se confundan los programas antiguos.
- **Cambiado**: las lecturas de imágenes de disco e ISO y los `COPY` son más
  rápidos.

### Rendimiento y estabilidad

- **Nuevo**: el gobernador de frecuencia mide el trabajo por fotograma emulado,
  sube antes cuando arranca un programa o hay un corte de audio, y tiene en
  cuenta la temperatura.
- **Corregido**: el gobernador bajaba la frecuencia cuando debía subirla.
- **Corregido**: las opciones del núcleo que BM-DOS contesta llegan de verdad a
  DOSBox (antes no coincidía ninguna).
- **Corregido**: el ritmo de fotogramas es exacto en los modos con frecuencias
  como 59,94 Hz o 70,086 Hz.
- **Cambiado**: el vigilante de bloqueos espera 10 s en lugar de 2, así que un
  `COPY` largo ya no quita la imagen con un falso bloqueo. Cualquier llamada al
  núcleo de más de 250 ms queda en el registro.
- **Corregido**: el reinicio de DOS aguanta una segunda y una tercera vez.
  También se arreglan las llamadas al firmware desde dos núcleos (que daban
  0 MHz y 0 grados), las notas MIDI que se perdían, los mensajes de FluidSynth
  pintados sobre la imagen y la parada del audio al salir.
