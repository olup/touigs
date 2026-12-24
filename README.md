# Touigs

Touigs is an open-source pocket pet you can build on a **Waveshare ESP32-S3-Touch-LCD-1.54** or play on a Mac. Its first little resident is Mousse, a cactus who drinks through a straw, giggles when you tickle him and falls asleep when you rock him.

[Play on a Mac](#play-on-a-mac) · [Build the handheld](docs/hardware.md) · [Open the Bluetooth companion](https://touigs-compagnon.olup.workers.dev) · [Read the illustrated guide](docs/playing.md)

<table>
<tr>
<td width="34%"><img src="docs/images/touigs-sur-la-carte.jpg" alt="Mousse under a crescent moon on the prototype’s screen, inside a white case"></td>
<td width="66%"><img src="docs/images/matin.png" alt="Mousse with a balloon, dressed for a party and asleep under a blanket"><br><img src="docs/images/jouer.png" alt="Three games in the simulator. Pop bubbles, roll a marble and help a snail move."></td>
</tr>
</table>

*The working prototype and six screenshots from the Mac simulator. Both run the same game code.*

We painted the three top buttons on our prototype by hand. With the screen facing you, they are 🔴 **red** (left, MINUS / BOOT), 🔵 **blue** (center, PWR) and 🟢 **green** (right, PLUS). On an unpainted device, use the same positions.

## A minute with Mousse

A water drop appears in a thought bubble. Tap it, choose the cup, then tilt the device so Mousse can take a sip. Tilt a little too far and you’ll get a puddle. Try tapping it.

You can also stroke his cheek, blow bubbles or tuck him in. The bag remembers what you picked last. Press the **green button (PLUS)** to open it, swipe up or down to browse and tap the middle to choose. One press of the **green button** takes you straight back from Bubbles or puts the blanket away while Mousse is awake.

![Mousse grows from a sprout to a branch, a flower, a bouquet and finally a cactus bearing fruit](docs/images/grandir-v8.png)

Mousse grows over weeks and months. Both age and **days of care** count. A sip, a cuddle or a round of play can earn the day’s credit. The days don’t have to be consecutive, and time away never erases progress. As Mousse grows, he learns new tricks, unlocks six games and eventually offers you a fruit.

The game and companion currently use French. The [English play guide](docs/playing.md) explains the gestures, translates the bag labels and shows what each stage unlocks.

## Play on a Mac

You’ll need a C++17 compiler, Make and Homebrew. From a terminal, run the following commands.

```sh
git clone https://github.com/olup/touigs.git
cd touigs
brew install sdl2 pkgconf uv
make playground
```

**Playground** opens a separate session that never reads or writes your regular save. The first build downloads the Jet renderer and a panda model used by another demo in the same simulator.

- Press **1** to see the first meeting. When two eyes peek out of the pot, click anywhere.
- Press **2–5** to jump to a later stage, then **M** to try its newest game.
- Press **V** to simulate daily visits until the next milestone. Let Mousse finish saying hello, then stroke his face to see him grow.
- Press **J**, **D** or **W** to advance four hours, one day or one week. Time travel alone earns no care credit. **B** brings out the boat in the rain.

Run `make cactus` for a **regular saved game**. The simulator uses the Mac’s local time for daylight and seasonal weather.

| Mac | Handheld |
|---|---|
| Click or drag | Tap or swipe. Stroke Mousse vertically, or tap his belly four times to tickle him. |
| Arrow keys | Tilt the device. Alternate left and right about twice a second to rock him. |
| **S** | Shake gently. Keep going and Mousse gets dizzy. |
| **F** | Blow. You can also tap the birthday candle or the Bubbles screen. |
| **C** for 30 seconds | Set the device face down to put Mousse to bed. |
| **M** | Press the **green button (PLUS)** to use the bag or leave an activity. |
| **K** | Hold the **red button (MINUS)** for two seconds to toggle sound. |
| **Space** | Briefly press the **blue button (PWR)** to sleep. Wake with **Space** or **M** on Mac, **blue PWR** or **green PLUS** on the device. |

## Build the handheld

The game targets the **Waveshare ESP32-S3-Touch-LCD-1.54**, with a 240 × 240 touchscreen, motion sensor and microphones. Start with a USB data cable. The [hardware guide](docs/hardware.md) covers first installation, controls and hardware checks.

| Command | What it does |
|---|---|
| `make cactus-firmware` | Build the game without writing to the board. |
| `make cactus-flash` | Install the game over USB on a new board. This replaces the existing firmware. |
| `make cactus-stub` | Build a diagnostic screen for checking hardware. |
| `make cactus-diag` | Build the game with performance and sensor logging. |
| `make cactus-monitor` | Open the USB serial monitor. |

Already running Touigs? Use [Bluetooth updates](docs/updates.md) to keep your save. The older `make launch`, `make firmware` and `make flash` targets belong to the [original frog prototype](docs/prototype-grenouille.md) (French).

## Connect and update

1. Open the [web companion](https://touigs-compagnon.olup.workers.dev) in Chrome on Android or Mac. Wake the device, release the buttons, then hold the **red and green outer buttons** together for three seconds.
2. Select **Connect my device** (*Connecter ma boîte*), choose **Touigs** and enter the four digits shown on the handheld. The companion sets the clock and shows battery status, growth and days of care.
3. When a [new release](https://github.com/olup/touigs/releases/latest) is available, choose **Update** (*Mettre à jour*). Keep the device powered and the page open until it restarts.

Starting with v0.1.2, the game resumes after a Bluetooth update with its save and local time. After a full power loss, reconnect or set the sun on the screen. See [how time zones and daylight saving work](docs/updates.md#time-zones-and-daylight-saving) if you live outside France or travel.

## How it works

The Mac and the ESP32-S3 share the [game rules](src/touig.cpp), [interactions](src/touig_play.cpp) and [Jet renderer](sim/jet/cactus.cpp). The renderer draws an 80 × 80 frame. The board turns each pixel into a 3 × 3 square on the LCD. Mousse, his flowers, the blanket and the rotating objects in the bag are 3D. His pixel-art eyes, cheeks and mouth follow points projected from his head.

The simulator stores progress in `cactus.progress` in the Mousse application data folder. When it upgrades a save from versions 1–8, it keeps a copy as `cactus.progress.before-v9.N`. It locks the active save and preserves unreadable files as `cactus.progress.bak.N`.

### Explore and test

In the simulator, **G** cycles through growth stages, **N** changes the light, **P** shows rain, **H** snow, **U** summer skies and **T** a thought bubble. **L** toggles the low-battery dot. Press **R** to return to the game. Previews leave your progress alone.

| Command | Purpose |
|---|---|
| `make build/mousse-panda` | Build the shared simulator without launching it. |
| `make check-panda` | Exercise gameplay, saves and rendering, and measure memory use. |
| `make check-board` | Test inputs, sound, clock changes and save retries on the host. |
| `./build/mousse-panda --seasons` | Simulate 180 days at four visit frequencies. |
| `./build/mousse-panda --life` | Print sample visit schedules, including a month away. |
| `./build/mousse-panda --scenes-frames > build/scenes.rgb565 2> build/scenes.txt` | Export one 80 × 80 little-endian RGB565 frame per scene and a matching list of names. |

For the experimental SPI demo, see [Testing the panda in Wokwi](docs/hardware.md#testing-the-panda-in-wokwi). See [Contributing](CONTRIBUTING.md) for the test suite and release workflow.

## More about Touigs

[Project diary and prototype photos](https://attic.olup.me/projects/touigs) · [Latest release](https://github.com/olup/touigs/releases/latest) · [MIT license](LICENSE)

The original French material is also available, including the [illustrated manual](docs/mode-emploi.md), [French PDF](docs/guide-touigs.pdf), [print edition](docs/guide-touigs-a4.pdf) (six single-sided A4 sheets, cut down the middle), [gameplay notes](docs/gameplay.md), [design notebook](docs/experience-touigs.pdf) and [six-month progression plan](docs/experience-touigs.md).
