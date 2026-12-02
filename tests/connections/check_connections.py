#!/usr/bin/env python3
"""Multi-connection share.conf parser, store round trip and request flow, ASan/UBSan."""
from pathlib import Path
import argparse, hashlib, json, os, re, subprocess

ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent
LIB = ROOT / "src/blackwire/library"
STREAM = ROOT / "src/blackwire/streamreader"
CASES = {
    "share_set": ["share_set_test.c", STREAM / "share_config.c"],
    "store_roundtrip": ["store_roundtrip_test.c", LIB / "native_setup.c", LIB / "native_request.c",
                        STREAM / "share_config.c", STREAM / "manifest.c"],
    "connections_flow": ["connections_flow_test.c", LIB / "native_request.c", STREAM / "share_config.c"],
}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    out = parser.parse_args().output.resolve()
    assert out.is_relative_to(ROOT / "build") and not out.exists()
    out.mkdir(parents=True)
    # Same host build of the settings store as tests/diagnostics/check_settings_storage.py.
    flags = ["clang-18", "-std=gnu11", "-D_DEFAULT_SOURCE", "-DBW_NATIVE_SETUP_HOST_TEST=1",
             "-DBW_SEND_DIAGNOSTIC=1", '-DBW_SEND_LOG_PATH="' + str(out / "send.log") + '"', "-O1", "-g", "-Wall", "-Wextra", "-Werror", "-Wno-unused-function", "-Wno-misleading-indentation",
             "-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-fno-omit-frame-pointer"]
    for folder in (LIB, STREAM, ROOT / "vendor/libsmb2/include"):
        flags += ["-I", str(folder)]
    env = {**os.environ, "ASAN_OPTIONS": "halt_on_error=1:detect_leaks=1", "UBSAN_OPTIONS": "halt_on_error=1"}
    results, checks = {}, 0
    for name, (test, *sources) in CASES.items():
        binary = out / name
        argv = flags + [str(HERE / test), *map(str, sources), "-pthread", "-o", str(binary)]
        r = subprocess.run(argv, capture_output=True, text=True)
        (out / (name + "-compile.log")).write_text(r.stdout + r.stderr)
        assert r.returncode == 0, r.stderr
        r = subprocess.run([binary], capture_output=True, text=True, env=env, cwd=out)
        (out / (name + "-run.log")).write_text(r.stdout + r.stderr)
        assert r.returncode == 0 and "FAIL" not in r.stdout, r.stdout + r.stderr
        counted = sum(int(n) for n in re.findall(r"(\d+)\s+checks?", r.stdout + r.stderr))
        checks += counted
        results[name] = {"passed": True, "checks": counted,
                         "sha256": hashlib.sha256((HERE / test).read_bytes()).hexdigest()}
    proof = {"passed": True, "cases": results, "checks": checks, "sanitizers": ["address", "undefined"],
             "consoleContacted": False, "networkConnected": False}
    (out / "proof.json").write_text(json.dumps(proof, indent=2) + "\n")
    print(json.dumps({"passed": True, "checks": checks}))


if __name__ == "__main__":
    main()
