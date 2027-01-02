# K5 MESH: guía técnica

Mensajería de texto en malla, al estilo de Meshtastic®, para el Quansheng UV-K5 **V1** (procesador DP32G030).
Parte del firmware de kamilsss655. No es compatible con LoRa ni con nodos Meshtastic®.
Meshtastic® es una marca registrada de Meshtastic LLC. Este proyecto es independiente: no está afiliado a ellos ni cuenta con su respaldo.

**Estado: experimental.** Los mensajes han funcionado entre dos UV-K5 V1 reales (bootloader 2.00.06). La versión HAM y el
reenvío entre tres radios solo se han probado en el emulador.

El [manual de usuario](../manual/manual.pdf) lo explica todo con pantallas, para las dos versiones. Se regenera con `python manual/generar.py`.

## Idiomas

Hay firmware, web y manual en español y en inglés:

| | Español | English |
|---|---|---|
| Normal | `salida/firmware.packed.bin` | `salida/firmware-en.packed.bin` |
| HAM | `salida/firmware-ham.packed.bin` | `salida/firmware-ham-en.packed.bin` |
| Manual | [manual.pdf](../manual/manual.pdf) | [manual-en.pdf](../manual/manual-en.pdf) |
| Web | `web/programador.html` | la misma: el idioma se elige arriba |

- El firmware se compila en inglés con `ENABLE_ENGLISH=1`. Los textos están en el código como `L("español", "inglés")` ([ui/lang.h](../ui/lang.h)). Los menús de la radio ya estaban en inglés en el original.
- El primer canal se llama «Publico» en los dos idiomas, para que las radios se entiendan entre sí.
- Las traducciones de la web están en la lista `EN` de `web/programador.html`; `node --test tests/i18n.test.mjs` avisa de las que falten.

## Antes de instalar

1. Comprueba que la radio es V1: bootloader 2.x a 4.x. En una V2 o V3 este firmware no sirve y puede dejarla inservible.
2. Guarda una copia de la EEPROM de **cada** radio con `web/programador.html` (Chrome o Edge). Incluye su calibración.
3. Instala una de las dos versiones con tu programa habitual: `salida/firmware.packed.bin` (normal, con cifrado) o
   `salida/firmware-ham.packed.bin` (radioaficionados, sin cifrado).

Para entrar en modo de instalación con algunos cables hay que encender con PTT **sin el cable** y enchufarlo después.

**Si vienes de EGZUMER, revisa `F Lock`** (en la web, «Bandas permitidas»). Las dos listas no coinciden a partir del séptimo valor:

| Valor guardado | En EGZUMER | En K5 MESH |
|---|---|---|
| 6 | No transmite | Solo PMR446 |
| 7 | Transmite en todas | No transmite |

En la radio se cambia encendiéndola con PTT y el botón lateral de arriba pulsados: aparece `F Lock` al final del menú.

La configuración de la malla ocupa la zona de contactos DTMF de la EEPROM (0x1C00-0x1DFF) y borra los que hubiera.

## Uso

`F` + `M` entra en el modo mensajería y `EXIT` sale. Mientras está activo no hay voz ni FM; fuera de él no se reciben
ni reenvían mensajes. Usa la frecuencia y la potencia del VFO activo, o las fijadas en los ajustes, siempre en simplex y sin subtonos.

| Pantalla | Teclas |
|---|---|
| Chat | `M` escribir, flechas canal, laterales desplazar, `*` nodos, `F` ajustes, `F` larga bloqueo |
| Editor | 0-9 letras (larga: número), `*` abc/ABC/123 (larga: chuleta), `F` borrar (larga: todo), flechas cursor, `M` enviar (larga: destinatario) |
| Nodos | flechas elegir, `M` mensaje privado |
| Ajustes | flechas elegir, `M` cambiar o abrir la lista, `EXIT` cancelar |

Marcas: `.` enviando, `+` confirmado (en un canal: alguien lo ha reenviado), `!` sin confirmar.
Un canal con `*` tras el número va cifrado.

En un canal, `!` no siempre significa que nadie lo haya recibido: un vecino CLIENT_MUTE lo lee, pero no lo reenvía.

