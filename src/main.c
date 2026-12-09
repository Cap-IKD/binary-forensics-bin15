#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum {
    CLASS_DAMAGED_STATUS = 1,
    CLASS_DAMAGED_TYPE,
    CLASS_INVALID_ID,
    CLASS_INVALID_LENGTH,
    CLASS_BAD_CHECKSUM,
    CLASS_DUPLICATE_ID,
    CLASS_VALID_ACTIVE,
    CLASS_RECOVERED
} RecordClass;

typedef union {
    char text[25];
    int32_t ints[6];
    float coords[2];
} PayloadUnion;

typedef struct {
    uint16_t id;
    uint8_t status;
    uint8_t type;
    uint16_t data_length;
    uint16_t checksum;
    char filename[17];
    uint8_t payload[24];
    RecordClass classification;
    PayloadUnion decoded;
} Record;

typedef struct {
    size_t total;
    size_t valid_active;
    size_t deleted_total;
    size_t recovered;
    size_t invalid;
    size_t damaged_status;
    size_t damaged_type;
    size_t invalid_id;
    size_t invalid_length;
    size_t bad_checksum;
    size_t duplicate_id;
    uint16_t *dup_ids;
    size_t dup_count;
    size_t dup_cap;
    size_t *recovered_indices;
    size_t rec_count;
    size_t rec_cap;
} ReportStats;

