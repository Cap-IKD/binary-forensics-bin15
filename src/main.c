#include <stdint.h>
#include <stdio.h>

static uint16_t read_u16_le(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

int main(void) {
    const char *path = "evidence/evidence.bin";
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        perror("Failed to open evidence/evidence.bin");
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
        fprintf(stderr, "Failed to read 16-byte header (read %zu bytes)\n", nread);
        return 1;
    }

    printf("File size: %ld bytes\n", file_size);
    printf("Header hex:");
    for (size_t i = 0; i < sizeof(header); i++) {
        printf(" %02X", header[i]);
    }
    printf("\n");

    printf("Magic: %.4s\n", (const char *)&header[0]);
    printf("Version: %u\n", read_u16_le(&header[4]));
    printf("Record count: %u\n", read_u16_le(&header[6]));
    printf("Record size: %u\n", read_u16_le(&header[8]));
    printf("Header size: %u\n", read_u16_le(&header[10]));
    printf("Evidence no: %u\n", read_u16_le(&header[12]));
    printf("Reserved: %u\n", read_u16_le(&header[14]));

    return 0;
}