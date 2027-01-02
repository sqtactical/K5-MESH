<p align="center"><img src="docs/social/social-preview-en.png" alt="K5 MESH: mesh messaging for the Quansheng UV-K5" width="100%"></p>

<p align="center"><a href="README.md">Español</a> · <b>English</b></p>

<p align="center">
  <a href="https://github.com/sqtactical/K5-MESH/actions/workflows/main.yml"><img src="https://img.shields.io/github/actions/workflow/status/sqtactical/K5-MESH/main.yml?branch=main&label=tests&color=1f6b3a" alt="tests"></a>
  <img src="https://img.shields.io/badge/radio-UV--K5%20V1-15180f" alt="UV-K5 V1">
  <img src="https://img.shields.io/badge/status-experimental-b34a00" alt="experimental">
  <a href="LICENSE"><img src="https://img.shields.io/badge/licence-AGPL--3.0-5d665f" alt="AGPL-3.0"></a>
</p>

<p align="center"><a href="#download"><b>Download</b></a> · <a href="#install"><b>Install</b></a> · <a href="manual/manual-en.pdf"><b>PDF manual</b></a> · <a href="#web-configurator"><b>Configurator</b></a> · <a href="docs/guia.md"><b>Technical guide (Spanish)</b></a></p>

**K5 MESH turns a Quansheng UV-K5 into a text messenger that needs no coverage, internet or phone.** Radios form a mesh, in the style of Meshtastic®, and pass messages on to each other, so they reach further than a single one. And they are still walkie-talkies.

> [!WARNING]
> **It is experimental.** Messages already work between two real UV-K5 V1 radios, but the HAM version and relaying between three radios have only been tested in an emulator. Save a backup before installing it. It is only for the UV-K5 **V1**: on a V2 or V3 it may leave the radio unusable.

## How it works

<p align="center"><img src="docs/social/demo-en.gif" alt="Ann writes a message, Eve's radio repeats it, Luke receives it and replies" width="100%"></p>

Ann and Luke are too far apart to hear each other. Eve's radio, in between, repeats their messages without anyone touching it. The `.` means “sending” and the `+` means “confirmed”.

<sub>These are the real screens: three radios running this firmware in the emulator. The transmission time shown is approximate.</sub>

## What it does

<table>
  <tr>
    <td align="center" valign="top" width="33%"><img src="manual/img/en/editor.png" alt="Write on the keypad"><br><b>Write on the keypad</b><br><sub>Like an old mobile phone. A box shows which letter comes next.</sub></td>
    <td align="center" valign="top" width="33%"><img src="manual/img/en/nodos.png" alt="See who is around"><br><b>See who is around</b><br><sub>Up to 12 radios, with their signal or how many hops away they are.</sub></td>
    <td align="center" valign="top" width="33%"><img src="manual/img/en/privado-escribir.png" alt="Private messages"><br><b>Private messages</b><br><sub>Choose a radio and write only to that one.</sub></td>
  </tr>
  <tr>
    <td align="center" valign="top" width="33%"><img src="manual/img/en/canales.png" alt="7 channels"><br><b>7 channels</b><br><sub>Open, or encrypted with AES-256 using a phrase or a key.</sub></td>
    <td align="center" valign="top" width="33%"><img src="manual/img/en/modem.png" alt="9 speeds"><br><b>9 speeds</b><br><sub>From FSK 150, for range, to FSK 6300. With error correction.</sub></td>
    <td align="center" valign="top" width="33%"><img src="manual/img/en/principal.png" alt="Still a walkie-talkie"><br><b>Still a walkie-talkie</b><br><sub>Voice, 200 channels, FM radio and six power levels, from 125 mW to 5 W.</sub></td>
  </tr>
</table>

A “private” message uses the channel's key: other radios don't show it, but it is not secret from anyone who has that key.

It is not compatible with LoRa or Meshtastic®, because the UV-K5 has no LoRa radio: it only talks to other UV-K5s running K5 MESH.

## What's new in v0.3

**Update if you use encrypted channels:** in v0.2, a message could go out unencrypted if another one arrived on an open channel just before.

- **The radio never changes channel by itself.** It shows `MESSAGE IN` and the number. A draft can only be sent on the channel where it was started, and open channels show `NOT ENCRYPTED` while you write.
- **It does not talk over anyone:** it waits for up to 5 minutes and shows `CHANNEL BUSY`. With the squelch (`Sql`) at 0 it still waits, by signal level, but without the notice and for up to a minute.
- **Harder to fool** with messages that were recorded and sent again.
- **HAM:** the callsign always goes out within 10 minutes, even with many messages waiting.
- **Two speeds being tested:** FSK 150 and FSK 6300. They have not been tried on real radios yet.
- If the cable is cut while writing from the web page, you can repeat it without losing anything.

It works with v0.2 at the speeds that already existed.

<details>
<summary><b>What's new in v0.2</b></summary>


- **Larger text** in messages and while writing.
- **Reliable FSK 300**, checked between two real radios. At that speed it does not work with v0.1.
- **HAM and standard are two separate meshes.** HAM v0.2 does not work with HAM v0.1.

</details>

## Download

