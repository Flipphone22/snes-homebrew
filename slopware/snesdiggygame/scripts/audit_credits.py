"""Verify retained attribution evidence; this does not determine copyright ownership."""
import ast
import hashlib
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def read(name):
    return (ROOT / name).read_text(encoding="utf-8")


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def audit():
    inventory = json.loads(read("licenses/audit-inventory.json"))
    verified = {}

    def verify(name, expected):
        actual = sha(ROOT / name)
        if actual != expected:
            raise ValueError(f"Attribution evidence changed: {name}")
        verified[name] = actual

    for entry in inventory["hash_verification"]:
        verify(entry["file"], entry["expected_sha256"])
    for entry in inventory["notice_copies"]:
        verify(entry["file"], entry["sha256"])
    for name, expected in inventory["generated_notice_hashes"].items():
        verify("licenses/" + name, expected)
    for package in inventory["research_packages"]:
        for entry in package["evidence_and_archives"]:
            verify(entry["file"], entry["sha256"])
    art = json.loads(read("assets/cc0/manifest.json"))
    for pack in art:
        for name in pack["files"]:
            verify("assets/cc0/" + name, pack["sha256"][name])
    music = json.loads(read("research/audio/music-selection.json"))["music"]
    for song in music:
        verify("research/audio/" + song["source"], song["sha256"])

    reference = read("audio/tests/reference/ft2_automation.c")
    values = re.search(r"vibratoTab\[32\][^{]+\{([^}]+)\}", reference).group(1)
    reference_table = bytes(int(v) for v in re.findall(r"\d+", values))
    generator = read("audio/tools/native_data.py")
    values = re.search(r"emit\('native_manual_sine',\s*(\[[^]]+\])", generator).group(1)
    generated_table = bytes(ast.literal_eval(values))
    header = read("audio/build/native_data.h")
    values = re.search(r"native_manual_sine\[32\]=\{([^}]+)\}", header).group(1)
    header_table = bytes(int(v) for v in values.split(","))
    if not (len(reference_table) == 32 and reference_table == generated_table == header_table):
        raise ValueError("Recheck FT2 runtime table provenance")
    payload = (ROOT / "audio/build/payload.bin").read_bytes()
    spc = (ROOT / "audio/build/engine.spc").read_bytes()
    payload_offset = payload.find(reference_table)
    spc_offset = spc.find(reference_table, 0x100, 0x10100)
    if payload_offset < 0 or spc_offset < 0:
        raise ValueError("Recheck FT2 table inclusion in runtime payload")
    if "native_manual_sine[" not in read("audio/engine/native.inc"):
        raise ValueError("Recheck runtime table use")

    roms = []
    for stem in ("SNESDiggyGame", "SNESDiggyGame-50xOre"):
        name = "build/" + stem + ".sfc"
        build = json.loads(read("build/" + stem + "-build.json"))
        verify(name, build["rom_sha256"])
        verify("audio/build/payload.bin", build["payload_sha256"])
        verify("audio/build/engine.spc", build["engine_sha256"])
        data = (ROOT / name).read_bytes()
        start = build["payload_file_offset"]
        if len(data) != build["rom_bytes"] or data[start:start + len(payload)] != payload:
            raise ValueError(f"ROM payload mismatch: {name}")
        roms.append({"file": name, "sha256": verified[name], "bytes": len(data),
                     "ft2_table_file_offset": start + payload_offset})

    extensions = {".c", ".h", ".cpp", ".s", ".inc", ".ld", ".py", ".lua", ".ps1", ".bat"}
    sources = {}
    for path in sorted(ROOT.rglob("*")):
        rel = path.relative_to(ROOT)
        if any(part in {"build", ".git", "__pycache__"} for part in rel.parts):
            continue
        if path.is_file() and path.suffix.lower() in extensions:
            sources[rel.as_posix()] = sha(path)
    report = {
        "audit_date": inventory["audit_date"],
        "scope": "Current source, asset manifests, retained notices and research evidence, and both ROM payloads.",
        "limits": "Hash checks preserve reviewed evidence; they do not prove ownership of upstream samples or automatically discover all licensing obligations. Generated build caches and external tools are discussed in LICENSE_AUDIT.md, not treated as authored source.",
        "art_packs": [{k: p[k] for k in ("name", "author", "url", "license")} for p in art],
        "music": [{k: s[k] for k in ("title", "author", "page", "license")} | {"license_note": s.get("license_note", "")} for s in music],
        "sound_effects": json.loads(read("audio/build/sfx-data-report.json")),
        "research_packages": [p["directory"] for p in inventory["research_packages"]],
        "verified_evidence": verified,
        "source_inventory_excluding_build_caches": sources,
        "ft2_runtime_evidence": {
            "table": "native_manual_sine matches upstream vibratoTab (32 bytes)",
            "table_sha256": hashlib.sha256(reference_table).hexdigest(),
            "spc_file_offset": spc_offset,
            "spc_ram_address": spc_offset - 0x100,
            "payload_file_offset": payload_offset,
            "runtime_use": "audio/engine/native.inc",
            "additional_derivation_comment": "audio/engine/mix.s: FT2-derived staged rounding",
            "notice": "licenses/ft2-clone-BSD-3-Clause.txt",
        },
        "roms": roms,
    }
    target = ROOT / "licenses/credits-audit.json"
    target.write_text(json.dumps(report, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(f"Credits evidence verified: {len(verified)} files, {len(sources)} source files inventoried, {len(roms)} ROM payloads")
    return report


if __name__ == "__main__":
    audit()
