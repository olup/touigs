# Contributing to Touigs

Please write commit messages, pull requests, new documentation and release notes in English. The game and web companion currently use French. When documenting a control, give the English meaning and quote the exact on-screen label so readers can find it. Keep the existing French material available.

## Test a change

Use the [Mac playground](README.md#play-on-a-mac) for experiments that should leave your save alone. Run the relevant checks from the repository root.

```sh
make check-board check-panda
node companion/test.mjs
node companion/update.test.mjs
make cactus-firmware
```

The simulator and handheld share game code. Check gestures in both when possible. For firmware changes, distinguish host tests from [checks on a physical board](docs/hardware.md#check-the-controls). If you change the save format, include a tested migration from an existing save.

## Publish a release

1. Bump `TOUIG_RELEASE` in `src/board/update.hpp` before building. The three bytes represent major, minor and patch. For example, `0x000102` is v0.1.2. Run the checks above on the release build.
2. Run `python3 tools/release.py sign` and then `python3 tools/release.py verify build/ota/touigs.ota`. Signing requires the private key at `~/.config/touigs/release.pem` matching the public key in the repository. Keep the private key out of Git and maintain a secure backup.
3. Tag the tested commit as `vMAJOR.MINOR.PATCH`. Attach `build/ota/touigs.json` and `build/ota/touigs.ota` to a stable GitHub release. The companion reads the latest manifest, then fetches the package for that exact tag.
4. Check the companion’s `/updates/latest` and `/updates/vMAJOR.MINOR.PATCH` routes. Compare the downloaded package with the signed file. Firmware releases don’t require a web deployment. For changes to the site or relay, run `wrangler deploy` from `companion/`.

For an independent distribution, generate a separate P-256 key pair, replace `tools/release-public.pem` and run `python3 tools/release.py key-header > src/board/release_key.hpp`. Change the repository in the Worker and the links on the page. Install the initial firmware over USB so the device trusts your public key.

### Package layout

The 48-byte signed header contains the seven ASCII bytes `TG154S3`, a format byte of 1, the release number and firmware size as little-endian 32-bit integers, and the 32-byte firmware SHA-256 digest. A one-byte signature length, DER-encoded ECDSA signature over the header using SHA-256 and zero padding follow. The ESP32-S3 application begins at byte offset 128.