static uint16_t read_u16_le(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t read_u32_le(const uint8_t *p) {
    return (uint32_t)p[0] |
           ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static int32_t read_i32_le(const uint8_t *p) {
    return (int32_t)read_u32_le(p);
}

static float read_f32_le(const uint8_t *p) {
    uint32_t bits = read_u32_le(p);
    float val = 0.0f;
    memcpy(&val, &bits, sizeof(val));
    return val;
}

static int validate_header(const uint8_t *h, long file_size,
                           uint16_t *out_record_count,
                           uint16_t *out_record_size,
                           uint16_t *out_header_size) {
    if (memcmp(&h[0], "CIUF", 4) != 0) {
        fprintf(stderr, "Error: invalid magic (expected CIUF)\n");
        return 0;
    }

    uint16_t version = read_u16_le(&h[4]);
    uint16_t record_count = read_u16_le(&h[6]);
    uint16_t record_size = read_u16_le(&h[8]);
    uint16_t header_size = read_u16_le(&h[10]);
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
        fprintf(stderr, "Error: invalid reserved %u (expected 0)\n", reserved);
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

static int is_valid_length_for_type(uint8_t type, uint16_t len) {
    if (len == 0 || len > 24) {
        return 0;
    }
    if (type == 1) {
        return 1;
    }
    if (type == 2) {
        return (len >= 4 && len <= 24 && (len % 4u) == 0u);
    }
    if (type == 3) {
        return (len == 8);
    }
    return 0;
}

static uint16_t compute_checksum(const uint8_t *payload, uint16_t len) {
    uint32_t sum = 0;
    for (uint16_t k = 0; k < len; k++) {
        sum += (uint32_t)payload[k];
    }
    return (uint16_t)(sum % 65536u);
}

static int is_duplicate_id(const Record *records, size_t current_idx, uint16_t id) {
    for (size_t j = 0; j < current_idx; j++) {
        if (records[j].id == id) {
            return 1;
        }
    }
    return 0;
}

static int append_recovered_index(ReportStats *stats, size_t idx) {
    if (stats->rec_count == stats->rec_cap) {
        size_t new_cap = (stats->rec_cap == 0) ? 4 : stats->rec_cap * 2;
        size_t *grown = realloc(stats->recovered_indices, new_cap * sizeof(size_t));
        if (!grown) {
            return 0;
        }
        stats->recovered_indices = grown;
        stats->rec_cap = new_cap;
    }
    stats->recovered_indices[stats->rec_count++] = idx;
    return 1;
}

static int append_dup_id(ReportStats *stats, uint16_t id) {
    if (stats->dup_count == stats->dup_cap) {
        size_t new_cap = (stats->dup_cap == 0) ? 4 : stats->dup_cap * 2;
        uint16_t *grown = realloc(stats->dup_ids, new_cap * sizeof(uint16_t));
        if (!grown) {
            return 0;
        }
        stats->dup_ids = grown;
        stats->dup_cap = new_cap;
    }
    stats->dup_ids[stats->dup_count++] = id;
    return 1;
}

static void decode_recovered_payload(Record *r) {
    memset(&r->decoded, 0, sizeof(r->decoded));
    if (r->type == 1) {
        for (uint16_t i = 0; i < r->data_length; i++) {
            uint8_t c = r->payload[i];
            r->decoded.text[i] = (c >= 32 && c <= 126) ? (char)c : '.';
        }
        r->decoded.text[r->data_length] = '\0';
    } else if (r->type == 2) {
        size_t count = (size_t)r->data_length / 4u;
        for (size_t i = 0; i < count; i++) {
            r->decoded.ints[i] = read_i32_le(&r->payload[i * 4u]);
        }
    } else if (r->type == 3) {
        r->decoded.coords[0] = read_f32_le(&r->payload[0]);
        r->decoded.coords[1] = read_f32_le(&r->payload[4]);
    }
}

static const char *class_label(RecordClass cls) {
    switch (cls) {
        case CLASS_DAMAGED_STATUS: return "DAMAGED_STATUS";
        case CLASS_DAMAGED_TYPE:   return "DAMAGED_TYPE";
        case CLASS_INVALID_ID:     return "INVALID_ID";
        case CLASS_INVALID_LENGTH: return "INVALID_LENGTH";
        case CLASS_BAD_CHECKSUM:   return "BAD_CHECKSUM";
        case CLASS_DUPLICATE_ID:   return "DUPLICATE_ID";
        case CLASS_VALID_ACTIVE:   return "VALID_ACTIVE";
        case CLASS_RECOVERED:      return "RECOVERED";
        default:                   return "UNKNOWN";
    }
}

static int classify_and_recover(Record *records, size_t count, ReportStats *stats) {
    stats->total = count;
    for (size_t i = 0; i < count; i++) {
        Record *r = &records[i];

        if (r->status == 0xD0) {
            stats->deleted_total++;
        }

        if (r->status != 0xA1 && r->status != 0xD0) {
            r->classification = CLASS_DAMAGED_STATUS;
            stats->damaged_status++;
            stats->invalid++;
        } else if (r->type != 1 && r->type != 2 && r->type != 3) {
            r->classification = CLASS_DAMAGED_TYPE;
            stats->damaged_type++;
            stats->invalid++;
        } else if (r->id == 0 || r->id > 999) {
            r->classification = CLASS_INVALID_ID;
            stats->invalid_id++;
            stats->invalid++;
        } else if (!is_valid_length_for_type(r->type, r->data_length)) {
            r->classification = CLASS_INVALID_LENGTH;
            stats->invalid_length++;
            stats->invalid++;
        } else if (compute_checksum(r->payload, r->data_length) != r->checksum) {
            r->classification = CLASS_BAD_CHECKSUM;
            stats->bad_checksum++;
            stats->invalid++;
        } else if (is_duplicate_id(records, i, r->id)) {
            r->classification = CLASS_DUPLICATE_ID;
            stats->duplicate_id++;
            stats->invalid++;
            if (!append_dup_id(stats, r->id)) {
                return 0;
            }
        } else if (r->status == 0xA1) {
            r->classification = CLASS_VALID_ACTIVE;
            stats->valid_active++;
        } else {
            r->classification = CLASS_RECOVERED;
            stats->recovered++;
            decode_recovered_payload(r);
            if (!append_recovered_index(stats, i)) {
                return 0;
            }
        }
    }
    return 1;
}

static void write_report_to_stream(FILE *out, const Record *records,
                                   size_t count, const ReportStats *stats) {
    fprintf(out, "RECORD ANALYSIS\n");
    for (size_t i = 0; i < count; i++) {
        const Record *r = &records[i];
        fprintf(out, "[%02zu]\n", i);
        fprintf(out, "ID-%u STATUS-0x%02X TYPE-%u LEN-%u %s\n",
                r->id, r->status, r->type, r->data_length, class_label(r->classification));

        if (r->classification == CLASS_RECOVERED) {
            if (r->type == 1) {
                fprintf(out, "TEXT: %s\n", r->decoded.text);
            } else if (r->type == 2) {
                size_t n_ints = (size_t)r->data_length / 4u;
                fprintf(out, "INT32:");
                for (size_t k = 0; k < n_ints; k++) {
                    fprintf(out, "%s %d", (k == 0) ? "" : ",", r->decoded.ints[k]);
                }
                fprintf(out, "\n");
            } else if (r->type == 3) {
                fprintf(out, "COORD: %.6f, %.6f\n", r->decoded.coords[0], r->decoded.coords[1]);
            }
        }
    }

    fprintf(out, "\nSUMMARY\n");
    fprintf(out, "Total records: %zu\n", stats->total);
    fprintf(out, "Valid active records: %zu\n", stats->valid_active);
    fprintf(out, "Deleted records: %zu\n", stats->deleted_total);
    fprintf(out, "Recovered records: %zu\n", stats->recovered);
    fprintf(out, "Invalid records: %zu\n", stats->invalid);
    fprintf(out, "Damaged status: %zu\n", stats->damaged_status);
    fprintf(out, "Invalid length: %zu\n", stats->invalid_length);
    fprintf(out, "Duplicate IDs detected: %zu\n", stats->duplicate_id);
    fprintf(out, "Damaged type: %zu\n", stats->damaged_type);
    fprintf(out, "Bad checksum: %zu\n", stats->bad_checksum);
    fprintf(out, "Invalid ID: %zu\n", stats->invalid_id);

    fprintf(out, "Duplicate ID:");
    if (stats->dup_count == 0) {
        fprintf(out, " none\n");
    } else {
        for (size_t i = 0; i < stats->dup_count; i++) {
            fprintf(out, " ID-%u", stats->dup_ids[i]);
        }
        fprintf(out, "\n");
    }
}

static void free_stats(ReportStats *stats) {
    free(stats->dup_ids);
    free(stats->recovered_indices);
    stats->dup_ids = NULL;
    stats->recovered_indices = NULL;
    stats->dup_count = 0;
    stats->dup_cap = 0;
    stats->rec_count = 0;
    stats->rec_cap = 0;
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <path-to-evidence.bin>\n", argv[0]);
        return 1;
    }

    FILE *fp = fopen(argv[1], "rb");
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
    if (fread(header, 1, sizeof(header), fp) != sizeof(header)) {
        fprintf(stderr, "Error: failed to read header\n");
        fclose(fp);
        return 1;
    }

    uint16_t record_count = 0;
    uint16_t record_size = 0;
    uint16_t header_size = 0;
    if (!validate_header(header, file_size, &record_count, &record_size, &header_size)) {
        fclose(fp);
        return 1;
    }

    size_t body_bytes = (size_t)record_count * (size_t)record_size;
    uint8_t *raw = malloc(body_bytes);
    Record *records = calloc((size_t)record_count, sizeof(Record));
    if (!raw || !records) {
        fprintf(stderr, "Error: memory allocation failed\n");
        free(raw);
        free(records);
        fclose(fp);
        return 1;
    }

    if (fseek(fp, (long)header_size, SEEK_SET) != 0 ||
        fread(raw, 1, body_bytes, fp) != body_bytes) {
        fprintf(stderr, "Error: failed to read record data\n");
        free(raw);
        free(records);
        fclose(fp);
        return 1;
    }
    fclose(fp);

    for (size_t i = 0; i < (size_t)record_count; i++) {
        records[i] = parse_record_bytes(raw + i * (size_t)record_size);
    }
    free(raw);

    ReportStats stats;
    memset(&stats, 0, sizeof(stats));
    if (!classify_and_recover(records, (size_t)record_count, &stats)) {
        fprintf(stderr, "Error: out of memory while recording results\n");
        free_stats(&stats);
        free(records);
        return 1;
    }

    write_report_to_stream(stdout, records, (size_t)record_count, &stats);

    FILE *out_fp = fopen("recovery_report.txt", "w");
    if (!out_fp) {
        perror("Failed to write recovery_report.txt");
        free_stats(&stats);
        free(records);
        return 1;
    }
    write_report_to_stream(out_fp, records, (size_t)record_count, &stats);
    fclose(out_fp);

    free_stats(&stats);
    free(records);
    return 0;
}