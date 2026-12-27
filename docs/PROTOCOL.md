# What the S4 MK1 says over USB

USB `17cc:baff`, one vendor interface (class ff).

- **Start:** configuration 1, claim interface 0, alternate setting 1, then command `0x0b {1,10,5}` on endpoint `0x01`. Answers come in on `0x81`.
- **Controls:** bulk `0x84`, blocks of 16 bytes: 0 = 96 buttons, 1 = 2 wheels (10 bit) and 9 encoders (4 bit), 2 to 7 = knobs and faders (12 bit). The S4 tells where its knobs are only after something is touched.
- **Lights:** bulk `0x08`, two bytes `{light 0..191, brightness 0..31}`. Keep reading `0x84` and `0x81` meanwhile, or the lights stall.
- **Sound:** command `0x09 {0,2,160,0,1}` = 44.1 kHz, 24 bit; answer 1 = good. In `0x82`, out `0x06`, isochronous. 4 channels each way, each sample 3 bytes big endian + 1 check byte (channel 0..3). Bit `0x80` in the check byte coming in = the S4 does not get its output right.
- Send back as many 160-byte packets as came in, in groups of 8 slots. macOS refuses a group whose last slot is empty, so fill the slots in the order 7, 5, 3, 1, 6, 2, 4, 0. Slots of other sizes make the S4 give up after about half a second.

## Numbers worth knowing

- **Knobs** are counted here as `(block - 2) * 7 + word - 1`. The app and its MIDI messages use the same numbers.
- **FX knobs run backwards:** FX 1 from left to right is 39, 38, 37, 36, and FX 2 is 23, 22, 21, 20. The buttons under them run forwards.
- **Middle section:** 4 = DRY/WET of the loop recorder, 6 = crossfader, 12 = microphone volume, 13 = cue mix. **Faders:** volume A 2, B 1, C 3, D 0; tempo left 10, right 9. Touching a wheel: 14 left, 15 right.
- **Channel strips:** filter, low, mid, high = A 28-31, B 24-27, C 32-35, D 16-19.
- **Buttons:** all of them are in [`mixxx/buttons.json`](../mixxx/buttons.json).
- **Lights the Linux driver does not name:** 158 = CLIP left and 159 = CLIP right next to MAIN, 13 = the USB icon at MASTER.
- **Displays:** every digit is turned half round compared to the names in the Linux driver: segments d e f a b c g. Digit 1 is the left one.
- **The bars next to MAIN** answered to no light number we tried. The MK2 manual says they show what leaves the device, after the MAIN knob, but on the S4 tested here they stayed dark with a loud tone.
- MAIN and CUE VOL are analog: the computer never sees them.

The programs in `proof/` are the first experiments, on libusb: `clang -O2 -o live live.c -I/opt/homebrew/include -L/opt/homebrew/lib -lusb-1.0`. Some of them play beeps, so turn the volume down first.
