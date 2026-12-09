# Memory study: where the RAM goes and how to get it back

CardputerOS runs apps from RAM on an ESP32-S3 with **no PSRAM**. The only measured number we have of the
whole device is from the first hardware test (`ram-probe` 0.1.0): **118 KB of free heap** for an app that does
nothing (71 KB when the launcher kept its buffers). Everything below is built on that number and on the real
ELF files published in the releases, measured with `tools/mem_report.py`.

> Honesty note: nothing here was measured on a device in this session. Sizes come from the published ELFs
> (exact); the 118 KB baseline is from an older OS and should be re-measured (see "First step"). The
> proposals are designs with estimates, each with the risk that decides whether it works.

## 1. What an app costs today

`python3 tools/mem_report.py <dir of .elf> --baseline-free 118000` (bytes, latest release of each app):

| app | code | rodata | data+bss | static total | share of 118 KB |
|---|---:|---:|---:|---:|---:|
| skypointer | 65,032 | 15,832 | 2,516 | 83,380 | **70 %** |
| mp3-player | 69,352 | 3,700 | 2,620 | 75,672 | **64 %** |
| wardriving | 28,620 | 4,716 | 9,928 | 43,264 | 36 % |
| meshtastic | 35,908 | 3,000 | 3,424 | 42,332 | 35 % |
| ble-sentinel | 32,404 | 4,872 | 1,564 | 38,840 | 32 % |
| tuner | 12,988 | 1,068 | 19,156 | 33,212 | 28 % |
| compass | 22,768 | 1,400 | 5,876 | 30,044 | 25 % |
| tv-b-gone | 6,156 | 13,260 | 168 | 19,584 | 16 % |
| snake | 5,612 | 468 | 1,776 | 7,856 | 6 % |

"static" is only what the loader copies in. On top of it comes whatever the app allocates, and that is where
the biggest finding is.

## 2. Findings (critical points)

**F1. Eleven of the 19 apps hold a full-screen 16-bit canvas: 64,800 B each.** `createSprite(240, 135)` in
ble-sentinel, compass, karting, led-rc, robot-control, shell-rc, snake, tetrix, tuner, tv-b-gone, wiz-rc.
That is **55 % of the free heap** before the app does anything. snake is 7.8 KB of code and 64.8 KB of
framebuffer. `gfx_create()` ignores its `depth` argument (`(void)depth`), so `setColorDepth(8)` cannot help
today. Most of these UIs use fewer than 16 distinct colors.

**F2. Code lives in the scarcest memory.** Median app: 20 KB of code in executable RAM; mp3-player 69 KB,
skypointer 65 KB. The flash holds ~1.9 MB of unused space and the CPU can execute from flash (the OS itself
does). The loader already needed a "load in parts" mechanism (`.cpos_splits`, up to N parts) because
executable RAM fragments: that complexity exists only because code is in RAM.

**F3. Read-only tables are copied into RAM.** The data segment is loaded whole, `.rodata` included:
tv-b-gone 13.3 KB (IR codes), skypointer 15.8 KB, skypointer-lite 10.8 KB, ekoparty-badge 8.8 KB (logo).
These never change. Together with code, an app's flash-resident bytes are 80-95 % of its static footprint.

**F4. Every app carries its own copy of shared code.** 266 functions are byte-identical in two or more apps:
**44 KB redundant over the 19 apps** (per app 2-3 KB; `Keyboard_Class::update` x11, `LGFXBase` wrappers,
`Intent::get`, `Serial` init, `String`/vector helpers). Real but small: ~10-15 % of an app. Worth doing as a
by-product of the ABI, not as a project on its own.

**F5. Band rendering is reimplemented per app.** mp3-player, meshtastic and meshtastic-ble each wrote a
`BandCanvas` wrapper (copy of ~10 draw calls with a y offset) to avoid the full canvas. It works, but each app
has to be rewritten around it, and the other eleven did not.

