#include <stdint.h>
typedef struct {
    char magic[8];
    uint32_t version, kind;
    char id[32], title[64], board[32], reserved[16], api[16];
    char cap_magic[8];
    uint32_t cap_version, cap_flags, cap_api;
} app_descriptor_t;
_Static_assert(sizeof(app_descriptor_t) == 196, "Sugarat descriptor ABI");
__attribute__((used, section(".rodata_custom_desc"), aligned(4)))
const app_descriptor_t tia_descriptor = {
    "AGSYS001", 1, 3, "tidb.companion", "TiDB Companion", "SDGOODS-ESP32S3", "", "0.1.0",
    "AGLCAP01", 2, 0, 1
};
