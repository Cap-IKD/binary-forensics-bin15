#include <stdint.h>
#include <stdio.h>
#include <string.h>

static uint16_t read_u16_le(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static int validate_header(const uint8_t *h, long file_size, uint16_t *out_evidence_no) {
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

    *out_evidence_no = evidence_no;
    return 1;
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
    size_t nread = fread(header, 1, sizeof(header), fp);
    fclose(fp);

    if (nread != sizeof(header)) {
        fprintf(stderr, "Error: failed to read 16-byte header\n");
        return 1;
    }

    uint16_t evidence_no = 0;
    if (!validate_header(header, file_size, &evidence_no)) {
        return 1;
    }

    printf("Header valid: size=%ld bytes, evidence_no=%u\n", file_size, evidence_no);
    return 0;
}