## Configurador web

Abre `web/programador.html` en Chrome o Edge. Es un archivo local: no envía nada a internet. Reconoce si la radio lleva la
versión normal o la HAM y enseña lo que tiene cada una.

- **Mensajería:** ajustes de la malla y los 7 canales, con sus claves en la versión normal.
- **Canales de radio:** los 200 canales con todos sus campos. Se buscan, mueven, duplican, y se importan o exportan en CSV de CHIRP.
- **Frecuencias A y B:** qué muestra cada una al encender, una frecuencia o un canal guardado.
- **Ajustes:** recepción, transmisión, escaneo, pantalla, teclas, batería, DTMF y bandas permitidas. En la HAM, también CW.

Antes de escribir enseña la lista de cambios. Solo escribe lo que cambia y nunca toca la calibración.

Sin radio, «Preparar una configuración» permite dejarla lista y guardarla. Al conectar una radio se le puede pasar.

| Archivo | Para qué |
|---|---|
| Copia de seguridad (`.bin`) | Toda la memoria de una radio, con su calibración. |
| Configuración (`.json`) | Repetir los mismos ajustes en varias radios. Cada una conserva su nombre, identidad y calibración. |

Los dos archivos contienen las claves de los canales cifrados: no los compartas.

## Ajustes en la radio

Canales, frecuencia, potencia, módem, FEC, nombre, rol, saltos, aviso y autoarranque. Lo mismo que en la web, salvo las
claves AES-256 aleatorias, que solo se crean y se cambian desde ella.

- **Frecuencia:** en MHz, con `*` como punto. Vacía, usa la del VFO.
- **Potencia:** la del VFO, o una de las seis de la tabla de abajo.
- **Canales:** `M` sobre uno libre pide el nombre y lo activa. En «Cifrado» se teclea una frase de hasta 32
  caracteres; vacía, el canal va sin cifrar. La radio tarda unos 2 segundos en calcular la clave.
- Dos radios de la misma versión se entienden si coinciden el nombre del canal y la frase, con sus mayúsculas y espacios.
- Al menos un canal queda siempre activo.
- Al escribir en un canal abierto se ve `SIN CIFRAR`. La radio nunca cambia de canal sola: si llega algo por otro, avisa con
  `MENSAJE EN` y su número. Un borrador solo se puede enviar por el canal donde se empezó.

### Antes de transmitir, escucha

Si el canal está ocupado, la malla espera; a los 10 segundos sale `CANAL OCUPADO`. Tras 5 minutos seguidos lo da por interferencia
y transmite.

Nota que alguien habla de dos formas: porque se abre el silenciador, o porque la señal supera en más de 6 dB el ruido de fondo. Lo
segundo funciona también con `Sql` en 0, pero entonces no sale el aviso y una señal seguida de un minuto pasa a contar como ruido.
Usa 1 o más.

## Versión HAM

Para radioaficionados con licencia: `salida/firmware-ham.packed.bin`. Todo lo de esta guía vale también para ella, salvo:

- **Nada va cifrado.** No incluye AES, ni frases, ni firma, ni el inversor de voz («Scramb»).
- **Es una malla aparte.** Una radio HAM y una normal no se hablan, ni siquiera en un canal sin cifrar: no leen, confirman ni
  reenvían nada de la otra, así que la HAM no lleva mensajes cifrados ni de terceros sin indicativo. Se separan dos veces: con una
  palabra de sincronización distinta (`4D53 2B4B` la normal, `4841 4D2B` la HAM), que hace que el chip no reciba lo ajeno, y con el
  bit 4 de `flags`. Al compartir frecuencia sí esperan a que el canal quede libre. Las HAM desde la v0.2 no se entienden con la v0.1.
- **Indicativo + SSID**, por ejemplo `EA1ABC-7`. El SSID es opcional, del 1 al 15. Sin indicativo, la mensajería no
  transmite nada; se pide al ir a escribir. Se emite en claro al menos cada 10 minutos mientras se está en mensajería.