**F6. Peak, not average, decides.** mp3-player (decoder buffers) and skypointer fail to load or run on
the margin, which is why `fail_msg()` has to print five different free/largest numbers. There is no budget:
neither the app nor the store knows what an app needs before it fails on the device.

**F7. Items that are sound already (keep).** WiFi and BLE are initialised on demand and torn down on exit
(`cpos_wifi_stop` when the app has no `wifi` permission); everything an app allocates through the ABI is tracked
and freed when it ends; FATFS sector size, mbedTLS dynamic buffers and WiFi buffer counts are already tuned for
no-PSRAM. This study is about the next layer.

**Unknown, needs data:** the OS's own static RAM (`.data/.bss`, task stacks, caches). The main task stack is
16 KB (`CONFIG_ESP_MAIN_TASK_STACK_SIZE`), data cache 32 KB: both are candidates, but without the link map I
will not guess. CI can print it (see "First step").

## 3. Proposals

### P1. Honor the canvas depth (days, low risk): +32 to +48 KB per affected app
Make `gfx_create()` use `depth`: 8 bit (RGB332, 32,400 B, -32 KB) and 4 bit with a 16-entry palette (16,200 B,
-48 KB). Apps opt in with the `setColorDepth()` call they already know, the shim maps 16-bit color arguments
to the palette (nearest, or allocate a free slot), and `pushSprite` expands per band in the flush task, which
already works in bands. snake, tetrix, tv-b-gone, led-rc, wiz-rc, shell-rc, robot-control are palette
candidates. Risk: apps that blend or draw gradients (compass, karting) stay at 16 bit.

### P2. Tile-based deferred rendering in the OS (the one nobody does on a microcontroller)
Phones solved "framebuffer too big" with tile-based GPUs: record the draw calls of a frame, then rasterize
tile by tile into a small buffer. Do the same in software. Every app that matters already draws immediate-mode
and ends the frame with `pushSprite(0, 0)` (verified: ble-sentinel, compass, karting, led-rc, ...), so the OS can:

1. give the app a **recording canvas**: draw calls (fillRect, drawString, drawLine, ...) append 8-16 byte
   commands to a **2-6 KB** display list instead of touching pixels;
2. on `pushSprite`, replay the list **once per 16-row band** (9 bands) into the two DMA bands the display
   driver already owns, clipped to the band, and send each band while the next one renders (the pipeline
   exists: `hal_display.c` has two DMA bands, `gfx.c` has the flush task).

Result: **0 B of framebuffer** for the 11 apps of F1 and no change to their source, because the M5GFX API
stays. It also deletes the three hand-written `BandCanvas` wrappers. Costs: CPU (replay is 9 passes of a
clipped list; text and fills dominate and are cheap at 240 MHz), and apps that read pixels back
(`readPixel`, `pushSprite` of a sprite into another) or never clear between frames need the fallback: a real
canvas, P1-style. A per-app flag `"render": "retained"` in `app.json` makes the fallback explicit.

### P3. Execute in place: apps run from flash, not from RAM (the biggest single win)
Freed per app: its whole `code` and `rodata` (see the table: 6-70 KB, median 20 KB), plus the "parts" loader.

* **Where:** the unused flash (1.9 MB, partition `appcache`; all 19 apps' code and rodata together are ~510 KB, so every
  installed app fits). When the store installs or updates an app, the OS also writes its code into a slot of
  this partition (once per version, keyed by a hash of the ELF; a slot is rewritten only when the app
  changes, so wear is negligible).
* **How it is mapped:** `esp_mmu_map` exposes flash through the instruction cache. Because apps already carry
  relocations (`--emit-relocs`), the OS can **pre-relocate the code at install time** for the deterministic
  virtual window it reserves at boot, and only the small data segment is relocated at launch (as today).
  Launch becomes "map + relocate data", which is also faster than copying 70 KB from the SD.
