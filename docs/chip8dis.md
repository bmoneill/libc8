<h1 align="center">
    <b>chip8dis</b>
</h1>

<h4 align="center">
    This is a disassembler for the CHIP-8 and SCHIP, utilizing libc8.
</h4>

## Usage

```bash
chip8dis [-alV] [-o outputfile] rom
```

- `-a` toggles printing of addresses.
- `-l` toggles printing of auto-generated labels.
- `-o` writes the output to `outputfile`.
- `-V` prints the version number.

By default, `chip8dis` will write to `stdout`.

## Notes

- Labels are numbered in address order. Addresses outside of the ROM are not
  labeled.
- Bytes that are not part of a whole instruction are written as `.DB`. These are
  the last byte of a ROM with an odd size, and both bytes of an instruction with
  a label pointing to its second byte.
- ROMs larger than 3584 bytes do not fit in memory and are rejected.