- **Telegrafía (CW)** con el PTT o un manipulador externo. Ver más abajo.
- **Analizador de banda:** `F` + `5`, o `SCOPE` en una tecla lateral. Mide 64 puntos alrededor de la frecuencia. Flechas
  mover, `*` cambiar el ancho (±200 kHz, ±400 kHz, ±800 kHz o ±3,2 MHz), `M` sintonizar la señal más fuerte, `EXIT` salir.
  Mientras está abierto no se oye nada.

Si pasas una radio de la versión normal a la HAM, los canales cifrados se conservan en la memoria, pero no se usan;
aparecen como libres, y si ocupas uno se borra su clave.

### Telegrafía

| Menú | Opciones |
|---|---|
| `CW` | `OFF`; `PTT`: la tecla PTT, o un manipulador vertical externo; `PADDLE`: dos palancas; `PAD INV`: igual, con punto y raya cambiados |
| `CW WPM` | De 5 a 40 palabras por minuto. Con `PTT` solo fija la espera antes de volver a recibir |

Lo que se transmite depende del modo del canal (menú `Demodu`), y se ve en la pantalla principal:

- **`MCW`, con el canal en FM:** un tono de 700 Hz sobre FM. Se oye en cualquier walkie.
- **`CW`, con el canal en USB:** portadora limpia, la telegrafía de siempre. Quien reciba necesita un equipo de CW o SSB, o
  esta misma radio en USB. En este modo se escucha 700 Hz por debajo, para oír como tono una portadora en la frecuencia marcada.
  Abre el silenciador para señales débiles.

Se empieza a transmitir con la primera pulsación y se vuelve a recibir diez puntos después de la última. El paddle es yámbico
(modo B): apretando las dos palancas alterna punto y raya. Mientras el modo está encendido, el PTT no transmite voz en la
pantalla principal; asigna `CW` a una tecla lateral para apagarlo y encenderlo rápido. `TxTOut` corta también la
telegrafía: súbelo si haces transmisiones largas. Con el PTT, por encima de unas 25 palabras por minuto el primer signo
puede salir corto; ahí es mejor el paddle.

**Conexión del manipulador** (conector tipo Kenwood de dos clavijas):

| Palanca | Contacto |
|---|---|
| Punto, o manipulador vertical | PTT: base (manguito) de la clavija de 3,5 mm |
| Raya | Datos que salen de la radio: anillo de la clavija de 2,5 mm, **con una resistencia de 1 kΩ en serie** |
| Común | Masa: base (manguito) de la clavija de 2,5 mm |

- La resistencia es necesaria: fuera de los instantes en que se lee, ese contacto es una salida de la radio.
- Es la distribución habitual de este conector, pero **no está comprobada en un UV-K5**: verifícala con un polímetro antes de soldar.
- No uses clavijas mono: unen contactos entre sí. Los paddles hechos para el firmware CEC funcionan de otra manera y no sirven aquí.
- El cable de programación usa los mismos contactos: conecta uno u otro.

Cumplir las normas (frecuencias, potencia, identificación, mensajes de terceros) sigue siendo cosa del operador.

## Funciones de radio en las dos versiones

- **Tono de 1750 Hz** para abrir repetidores: transmitiendo, tecla lateral inferior.
- **Tonos DTMF:** transmitiendo, teclas numéricas.

## Potencia

Seis niveles, en walkie y en mensajería. En la pantalla principal se ven debajo de la banda o el canal, también al
transmitir.

| EL | UL | VL | L | M | H |
|---|---|---|---|---|---|
| Extremely low | Ultra low | Very low | Low | Medium | High |
| 125 mW | 250 mW | 500 mW | 1 W | 2,5 W | 5 W |

Son **aproximados**: se calculan a partir de la calibración de fábrica de cada radio, con proporciones basadas en el firmware
F4HWN, y cambian con la frecuencia y la batería. Los reales solo se saben midiendo con un vatímetro. 5 W es la potencia
alta de fábrica, nunca más. Los canales guardados como LOW, MID y HIGH pasan a VL, M y H.

## Velocidad y corrección de errores

