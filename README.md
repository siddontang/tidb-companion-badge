# TiDB Companion — Sugarat badge firmware

Offline English demo app ("Tia") for the 360×360 Sugarat ESP32-S3 badge.
The deployed app is `apps/companion`; `components/` are the Sugarat board
components it builds against (vendor code, keep as-is).

## Requirements
Toolchain in `~/.cache/ai-passport-tools` (ESP-IDF 5.5.4, espressif tools,
`media-venv` with Pillow). Override with `SUGARAT_TOOL_ROOT`. `ffmpeg` for speech.

## Build
    ./build.sh
Produces `dist/tidb-companion-<version>.bin` and `dist/launcher-cover.bin`.
Fails if the app outgrows its slot or the built version differs from `version.txt`.

## Deploy / upgrade (USB)
    tools/deploy.sh dist/tidb-companion-<version>.bin [--cover dist/launcher-cover.bin]
Reads the badge's own partition table, backs up the whole app slot to
`backups/<stamp>/app_00.bin`, writes the image (hash-verified) and reboots.
The badge then shows the launcher; open TiDB Companion from it.
Never use the `idf.py flash` commands: the badge layout (recovery, launcher,
app slots) is managed by the Sugarat platform and differs from
`apps/companion/platform/partitions.csv`, which is a build input only.

## Rollback
    tools/deploy.sh backups/<stamp>/app_00.bin
A full-slot backup restores both the app and its launcher cover.

## Releasing a change
1. Edit sources; regenerate assets if needed (below).
2. Bump `apps/companion/version.txt` (semver; the launcher shows it).
3. `./build.sh`, deploy, check on the badge.
4. Commit, `git tag v<version>`. Keep the released bin outside git
   (currently `~/.local/share/sugarat-tianyi/releases/`).

## Stories
Home: Tia holds up the TiDB mark, which keeps growing toward the viewer and settling back
(`main/home.c`, art from `assets/home.py`; preview off-device with `tools/home_preview.sh`).
Tapping anywhere opens a 2x2 picker; the presenter picks the value story there. Each story has the same 7 cues: hook, tap, response, tap, response, proof, close
(LinkedIn QR). Text, captions and voice takes: `assets/stories.py`. Visuals: `main/story_<id>.c`
(hook + interactive scene); proof and close scenes are shared in `main/stage.c`.

To add a story: add it to `stories.py`, render a take, find cuts, add `main/story_<id>.c`,
list it in `main/stories.c` and in the `foreach` in `main/CMakeLists.txt`.

## Assets (`apps/companion/assets`)
| What | Command | Output |
|---|---|---|
| Voice take for a story | `render_style.py voice/<take>.wav STYLE STORY [SEED]` (MLX, `tia-voice-design` env) | wav to pick from |
| Cue boundaries | `cuts.py STORY voice/<take>.wav` (faster-whisper) | `TAKES` entry for `stories.py` |
| Speech (all stories) | `python3 assets/speech.py` | `main/speech_<id>.adpcm`, `main/speech_<id>.h` |
| Launcher cover | `media-venv/bin/python assets/cover.py` | `build/launcher-cover.bin` |
| Portraits | `assets/pack.py` | `main/*.rgb`, `main/portraits.h` |
| Home logo + hands mask | `media-venv/bin/python assets/home.py` | `main/logo.rgba`, `main/hands.a8`, `main/home_geometry.h` |
| Diagram icons | `assets/diagrams.py` | `main/diagram.rgb`, `main/diagram_data.h` |

Narration is stored as IMA ADPCM at 12 kHz (about 6 KB per second) and played at 16 kHz; it is
decoded into PSRAM when a story is picked. Four ~35 s stories take ~0.8 MB of the 1.97 MB app slot.

On-device check: `tools/drive.sh` sends serial keys and saves screenshots to `backups/shots/`
(`6` or `1` tap the home screen, `a`-`d` pick a story, `1` tap). Opening the port reboots the badge into the app.
Ending QR target: `QR_URL` in `main/stage.c`.
Launcher cover format (ALCOVER1, RGB565 little-endian + A8) is documented in `cover.py`.