<table>
  <tr>
    <th width="50%">Standard</th>
    <th width="50%">HAM</th>
  </tr>
  <tr>
    <td align="center"><img src="manual/img/en/canal.png" alt="A channel encrypted with a phrase"></td>
    <td align="center"><img src="manual/img/en/ham-chat.png" alt="Chat with callsigns"></td>
  </tr>
  <tr>
    <td valign="top"><ul><li>Channels encrypted with AES-256</li><li>Any name you like</li><li>Voice inverter</li></ul></td>
    <td valign="top"><ul><li>Everything in the clear, for the amateur bands</li><li>Callsign and SSID: <code>EA1ABC-7</code></li><li>Morse code with the PTT or a paddle</li><li>Band scope</li></ul></td>
  </tr>
  <tr>
    <td align="center"><a href="salida/firmware-en.packed.bin?raw=true"><b>⬇ Download in English</b></a> · <a href="salida/firmware.packed.bin?raw=true"><b>in Spanish</b></a></td>
    <td align="center"><a href="salida/firmware-ham-en.packed.bin?raw=true"><b>⬇ Download in English</b></a> · <a href="salida/firmware-ham.packed.bin?raw=true"><b>in Spanish</b></a></td>
  </tr>
</table>

**They are two independent meshes: a HAM radio and a standard one do not talk to each other**, nor repeat each other's messages. Install the same version on all your radios; the language can be different.

To check a download, compare its SHA-256 with [salida/SHA256SUMS.txt](salida/SHA256SUMS.txt).

## Web configurator

<p align="center"><img src="manual/img/en/web-mensajeria.png" alt="The web configurator showing a radio's settings" width="85%"></p>

Set up messaging, the 200 channels and the settings from your computer, and repeat the same configuration on several radios. It imports and exports channels as CHIRP CSV, and it is in English and Spanish.

It is a file you open on your computer, [web/programador.html](web/programador.html), and **it sends nothing to the internet**. It needs Chrome or Edge.

## Install

1. **Download** the repository as [this ZIP](https://github.com/sqtactical/K5-MESH/archive/refs/heads/main.zip) and unzip it.
2. **Save a backup.** Open `web/programador.html`, connect the radio with its cable, and press *Connect and read* and then *Backup*. It includes that radio's calibration, which is unique.
3. **Install.** With the cable unplugged, switch the radio on while holding PTT; the screen stays off. Plug in the cable and load an `-en.packed.bin` file from the `salida` folder with your usual UV-K5 flashing program.
4. **Enter messaging:** <kbd>F</kbd> and then <kbd>M</kbd>. Set all the radios to the same frequency.

Messaging uses the memory area of the DTMF contacts and erases any that are there. The radio channels are kept.

Coming from EGZUMER and seeing `TX DISABLE`? Check *Allowed bands* in the configurator: its list is in a different order and everything may end up blocked.

## Cheat sheet

| Key | In the chat | While writing |
|:---:|---|---|
| <kbd>M</kbd> | Write | Send |
| <kbd>▲</kbd> <kbd>▼</kbd> | Change channel | Move the cursor |
| <kbd>*</kbd> | See the radios | abc, ABC or 123 |
| <kbd>F</kbd> | Settings | Delete |
| <kbd>EXIT</kbd> | Back to the walkie-talkie | Leave and keep the text |

Everything else is explained, with pictures, in the [PDF manual](manual/manual-en.pdf).

## More details

<details>
<summary><b>The role each radio can have</b></summary>

| Role | What it does |
|---|---|
| `CLIENT` | The usual one. Repeats others' messages if nobody has done so already. |
| `CLIENT_MUTE` | Sends and receives, but does not repeat. |
| `ROUTER` | Always repeats, and goes first. For a radio somewhere high up. |

</details>

<details>
<summary><b>How long a message takes</b></summary>

Calculated time for about 35 characters with error correction:

| Modem | Time | What for |
|---|---|---|
| FSK 150 | 5 s | Being tested, very slow. Every radio needs v0.3 or later |
| FSK 300 | 2.5 s | Slow. Every radio needs v0.2 or later |
| FSK 450 | 1.6 s | Long range |
| FSK 700 | 1.1 s | In between |
| **FFSK 1200** | **0.6 s** | **The default** |
| FFSK 2400 and FSK 2400 | 0.3 s | Faster |
| FSK 4800 | 0.15 s | Experimental |
| FSK 6300 | 0.12 s | Being tested. Every radio needs v0.3 or later |

</details>

<details>
<summary><b>Building and testing</b></summary>

You need the [Arm toolchain 10.3-2021.10](https://developer.arm.com/downloads/-/gnu-rm), Python 3 and, for the tests, Node 22 or later.

```
python build.py --gcc <toolchain>/bin --name en ENABLE_ENGLISH=1
python build.py --gcc <toolchain>/bin --name ham-en ENABLE_HAM=1 ENABLE_ENGLISH=1
python tests/run.py --gcc <toolchain>/bin
```

The tests run the real ARM code in a Cortex-M0 emulator, with a simulated radio, memory and cable. The [technical guide](docs/guia.md), in Spanish, covers security, modems and wiring.

</details>

## Use it legally

Frequencies, power and encryption depend on your country and your licence. Encryption is usually forbidden on the amateur bands; that is what the HAM version is for. Do not rely on this firmware in an emergency.

## Licence and credits

[AGPL-3.0](LICENSE), with no warranty: you may use, change and share it, and if you distribute a modified version you must publish its source under the same licence.

Based on [kamilsss655's firmware](https://github.com/kamilsss655/uv-k5-firmware-custom), which builds on the work of DualTachyon, OneOfEleven, egzumer, fagci, joaquimorg and others. That inherited code keeps its [Apache 2.0](LICENSES/Apache-2.0.txt) licence. See [CREDITOS.md](CREDITOS.md).

<sub>Meshtastic® is a registered trademark of Meshtastic LLC. K5 MESH is an independent project: it is not affiliated with or endorsed by the Meshtastic project or Quansheng.</sub>
