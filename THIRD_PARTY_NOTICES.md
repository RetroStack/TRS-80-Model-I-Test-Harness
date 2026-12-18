# Third-party notices

The firmware images of a release - one `.hex` file per display, with its `.elf` - are built
from this repository's source, which is under the [MIT License](LICENSE), and link the code
listed below. One part of it, the SD library, is under the GNU General Public License version
3. **The combined images are therefore distributed under the terms of the GPL-3.0.** Their
Corresponding Source is the source archive of the release,
`M1TestHarness-v<version>-source.tar.gz`: this repository at the release's tag, the libraries
at the versions below and the Arduino AVR core, with a `SOURCE.txt` that says how to build
each image from it. The source files of this repository stay under the MIT License.

| Component | Version | Licence | Source |
| --- | --- | --- | --- |
| TRS-80 Model I Arduino Library | 2.2.1, commit `75512219b9c167e1e0170a01bd9b33a315f189f4` | MIT | https://github.com/RetroStack/TRS-80-Model-I-Arduino-Library |
| SD | 1.3.0 | GPL-3.0 | https://github.com/arduino-libraries/SD |
| Adafruit GFX Library | 2.0.1 | BSD | https://github.com/adafruit/Adafruit-GFX-Library |
| Adafruit BusIO | 1.17.4 | MIT | https://github.com/adafruit/Adafruit_BusIO |
| Adafruit ST7735 and ST7789 Library | 1.12.0 | MIT | https://github.com/adafruit/Adafruit-ST7735-Library |
| Adafruit ILI9341 | 1.7.1 | MIT | https://github.com/adafruit/Adafruit_ILI9341 |
| Adafruit HX8357 Library | 1.2.0 | MIT | https://github.com/adafruit/Adafruit_HX8357_Library |
| Adafruit SSD1306 | 2.5.18 | BSD | https://github.com/adafruit/Adafruit_SSD1306 |
| Adafruit SH110X | 2.1.15 | BSD | https://github.com/adafruit/Adafruit_SH110x |
| Arduino AVR core | `arduino:avr` 1.8.8 | LGPL-2.1 | https://github.com/arduino/ArduinoCore-avr |
| avr-libc, in the AVR toolchain | as the core installs it | modified BSD | https://github.com/avrdudes/avr-libc |

Each image links the TRS-80 Model I library, SD, Adafruit GFX, Adafruit BusIO, the AVR core
and avr-libc, and the driver of its own display: ST7735 and ST7789 for the ST77xx panels,
ILI9341, HX8357, SSD1306 or SH110X. The SD library is linked through the TRS-80 Model I
library, although the harness has no SD card (TODO.md, "For the library").

The texts of the GPL-3.0 (`GPL-3.0.txt`, from the SD library) and of the LGPL-2.1, the AVR
core's licence (`LGPL-2.1.txt`, this repository's [LICENSES/LGPL-2.1.txt](LICENSES/LGPL-2.1.txt),
as https://www.gnu.org/licenses/old-licenses/lgpl-2.1.txt gives it), are files of each release.

