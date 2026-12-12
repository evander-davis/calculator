#!/usr/bin/env python3
"""Exercise persisted sessions through separate real emulator processes."""
import pathlib
import struct
import subprocess
import sys
import tempfile
import zlib


def main():
    executable = pathlib.Path(sys.argv[1]).resolve()
    with tempfile.TemporaryDirectory(prefix="calculator-restart-test-") as folder:
        root = pathlib.Path(folder)
        profile = root / "profile with spaces"
        script = root / "usage.txt"

        def run(commands, *, saved=True, expected=0, extra=()):
            script.write_text(commands, encoding="utf-8")
            args = [str(executable), "--headless", "--script", str(script)]
            if saved:
                args += ["--state-dir", str(profile)]
            result = subprocess.run(args + list(extra), cwd=root, capture_output=True, text=True, timeout=15)
            assert result.returncode == expected, (result.returncode, result.stdout, result.stderr)
            return result

        run("key Digit7 Store LetterA Enter\ntext 12+\nexpect expression 12+\n")
        snapshots = list(profile.glob("session-v1.*.bin"))
        assert len(snapshots) == 1
        snapshot = snapshots[0]
        original = snapshot.read_bytes()
        assert len(original) == 12288
        run("expect expression 12+\n")
        assert snapshot.read_bytes() == original, "unchanged restart rewrote semantic state"
        run("expect expression\ntext 99\n", saved=False)
        assert snapshot.read_bytes() == original, "default automation touched the saved profile"
        run("expect expression\ntext 88\n", saved=False, extra=("--no-state",))
        assert snapshot.read_bytes() == original, "fresh session touched the saved profile"
        run("expect expression 12+\nkey Digit3\nexpect expression 12+3\n")
        updated = snapshot.read_bytes()
        assert updated != original
        run("expect expression 12+3\n")

        corrupt = bytearray(updated)
        corrupt[-1] ^= 0x80
        snapshot.write_bytes(corrupt)
        rejected = run("expect expression\ntext 25\n")
        assert "DAMAGED" in rejected.stderr
        assert snapshot.with_name(snapshot.name + ".rejected-1").read_bytes() == corrupt
        run("expect expression 25\n")

        # A valid envelope with a future schema must survive attempts to save.
        future = bytearray(snapshot.read_bytes())
        struct.pack_into("<H", future, 8, 65535)
        struct.pack_into("<I", future, 20, zlib.crc32(future[:20] + future[24:]))
        snapshot.write_bytes(future)
        incompatible = run("expect expression\ntext 44\n", expected=1)
        assert "UNSUPPORTED" in incompatible.stderr
        assert snapshot.read_bytes() == future

        snapshot.write_bytes(b"truncated")
        run("expect expression\ntext 31\n")
        assert snapshot.with_name(snapshot.name + ".rejected-2").read_bytes() == b"truncated"
        run("expect expression 31\n")
        assert not list(profile.glob("*.tmp-*")), "temporary save file left after normal exit"
        run("", saved=True, expected=2, extra=("--no-state",))
        run("", saved=True, expected=2, extra=("--self-test",))
    print("Session process tests: restart, isolation, replacement, corruption recovery and version protection passed")


if __name__ == "__main__":
    main()
