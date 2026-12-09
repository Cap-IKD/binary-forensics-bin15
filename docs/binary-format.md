# Binary Format Specification

## Container Overview
- Evidence file: evidence/evidence.bin (from STUDENT_15.bin)
- Total size: 976 bytes (16-byte header + 20 records x 48 bytes)
- Endianness: Little-endian for multi-byte integer and float fields

## Header Layout (16 Bytes, Offsets 0..15)
- 0..3 (4 bytes): magic = CIUF (43 49 55 46)
- 4..5 (uint16_t LE): version = 1
- 6..7 (uint16_t LE): record_count = 20
- 8..9 (uint16_t LE): record_size = 48
- 10..11 (uint16_t LE): header_size = 16
- 12..13 (uint16_t LE): evidence_no = 15
- 14..15 (uint16_t LE): reserved = 0

## Record Layout (48 Bytes Each, Starting at 16 + 48 * i)
- 0..1 (uint16_t LE): id (valid range 1..999, unique across prior records)
- 2 (uint8_t): status (0xA1 = active, 0xD0 = deleted)
- 3 (uint8_t): type (1 = TEXT, 2 = INT32, 3 = COORD)
- 4..5 (uint16_t LE): data_length (payload byte count)
- 6..7 (uint16_t LE): checksum (sum of payload[0..data_length - 1] mod 65536)
- 8..23 (char[16]): filename
- 24..47 (uint8_t[24]): payload

## Type Length Rules and 8-Class Precedence (First Match Wins)
- Length rules: TEXT (type 1) requires 1..24 bytes; INT32 (type 2) requires 4..24 bytes and multiple of 4; COORD (type 3) requires 8 bytes (two float32 values).
- Precedence: 1. DAMAGED_STATUS, 2. DAMAGED_TYPE, 3. INVALID_ID, 4. INVALID_LENGTH, 5. BAD_CHECKSUM, 6. DUPLICATE_ID, 7. VALID_ACTIVE, 8. RECOVERED.
