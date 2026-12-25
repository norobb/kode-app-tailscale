# Tailscale for the Kode Dot

Joins the Dot to your tailnet ([microlink](https://github.com/CamM2325/microlink)) and shows its `100.x` address and the peers.

**Status: builds with ESP-IDF 6.1, not yet tested on a Kode Dot.** Unofficial, not affiliated with Tailscale Inc. or Kode.

1. Join a Wi-Fi network in kodeOS first.
2. Start the app and scan the QR code to log in.
3. In the Tailscale admin console, disable key expiry for `kode-dot` (the app cannot renew an expired key).

Build (ESP-IDF 6.1) and install:

```bash
idf.py build
python path/to/KodeOS/tools/kcli.py -p PORT install build/tailscale.bin
```

Change the DERP region (default 4, Frankfurt) with `CONFIG_ML_DERP_REGION`.

GPL-3.0-or-later, see `LICENSE` and `NOTICE.md`.
