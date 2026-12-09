# Design and Algorithm

## Module Breakdown (src/main.c)
- Endian Helpers: read_u16_le, read_u32_le, read_i32_le, and read_f32_le decode little-endian values byte-by-byte and via memcpy without unaligned struct casts.
- Header Validator: validate_header checks the CIUF magic string, header fields, and exact 976-byte file size before allocating record memory.
- Record Parser: parse_record_bytes parses each 48-byte record into a Record struct with NUL-terminated filename.
- Classifier and Payload Decoder: classify_and_recover and decode_recovered_payload apply the 8 first-match-wins rules, track indexes with realloc, and decode RECOVERED payloads using PayloadUnion.
- Report Writer and Cleanup: write_report_to_stream and free_stats write output to stdout and recovery_report.txt and free all heap memory.

## Core Data Structures
- PayloadUnion: Shared union for decoded TEXT, INT32, and COORD payloads.
- Record: Holds parsed header/record fields, classification result, and decoded payload.
- ReportStats: Tracks summary counts plus dynamically grown duplicate ID and recovered index arrays.
