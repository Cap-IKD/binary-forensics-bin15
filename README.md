# Binary Data Forensics and Recovery (binary-forensics-bin15)

A defensive C11 command-line tool that validates a CIUF binary evidence container (evidence/evidence.bin from STUDENT_15.bin), classifies every 48-byte record using strict first-match-wins forensic rules, recovers valid deleted payloads (0xD0), and writes a structured analysis report to stdout and recovery_report.txt.

## Project Structure
- src/main.c: C11 parser, header/record validator, 8-class classifier, union payload decoder, and report generator
- evidence/evidence.bin: Read-only binary evidence container (STUDENT_15.bin, 976 bytes)
- docs/: Problem analysis, binary format specification, design and algorithm, and testing/validation notes

## Build and Run
Compile with gcc -Wall -Wextra -std=c11 -o forensics src/main.c and run ./forensics evidence/evidence.bin.

## Documentation
- docs/problem-analysis.md
- docs/binary-format.md
- docs/design-and-algorithm.md
- docs/testing-and-validation.md
