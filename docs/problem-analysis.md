# Problem Analysis

## Goal
Build a defensive C11 command-line tool that validates a CIUF binary evidence file (evidence/evidence.bin from STUDENT_15.bin), classifies all 20 records using first-match-wins forensic rules, recovers valid deleted records (0xD0), and writes results to stdout and recovery_report.txt without altering the evidence file.

## Inputs and Outputs
- Input: Evidence binary path passed via CLI argument (976 bytes: 16-byte header + 20 x 48-byte records).
- Output: Record-by-record analysis and summary counts on stdout and in recovery_report.txt, plus errors on stderr.

## Constraints and Risks
- Compile cleanly with gcc -Wall -Wextra -std=c11.
- Parse little-endian integers and IEEE-754 floats via byte shifts and memcpy instead of raw struct casts.
- Check every heap allocation and free all memory before exiting.
