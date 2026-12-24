# Connect and update Touigs

[Back to Touigs](../README.md) · [First USB installation](hardware.md) · [French update guide](mises-a-jour.md)

The [web companion](https://touigs-compagnon.olup.workers.dev) runs in Chrome on Android and Mac. It connects directly to the handheld over Bluetooth. The phone or Mac needs internet access to fetch a release. The toy doesn’t need Wi-Fi or an account.

We painted the three top buttons on our prototype by hand. With the screen facing you, they are 🔴 **red** (left, MINUS / BOOT), 🔵 **blue** (center, PWR) and 🟢 **green** (right, PLUS). On an unpainted device, use the same positions.

## Connect

1. If the device is asleep, press and release the **blue center button**. Hold the two outer buttons, **red and green**, together for three seconds. A blue dot and a four-digit code appear.
2. Within 30 seconds, tap **Connect my device** (*Connecter ma boîte*) and choose **Touigs**.
3. Enter the code, then choose **Sync time** (*Synchroniser l’heure*). Each connection sets the clock. The code changes each time you open Bluetooth. Three incorrect attempts close the session.

The dashboard shows Mousse’s stage, age, days of care, battery estimate, sound setting and firmware version. Each heart represents one day of care. The page refreshes its readings every three seconds and keeps the device awake. When you finish, tap **Disconnect** (*Déconnecter la boîte*).

## Install an update

1. Keep the handheld powered and close to your phone or Mac. The installer requires a battery reading of at least 3.70 V.
2. Check the version at the bottom of the dashboard. Tap **Update** (*Mettre à jour*) when a newer [stable release](https://github.com/olup/touigs/releases/latest) is available.
3. Keep the page in the foreground until the device restarts. If a transfer stops before verification, reconnect and start it again.
4. The game resumes with its save. Starting with v0.1.2, it also restores local time. Reconnect with a fresh code to check the installed version and progress.

If Android can’t see the update feature after a first USB installation, close the page, turn Bluetooth off and on, then try again.

**Installing for the first time?** Use the [USB instructions](hardware.md#first-installation) for a new board. The release assets are for the companion. Never flash the entire `.ota` file over USB.

A board running a build from before Bluetooth updates needs a one-time USB upgrade. Back up NVS and verify the partition table and active slot first. For a development board using `default_16MB` and booting **app0** at `0x10000`, build the bootstrap application with `make build/JetConfig.hpp` and `uvx --with pip --from platformio==6.1.19 pio run -e cactus-bootstrap`. Write only the application binary to that confirmed slot. Avoid a full erase.

## Time zones and daylight saving

The browser sends UTC, the local offset and the next clock change. A phone sync corrects the displayed time without awarding extra days of care.

- **Paris and matching schedules.** The device calculates future spring and autumn transitions on its own, including changes during deep sleep. Mousse’s sleep and growth follow elapsed time.
- **Other schedules.** The device applies the next transition supplied by the browser. Reconnect afterward to load the following change. Reconnect after traveling to switch to the new local time.
- **First upgrade from v0.1.0 or v0.1.1.** These builds saved only local time. The new firmware compares it with the running clock to estimate the offset. If the clock is unavailable, it keeps the last displayed time and uses the Paris schedule until the next sync. Reconnect once to confirm your time zone, especially outside France.
- **Later upgrades.** From v0.1.2 onward, Touigs also saves the offset and next transition before installation. If the clock reading is inconsistent at restart, it falls back to the last saved time.
- **Full power loss.** Reconnect or tap a sun to set an approximate time. The game keeps the save and gives no credit for an unknown absence.

## What the installer checks

The companion reads the latest release manifest through a Cloudflare Worker and checks the package size and SHA-256. The device assembles consecutive chunks in PSRAM, takes a snapshot of the game and checks a second copy under `ota_backup`. It verifies the board model, increasing version, ECDSA P-256 signature and firmware hash. It writes the inactive slot and compares the bytes before switching the boot target.

On the first boot, the new firmware checks the save against its backup, starts the game, draws a frame and checks that it can produce a readable save. It then confirms the update. Rollback depends on the ESP-IDF bootloader having rollback enabled. The backup remains available for manual recovery.

The temporary code limits access to the companion service. The firmware verifies signatures independently of the browser. This build does not enable Bluetooth link encryption or hardware Secure Boot, and it leaves eFuses unchanged.

For signing, publishing and package layout, see [Contributing](../CONTRIBUTING.md#publish-a-release).