**Not in any image:** the simulated bench (`sim/`) is built with simavr
(https://github.com/buserror/simavr), which is GPL-3.0. A built bench is GPL-3.0 and is not
to be published under the MIT License; this repository holds none of simavr's code.

## Melodies of the song player

The song player (Cassette > Song Player) plays eight melodies, written out as notes in
`M1TestHarness/SongNotes.h`.

| Song | Source |
| --- | --- |
| Ode to Joy | Beethoven, Symphony No. 9 in D minor, Op. 125, last movement (1824) |
| Korobeiniki | A Russian folk song (19th century). The stored notes are the two phrases of the folk tune; the slow middle section of the 1989 Game Boy arrangement, its own addition, is not among them. Named "Tetris Theme" before 1.3.0 |
| Fur Elise | Beethoven, Bagatelle in A minor, WoO 59, "Fur Elise" (1810), its first theme |
| Frere Jacques | Frere Jacques, a French folk round (18th century) |
| Mountain King | Grieg, Peer Gynt, Op. 23 (1875), "In the Hall of the Mountain King", its theme |
| Twinkle Twinkle | "Ah! vous dirai-je, maman", a French folk melody (1761), sung as "Twinkle, Twinkle, Little Star" |
| Greensleeves | Greensleeves, an English folk song (16th century) |
| Oh! Susanna | Stephen Foster, "Oh! Susanna" (1848) |

All are in the public domain: folk tunes, and works whose composers died more than 70 years
ago, published long before 1931. They are written out as notes from the tunes themselves for
this firmware; no edition's or arrangement's notation was copied. Before 1.3.0 the player also
had seven themes of films, games and television series still under copyright, with no licence
recorded; these are gone.

## The QR encoder

`M1TestHarness/QrCode.h`, which makes the QR codes of the Help page and the board map, is
written for this firmware from the standard, ISO/IEC 18004. How it counts the third penalty
rule - finder-like patterns, over the lengths of a row's last seven runs - follows Project
Nayuki's QR Code generator library (MIT, notice below). The symbols its host test compares
against are made at development time by qrcodegen 1.8.0 and qrcode 8.2
(`scripts/qr/make_vectors.py`); neither is in any image.

## Notices

### TRS-80 Model I Arduino Library

```text
MIT License

Copyright (c) 2024-2025 Ven Reddy, Marcel Erz
Copyright (c) 2026 Marcel Erz

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

### Adafruit GFX Library

```text
Software License Agreement (BSD License)

Copyright (c) 2012 Adafruit Industries.  All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met:

- Redistributions of source code must retain the above copyright notice,
  this list of conditions and the following disclaimer.
- Redistributions in binary form must reproduce the above copyright notice,
  this list of conditions and the following disclaimer in the documentation
  and/or other materials provided with the distribution.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE
LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
POSSIBILITY OF SUCH DAMAGE.
```

### Adafruit SSD1306 and Adafruit SH110X

The two carry the same licence text.

```text
Software License Agreement (BSD License)

Copyright (c) 2012, Adafruit Industries
All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met:
1. Redistributions of source code must retain the above copyright
notice, this list of conditions and the following disclaimer.
2. Redistributions in binary form must reproduce the above copyright
notice, this list of conditions and the following disclaimer in the
documentation and/or other materials provided with the distribution.
3. Neither the name of the copyright holders nor the
names of its contributors may be used to endorse or promote products
derived from this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS ''AS IS'' AND ANY
EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER BE LIABLE FOR ANY
DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
(INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND
ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
(INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
```

### Adafruit BusIO

```text
The MIT License (MIT)

Copyright (c) 2017 Adafruit Industries

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

### Adafruit ST7735 and ST7789, ILI9341 and HX8357 libraries

Each says in its README: "Written by Limor Fried/Ladyada for Adafruit Industries. MIT
license, all text above must be included in any redistribution." The MIT License's text is
the one of Adafruit BusIO above, with "Copyright (c) Adafruit Industries".

### avr-libc

The C library of the AVR toolchain, part of every image; the AVR core's compiler carries
avr-libc 2.0.0. Its `LICENSE` file at that release:

```text
The contents of avr-libc are licensed with a Modified BSD License.

All of this is supposed to be Free Software, Open Source, DFSG-free,
GPL-compatible, and OK to use in both free and proprietary applications.

See the license information in the individual source files for details.

Additions and corrections to this file are welcome.

*******************************************************************************
Portions of avr-libc are Copyright (c) 1999-2010
Keith Gudger,
Bjoern Haase,
Steinar Haugen,
Peter Jansen,
Reinhard Jessich,
Magnus Johansson,
Artur Lipowski,
Marek Michalkiewicz,
Colin O'Flynn,
Bob Paddock,
Reiner Patommel,
Michael Rickman,
Theodore A. Roth,
Juergen Schilling,
Philip Soeberg,
Anatoly Sokolov,
Nils Kristian Strom,
Michael Stumpf,
Stefan Swanepoel,
Eric B. Weddington,
Joerg Wunsch,
Dmitry Xmelkov,
The Regents of the University of California.
All rights reserved.

   Redistribution and use in source and binary forms, with or without
   modification, are permitted provided that the following conditions are met:

   * Redistributions of source code must retain the above copyright
     notice, this list of conditions and the following disclaimer.

   * Redistributions in binary form must reproduce the above copyright
     notice, this list of conditions and the following disclaimer in
     the documentation and/or other materials provided with the
     distribution.

   * Neither the name of the copyright holders nor the names of
     contributors may be used to endorse or promote products derived
     from this software without specific prior written permission.

   THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
   AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
   IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
   ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE
   LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
   CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
   SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
   INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
   CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
   ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
   POSSIBILITY OF SUCH DAMAGE.

*******************************************************************************
```

### QR Code generator library (Project Nayuki)

```text
Copyright (c) Project Nayuki. (MIT License)
https://www.nayuki.io/page/qr-code-generator-library

Permission is hereby granted, free of charge, to any person obtaining a copy of
this software and associated documentation files (the "Software"), to deal in
the Software without restriction, including without limitation the rights to
use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of
the Software, and to permit persons to whom the Software is furnished to do so,
subject to the following conditions:
- The above copyright notice and this permission notice shall be included in
  all copies or substantial portions of the Software.
- The Software is provided "as is", without warranty of any kind, express or
  implied, including but not limited to the warranties of merchantability,
  fitness for a particular purpose and noninfringement. In no event shall the
  authors or copyright holders be liable for any claim, damages or other
  liability, whether in an action of contract, tort or otherwise, arising from,
  out of or in connection with the Software or the use or other dealings in the
  Software.
```
