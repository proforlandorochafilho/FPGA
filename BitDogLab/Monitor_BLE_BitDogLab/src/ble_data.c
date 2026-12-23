#include "ble_data.h"
#include <string.h>

// Bluetooth SIG, Heart Rate Service 1.0, seção 3.1.1.
bool hr_parse(const uint8_t *p, size_t n, hr_sample_t *out) {
    if (!p || !out || n < 2) return false;
    const uint8_t flags = p[0];
    // HRP 1.0. O coletor ignora os bits reservados dos flags.

    const bool wide = (flags & 1u) != 0;
    size_t used = wide ? 3u : 2u;
    if (flags & 0x08u) used += 2;  // energia gasta, uint16
    if (n < used) return false;
    if (flags & 0x10u) {
        // Os intervalos RR, se anunciados, formam um ou mais pares de bytes.
        if (n == used || (n - used) % 2 != 0) return false;
    } else if (n != used) {
        return false;
    }

    uint16_t bpm = p[1];
    if (wide) bpm = (uint16_t)(bpm | ((uint16_t)p[2] << 8));
    out->bpm = bpm;
    out->no_contact = (flags & 0x06u) == 0x04u;
    return true;
}

// UUID em ordem little-endian no anúncio, derivado de
// 0000180d-0000-1000-8000-00805f9b34fb.
static const uint8_t hrs128[16] = {
    0xfb, 0x34, 0x9b, 0x5f, 0x80, 0x00, 0x00, 0x80,
    0x00, 0x10, 0x00, 0x00, 0x0d, 0x18, 0x00, 0x00
};

static bool has_uuid16(uint8_t type, const uint8_t *p, size_t n, uint16_t uuid) {
    // Listas incompletas/completas de UUIDs e o UUID inicial de Service Data.
    size_t width;
    switch (type) {
    case 0x02: case 0x03: case 0x16: width = 2;  break;
    case 0x04: case 0x05: case 0x20: width = 4;  break;
    case 0x06: case 0x07: case 0x21: width = 16; break;
    default: return false;
    }
    if (n < width) return false;
    if (type >= 0x16) n = width;
    if (n % width != 0) return false;
    uint8_t base[16];
    memcpy(base, hrs128, sizeof base);
    base[12] = (uint8_t)uuid;
    base[13] = (uint8_t)(uuid >> 8);
    const uint8_t *target = width == 16 ? base : base + 12;
    for (size_t offset = 0; offset < n; offset += width) {
        if (memcmp(p + offset, target, width) == 0) return true;
    }
    return false;
}

static void save_name(adv_data_t *adv, const uint8_t *p, size_t n) {
    // Remover controles do texto exibido no terminal e normalizar o nome
    // para reconhecer também "Mi-Band", "Band9" e "SMART_BAND 9".
    char key[255];
    size_t k = 0, copied = 0;
    for (size_t i = 0; i < n && p[i]; ++i) {
        unsigned char c = p[i];
        if (copied < sizeof adv->name - 1)
            adv->name[copied++] = c >= 32 && c <= 126 ? (char)c : '?';
        if (c >= 'A' && c <= 'Z') c = (unsigned char)(c + ('a' - 'A'));
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))
            key[k++] = (char)c;
    }
    adv->name[copied] = '\0';
    key[k] = '\0';  // campo AD contém no máximo 254 bytes de dados
    adv->band = strstr(key, "xiaomi") || strstr(key, "miband") ||
                strstr(key, "band9") || strstr(key, "smartband");
}

adv_data_t adv_parse(const uint8_t *p, size_t n) {
    adv_data_t adv = {0};
    bool full_name = false;
    // Cada campo AD começa com um comprimento que inclui o tipo.
    while (p && n) {
        size_t len = *p++;
        n--;
        if (len == 0 || len > n) break;
        uint8_t type = p[0];
        if (type == 0x08 || type == 0x09) {
            if (len > 1 && p[1] && (type == 0x09 || !full_name)) {
                save_name(&adv, p + 1, len - 1);
                full_name = type == 0x09;  // preferir o nome completo
            }
        } else {
            adv.hrs |= has_uuid16(type, p + 1, len - 1, 0x180d);
            adv.fe95 |= has_uuid16(type, p + 1, len - 1, 0xfe95);
            adv.fdab |= has_uuid16(type, p + 1, len - 1, 0xfdab);
        }
        p += len;
        n -= len;
    }
    return adv;
}
