<p align="center"><img src="docs/social/social-preview.png" alt="K5 MESH: mensajes en malla para el Quansheng UV-K5" width="100%"></p>

<p align="center"><b>Español</b> · <a href="README.en.md">English</a></p>

<p align="center">
  <a href="https://github.com/sqtactical/K5-MESH/actions/workflows/main.yml"><img src="https://img.shields.io/github/actions/workflow/status/sqtactical/K5-MESH/main.yml?branch=main&label=pruebas&color=1f6b3a" alt="pruebas"></a>
  <img src="https://img.shields.io/badge/radio-UV--K5%20V1-15180f" alt="UV-K5 V1">
  <img src="https://img.shields.io/badge/estado-experimental-b34a00" alt="experimental">
  <a href="LICENSE"><img src="https://img.shields.io/badge/licencia-AGPL--3.0-5d665f" alt="AGPL-3.0"></a>
</p>

<p align="center"><a href="#descargar"><b>Descargar</b></a> · <a href="#instalar"><b>Instalar</b></a> · <a href="manual/manual.pdf"><b>Manual en PDF</b></a> · <a href="#configurador-web"><b>Configurador</b></a> · <a href="docs/guia.md"><b>Guía técnica</b></a></p>

**K5 MESH convierte un Quansheng UV-K5 en un mensajero de texto sin cobertura, internet ni teléfono.** Las radios forman una malla, al estilo de Meshtastic®, y se pasan los mensajes unas a otras, así que llegan más lejos que una sola. Y siguen siendo walkies.

> [!WARNING]
> **Es experimental.** Los mensajes ya han funcionado entre dos UV-K5 V1 reales, pero la versión HAM y el reenvío entre tres radios solo se han probado en un emulador. Guarda una copia de seguridad antes de instalarlo. Solo vale para el UV-K5 **V1**: en una V2 o V3 puede dejar la radio inservible.

## Así funciona

<p align="center"><img src="docs/social/demo.gif" alt="Ana escribe un mensaje, la radio de Eva lo repite, Luis lo recibe y contesta" width="100%"></p>

Ana y Luis están demasiado lejos para oírse. La radio de Eva, que está entre los dos, repite sus mensajes sin que nadie toque nada. El `.` significa «enviando» y el `+`, «confirmado».

<sub>Son las pantallas reales: tres radios con este firmware en el emulador. El tiempo de transmisión que se ve es aproximado.</sub>

## Qué hace

<table>
  <tr>
    <td align="center" valign="top" width="33%"><img src="manual/img/editor.png" alt="Escribe con el teclado"><br><b>Escribe con el teclado</b><br><sub>Como en un móvil antiguo. Un recuadro enseña qué letra toca.</sub></td>
    <td align="center" valign="top" width="33%"><img src="manual/img/nodos.png" alt="Mira quién está"><br><b>Mira quién está</b><br><sub>Hasta 12 radios, con su señal o los saltos que las separan.</sub></td>
    <td align="center" valign="top" width="33%"><img src="manual/img/privado-escribir.png" alt="Mensajes privados"><br><b>Mensajes privados</b><br><sub>Elige una radio y escríbele solo a ella.</sub></td>
  </tr>
  <tr>
    <td align="center" valign="top" width="33%"><img src="manual/img/canales.png" alt="7 canales"><br><b>7 canales</b><br><sub>Abiertos o cifrados con AES-256, con una frase o una clave.</sub></td>
    <td align="center" valign="top" width="33%"><img src="manual/img/modem.png" alt="9 velocidades"><br><b>9 velocidades</b><br><sub>De FSK 150, para llegar lejos, a FSK 6300. Con corrección de errores.</sub></td>
    <td align="center" valign="top" width="33%"><img src="manual/img/principal.png" alt="Sigue siendo un walkie"><br><b>Sigue siendo un walkie</b><br><sub>Voz, 200 canales, radio FM y seis potencias, de 125 mW a 5 W.</sub></td>
  </tr>
</table>

Un mensaje «privado» va con la clave del canal: las demás radios no lo enseñan, pero no es secreto para quien tenga esa clave.

