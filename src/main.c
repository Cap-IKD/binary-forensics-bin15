#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint16_t id;
    uint8_t status;
    uint8_t type;
    uint16_t data_length;
    uint16_t checksum;
    char filename[17];
    uint8_t payload[24];
} Record;

static uint16_t read_u16_le(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t read_u32_le(const uint8_t *p) {
    return (uint32_t)p[0] |
           ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static int validate_header(const uint8_t *h, long file_size,
                           uint16_t *out_record_count,
                           uint16_t *out_record_size,
                           uint16_t *out_header_size,
                           uint16_t *out_evidence_no) {
    if (memcmp(&h[0], "CIUF", 4) != 0) {
        fprintf(stderr, "Error: invalid magic (expected CIUF)\n");
        return 0;
    }

    uint16_t version = read_u16_le(&h[4]);
    uint16_t record_count = read_u16_le(&h[6]);
    uint16_t record_size = read_u16_le(&h[8]);
    uint16_t header_size = read_u16_le(&h[10]);
    uint16_t evidence_no = read_u16_le(&h[12]);
    uint16_t reserved = read_u16_le(&h[14]);

    if (version != 1) {
        fprintf(stderr, "Error: invalid version %u (expected 1)\n", version);
        return 0;
    }
    if (record_count != 20) {
        fprintf(stderr, "Error: invalid record_count %u (expected 20)\n", record_count);
        return 0;
    }
    if (record_size != 48) {
        fprintf(stderr, "Error: invalid record_size %u (expected 48)\n", record_size);
        return 0;
    }
    if (header_size != 16) {
        fprintf(stderr, "Error: invalid header_size %u (expected 16)\n", header_size);
        return 0;
    }
    if (reserved != 0) {
        fprintf(stderr, "Error: invalid reserved value %u (expected 0)\n", reserved);
        return 0;
    }

    long expected_size = (long)header_size + (long)record_count * (long)record_size;
    if (file_size != expected_size) {
        fprintf(stderr, "Error: invalid file size %ld (expected %ld)\n", file_size, expected_size);
        return 0;
    }

    *out_record_count = record_count;
    *out_record_size = record_size;
    *out_header_size = header_size;
    *out_evidence_no = evidence_no;
    return 1;
}

static Record parse_record_bytes(const uint8_t *b) {
    Record r;
    memset(&r, 0, sizeof(r));

    r.id = read_u16_le(&b[0]);
    r.status = b[2];
    r.type = b[3];
    r.data_length = read_u16_le(&b[4]);
    r.checksum = read_u16_le(&b[6]);

    for (size_t i = 0; i < 16; i++) {
        uint8_t ch = b[8 + i];
        r.filename[i] = (ch == 0) ? '\0' : (char)ch;
    }
    r.filename[16] = '\0';

    memcpy(r.payload, &b[24], 24);
    return r;
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <path-to-evidence.bin>\n", argv[0]);
        return 1;
    }

    const char *path = argv[1];
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        perror("Failed to open evidence file");
        return 1;
    }

    if (fseek(fp, 0, SEEK_END) != 0) {
        perror("fseek failed");
        fclose(fp);
        return 1;
    }

    long file_size = ftell(fp);
    if (file_size < 0) {
        perror("ftell failed");
        fclose(fp);
        return 1;
    }

    rewind(fp);

    uint8_t header[16];
    size_t hread = fread(header, 1, sizeof(header), fp);
    if (hread != sizeof(header)) {
        fprintf(stderr, "Error: failed to read 16-byte header\n");
        fclose(fp);
        return 1;
    }

    uint16_t record_count = 0;
    uint16_t record_size = 0;
    uint16_t header_size = 0;
    uint16_t evidence_no = 0;
    if (!validate_header(header, file_size, &record_count, &record_size,
                         &header_size, &evidence_no)) {
        fclose(fp);
        return 1;
    }

    size_t body_bytes = (size_t)record_count * (size_t)record_size;
    uint8_t *raw_records = malloc(body_bytes);
    Record *records = malloc((size_t)record_count * sizeof(Record));
    if (!raw_records || !records) {
        fprintf(stderr, "Error: memory allocation failed\n");
        free(raw_records);
        free(records);
        fclose(fp);
        return 1;
    }

    if (fseek(fp, (long)header_size, SEEK_SET) != 0) {
        perror("fseek to records failed");
        free(raw_records);
        free(records);
        fclose(fp);
        return 1;
    }

    size_t rread = fread(raw_records, 1, body_bytes, fp);
    fclose(fp);

    if (rread != body_bytes) {
        fprintf(stderr, "Error: failed to read all record bytes (%zu/%zu)\n", rread, body_bytes);
        free(raw_records);
        free(records);
        return 1;
    }

    printf("Header valid: size=%ld bytes, evidence_no=%u, records=%u\n\n",
           file_size, evidence_no, record_count);

    for (uint16_t i = 0; i < record_count; i++) {
        const uint8_t *rec_ptr = raw_records + ((size_t)i * (size_t)record_size);
        records[i] = parse_record_bytes(rec_ptr);
        uint32_t first_word = read_u32_le(records[i].payload);
        printf("[%02u] id=%u status=0x%02X type=%u len=%u csum=%u file=\"%s\" p0=0x%08X\n",
               i, records[i].id, records[i].status, records[i].type,
               records[i].data_length, records[i].checksum,
               records[i].filename, first_word);
    }

    free(raw_records);
    free(records);
    return 0;
}