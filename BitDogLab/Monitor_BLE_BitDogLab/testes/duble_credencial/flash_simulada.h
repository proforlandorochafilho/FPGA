#ifndef FLASH_SIMULADA_H
#define FLASH_SIMULADA_H
#include <stddef.h>
#include <stdint.h>
#define PICO_OK 0
#define FLASH_PAGE_SIZE 256u
#define FLASH_SECTOR_SIZE 4096u
#define PICO_FLASH_SIZE_BYTES 0x200000u
#define PICO_FLASH_BANK_TOTAL_SIZE (2u * FLASH_SECTOR_SIZE)
#define PICO_FLASH_BANK_STORAGE_OFFSET (PICO_FLASH_SIZE_BYTES - PICO_FLASH_BANK_TOTAL_SIZE)
extern uint8_t memoria[PICO_FLASH_SIZE_BYTES];
extern size_t tamanho_bin;
#define XIP_BASE ((uintptr_t)memoria)
#define FIM_FIRMWARE (XIP_BASE + tamanho_bin)
#define __not_in_flash_func(f) f
void flash_range_erase(uint32_t ofs, size_t n);
void flash_range_program(uint32_t ofs, const uint8_t *p, size_t n);
int flash_safe_execute(void (*callback)(void *), void *arg, uint32_t timeout_ms);
#endif