No es compatible con LoRa ni con Meshtastic®, porque el UV-K5 no tiene radio LoRa: solo se entiende con otros UV-K5 que lleven K5 MESH.

## Novedades de la v0.3

**Actualiza si usas canales cifrados:** en la v0.2, un mensaje podía salir sin cifrar si justo antes llegaba otro por un canal abierto.

- **La radio nunca cambia de canal sola.** Avisa con `MENSAJE EN` y el número. Un borrador solo sale por el canal donde se empezó, y en los abiertos se ve `SIN CIFRAR` al escribir.
- **No pisa a quien habla:** espera hasta 5 minutos y avisa con `CANAL OCUPADO`. Con el silenciador (`Sql`) en 0 también espera, por nivel de señal, pero sin aviso y hasta un minuto.
- **Más difícil de engañar** con mensajes grabados y vueltos a emitir.
- **HAM:** el indicativo sale siempre antes de 10 minutos, aunque haya muchos mensajes en cola.
- **Dos velocidades en prueba:** FSK 150 y FSK 6300. Aún no se han probado en radios reales.
- Si el cable se corta al escribir desde la web, se puede repetir sin perder nada.

Se entiende con la v0.2 en las velocidades que ya había.

<details>
<summary><b>Novedades de la v0.2</b></summary>


- **Letra más grande** en los mensajes y al escribir.
- **FSK 300 fiable**, comprobado entre dos radios reales. A esa velocidad no se entiende con la v0.1.
- **HAM y normal, dos mallas separadas.** La HAM v0.2 no se entiende con la HAM v0.1.

</details>

## Descargar

<table>
  <tr>
    <th width="50%">Normal</th>
    <th width="50%">HAM</th>
  </tr>
  <tr>
    <td align="center"><img src="manual/img/canal.png" alt="Un canal cifrado con una frase"></td>
    <td align="center"><img src="manual/img/ham-chat.png" alt="Chat con indicativos"></td>
  </tr>
  <tr>
    <td valign="top"><ul><li>Canales cifrados con AES-256</li><li>El nombre que quieras</li><li>Inversor de voz</li></ul></td>
    <td valign="top"><ul><li>Todo en claro, para bandas de radioaficionado</li><li>Indicativo y SSID: <code>EA1ABC-7</code></li><li>Telegrafía con el PTT o un paddle</li><li>Analizador de banda</li></ul></td>
  </tr>
  <tr>
    <td align="center"><a href="salida/firmware.packed.bin?raw=true"><b>⬇ Descargar en español</b></a> · <a href="salida/firmware-en.packed.bin?raw=true"><b>en inglés</b></a></td>
    <td align="center"><a href="salida/firmware-ham.packed.bin?raw=true"><b>⬇ Descargar en español</b></a> · <a href="salida/firmware-ham-en.packed.bin?raw=true"><b>en inglés</b></a></td>
  </tr>
</table>

**Son dos mallas independientes: una radio HAM y una normal no se hablan**, ni repiten los mensajes de la otra. Instala la misma versión en todas tus radios; el idioma sí puede ser distinto.

Para comprobar una descarga, compara su SHA-256 con [salida/SHA256SUMS.txt](salida/SHA256SUMS.txt).

## Configurador web

<p align="center"><img src="manual/img/web-mensajeria.png" alt="El configurador web con los ajustes de una radio" width="85%"></p>

Prepara la mensajería, los 200 canales y los ajustes desde el ordenador, y repite la misma configuración en varias radios. Importa y exporta canales en el CSV de CHIRP. Está en español y en inglés.

Es un archivo que abres en tu ordenador, [web/programador.html](web/programador.html), y **no envía nada a internet**. Necesita Chrome o Edge.

## Instalar

