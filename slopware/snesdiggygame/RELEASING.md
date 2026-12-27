# Preparing a release candidate

The complete release workflow is validated on Windows. From the project directory,
with Python 3.10+, Pillow, the custom llvm-mos SDK, GCC/G++ and Mesen installed:

```powershell
python scripts/prepare_release.py --sdk C:/llvm-mos --mesen C:/path/to/Mesen.exe
```

`HOST_CC` overrides the host C compiler and `SPC_RENDER_CXX` overrides the audio
test renderer's C++ compiler; both default to the MinGW installation under
`C:/msys64/mingw64/bin`. The renderer downloads hash-pinned Game_Music_Emu source
files if its vendor cache is absent. These test tools are excluded from the ZIPs.

This regenerates assets, builds both ROMs, runs host and release-package tests,
then runs gameplay and audio checks on both ROMs. It verifies credits and creates:

- `build/SNESDiggyGame-release.zip`: regular ROM and player documentation.
- `build/SNESDiggyGame-test.zip`: clearly labelled 50x test ROM and documentation.
- `build/release-report.json`: local package hashes and validation evidence.

The packager can be rerun with `python scripts/package_release.py` after editing
documentation. Edit `CREDITS.md` as the single credit list; packaging regenerates
the UTF-8 `CREDITS.txt` in the project root and includes both in each archive.
It rejects mismatched ROMs, source inputs or validation receipts.
Source or test changes require rerunning the preparation command. ZIP file order,
timestamps and contents are deterministic for the same inputs. Verify distributed
files against `SHA256.json`; `RELEASE.json` identifies the variant and ROM hash.

## Before final release

- Finish a fresh regular-economy campaign and assess pacing and fuel availability.
- Listen to music/effect balance during sustained drilling and flying.
- Check text and controls with a controller on the intended display.
- Test the intended console/flash cartridge if claiming real-hardware support.
- Decide whether built-in saving is required; disclose its absence until added.
- Review the release notes and retained attribution records.

Keep candidate status until the relevant checks are complete. Packaging is local;
this command does not tag, push or publish a release. Do not distribute the entire
working directory: it contains research assets, test executables and build caches.
