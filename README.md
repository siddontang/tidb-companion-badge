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
   (currently `~/.local/share/sugarat-tianyi/tia-v2-20261129/`).

## Assets (`apps/companion/assets`)
| What | Command | Output |
|---|---|---|
| Speech (voice + cue captions) | `python3 assets/speech.py` | `main/speech.pcm`, `main/speech.h` |
| New voice take | `render_v2.py assets/voice.py out.wav [seed]` (MLX, `tia-voice-design` env) | wav to pick from |
| Launcher cover | `media-venv/bin/python assets/cover.py` | `build/launcher-cover.bin` |
| Portraits | `assets/pack.py` | `main/*.rgb`, `main/portraits.h` |
| Diagram icons | `assets/diagrams.py` | `main/diagram.rgb`, `main/diagram_data.h` |

The approved voice take is `voice/take5-42.wav`; `speech.py` cuts the unused
"Scan to start free." span and splits it into cues, reproducing the shipped
audio byte-for-byte. Ending QR target: `QR_URL` in `main/visual_story.c`.
Launcher cover format (ALCOVER1, RGB565 little-endian + A8) is documented in `cover.py`.