1. **Descarga** el repositorio con [este ZIP](https://github.com/sqtactical/K5-MESH/archive/refs/heads/main.zip) y descomprímelo.
2. **Guarda una copia de seguridad.** Abre `web/programador.html`, conecta la radio con su cable y pulsa *Conectar y leer* y *Copia de seguridad*. Incluye la calibración de esa radio, que es única.
3. **Instala.** Sin el cable, enciende la radio con el PTT pulsado; la pantalla se queda apagada. Enchufa el cable y carga un `.packed.bin` de la carpeta `salida` con tu programa habitual para UV-K5.
4. **Entra en la mensajería:** <kbd>F</kbd> y luego <kbd>M</kbd>. Pon todas las radios en la misma frecuencia.

La mensajería ocupa la memoria de los contactos DTMF y borra los que hubiera. Los canales de radio se conservan.

¿Vienes de EGZUMER y sale `TX DISABLE`? Revisa *Bandas permitidas* en el configurador: su lista va en otro orden y puede quedar todo bloqueado.

## Chuleta

| Tecla | En el chat | Escribiendo |
|:---:|---|---|
| <kbd>M</kbd> | Escribir | Enviar |
| <kbd>▲</kbd> <kbd>▼</kbd> | Cambiar de canal | Mover el cursor |
| <kbd>*</kbd> | Ver las radios | abc, ABC o 123 |
| <kbd>F</kbd> | Ajustes | Borrar |
| <kbd>EXIT</kbd> | Volver al walkie | Salir sin perder el texto |

Todo lo demás está explicado, con pantallas, en el [manual en PDF](manual/manual.pdf).

## Más detalles

<details>
<summary><b>Qué papel puede tener cada radio</b></summary>

| Rol | Qué hace |
|---|---|
| `CLIENT` | Lo normal. Repite los mensajes de otros si nadie lo ha hecho antes. |
| `CLIENT_MUTE` | Envía y recibe, pero no repite. |
| `ROUTER` | Repite siempre y la primera. Para una radio en un sitio alto. |

</details>

<details>
<summary><b>Cuánto tarda un mensaje</b></summary>

Tiempo calculado para unos 35 caracteres con corrección de errores:

| Módem | Tiempo | Para qué |
|---|---|---|
| FSK 150 | 5 s | En prueba, muy lento. Todas las radios con v0.3 o posterior |
| FSK 300 | 2,5 s | Lento. Todas las radios con v0.2 o posterior |
| FSK 450 | 1,6 s | Largo alcance |
| FSK 700 | 1,1 s | Intermedio |
| **FFSK 1200** | **0,6 s** | **El de fábrica** |
| FFSK 2400 y FSK 2400 | 0,3 s | Más rápidos |
| FSK 4800 | 0,15 s | Experimental |
| FSK 6300 | 0,12 s | En prueba. Todas las radios con v0.3 o posterior |

</details>

<details>
<summary><b>Compilar y probar</b></summary>

Hacen falta el [compilador de Arm 10.3-2021.10](https://developer.arm.com/downloads/-/gnu-rm), Python 3 y, para las pruebas, Node 22 o posterior.

```
python build.py --gcc <toolchain>/bin
python build.py --gcc <toolchain>/bin --name ham ENABLE_HAM=1
python build.py --gcc <toolchain>/bin --name en ENABLE_ENGLISH=1
python tests/run.py --gcc <toolchain>/bin
```

Las pruebas ejecutan el código ARM real en un emulador de Cortex-M0, con radio, memoria y cable simulados. La [guía técnica](docs/guia.md) explica la seguridad, los módems y las conexiones.

</details>

## Úsalo dentro de la ley

Las frecuencias, la potencia y el cifrado dependen de tu país y de tu licencia. En las bandas de radioaficionado cifrar suele estar prohibido; para eso está la versión HAM. No dependas de este firmware en una emergencia.

## Licencia y créditos

[AGPL-3.0](LICENSE), sin garantía: puedes usarlo, cambiarlo y compartirlo, y si distribuyes una versión modificada tienes que publicar su código con la misma licencia.

Parte del [firmware de kamilsss655](https://github.com/kamilsss655/uv-k5-firmware-custom), que se apoya en el trabajo de DualTachyon, OneOfEleven, egzumer, fagci, joaquimorg y otros. Ese código heredado conserva su licencia [Apache 2.0](LICENSES/Apache-2.0.txt). Ver [CREDITOS.md](CREDITOS.md).

<sub>Meshtastic® es una marca registrada de Meshtastic LLC. K5 MESH es un proyecto independiente: no está afiliado al proyecto Meshtastic ni a Quansheng, ni cuenta con su respaldo.</sub>