* **Hot code stays in RAM:** the cache is 16 KB. Tight loops (FFT in tuner, mp3 decode, IR bit-banging) are
  marked with `CPOS_HOT` (a new `.cpos_hot` section the loader still copies to RAM, like IDF's `IRAM_ATTR`).
* **Safe rollout:** the RAM loader stays as the fallback, so an app that is not cached, or a failed map, keeps
  working exactly as today. The ABI does not change; it is a loader and store change plus a build flag.

Estimated effect (static + the canvas, before the app's own allocations):

| app | today | P3 (XIP) | P2 (no framebuffer) | P2 + P3 |
|---|---:|---:|---:|---:|
| snake | 72.7 KB | 66.6 KB | 8.0 KB | **1.8 KB** |
| led-rc | 74.4 KB | 65.0 KB | 9.6 KB | **0.2 KB** |
| ble-sentinel | 103.6 KB | 66.4 KB | 38.8 KB | **1.6 KB** |
| tuner | 98.0 KB | 84.0 KB | 33.2 KB | **19.2 KB** |
| mp3-player | 75.7 KB | 2.6 KB | 75.7 KB | **2.6 KB** |
| skypointer | 83.4 KB | 2.5 KB | 83.4 KB | **2.5 KB** |

Read it as: a typical canvas app goes from using 60-90 % of the 118 KB to under 5 %, and mp3-player or
skypointer leave ~115 KB for decoder buffers or star catalogs instead of ~40 KB. A "full screen app with a
WiFi stack and TLS" stops being a puzzle.

**Risks that decide P3 (a spike answers them on the board, not in the emulator):**
(1) can IDF 5.4 map flash pages at an address that is stable across boots and not used by the OS image, and
may code literal loads (`l32r`) read through the instruction cache? (the OS itself does both, so likely yes);
(2) cache-miss slowdown with a 16 KB I-cache, bounded by the `CPOS_HOT` section;
(3) flash writes disable the cache, so installs must run when the app is not (the store already does OTA).
Do the spike first: map one stored `ram-probe` image and call its entry point.

### P4. Memory contracts: budgets, pressure, and a store that knows (small, high leverage)
* **Measured, not guessed:** CI already boots every app in QEMU (`APPMEM` log). Record **peak heap and peak
  contiguous block** per app per release into the release notes and into `app.json`'s `ram` field; the store
  shows "needs 38 KB" and refuses with a clear message before downloading something that cannot run.
* **Pressure callbacks:** an optional `on_low_memory()` (weak symbol, same pattern as `on_intent`). The OS calls
  it before a failed allocation is returned: apps drop caches, album art, history. Android's `onTrimMemory`
  for a device with 118 KB.
* **`cpos_api` memory stats:** per-app high-water mark from the allocation tracking that already exists, shown
  in System. It makes F6 visible to the user and to the next study.

### P5. Shared code in the OS image (follows from the ABI; ~2-3 KB per app)
Export the repeated wrappers (`Keyboard_Class::update`, `LGFXBase` setters, `Intent::get`, `String` helpers) as
ABI functions the way libc/libm already are. The OS flash holds them once; apps shrink 10-15 %. Do it
incrementally and only for symbols repeated in >=5 apps (22 KB of the 44 KB redundant): `mem_report.py` lists them.

### P6. Build-level compaction (measure with the real toolchain; no change to behavior)
`-flto` plus `--gc-sections` (already on) usually returns 5-15 % of code; `-fno-asynchronous-unwind-tables`
and `-fno-stack-protector` if present; keep `.rodata` strings deduplicated (`-fmerge-constants`); move big
constant tables out of apps to the SD and stream them (tv-b-gone IR codes: 13 KB resident, ~0.5 KB needed at a
time). Every one is a CI diff in `mem_report.py` output, so each can be accepted or reverted on numbers.

### Not recommended now
* **Code overlays / software paging:** a trampoline per cross-overlay call, an SD read in the middle of a draw
  frame. P3 removes the problem it solves.
* **Compressing code in RAM:** decompression needs the RAM it saves.
* **Suspend-to-SD of a running app:** attractive for intent chaining, but the saved heap holds raw pointers;
  restoring needs identical addresses. Keep it for the chaining design, not the memory work.

## 4. Order of work

| # | Step | Effort | Gain | Depends on |
|---|---|---|---|---|
| 0 | Re-measure on the device: `APPMEM` for every app, plus CI step printing the OS link-map summary and `mem_report.py` | hours | truth for the rest | nothing |
| 1 | P1 palette canvases | days | +32-48 KB on 7 apps | 0 |
| 2 | P4 budgets + `on_low_memory` + stats | days | no more silent failures | 0 |
| 3 | **Spike P3** on the board | a day | decides the big one | board |
| 4 | P3 XIP + `CPOS_HOT` | 1-2 weeks | -20 KB median, -65 KB big apps | 3 |
| 5 | P2 deferred rendering | 1-2 weeks | -64.8 KB on 11 apps, no app change | 1 (fallback) |
| 6 | P5 / P6 | ongoing | 10-15 % | 0 |

## 5. First step (reproducible)

```
# every published app, static budget
python3 tools/mem_report.py <folder with the .elf files> --baseline-free 118000
```
Add it to `build.yml` after the apps build to print the table on every push; a growing row is then visible in the
PR. For the OS side, add `idf.py size-components` to the OS job and attach the output to the release.

## 6. The spike (OS 0.10.0): what is built and how to try it

P3 is implemented as a spike inside the normal OS update. **No app has to be updated or reinstalled**: the 19
published ELF files already carry what the conversion needs (checked: in all of them the `.text` relocations are
a single, sorted, 4-aligned table).

How it works (code: `os/components/cpos_core/xip.c`):

* **Region.** The flash after the last partition of the running table (0x620000, 1.875 MB on the production
  table; found at run time, nothing in the partition table changes, so an OTA is enough). It is used only if it is
  blank or already ours (`CXRG` header); anything else is left alone and XIP stays off.
* **Mapping.** `esp_mmu_map` once, first thing in `app_main`, through the instruction bus: the code window.
* **Conversion on first launch.** The loader allocates the app's data block as always, then, if the app is not
  cached, streams its code from the SD in 4 KB sectors, relocates it for (code window, that data block) and
  writes it to flash with a read-back check. The slot header goes last. Roughly 1 s for a large app, once.
* **Launch.** Cached: code stays in flash, only the data segment is relocated (as today). No RAM for code.
* **Data address.** Literals in the stored code point into the data block, whose address comes from the heap.
  The slot records it; a launch whose block lands elsewhere uses the RAM loader ("Data block moved" counter) and a
  third miss in a row rebuilds the slot for the new address (at most 8 conversions per boot). **How often it
  matches is the main thing the spike measures.**
* **Safety net.** Any failure uses the RAM loader. A crash of an app that ran from flash is detected on the next
  boot, that app is pinned to RAM, and after two such crashes XIP turns itself off. `System > XIP lab` has the
  switch, "Convert all installed apps" and "Clear cache and reset".

Not in the spike: `.rodata` stays in RAM (needs its own fixed address, step 2), no `CPOS_HOT`, no eviction (when
the 1.9 MB are full the log is dropped and apps convert again).

### What to try on the device and report back
1. Update the OS to 0.10.0 from the store and reboot. Open `System > XIP lab`: "Flash region" must show
   `0x620000 1920K` and "Code window" an address starting with `0x42`. Anything else (e.g. "mmu map failed")
   is the first answer of the spike.
2. Run `ram-probe`: first launch converts (watch "Conversions"), run it again: "Last" must read `flash` and a free
   heap of ~118 KB or more. Then run a large app (`mp3-player`, `skypointer`) and compare "Last ... K" against
   the same app with XIP off.
3. Run each app twice. Report "Launches: cache / converted", "Data block moved" and any "Last problem".
4. If an app crashes the device, the next boot says so and pins it to RAM; report which one.

Open questions this answers on the board: does execution (and `l32r` literal loading) from the mapped region
work, how large is the data-address mismatch rate, what the cache-miss slowdown is (tuner, mp3 decode).
