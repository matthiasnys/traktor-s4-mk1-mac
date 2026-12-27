<img src="docs/logo.png" width="150" alt="The logo: a jog wheel whose marker is a power symbol, switched on">

# Traktor Kontrol S4 MK1 on a modern Mac, with Mixxx or djay

**No kernel driver. No lowered security. No Traktor needed.** Open one app, and the first Traktor Kontrol S4 works again on a Mac with an Apple chip, with the free DJ software [Mixxx](https://mixxx.org) or with [djay Pro](https://www.algoriddim.com/djay-pro-mac): sound, buttons, knobs, wheels, lights and displays.

Still have one in a cupboard? Don't scrap it.

![A 3D render of the Traktor Kontrol S4 with its lights on, drawn by the app itself](docs/deck.png)

## Why this is easy on your Mac

- **No kernel extension.** The app talks to the S4 over USB as a normal program. You never go into recovery mode, and the startup security of your Mac stays as it is.
- **One small sound plug-in,** so your DJ software sees the S4 as a sound card. It is an ordinary macOS audio plug-in: you type your password once to install it, and once to remove it.
- **Made for Mixxx and djay.** One click puts the mapping in either of them. Nothing to assign yourself.

## What you get

- **A sound card** in macOS called "Traktor Kontrol S4", with 4 outputs: 1-2 for MAIN, 3-4 for the headphone.
- **A MIDI controller** with the same name, so other programs that speak MIDI can use it too.
- **A Mixxx mapping**: four decks, sync, hot cues, loops, samples, EQ, two FX units, level meters and the displays.
- **A djay mapping**: four decks, sync, hot cues, loops, sampler, EQ, effects, level meters, and how far the track is on the displays.
- **A test mode** that walks through every button, knob, wheel and light, handy to check a second-hand S4.

The app shows your S4 in 3D, and every light, knob and fader moves along:

<img src="docs/app.png" width="600" alt="The S4 app: the 3D controller, buttons to put the mapping in Mixxx or djay, a test, and a beep for each output">

## What you need

- A Traktor Kontrol S4 **MK1**, the first one (USB id `17cc:baff`), with its USB cable and preferably its own power adapter. The MK2 and MK3 are different devices and do not work with this.
- A Mac with an Apple chip (M1 or newer) and macOS 15 or newer.
- [Mixxx](https://mixxx.org/download/), which is free, or djay Pro. In djay, using your own MIDI mapping may need its paid version.

## Set it up

**1. Download.** Get [S4-mac.zip](https://github.com/matthiasnys/traktor-s4-mk1-mac/releases/latest/download/S4-mac.zip), open it, and drag **S4** to your Applications folder.

**2. Open it.** macOS stops it the first time, because this app is not registered with Apple. Then go to **System Settings > Privacy & Security**, scroll down, and click **Open Anyway** next to S4. You only do this once. If you would rather not, [build it yourself](#build-it-yourself).

**3. Click "Install the sound card"** in the app and type your Mac password. All sound stops for a second or two.

**4. Connect the S4** with USB and press any button on it. The app says **S4 connected**, and the 3D picture moves along with your hands. Click a **Beep** to hear an output. Turn MAIN and CUE VOL low first.

Now choose your DJ software. For djay, go to [Set it up for djay](#set-it-up-for-djay).

**5. Open Mixxx once and close it again,** so its folder exists. Then click **Put it in Mixxx** in the S4 app. If macOS shows a folder window, click **Allow**.

**6. Open Mixxx and choose the S4 twice:**
   - **Settings > Sound Hardware:** 44100 Hz, Main = "Traktor Kontrol S4" channels 1-2, Headphones = "Traktor Kontrol S4" channels 3-4.
   - **Settings > Controllers:** pick "Traktor Kontrol S4", switch it on, and choose the mapping "Traktor Kontrol S4 MK1".

**Every time after that:** open S4 first, then Mixxx or djay, and press any button on the S4 so it tells where its knobs and faders are. Keep the S4 app open while you play: the sound card and the controller only exist while it runs.

## Set it up for djay

Do steps 1 to 4 above, then:

1. Open djay, and click **Put it in djay** in the S4 app. If djay asks whether to install the mapping, say yes.
2. Quit djay and open it again: it takes a new mapping when it finds the controller.
3. In djay's settings, choose **Traktor Kontrol S4** as the sound device: master on 1-2, headphones on 3-4.
4. Press any button on the S4, load a track, and play.

Nothing happens? In djay's MIDI settings, pick **S4 for djay** and give it the mapping **Traktor Kontrol S4 MK1**. The other one, "Traktor Kontrol S4", is for Mixxx.

## What every control does in Mixxx

| On the S4 | What it does | With SHIFT |
|---|---|---|
| PLAY | play or pause | key lock |
| CUE (deck) | cue | back to the start |
| SYNC | match tempo and beat | make this deck the leader |
| 1 to 4 | hot cues (blue) and saved loops (green) | clear it |
| The row above, with the triangles | samples: load the chosen track, then play it | stop, then take it out |
| IN, OUT | start and end of a loop | jump to that point |
| Left loop knob: turn, press | jump some beats or move the loop; loop on or off | size of the jump; back to the loop and stop |
| Right loop knob: turn, press | loop half or double; start a loop | key down or up; key back to normal |
| Wheel | touch the top to scratch, push the edge to nudge; winds a stopped track | winds faster |
| TEMPO, OFFSET | tempo; hold OFFSET to bend for a moment | OFFSET: small tempo step |
| LOAD | load the chosen track | take it out, when stopped |
| DECK C, DECK D | switch this side to its second deck | |
| Channel: GAIN, HI, MID, LOW, FILTER, fader | as printed; press GAIN to reset it | |
| Channel: FX 1, FX 2 | send this channel through that FX unit | |
| Channel: CUE | hear it in the headphone | |
| BROWSE knob: turn, press | walk through the list; open or load | turn: move to another part of the window |
| BROWSE button | large library | |
| DRY/WET of the loop recorder | volume of the samples (Mixxx has no loop recorder) | |
| QUANT, SNAP | keep everything on the beat; slip mode | |
| REC | record your mix | |
| Displays | loop size, BPM or time left; you choose in Settings > Controllers | |

**The FX units**

| On the S4 | What it does |
|---|---|
| DRY/WET, and the button under it | the whole unit: how much, on or off |
| Knobs and buttons 1, 2, 3 | the three effects: how much, on or off. On an empty place the button loads an effect |
| SHIFT + button 1, 2, 3 | the next effect in that place |
| MODE | into the first effect: the knobs become its own controls |
| SHIFT + MODE | the next set of effects |

## What every control does in djay

Most of it is the same as in Mixxx: PLAY, CUE, SYNC, cue points 1 to 4, IN, OUT, the channels, the crossfader, the wheels. This is different:

| On the S4 | What it does | With SHIFT |
|---|---|---|
| PLAY, CUE, SYNC | as printed | key lock; play from the start; make this deck the leader |
| The row with the triangles | sampler, slots 1 to 4 of that side | |
| Left loop knob: turn, press | jump; loop on or off | turn: size of the jump |
| Right loop knob: turn, press | loop half or double; start a loop | press: key back to normal |
| OFFSET | hold to bend for a moment | key up or down |
| Wheel at the edge | nudge | wind |
| FX unit: knobs and buttons 1, 2, 3 | the three effects of the deck on that side: how much, on or off | knob: its own setting; button: the next effect |
| FX unit: DRY/WET | the own setting of effect 1 | |
| FX unit: the button under DRY/WET, and MODE | instant effects 1 and 2, as long as you hold them | |
| Channel: FX 1, FX 2 | effect 1 or 2 of that deck, on or off | |
| BROWSE knob: turn, press | walk through the list; switch between list and sources | turn: other sections; press: back |
| BROWSE button | show or hide the library | |
| QUANT, SNAP, REC | quantize; slip on all decks; record | |
| Displays | how far the track is, 0 to 99 | |

## If something does not work

| What you see | What to do |
|---|---|
| The app does not find the S4 | Check the cable and the power adapter, and close other programs that use the S4 |
| "Traktor Kontrol S4" is not in Mixxx or djay | Open the S4 app first, then restart Mixxx or djay |
| Knobs do nothing after starting | Press any button on the S4 once |
| No sound | Is MAIN or CUE VOL turned up? Are the channels right in Sound Hardware? |
| An FX knob does nothing | Is there an effect in that place, is it on, and is FX 1 or FX 2 lit on your channel? |
| Two tracks do not lock with SYNC | Both need beat lines: right-click the track in Mixxx and choose Analyze |

Still stuck? Click **Start the test** in the app and touch everything once. Then [open an issue](../../issues) with what did not light up. The log is in `~/Library/Logs/S4.log`; read it through before you share it, because it can contain the name of your user folder.

## Build it yourself

You need Xcode or its command line tools, with Swift 6.

```bash
git clone https://github.com/matthiasnys/traktor-s4-mk1-mac.git
cd traktor-s4-mk1-mac
./app.sh        # builds S4.app
./install.sh    # adds the sound card to macOS, asks for your password
open S4.app
```

## Remove it

Run `./install.sh --remove` from the download or from this code, then throw S4 away. In Mixxx, remove `S4-MK1.js` and `S4-MK1.midi.xml` from the user mapping folder. In djay, delete the mapping in its MIDI settings.

## Known limits

- Tested with **one** S4, on one Mac (macOS 27), with Mixxx 2.5.6 and djay Pro 6.0.3. Does yours work, or not? Please tell in an [issue](../../issues).
- The ready-made download is built and checked by GitHub, but has not been used with a real S4 yet. The same code, built at home, has.
- Not every control has been checked one by one. The test in the app helps you find what is off.
- The level bars next to the MAIN knob stay dark. Only their two CLIP lights work.
- The inputs of the S4 (microphone, turntables) do not work yet.
- 44.1 kHz only.
- MAIN and CUE VOL work inside the S4 itself. The app cannot see them, so in the 3D picture they stand still.
- MASTER, UNDO, SIZE and the loop recorder's PLAY do nothing yet, in Mixxx or djay.
- If you restart S4.app while Mixxx or djay is open, restart that too.
- When the Mac is very busy, the sound can click now and then. "Hiccups" in the app counts them.

## How it works

`S4.app` talks to the S4 over USB from a normal program, straight on macOS's own USB interface. The sound card is a small macOS audio plug-in that shares memory with the app, and the clock of the S4 sets the pace, so nothing is resampled. What the S4 says over USB is written down in [docs/PROTOCOL.md](docs/PROTOCOL.md).

- `node mixxx/test.js` tests the mapping against an imitation of Mixxx.
- `djay/make.py` writes the djay mapping, and `djay/test.c` tests the plain four-deck MIDI under it. The messages are listed at the top of `Sources/CS4/decks.c`, so you can map the port "S4 for djay" in other programs too.
- `.build/release/S4 check 10` runs a real S4 for 10 seconds and counts what goes wrong. Quit S4.app first.

## Thanks

To the authors of the `caiaq` driver in the Linux kernel, and to the people who wrote down how the S4 behaves on Linux. No code was copied from them; the facts about the device were a great help.

MIT licence. This project is not made or supported by Native Instruments, Mixxx or Algoriddim. "Traktor" and "Kontrol" are names of Native Instruments, used here only to say which device this is for.
