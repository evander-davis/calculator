# Session persistence

The desktop emulator restores the previous session at startup and saves after
one second without calculator input, flushing remaining changes on normal exit. It
preserves scalar variables, `Ans`, random state, angle/output settings, history
and the unfinished Home expression; all ten Y expressions; graph and table
settings; six statistical lists and an unfinished list edit; and solver inputs.
Selection and editor cursors are restored where supported. Graph caches,
statistical results, pressed keys and other temporary state are recomputed or
reset. A Math menu reopens its underlying editor.

## Desktop files and recovery

Interactive runs use SDL's per-user application-data folder for
`evander-davis/calculator`. Files are named `session-v1.double.bin` and
`session-v1.float.bin`: changing numeric precision uses a separate profile.
Use `--state-dir PATH` for a particular folder, or `--no-state` to start fresh
without reading or writing a saved session.

Scripts, screenshots and self-tests start fresh by default. A script can
explicitly opt into persistence with `--state-dir PATH`; the script saves on
successful completion. `--self-test` cannot use a persistent profile. An
assertion or screenshot failure does not commit the script's changes.

An operating-system lock prevents two emulator processes from writing the
same profile. Each write creates a new file exclusively, writes and flushes it,
then replaces the old file atomically. A failure keeps the previous file and
leaves the new state in memory. The footer reports save failures, and the
interactive host retries after five seconds. Closing the program cannot
retain unsaved memory if every write attempt fails.

Missing files are a normal first-run condition. Invalid files leave the core
at its initialized defaults. Before replacing a rejected file, the desktop
host keeps its original bytes in an unused `.rejected-N` recovery file. A
valid record from an unsupported schema or precision is left untouched and
saving is disabled for that session; use a different `--state-dir` with a
compatible build. No conversion between precision formats is claimed.

## Portable contract

`calc_init()` reads the optional `Platform::storage` hook once.
`calc_save_state()` explicitly saves through its write hook and returns a
`PersistenceStatus`. `calc_persistence_status()` reports the latest outcome.
The core does not start timers or perform background I/O; the host decides
when to save. Hooks must accept the exact `kSessionSnapshotSize` (12,288 bytes)
under key `session-v1`. They run synchronously on the calculator thread.

The record has magic, schema version, numeric-precision marker, fixed record
size, payload length and CRC32. Integers and IEEE numeric bits use explicit
little-endian encoding. Text lengths, padding, counts, cursor positions,
finite numbers and cross-field invariants are checked before any state is
restored. Native C++ struct layout and pointers never enter the file.

One static 12 KiB buffer supports encoding, validation and loading without
heap allocation or a second large stack object. Restoration first validates
the whole record, then applies it. Saves also validate live state. Unchanged
records skip the write hook; failed writes remain retryable. A storage backend
must preserve its last good record when returning failure—core validation
alone cannot make a destructive backend atomic.

The RP2350 tether currently has no storage backend, so its state remains in
memory until reset. Standalone persistence still needs reserved flash space,
an interrupted-write recovery scheme, wear management and board testing.
Session snapshots are not a named-object filesystem, general import/export
format or implementation of TI's archive/memory commands.

## Verification

Core tests cover restart through semantic key flows, full lists, complex and
subnormal values, unfinished edits, corrupt/checksum-valid malformed records,
unsupported versions and precisions, read/write failure and retry. Independent
review tests exercise the serializer separately. Desktop tests check exact
file sizes, writer locking, atomic replacement and recovery copies; separate
emulator processes verify restart and isolated automation. A dummy SDL event
loop verifies autosaving from a static graph screen before shutdown. Actual
Windows filesystem behavior and RP2350 flash interruption remain device/host
verification gates.
