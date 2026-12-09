# Testing and Validation

## Build Check
```bash
gcc -Wall -Wextra -std=c11 -o forensics src/main.c
```
Builds cleanly with zero compiler warnings.

## Test Matrix

| Test Case | File | Expected Behavior | Result |
| :--- | :--- | :--- | :--- |
| Primary evidence | `evidence/evidence.bin` (`STUDENT_15.bin`) | Valid `CIUF` header (`976` bytes); `20` records classified; valid `0xD0` records decoded; `valid_active + recovered + invalid == 20`. | Passed (`15` valid active, `2` recovered, `3` invalid; `2` `INT32` records recovered: `ID-836` -> `7242, 7720` and `ID-883` -> `2869, 3124`) |
| Invalid magic | `tests/bad_magic.bin` | Rejected at header validation with `Error: invalid magic (expected CIUF)` and non-zero exit code. | Passed |
| Truncated file | `tests/truncated.bin` | Rejected at size validation (`500` vs. `976` bytes) before reading records. | Passed |
| Corrupted checksum | `tests/bad_checksum.bin` | Record `[00]` flagged as `BAD_CHECKSUM`; `valid_active` decreases by `1` and `invalid` increases by `1`. | Passed |

## `STUDENT_15.bin` Findings Summary
- **Valid Active (`15`):** `[00]` (`ID-502`), `[02]` (`ID-417`), `[03]` (`ID-682`), `[04]` (`ID-810`), `[05]` (`ID-247`), `[06]` (`ID-491`), `[07]` (`ID-891`), `[09]` (`ID-171`), `[10]` (`ID-128`), `[11]` (`ID-585`), `[15]` (`ID-705`), `[16]` (`ID-526`), `[17]` (`ID-366`), `[18]` (`ID-894`), `[19]` (`ID-490`)
- **Recovered (`2`, `STATUS-0xD0`):**
  - `[01]` `ID-836` (`TYPE-2`, `LEN-8`): `INT32: 7242, 7720`
  - `[13]` `ID-883` (`TYPE-2`, `LEN-8`): `INT32: 2869, 3124`
- **Invalid (`3`):**
  - `[08]` `ID-235` (`STATUS-0xD0`, `TYPE-126`, `LEN-8`): `DAMAGED_TYPE`
  - `[12]` `ID-808` (`STATUS-0xA1`, `TYPE-1`, `LEN-0`): `INVALID_LENGTH`
  - `[14]` `ID-399` (`STATUS-0xA1`, `TYPE-1`, `LEN-9`): `BAD_CHECKSUM`
- **Accounting check:** `15 (valid_active) + 2 (recovered) + 3 (invalid) = 20` total records (`0` duplicate IDs, `0` invalid IDs, `0` damaged status).