Tiempo en el aire de un mensaje de unos 35 caracteres con FEC, calculado:

| Módem | Tiempo aprox. | Notas |
|---|---|---|
| FSK 150 | 5 s | En prueba, sin comprobar en radios reales. Con el mezclador, como FSK 300. Desde la v0.3 |
| FSK 300 | 2,5 s | Usa el mezclador de bits del chip: no se entiende con la v0.1 a esta velocidad |
| FSK 450 | 1,6 s | Largo alcance |
| FSK 700 | 1,1 s | |
| FFSK 1200 | 0,6 s | Por defecto. Tonos de audio 1200/1800 |
| FFSK 2400 | 0,3 s | Tonos de audio 1200/2400 |
| FSK 2400 | 0,3 s | FSK directa |
| FSK 4800 | 0,15 s | Experimental: supera lo que documenta el fabricante |
| FSK 6300 | 0,12 s | En prueba, sin comprobar en radios reales. Casi el máximo que admite el registro del chip. Desde la v0.3 |

A 300 baudios, sin el mezclador (`REG_59<13>`), hasta 44 bits iguales seguidos dejaban la señal quieta unos 150 ms y se perdían
tramas entre radios reales. También se probó FFSK a 600 baudios con el modo 1200/1800 del chip: transmite, pero no recibe.

Todas las radios deben usar el mismo módem. Los dos de 2400 siguen la nota de aplicación del BK4819, pero hay que
comprobar en radios reales cuál funciona mejor.

La FEC (Reed-Solomon, activada por defecto) añade 16 bytes y corrige hasta 8 bytes dañados por trama. Se puede
activar en unas radios y en otras no: el receptor lo detecta solo. No recupera una trama si se pierde su inicio.

## Pantalla de arranque

Logo, «K5 MESH» y versión, iguales en todas las radios; debajo, el nombre del nodo y la batería. En el menú de mensaje
de encendido, MESSAGE y VOLTAGE muestran esta pantalla, FULL la deja en negro y NONE la omite.
El logo está en `ui/mesh.c` (`boot_logo`) y la versión en `build.py`.

## Seguridad

- Canales cifrados: AES-256-CTR con clave de 32 bytes y firma de 4 bytes (CBC-MAC con la misma clave). Sin la clave no
  se puede leer, alterar ni inventar un mensaje; los falsos se descartan y no se reenvían.
- Los canales sin cifrar no llevan firma: cualquiera puede escribir en ellos con el nombre de otro.
- La firma demuestra que quien escribe tiene la clave del canal, no quién es: un miembro puede hacerse pasar por otro.
- Un mensaje cifrado que se graba y se vuelve a emitir se descarta, salvo que la radio que lo recibe se haya apagado desde
  entonces o ya no recuerde a ese nodo. Recuerda 12, y quien no tiene la clave no puede hacer que olvide a los verificados.
- **Frase:** protege tanto como cueste adivinarla. Usa cuatro o cinco palabras al azar, no un nombre ni una palabra
  suelta. La clave sale de 2000 vueltas de AES-256, que frenan poco a quien pruebe frases con un ordenador potente. En
  la radio se guarda la clave calculada, no la frase. Lo más seguro es una clave AES-256 generada en la web.
- Los mensajes "privados" van con la clave del canal. Quien la tenga puede leerlos con un firmware modificado;
  en un canal sin cifrar, cualquiera.
- La cabecera (quién habla con quién) viaja siempre en claro, para que cualquier radio pueda reenviar el mensaje. Sigue el formato de cabecera de Meshtastic.
- No hay contraseña de encendido (se quitó para hacer sitio) y las claves se pueden leer por el cable: una radio perdida obliga a cambiarlas.

## Compilar y probar

Hace falta el compilador de Arm 10.3-2021.10, Python 3 y Node.

    python build.py --gcc <toolchain>/bin
    python build.py --gcc <toolchain>/bin --name ham ENABLE_HAM=1
    python tests/run.py --gcc <toolchain>/bin

Las pruebas ejecutan el código ARM real en un emulador de Cortex-M0, con radio, EEPROM y cable simulados.
